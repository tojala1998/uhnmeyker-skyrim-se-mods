// NPC Heights - SKSE plugin for Skyrim Special Edition 1.7.104
// Gives every man and woman their own height around an average for their race and sex. The height is worked out from the person's
// own IDs, so the same person always gets the same one. It's set in memory just before their model loads, without marking the
// person as changed, so it isn't meant to go into the save. The player, creatures and anyone given a special size are left alone.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <vector>
#include <unordered_map>

struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
struct Message { const char* sender; uint32_t type, dataLen; void* data; };
struct Messaging { uint32_t version; bool (*RegisterListener)(uint32_t, const char*, void (*)(Message*)); };
struct TaskDelegate { virtual void Run() = 0; virtual void Dispose() = 0; };      // vtable layout must stay exactly Run, Dispose
struct Tasks { uint32_t version; void (*AddTask)(TaskDelegate*); };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 1, "NPCHeights", "", "", 0, 0, { kRuntime17, 0 }, 0 };

static FILE* logFile; static CRITICAL_SECTION lock; static std::unordered_map<uint32_t, uint16_t> given; static double spread[2] = { 0.03, 0.04 }, limitBy[2] = { 0.07, 0.09 };   // men, women
static bool on = true; static double child[2] = { 0.80, 0.80 }, childSpread[2] = { 0.02, 0.02 }; static Tasks* tasks; static wchar_t settingsPath[MAX_PATH]; static void* characterVt; static void* (*FindForm)(uint32_t);
static void Log(const char* f, ...) {
	if (!logFile) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(logFile, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
	va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a); fputc('\n', logFile); fflush(logFile);
}
struct Race { const char* name; uint32_t id, vampire; double man, woman; };       // form IDs in Skyrim.esm
static Race races[] = {
	{ "Orc", 0x13747, 0xA82B9, 1.07, 1.02 }, { "High Elf", 0x13743, 0x88840, 1.05, 1.00 }, { "Nord", 0x13746, 0x88794, 1.02, 0.97 }, { "Redguard", 0x13748, 0x88846, 1.01, 0.96 },
	{ "Argonian", 0x13740, 0x8883A, 1.01, 0.96 }, { "Dark Elf", 0x13742, 0x8883D, 1.00, 0.95 }, { "Khajiit", 0x13745, 0x88845, 0.99, 0.94 }, { "Imperial", 0x13744, 0x88844, 0.98, 0.93 },
	{ "Breton", 0x13741, 0x8883C, 0.97, 0.92 }, { "Wood Elf", 0x13749, 0x88884, 0.94, 0.90 }, { "Elder", 0x67CD8, 0xA82BA, 0.96, 0.91 } };

// ---------------------------------------------------------------- the height
template <class T> static T& At(void* p, size_t o) { return *(T*)((uint8_t*)p + o); }
static uint32_t Local(uint32_t id) { return (id >> 24) == 0xFF ? 0 : (id >> 24) == 0xFE ? id & 0xFFF : id & 0xFFFFFF; }          // without the load order part; 0 for IDs the game makes up while playing
static uint64_t Mix(uint64_t x) { x += 0x9E3779B97F4A7C15ull; x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull; x = (x ^ (x >> 27)) * 0x94D049BB133111EBull; return x ^ (x >> 31); }
static double Vary(uint64_t seed, double spread, double limitBy) {               // bell curve around 0; anything past the limit is drawn again
	for (int i = 0; i < 16; i++) {
		double a = ((Mix(seed + 2 * i) >> 11) + 1) / 9007199254740993.0, b = (Mix(seed + 2 * i + 1) >> 11) / 9007199254740992.0, v = spread * sqrt(-2 * log(a)) * cos(6.283185307179586 * b);
		if (fabs(v) <= limitBy) return v;
	}
	return 0;
}
static uint16_t Wanted(void* actor, const char** name, double* height) {          // the scale in percent, 0 to leave the person alone
	void* npc = At<void*>(actor, 0x40); if (!npc || At<uint8_t>(npc, 0x1A) != 43) return 0;
	void* race = At<void*>(npc, 0x158); void* now = At<void*>(actor, 0x1F8); if (!race || At<uint8_t>(race, 0x1A) != 14 || (now && now != race)) return 0;
	uint32_t rid = At<uint32_t>(race, 0x14), ref = At<uint32_t>(actor, 0x14); int sex = At<uint32_t>(npc, 0x38) & 1; float raceHeight = At<float>(race, 0xF8 + 4 * sex); if (!(raceHeight > 0.5f && raceHeight < 2.f)) return 0;
	if (fabsf(At<float>(npc, 0x1F8) - 1.f) > 0.001f) return 0;                         // someone the game already gave a special height
	double average = 0, sp = spread[sex], most = limitBy[sex];
	if (At<uint32_t>(race, 0x108) & 4) { *name = "Child"; average = child[sex]; sp = childSpread[sex]; most = 2.5 * sp; }        // the race's own "child" mark
	else for (Race& r : races) if (rid == r.id || rid == r.vampire) { *name = r.name; average = sex ? r.woman : r.man; }
	if (average <= 0) return 0;
	*height = average + Vary(Mix(((uint64_t)(Local(ref) ? Local(ref) : ref) << 32) | Local(At<uint32_t>(npc, 0x14))), sp, most);
	int s = (int)lround(100 * *height / raceHeight); return (uint16_t)(s < 50 ? 50 : s > 150 ? 150 : s);
}
static uint16_t Apply(void* actor) {               // returns the new scale if this person is one of ours, otherwise 0
	uint16_t& scale = At<uint16_t>(actor, 0x98); uint32_t id = At<uint32_t>(actor, 0x14); const char* name = ""; double h = 0;
	EnterCriticalSection(&lock); uint16_t want = Wanted(actor, &name, &h), target = want && on ? want : 100; auto it = given.find(id); bool ours = it != given.end() && it->second == scale;
	if (ours || (want && (scale == 100 || scale == want))) {                             // !want and ours: turned into something else, such as a werewolf
		if (it == given.end() && given.size() < 400) Log("%08X %s %s: %.2f", id, name, At<uint32_t>(At<void*>(actor, 0x40), 0x38) & 1 ? "woman" : "man", on ? h : 1.0);
		scale = given[id] = target;
	} else target = 0;
	LeaveCriticalSection(&lock); return target;
}
static void Refresh() {                            // on the game's main thread, after the settings changed: everyone who is loaded now
	std::vector<uint32_t> ids; int n = 0; EnterCriticalSection(&lock); for (auto& g : given) ids.push_back(g.first); LeaveCriticalSection(&lock);
	for (uint32_t id : ids) {
		void* a = FindForm(id); if (!a || At<void*>(a, 0) != characterVt || At<uint8_t>(a, 0x1A) != 62) continue; uint16_t s = Apply(a); if (!s) continue;
		void* npc = At<void*>(a, 0x40); void* loaded = At<void*>(a, 0x68); void* model = loaded ? At<void*>(loaded, 0x68) : nullptr; if (!npc || !model) continue;
		void* race = At<void*>(npc, 0x158); if (!race) continue; At<float>(model, 0x78) = s / 100.f * At<float>(race, 0xF8 + 4 * (At<uint32_t>(npc, 0x38) & 1)) * At<float>(npc, 0x1F8); n++;   // same sum as the game's
	}
	Log("updated %d people nearby", n);
}
struct RefreshTask : TaskDelegate { void Run() override { Refresh(); } void Dispose() override { delete this; } };
typedef void* (*Load3D_t)(void*, bool); static Load3D_t next;
static void* Load3D(void* actor, bool background) { Apply(actor); return next(actor, background); }

// ---------------------------------------------------------------- settings
static void ReadSettings(const wchar_t* path) {
	EnterCriticalSection(&lock); struct Leave { ~Leave() { LeaveCriticalSection(&lock); } } leave;
	FILE* f = _wfopen(path, L"rb"); if (!f) { Log("no settings file, using the built-in heights"); return; } char b[512]; int n = 0;
	while (fgets(b, sizeof b, f)) {
		char* e = strchr(b, '='); if (b[0] == ';' || !e) continue; *e = 0; for (char* q = e; q > b && (q[-1] == ' ' || q[-1] == '\t'); ) *--q = 0;
		double x = 0, y = 0; int k = sscanf(e + 1, "%lf , %lf", &x, &y);
		if (k >= 1 && !_stricmp(b, "enabled")) on = x != 0;
		else if (k == 2 && !_stricmp(b, "child")) { if (x > 0.4 && x < 1.3 && y > 0.4 && y < 1.3) { child[0] = x; child[1] = y; } } else if (k == 2 && !_stricmp(b, "child variation")) { if (x >= 0 && x <= 0.2 && y >= 0 && y <= 0.2) { childSpread[0] = x; childSpread[1] = y; } }
		else if (k == 2 && !_stricmp(b, "variation")) { if (x >= 0 && x <= 0.2 && y >= 0 && y <= 0.2) { spread[0] = x; spread[1] = y; } } else if (k == 2 && !_stricmp(b, "limit")) { if (x >= 0 && x <= 0.4 && y >= 0 && y <= 0.4) { limitBy[0] = x; limitBy[1] = y; } }
		else for (Race& r : races) if (!_stricmp(b, r.name) && k == 2 && x > 0.5 && x < 1.5 && y > 0.5 && y < 1.5) { r.man = x; r.woman = y; n++; }
	}
	fclose(f); Log("settings: %s, %d races, variation %.3f / %.3f, limit %.3f / %.3f", on ? "on" : "off", n, spread[0], spread[1], limitBy[0], limitBy[1]);
}

static DWORD WINAPI Watch(void*) {                 // the settings page writes the file; wait until it stays the same for a moment, then use it
	WIN32_FILE_ATTRIBUTE_DATA a; FILETIME used = {}, last = {}; if (GetFileAttributesExW(settingsPath, GetFileExInfoStandard, &a)) used = last = a.ftLastWriteTime;
	for (;; Sleep(150)) {
		if (!GetFileAttributesExW(settingsPath, GetFileExInfoStandard, &a)) continue; bool same = !CompareFileTime(&a.ftLastWriteTime, &last); last = a.ftLastWriteTime;
		if (same && CompareFileTime(&last, &used)) { used = last; ReadSettings(settingsPath); tasks->AddTask(new RefreshTask); }
	}
}
static void OnMessage(Message* m) { if (m->type == 8) CloseHandle(CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr)); }       // the game's data is loaded

// ---------------------------------------------------------------- start
static uint32_t Address(uint32_t id) {           // Address Library, format 5: 96-byte header, then one 32-bit offset per id
	wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); wchar_t* s = wcsrchr(p, L'\\'); if (!s) return 0; wcscpy(s + 1, L"Data\\SKSE\\Plugins\\versionlib-1-7-104-0.bin");
	FILE* f = _wfopen(p, L"rb"); if (!f) return 0; uint32_t h[24], o = 0; bool ok = fread(h, 4, 24, f) == 24 && h[0] == 5 && h[1] == 1 && h[2] == 7 && h[3] == 104 && h[21] == 8 && h[22] == 0 && id < h[23];
	if (ok) { fseek(f, 96 + 4 * id, SEEK_SET); if (fread(&o, 4, 1, f) != 1) o = 0; } fclose(f); return o;
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; InitializeCriticalSection(&lock);
	wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p); wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\NPCHeights.log"); logFile = _wfopen(p, L"w"); Log("NPC Heights 1.1.0");
	uint8_t* base = (uint8_t*)GetModuleHandleW(nullptr); auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew); uint8_t* end = base + nt->OptionalHeader.SizeOfImage;
	uint32_t o = Address(207886), look = Address(14617); if (!o || !look) { Log("Address Library entry not found, not loading"); return false; }                              // the Character vtable (the player has its own)
	characterVt = base + o; FindForm = (void* (*)(uint32_t))(base + look); void** slot = (void**)(base + o) + 0x6A; if ((uint8_t*)slot >= end || !*slot) { Log("unexpected game layout, not loading"); return false; }
	GetModuleFileNameW(nullptr, settingsPath, MAX_PATH); wcscpy(wcsrchr(settingsPath, L'\\') + 1, L"Data\\SKSE\\Plugins\\NPCHeights.txt"); ReadSettings(settingsPath);
	tasks = (Tasks*)skse->QueryInterface(4); auto* msg = (Messaging*)skse->QueryInterface(5);
	DWORD old; if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) { Log("couldn't connect to the game, not loading"); return false; }
	next = (Load3D_t)*slot; *slot = (void*)Load3D; VirtualProtect(slot, 8, old, &old); if (!tasks || !msg || !msg->RegisterListener(skse->GetPluginHandle(), "SKSE", OnMessage)) Log("changes made while playing will need a restart"); Log("ready"); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
