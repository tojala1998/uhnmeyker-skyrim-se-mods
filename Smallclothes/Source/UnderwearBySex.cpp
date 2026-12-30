// Underwear By Sex - SKSE plugin for Skyrim Special Edition 1.7.104. Works together with Underwear.dll.
// 1. Underwear.dll puts underwear on people whose clothes the player takes, but picks from one list for everybody. If the person already
//    carries something from its list, it uses that instead. So just before it looks, this adds one item made for that person's sex. Everyone has a fixed set of their own, shuffled once for each new game.
// 2. Men can't put on the women's underwear and women can't put on the boxers. The player gets a message; anyone who isn't a follower gets
//    the right kind instead.
// 3. A full set sits in the body slot, where clothes go. The player's sets are swapped for a version that goes on under clothes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>
#include <map>

struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
struct Message { const char* sender; uint32_t type, dataLen; void* data; };
struct Messaging { uint32_t version; bool (*RegisterListener)(uint32_t, const char*, void (*)(Message*)); };
struct TaskDelegate { virtual void Run() = 0; virtual void Dispose() = 0; };      // vtable layout must stay exactly Run, Dispose
struct Tasks { uint32_t version; void (*AddTask)(TaskDelegate*); };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 1, "UnderwearBySex", "", "", 0, 0, { kRuntime17, 0 }, 0 };

#ifndef TOLD_MAN
#define TOLD_MAN "If that's your thing, we're not against it. Sorry you can't equip your green panties, dude, we just didn't make the models to accommodate that."
#define TOLD_WOMAN "I love a woman in boxer briefs myself, but unfortunately we didn't code that in, so you'll have to wear clothing designed for women :/"
#endif

static FILE* logFile; static CRITICAL_SECTION lock; static Tasks* tasks; static uint8_t *base, *end; static void** characterVt;
static void* (*FindForm)(uint32_t); static void (*ShowBox)(const char*, void*, uint32_t, uint32_t, uint32_t, const char*, const char*);
static void Log(const char* f, ...) {
	if (!logFile) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(logFile, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
	va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a); fputc('\n', logFile); fflush(logFile);
}
template <class T> static T& At(void* p, size_t o) { return *(T*)((uint8_t*)p + o); }

// ---------------------------------------------------------------- items
enum { kArmor = 26, kNpc = 43, kActor = 62, kMan = 0, kWoman = 1, kEither = 2 };
struct Item { uint32_t local; int weight; std::string name; void* form; uint32_t underLocal; void* under; };
static std::vector<Item> items[2]; static void* nothing; static int noneIn = 10; static bool ready;
static const char* Name(void* form) { if (!form || At<uint8_t>(form, 0x1A) != kArmor) return ""; const char* s = At<const char*>(form, 0x38); return s ? s : ""; }
static bool Starts(const char* s, const char* p) { return !_strnicmp(s, p, strlen(p)); }      // the game may change upper and lower case
static int MadeFor(const char* n) {               // which sex an item is for, by its name
	if (Starts(n, "Undergarments - Boxers, ")) return kMan;
	return Starts(n, "Undergarments - ") || Starts(n, "Bra - ") || Starts(n, "Underwear - ") || Starts(n, "Garter Belt - ") || Starts(n, "Stockings - ") ? kWoman : kEither;
}
static void* Under(void* form) { for (Item& i : items[kWoman]) if (i.form == form) return i.under; return nullptr; }      // the version for under clothes
static bool WholeSet(const char* n) { return Starts(n, "Undergarments - "); }
static int Sex(void* actor) { void* npc = actor ? At<void*>(actor, 0x40) : nullptr; return npc && At<uint8_t>(npc, 0x1A) == kNpc ? (int)(At<uint32_t>(npc, 0x38) & 1) : kEither; }
static bool Follower(void* actor) { return (At<uint32_t>(actor, 0xE8) >> 26) & 1; }
static bool Person(void* actor) {                 // the race has the ActorTypeNPC keyword
	void* npc = At<void*>(actor, 0x40); void* race = npc ? At<void*>(npc, 0x158) : nullptr; if (!race || At<uint8_t>(race, 0x1A) != 14) return false;
	void** k = At<void**>(race, 0x78); uint32_t n = At<uint32_t>(race, 0x80); if (!k || n > 200) return false;
	for (uint32_t i = 0; i < n; i++) if (k[i] && At<uint32_t>(k[i], 0x14) == 0x13794) return true; return false;
}
template <class F> static void* Carried(void* actor, F want) {      // the first thing somebody was given that fits
	struct Node { void* item; Node* next; }; int guard = 0;
	for (void* x = At<void*>(actor, 0x78); x && guard < 100; x = At<void*>(x, 8), guard++) {
		if ((*(uint32_t (***)(void*))x)[1](x) != 0x15) continue;                          // the list of what they carry
		void* changes = At<void*>(x, 0x10); if (!changes) return nullptr; int most = 0;
		for (Node* n = At<Node*>(changes, 0); n && most < 5000; n = n->next, most++) if (n->item && At<int32_t>(n->item, 0x10) > 0 && want(At<void*>(n->item, 0))) return At<void*>(n->item, 0);
		return nullptr;
	}
	return nullptr;
}
// Everyone has their own fixed set: the pick follows from who they are and from a number made when the game was started, which is stored
// with the save (SKSE's .skse file). So it survives reloads, inventory resets and restarts, and differs between playthroughs.
// Saves from before 1.3 have no number and use 0.
// The load order number is left out of the ID, so moving mods around doesn't change anyone. Each set gets its own draw for this person
// and the lowest wins, so adding a set to the list only changes the people who get the new one.
static uint32_t shuffle;
static double Draw(void* actor, const char* name) {   // between 0 and 1, always the same for this person and this name
	uint32_t id = At<uint32_t>(actor, 0x14); if (id >> 24 == 0xFE) id &= 0xFFF; else if (id >> 24 != 0xFF) id &= 0xFFFFFF;
	uint64_t h = 0xCBF29CE484222325ull; for (const char* c = name; *c; c++) h = (h ^ (uint8_t)tolower((uint8_t)*c)) * 0x100000001B3ull;
	h += id * 0x9E3779B97F4A7C15ull; h ^= shuffle * 0xD6E8FEB86659FD93ull; h = (h ^ h >> 30) * 0xBF58476D1CE4E5B9ull; h = (h ^ h >> 27) * 0x94D049BB133111EBull; h ^= h >> 31; return ((h >> 11) + 0.5) / 9007199254740992.0;
}
static void* Pick(void* actor, int sex, bool mayBeNothing) {
	if (mayBeNothing && nothing && noneIn > 0 && Draw(actor, "no underwear") * noneIn < 1) return nothing;
	void* best = nullptr; double low = 0; for (Item& i : items[sex]) if (i.form) { double d = -log(Draw(actor, i.name.c_str())) / i.weight; if (!best || d < low) { best = i.form; low = d; } } return best;
}
struct Saver { uint32_t version; void (*SetUniqueID)(uint32_t, uint32_t); void (*SetRevert)(uint32_t, void (*)(Saver*)); void (*SetSave)(uint32_t, void (*)(Saver*)); void (*SetLoad)(uint32_t, void (*)(Saver*)); void (*SetFormDelete)(uint32_t, void (*)(uint64_t));
	bool (*WriteRecord)(uint32_t, uint32_t, const void*, uint32_t); bool (*OpenRecord)(uint32_t, uint32_t); bool (*WriteRecordData)(const void*, uint32_t); bool (*GetNextRecordInfo)(uint32_t*, uint32_t*, uint32_t*); uint32_t (*ReadRecordData)(void*, uint32_t); };
static void NewShuffle() {                        // a new game
	FILETIME t; GetSystemTimeAsFileTime(&t); LARGE_INTEGER q; QueryPerformanceCounter(&q); uint64_t h = ((uint64_t)t.dwHighDateTime << 32 | t.dwLowDateTime) + (uint64_t)q.QuadPart * 0x9E3779B97F4A7C15ull;
	h = (h ^ h >> 30) * 0xBF58476D1CE4E5B9ull; h = (h ^ h >> 27) * 0x94D049BB133111EBull; shuffle = (uint32_t)(h >> 32) | 1; Log("new game: sets are shuffled (%08X)", shuffle);
}
static void OnSave(Saver* s) { if (!s->WriteRecord('SHUF', 1, &shuffle, 4)) Log("the shuffle couldn't be saved"); }
static void OnLoad(Saver* s) { uint32_t type, version, size, n; while (s->GetNextRecordInfo(&type, &version, &size)) if (type == 'SHUF' && version == 1 && size == 4 && s->ReadRecordData(&n, 4) == 4) { shuffle = n; Log("save loaded, shuffle %08X", shuffle); } }
static void OnRevert(Saver*) {}
static void Give(void* actor, void* form) { (*(void (***)(void*, void*, void*, int32_t, void*))actor)[0x5A](actor, form, nullptr, 1, nullptr); }      // AddObjectToContainer

static void TakeAway(void* actor, void* form, int count) {
	uint32_t handle = 0; (*(void* (***)(void*, void*, void*, int32_t, uint32_t, void*, void*, const void*, const void*))actor)[0x56](actor, &handle, form, count, 0, nullptr, nullptr, nullptr, nullptr);
}

// ---------------------------------------------------------------- 1. the player takes somebody's clothes
typedef void* (*RemoveItem_t)(void*, void*, void*, int32_t, uint32_t, void*, void*, const void*, const void*); static RemoveItem_t nextRemove;
static bool Right(void* actor, int sex) { return Carried(actor, [sex](void* f) { const char* n = Name(f); return f == nothing || (WholeSet(n) && MadeFor(n) == sex); }) != nullptr; }
static void BeforeRemove(void* actor, void* form, void* to) {
	if (!ready || !actor || !form || !to || At<uint32_t>(to, 0x14) != 0x14 || At<uint8_t>(form, 0x1A) != kArmor || !(At<uint32_t>(form, 0x1B8) & 4) || form == nothing || MadeFor(Name(form)) != kEither) return;
	int sex = Sex(actor); if (sex == kEither || Follower(actor) || !Person(actor) || (*(bool (***)(void*))actor)[0x5E](actor)) return;                    // 0x5E: a child
	void** holder = (*(void** (***)(void*))actor)[0x7F](actor); void* biped = holder ? *holder : nullptr; if (!biped || At<void*>(biped, 0x10 + 2 * 0x78) != form) return;       // wearing it on the body
	if (Right(actor, sex)) return; void* f = Pick(actor, sex, true); if (!f) return;
	Log("%08X (%s) loses %s, gets %s", At<uint32_t>(actor, 0x14), sex ? "woman" : "man", Name(form), Name(f)); Give(actor, f);
}
static void* RemoveItem(void* actor, void* ret, void* form, int32_t count, uint32_t why, void* extra, void* to, const void* at, const void* turn) {
	BeforeRemove(actor, form, to); return nextRemove(actor, ret, form, count, why, extra, to, at, turn);
}

struct AwayTask : TaskDelegate {                  // a moment later: the item somebody couldn't wear is taken out of their pockets
	uint32_t id; void* form; AwayTask(uint32_t i, void* f) : id(i), form(f) {} void Dispose() override { delete this; }
	void Run() override { void* a = FindForm(id); void* f = form; if (a && At<void**>(a, 0) == characterVt && At<uint8_t>(a, 0x1A) == kActor && Carried(a, [f](void* c) { return c == f; })) TakeAway(a, form, 1); }
};
static std::map<void*, int> paid;                 // sets whose under-clothes version was handed over already, while a menu was open
// ---------------------------------------------------------------- 2. somebody puts something on
typedef void (*Equip_t)(void*, void*, void*, void*, uint32_t, const void*, bool, bool, bool, bool); static Equip_t nextEquip;
struct BoxTask : TaskDelegate { const char* text; BoxTask(const char* t) : text(t) {} void Run() override { ShowBox(text, nullptr, 0, 4, 10, "OK", nullptr); } void Dispose() override { delete this; } };
static void Tell(void* actor, void* form, int sex, bool player) {
	static ULONGLONG last; static std::map<uint64_t, ULONGLONG> told; ULONGLONG now = GetTickCount64(); bool show = false; uint64_t key = ((uint64_t)At<uint32_t>(actor, 0x14) << 32) | At<uint32_t>(form, 0x14);
	EnterCriticalSection(&lock); if (now - last > 700 || !last) { auto it = told.find(key); if (player || it == told.end() || now - it->second > 600000) { show = true; last = told[key] = now; } } LeaveCriticalSection(&lock);
	if (show) { Log("%s (%s) can't wear %s", player ? "you" : "a follower", sex ? "woman" : "man", Name(form)); tasks->AddTask(new BoxTask(sex ? TOLD_WOMAN : TOLD_MAN)); }
}
static void Equip(void* manager, void* actor, void* form, void* extra, uint32_t count, const void* slot, bool queue, bool force, bool sounds, bool now) {
	if (!actor) return;                                  // the game's own first check, which the hook replaced
	if (form && At<uint8_t>(form, 0x1A) == kArmor) {
		const char* n = Name(form); int made = MadeFor(n), sex = made == kEither ? kEither : Sex(actor);
		if (sex != kEither && made != sex) {
			bool player = At<uint32_t>(actor, 0x14) == 0x14; if (player || Follower(actor)) { Tell(actor, form, sex, player); return; }
			if (!WholeSet(n) || !ready || At<void**>(actor, 0) != characterVt) return;
			void* f = Carried(actor, [sex](void* c) { const char* m = Name(c); return WholeSet(m) && MadeFor(m) == sex; }); if (!f) { f = Pick(actor, sex, false); if (!f) return; Give(actor, f); }
			Log("%08X (%s) had %s, wears %s", At<uint32_t>(actor, 0x14), sex ? "woman" : "man", n, Name(f)); tasks->AddTask(new AwayTask(At<uint32_t>(actor, 0x14), form)); form = f; extra = nullptr;
		} else if (made == kWoman && ready && At<uint32_t>(actor, 0x14) == 0x14) {              // the player's own: goes on under the clothes
			void* u = Under(form); if (u) { if (!Carried(actor, [u](void* c) { return c == u; })) { Give(actor, u); EnterCriticalSection(&lock); paid[form]++; LeaveCriticalSection(&lock); } Log("you wear %s under your clothes", n); form = u; extra = nullptr; }
		}
	}
	nextEquip(manager, actor, form, extra, count, slot, queue, force, sounds, now);
}

// ---------------------------------------------------------------- 3. the player's sets
static void **playerPtr, **uiPtr, **managerPtr; static volatile LONG inGame, queued;
static bool Worn(void* entry) {
	struct Node { void* list; Node* next; }; int most = 0;
	for (Node* n = At<Node*>(entry, 8); n && most < 1000; n = n->next, most++) if (n->list) { int k = 0; for (void* x = At<void*>(n->list, 8); x && k < 100; x = At<void*>(x, 8), k++) if ((*(uint32_t (***)(void*))x)[1](x) == 0x16) return true; }
	return false;
}
static void SwapSets() {                          // on the main thread, with no menu open; one kind of set at a time
	void* you = playerPtr ? *playerPtr : nullptr; void* ui = uiPtr ? *uiPtr : nullptr; if (!ready || !you || !ui || At<uint32_t>(ui, 0x160) > 0 || !At<void*>(you, 0x68)) return;
	struct Node { void* item; Node* next; }; int guard = 0; void *form = nullptr, *under = nullptr; int count = 0; bool worn = false;
	for (void* x = At<void*>(you, 0x78); x && guard < 100 && !form; x = At<void*>(x, 8), guard++) {
		if ((*(uint32_t (***)(void*))x)[1](x) != 0x15) continue; void* changes = At<void*>(x, 0x10); if (!changes) return; int most = 0;
		for (Node* n = At<Node*>(changes, 0); n && most < 5000; n = n->next, most++) if (n->item && (count = At<int32_t>(n->item, 0x10)) > 0 && (under = Under(At<void*>(n->item, 0)))) { form = At<void*>(n->item, 0); worn = Worn(n->item); break; }
		break;
	}
	EnterCriticalSection(&lock); int had = 0; if (!form) paid.clear(); else { auto it = paid.find(form); if (it != paid.end()) { had = it->second; paid.erase(it); } } LeaveCriticalSection(&lock); if (!form) return;
	for (int i = had; i < count; i++) Give(you, under); TakeAway(you, form, count);
	if (worn) nextEquip(*managerPtr, you, under, nullptr, 1, nullptr, true, false, false, false);
	Log("%d x %s: now the version for under clothes%s", count, Name(under), worn ? ", worn" : "");
}
struct SwapTask : TaskDelegate { void Run() override { SwapSets(); } void Dispose() override { InterlockedExchange(&queued, 0); delete this; } };

// ---------------------------------------------------------------- start
#ifndef TEST
static DWORD WINAPI Worker(void*) { for (;; Sleep(250)) if (inGame && InterlockedCompareExchange(&queued, 1, 0) == 0) tasks->AddTask(new SwapTask); }
static bool ReadList() {
	wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); wcscpy(wcsrchr(p, L'\\') + 1, L"Data\\SKSE\\Plugins\\UnderwearBySex.txt"); FILE* f = _wfopen(p, L"rb"); if (!f) { Log("list not found"); return false; } char b[512];
	while (fgets(b, sizeof b, f)) {
		size_t n = strlen(b); while (n && (b[n - 1] == '\n' || b[n - 1] == '\r')) b[--n] = 0; char who[16]; int w, at = 0; uint32_t id;
		if (sscanf(b, "none %d", &w) == 1) noneIn = w; else if (sscanf(b, "%15s %d %x %n", who, &w, &id, &at) == 3 && at && w > 0 && w < 1000 && id < 0x1000 && (!strcmp(who, "man") || !strcmp(who, "woman"))) {
			int skip = 0; uint32_t u = 0; bool lady = !strcmp(who, "woman"); if (lady && (sscanf(b + at, "%x %n", &u, &skip) != 1 || !skip || u >= 0x1000)) continue; items[lady].push_back({ id, w, b + at + skip, nullptr, u, nullptr });
		}
	}
	fclose(f); return !items[0].empty() && !items[1].empty();
}
static void* Light(uint32_t index, uint32_t local, const char* name) { void* f = FindForm(0xFE000000u | index << 12 | local); return f && !_stricmp(Name(f), name) ? f : nullptr; }
static void Start() {                             // the game's data is loaded and every other plugin has had its turn
	int found[2] = {}, unders = 0; Item& a = items[0][0]; Item& b = items[1][0];
	for (uint32_t i = 0; i < 0x1000; i++) {
		if (!nothing) nothing = Light(i, 0x800, "No Underwear");
		if (!found[0] && Light(i, a.local, a.name.c_str()) && Light(i, b.local, b.name.c_str())) for (int s = 0; s < 2; s++) for (Item& it : items[s]) if ((it.form = Light(i, it.local, it.name.c_str()))) { found[s]++; if (s && (it.under = Light(i, it.underLocal, it.name.c_str()))) unders++; }
	}
	Log("%d of %d men's items, %d of %d women's sets, %d for under clothes, going without: %s", found[0], (int)items[0].size(), found[1], (int)items[1].size(), unders, nothing ? "yes" : "not found"); if (!found[0] || !found[1]) return;
	void** slot = characterVt + 0x56; DWORD old; if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) return; nextRemove = (RemoveItem_t)*slot; *slot = (void*)RemoveItem; VirtualProtect(slot, 8, old, &old); ready = true; CloseHandle(CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr)); Log("ready");
}
struct StartTask : TaskDelegate { void Run() override { Start(); } void Dispose() override { delete this; } };
static void OnMessage(Message* m) { if (m->type == 2) shuffle = 0; if (m->type == 7) NewShuffle(); if ((m->type == 3 && m->data) || m->type == 7) inGame = 1; if (m->type == 8) tasks->AddTask(new StartTask); }       // one step later than Underwear.dll, so this one comes first

static uint32_t Address(uint32_t id) {           // Address Library, format 5: 96-byte header, then one 32-bit offset per id
	wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); wchar_t* s = wcsrchr(p, L'\\'); if (!s) return 0; wcscpy(s + 1, L"Data\\SKSE\\Plugins\\versionlib-1-7-104-0.bin");
	FILE* f = _wfopen(p, L"rb"); if (!f) return 0; uint32_t h[24], o = 0; bool ok = fread(h, 4, 24, f) == 24 && h[0] == 5 && h[1] == 1 && h[2] == 7 && h[3] == 104 && h[21] == 8 && h[22] == 0 && id < h[23];
	if (ok) { fseek(f, 96 + 4 * id, SEEK_SET); if (fread(&o, 4, 1, f) != 1) o = 0; } fclose(f); return o;
}
#endif
static bool HookEquip(uint8_t* at) {              // its first two instructions are "no actor: return", which Equip does itself; the rest is run from byte 9 on
	static const uint8_t known[12] = { 0x48, 0x85, 0xD2, 0x0F, 0x84, 0xC3, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xC4 }; if (memcmp(at, known, 12) || at[9 + 0x1C3] != 0xC3 || ((uintptr_t)at & 7)) return false;
	uint8_t* jump = nullptr; for (uint8_t* p = (uint8_t*)((uintptr_t)at & ~0xFFFFull) - 0x10000; !jump && at - p < 0x70000000 && p > (uint8_t*)0x10000; p -= 0x10000) jump = (uint8_t*)VirtualAlloc(p, 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (!jump) return false; jump[0] = 0xFF; jump[1] = 0x25; memset(jump + 2, 0, 4); void* to = (void*)Equip; memcpy(jump + 6, &to, 8); DWORD old; if (!VirtualProtect(jump, 64, PAGE_EXECUTE_READ, &old)) return false;
	nextEquip = (Equip_t)(at + 9); uint8_t b[8]; memcpy(b, at, 8); int32_t d = (int32_t)(jump - (at + 5)); b[0] = 0xE9; memcpy(b + 1, &d, 4); LONG64 v; memcpy(&v, b, 8);
	if (!VirtualProtect(at, 8, PAGE_EXECUTE_READWRITE, &old)) return false; InterlockedExchange64((LONG64*)at, v); VirtualProtect(at, 8, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 8); return true;
}
#ifndef TEST
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; InitializeCriticalSection(&lock);
	wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p); wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\UnderwearBySex.log"); logFile = _wfopen(p, L"w"); Log("Underwear By Sex 1.3.0");
	base = (uint8_t*)GetModuleHandleW(nullptr); auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew); end = base + nt->OptionalHeader.SizeOfImage;
	uint32_t vt = Address(207886), find = Address(14617), equip = Address(38894), box = Address(52269), pl = Address(403521), u = Address(400327), mg = Address(400636); if (!vt || !find || !equip || !box || !pl || !u || !mg) { Log("Address Library entry not found, not loading"); return false; }
	characterVt = (void**)(base + vt); playerPtr = (void**)(base + pl); uiPtr = (void**)(base + u); managerPtr = (void**)(base + mg); FindForm = (void* (*)(uint32_t))(base + find); ShowBox = (decltype(ShowBox))(base + box);
	tasks = (Tasks*)skse->QueryInterface(4); auto* msg = (Messaging*)skse->QueryInterface(5); if (!tasks || !msg || !ReadList()) return false;
	if (!msg->RegisterListener(skse->GetPluginHandle(), "SKSE", OnMessage)) return false;
	if (auto* s = (Saver*)skse->QueryInterface(3)) { uint32_t me = skse->GetPluginHandle(); s->SetUniqueID(me, 'UwBS'); s->SetRevert(me, OnRevert); s->SetSave(me, OnSave); s->SetLoad(me, OnLoad); } else Log("no storage: every game uses the same sets");
	Log(HookEquip(base + equip) ? "the wrong kind can't be worn" : "couldn't connect to the equip code, the wrong kind can still be worn"); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
#endif
