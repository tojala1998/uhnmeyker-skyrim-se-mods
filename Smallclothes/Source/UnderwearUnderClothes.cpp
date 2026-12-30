// Underwear Under Clothes - SKSE plugin for Skyrim Special Edition 1.7.104
// The separate bra, underwear, garter belt and stockings use their own equipment slots, so the game draws them on top of
// regular clothes. While the player wears something on the body slot, this hides their models (the game's own "hidden" flag).
// They stay equipped and nothing goes into the save. Since 1.2 this also works for followers and everyone else nearby: the game's
// "load this person's model" call is only used to note who is around.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>
#include <vector>
#include <set>
#include <map>

struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
struct Message { const char* sender; uint32_t type, dataLen; void* data; };
struct Messaging { uint32_t version; bool (*RegisterListener)(uint32_t, const char*, void (*)(Message*)); };
struct TaskDelegate { virtual void Run() = 0; virtual void Dispose() = 0; };      // vtable layout must stay exactly Run, Dispose
struct Tasks { uint32_t version; void (*AddTask)(TaskDelegate*); };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 1, "UnderwearUnderClothes", "", "", 0, 0, { kRuntime17, 0 }, 0 };

static Tasks* tasks; static FILE* logFile; static volatile LONG inGame, queued; static uint8_t *base, *end; static void** playerPtr;
static std::vector<std::string> showWith; static bool hide = true, off; static CRITICAL_SECTION lock; static std::map<uint32_t, std::string> lastState; static std::set<uint32_t> around; static void** characterVt; static void* (*FindForm)(uint32_t); static wchar_t listPath[MAX_PATH];
static void Log(const char* f, ...) {
	if (!logFile) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(logFile, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
	va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a); fputc('\n', logFile); fflush(logFile);
}
static bool InGame(const void* p) { return (uint8_t*)p >= base && (uint8_t*)p < end; }

// ---------------------------------------------------------------- game layout
enum { kArmor = 26, kArmature = 102, kSlots = 42, kBody = 2 };                 // slot 32 is the third one
struct Worn { uint8_t* item; uint8_t* addon; void* model; void* skin; uint8_t* node; uint8_t rest[0x78 - 0x28]; };
static_assert(sizeof(Worn) == 0x78, "size");
static const char* Name(uint8_t* form) {        // armor only
	if (!form || form[0x1A] != kArmor || !InGame(*(void**)(form + 0x30))) return ""; const char* s = *(const char**)(form + 0x38); return s ? s : "";
}
static bool Starts(const char* s, const char* p) { return !strncmp(s, p, strlen(p)); }
static bool Separate(const char* n) { return Starts(n, "Bra - ") || Starts(n, "Underwear - ") || Starts(n, "Garter Belt - ") || Starts(n, "Stockings - ") || Starts(n, "Undergarments - "); }      // a full set in the body slot counts as clothes for nothing, so it still shows
static std::string Lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }      // the game doesn't keep upper and lower case reliably
static bool Covers(uint8_t* form) {              // regular clothing or armor, not bare skin or the one-piece underwear
	const char* n = Name(form); if (!*n || (*(uint32_t*)(form + 0x10) & 4) || Starts(n, "Undergarments") || Separate(n)) return false;
	std::string key = Lower(std::to_string(*(uint32_t*)(form + 0x14) & 0xFFF) + "|" + n);                           // same rule as in the settings page script
	EnterCriticalSection(&lock); bool covers = hide; for (auto& s : showWith) if (s == key) covers = false; LeaveCriticalSection(&lock); return covers;
}

static bool Dress(uint8_t* who, uint32_t id) {    // hides or shows one person's underwear; false if they have none on
	void** vt = *(void***)who; uint8_t** holder = ((uint8_t** (*)(void*))vt[0x7F])(who); uint8_t* biped = holder ? *holder : nullptr; if (!biped) return false;     // GetBiped
	Worn* worn = (Worn*)(biped + 0x10); std::string state; bool cover = false, any = false;
	for (int i = 0; i < kSlots; i++) {
		Worn& w = worn[i]; if (!w.item || !w.node || !w.addon || w.addon[0x1A] != kArmature || !Separate(Name(w.item)) || !InGame(*(void**)w.node)) continue;
		if (!any) { any = true; cover = Covers(worn[kBody].item); }
		uint32_t& flags = *(uint32_t*)(w.node + 0xF4); if (cover) flags |= 1; else flags &= ~1u;                   // bit 0: hidden
		if (state.find(Name(w.item)) == std::string::npos) { if (!state.empty()) state += ", "; state += Name(w.item); }
	}
	if (any) { const char* over = Name(worn[kBody].item); state = (cover ? "hiding " : "showing ") + state + (*over ? std::string(cover ? " under " : " with ") + over : ""); }
	std::string& last = lastState[id]; if (state != last) { last = state; if (any) { if (id == 0x14) Log("%s", state.c_str()); else Log("%08X: %s", id, state.c_str()); } }
	return any;
}
static void Update() {                           // on the game's main thread
	uint8_t* player = *(uint8_t**)playerPtr; if (off || !player) return;
	void** vt = *(void***)player; if (!InGame(vt) || !InGame(vt[0x7F])) { off = true; Log("player not recognised, doing nothing"); return; }
	Dress(player, 0x14); static unsigned turn; static std::vector<uint32_t> dressed; if (!characterVt) return;
	bool all = turn++ % 5 == 0; std::vector<uint32_t> ids; if (all) { dressed.clear(); EnterCriticalSection(&lock); ids.assign(around.begin(), around.end()); LeaveCriticalSection(&lock); } else ids = dressed;     // those wearing some: every time
	for (uint32_t id : ids) {
		uint8_t* a = (uint8_t*)FindForm(id);
		if (!a || *(void***)a != characterVt || a[0x1A] != 62 || !*(void**)(a + 0x68)) { EnterCriticalSection(&lock); around.erase(id); LeaveCriticalSection(&lock); lastState.erase(id); continue; }      // gone; comes back when loaded again
		if (Dress(a, id) && all) dressed.push_back(id);
	}
}
typedef void* (*Load3D_t)(void*, bool); static Load3D_t nextLoad;
static void* Load3D(void* actor, bool background) {
	void* model = nextLoad(actor, background); uint32_t id = *(uint32_t*)((uint8_t*)actor + 0x14); EnterCriticalSection(&lock); around.insert(id); LeaveCriticalSection(&lock); return model;
}
struct UpdateTask : TaskDelegate { void Run() override { Update(); } void Dispose() override { InterlockedExchange(&queued, 0); delete this; } };

// ---------------------------------------------------------------- the list the settings page writes
static void ReadList() {
	std::vector<std::string> l; bool h = true; FILE* f = _wfopen(listPath, L"rb"); if (!f) return; char b[1024];
	while (fgets(b, sizeof b, f)) { size_t n = strlen(b); while (n && (b[n - 1] == '\n' || b[n - 1] == '\r')) b[--n] = 0; if (Starts(b, "hide=0")) h = false; else if (strchr(b, '|')) l.push_back(Lower(b)); }
	fclose(f); EnterCriticalSection(&lock); showWith.swap(l); hide = h; LeaveCriticalSection(&lock); Log("settings: hiding %s, %d exceptions", h ? "on" : "off", (int)showWith.size());
}
static DWORD WINAPI Worker(void*) {
	FILETIME seen = {}; DWORD size = 0; bool first = true;
	for (int n = 0;; n++, Sleep(40)) {
		WIN32_FILE_ATTRIBUTE_DATA a; if (n % 8 == 0 && GetFileAttributesExW(listPath, GetFileExInfoStandard, &a) && (first || CompareFileTime(&a.ftLastWriteTime, &seen) || a.nFileSizeLow != size)) { first = false; seen = a.ftLastWriteTime; size = a.nFileSizeLow; ReadList(); }
		if (inGame && InterlockedCompareExchange(&queued, 1, 0) == 0) tasks->AddTask(new UpdateTask);
	}
}
static void OnMessage(Message* m) {
	if ((m->type == 3 && m->data) || m->type == 7) inGame = 1;                    // a save was loaded, or a new game started
	else if (m->type == 8) CloseHandle(CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr));       // the game's data is loaded
}

#ifndef TEST
// ---------------------------------------------------------------- start
static uint32_t Address(uint32_t id) {           // Address Library, format 5: 96-byte header, then one 32-bit offset per id
	wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); wchar_t* s = wcsrchr(p, L'\\'); if (!s) return 0; wcscpy(s + 1, L"Data\\SKSE\\Plugins\\versionlib-1-7-104-0.bin");
	FILE* f = _wfopen(p, L"rb"); if (!f) return 0; uint32_t h[24], o = 0; bool ok = fread(h, 4, 24, f) == 24 && h[0] == 5 && h[1] == 1 && h[2] == 7 && h[3] == 104 && h[21] == 8 && h[22] == 0 && id < h[23];
	if (ok) { fseek(f, 96 + 4 * id, SEEK_SET); if (fread(&o, 4, 1, f) != 1) o = 0; } fclose(f); return o;
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; InitializeCriticalSection(&lock);
	wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p); wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\UnderwearUnderClothes.log"); logFile = _wfopen(p, L"w"); Log("Underwear Under Clothes 1.2.0");
	base = (uint8_t*)GetModuleHandleW(nullptr); auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew); end = base + nt->OptionalHeader.SizeOfImage;
	uint32_t o = Address(403521); if (!o) { Log("Address Library entry not found, not loading"); return false; } playerPtr = (void**)(base + o);
	uint32_t cv = Address(207886), find = Address(14617); void** slot = (void**)(base + cv) + 0x6A; DWORD old;
	if (cv && find && VirtualProtect(slot, 8, PAGE_READWRITE, &old)) { characterVt = (void**)(base + cv); FindForm = (void* (*)(uint32_t))(base + find); nextLoad = (Load3D_t)*slot; *slot = (void*)Load3D; VirtualProtect(slot, 8, old, &old); Log("works for everyone nearby"); } else Log("works for you only");
	GetModuleFileNameW(nullptr, listPath, MAX_PATH); wcscpy(wcsrchr(listPath, L'\\') + 1, L"Data\\SKSE\\Plugins\\UnderwearUnderClothes.txt");
	tasks = (Tasks*)skse->QueryInterface(4); auto* msg = (Messaging*)skse->QueryInterface(5);
	return tasks && msg && msg->RegisterListener(skse->GetPluginHandle(), "SKSE", OnMessage);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }

#endif
