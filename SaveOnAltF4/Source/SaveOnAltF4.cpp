// Save on Alt+F4 - SKSE plugin for Skyrim Special Edition 1.6.1170 and 1.7.104
// Alt+F4 runs the game's own quicksave, waits until the save file is completely written, then closes the game.
// If the game can't save, it stays open; pressing F4 again within 2 seconds, with Alt still held, quits without saving.
// Any later press tries to save again.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>

// ---------------------------------------------------------------- SKSE interface (from SKSE's PluginAPI.h)
struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
struct Message { const char* sender; uint32_t type, dataLen; void* data; };
struct Messaging { uint32_t version; bool (*RegisterListener)(uint32_t, const char*, void (*)(Message*)); };
struct TaskDelegate {   // vtable layout must stay exactly Run, Dispose
	 virtual void Run() = 0; virtual void Dispose() = 0; };
struct Tasks { uint32_t version; void (*AddTask)(TaskDelegate*); };
enum { kInterface_Task = 4, kInterface_Messaging = 5 };
enum { kPostLoadGame = 3, kSaveGame = 4, kNewGame = 7, kDataLoaded = 8 };
constexpr uint32_t kRuntime16 = (1u << 24) | (6u << 16) | (1170u << 4), kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);     // 1.6.1170, 1.7.104
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 4, "SaveOnAltF4", "", "", 0, 0, { kRuntime16, kRuntime17, 0 }, 0 };

// ---------------------------------------------------------------- state
static Tasks* tasks; static HANDLE pressed; static HWND gameWindow; static FILE* logFile;
static volatile LONG gameLoaded, saveSeen, busy; static volatile ULONGLONG mayForceUntil; static volatile LONG altLifted, altMatters; static char saveName[1024]; static wchar_t documents[MAX_PATH];
static void **saveManager, **inputManager, *keyboardVtable; static bool (*CanSave)(void*, bool); static void (*QueueRequest)(void*, uint32_t); static void (*DebugNotification)(const char*, const char*, bool);

static void Log(const char* f, ...) {
	if (!logFile) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(logFile, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
	va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a); fputc('\n', logFile); fflush(logFile);
}

// ---------------------------------------------------------------- Address Library (format 2 up to 1.6, format 5 from 1.7)
static bool FindAddresses(uint32_t runtime, const uint64_t* ids, uint8_t** out, int n) {
	int want[3] = { (int)(runtime >> 24), (int)(runtime >> 16 & 255), (int)(runtime >> 4 & 4095) };
	wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); wchar_t* s = wcsrchr(p, L'\\'); if (!s) return false; swprintf(s + 1, MAX_PATH - (s + 1 - p), L"Data\\SKSE\\Plugins\\versionlib-%d-%d-%d-0.bin", want[0], want[1], want[2]);
	FILE* f = _wfopen(p, L"rb"); if (!f) { Log("Address Library file not found"); return false; }
	auto rd = [&](int size) { uint64_t v = 0; if (fread(&v, 1, size, f) != (size_t)size) v = 0; return v; };
	int fmt = (int)rd(4), ver[4]; for (int& v : ver) v = (int)rd(4); uint8_t* base = (uint8_t*)GetModuleHandleW(nullptr); for (int i = 0; i < n; i++) out[i] = nullptr;
	if (ver[0] != want[0] || ver[1] != want[1] || ver[2] != want[2]) { Log("Address Library file is for another version"); fclose(f); return false; }
	if (fmt == 5) {      // 64-byte name, pointer size, 0, count, then one 32-bit offset per id
		fseek(f, 64, SEEK_CUR); uint64_t size = rd(4), kind = rd(4), total = rd(4); int found = 0; if (size != 8 || kind != 0) { Log("unexpected Address Library file"); fclose(f); return false; }
		for (int k = 0; k < n; k++) { if (ids[k] >= total) continue; fseek(f, (long)(96 + 4 * ids[k]), SEEK_SET); if (uint64_t o = rd(4)) { out[k] = base + o; found++; } }
		fclose(f); return found == n;
	}
	int nameLen = (int)rd(4); fseek(f, nameLen, SEEK_CUR); uint64_t ptr = rd(4); int count = (int)rd(4), found = 0;
	if (fmt != 2 || ptr != 8) { Log("unexpected Address Library file"); fclose(f); return false; }
	uint64_t id = 0, off = 0;
	auto next = [&](int t, uint64_t prev) -> uint64_t { switch (t) { case 0: return rd(8); case 1: return prev + 1; case 2: return prev + rd(1); case 3: return prev - rd(1); case 4: return prev + rd(2); case 5: return prev - rd(2); case 6: return rd(2); default: return rd(4); } };
	for (int i = 0; i < count; i++) { int t = (int)rd(1); id = next(t & 7, id); int h = t >> 4; uint64_t o = next(h & 7, (h & 8) ? off / ptr : off); if (h & 8) o *= ptr; off = o;
		for (int k = 0; k < n; k++) if (ids[k] == id) { out[k] = base + off; found++; } }
	fclose(f); return found == n;
}

// ---------------------------------------------------------------- the quicksave itself, run on the game's main thread
enum Result { kWaiting, kRunning, kSent, kRefused };
// The same two calls the game's own quicksave key makes. That key is also ignored in every pausing menu, but the game's check
// already knows which menus allow saving, so this works from the Esc menu too.
static bool Announce() {
	void* manager = *saveManager; bool can = manager && CanSave(manager, true); Log(can ? "quicksaving" : "the game says it can't save now");
	if (can) DebugNotification("Quicksaving...", nullptr, true); return can;
}
static bool Quicksave() { void* manager = *saveManager; if (!manager || !CanSave(manager, true)) return false; QueueRequest(manager, 0xF0000200); return true; }

struct GameTask : TaskDelegate {
	bool (*what)(); volatile LONG result = kWaiting, refs = 2; HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	GameTask(bool (*f)()) : what(f) {}
	void Release() { if (InterlockedDecrement(&refs) == 0) { CloseHandle(done); delete this; } }
	void Run() override {
		if (InterlockedCompareExchange(&result, kRunning, kWaiting) != kWaiting) return;      // given up on already
		result = what() ? kSent : kRefused; SetEvent(done);
	}
	void Dispose() override { Release(); }
};
static bool OnGameThread(bool (*f)()) {
	auto* t = new GameTask(f); tasks->AddTask(t); WaitForSingleObject(t->done, 2000);
	if (InterlockedCompareExchange(&t->result, kRefused, kWaiting) == kRunning) WaitForSingleObject(t->done, 30000);   // the game is busy with it
	bool ok = t->result == kSent; t->Release(); return ok;
}
struct NoteTask : TaskDelegate { void Run() override { DebugNotification("Can't save right now. Keep holding Alt and press F4 again to quit without saving.", nullptr, true); } void Dispose() override { delete this; } };

static bool SaveFolder(wchar_t* out) {
	wchar_t ini[MAX_PATH], sub[MAX_PATH] = L""; const wchar_t* files[] = { L"SkyrimCustom.ini", L"Skyrim.ini" };
	for (auto f : files) { swprintf(ini, MAX_PATH, L"%ls\\%ls", documents, f); GetPrivateProfileStringW(L"General", L"sLocalSavePath", L"", sub, MAX_PATH, ini); if (*sub) break; }
	if (!*sub) wcscpy(sub, L"Saves\\"); size_t n = wcslen(sub); if (sub[n - 1] != L'\\' && sub[n - 1] != L'/') wcscat(sub, L"\\");
	return swprintf(out, MAX_PATH, L"%ls\\%ls", documents, sub) > 0;
}

// a finished save: the .ess exists, was written after "from", nothing holds it open for writing, and neither it nor its .skse changed for 0.7 s
static bool WaitForFile(ULONGLONG from) {
	wchar_t dir[MAX_PATH], path[2][MAX_PATH * 2], name[1024]; SaveFolder(dir); MultiByteToWideChar(CP_ACP, 0, saveName, -1, name, 1024);
	swprintf(path[0], MAX_PATH * 2, L"%ls%ls.ess", dir, name); swprintf(path[1], MAX_PATH * 2, L"%ls%ls.skse", dir, name);
	ULONGLONG give = GetTickCount64() + 30000, quiet = GetTickCount64(), last = 0;
	while (GetTickCount64() < give) {
		Sleep(50); ULONGLONG sig = 0; bool ess = false, open = false;
		for (int i = 0; i < 2; i++) { WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(path[i], GetFileExInfoStandard, &a)) continue; ULONGLONG w = ((ULONGLONG)a.ftLastWriteTime.dwHighDateTime << 32) | a.ftLastWriteTime.dwLowDateTime; if (w < from) continue;
			sig += w + a.nFileSizeLow; HANDLE h = CreateFileW(path[i], GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) open = true; else { CloseHandle(h); if (i == 0 && a.nFileSizeLow) ess = true; } }
		if (sig != last || open) { last = sig; quiet = GetTickCount64(); }
		if (ess && !open && GetTickCount64() - quiet >= 700) return true;
	}
	return false;
}

static bool SecondPress() { return GetTickCount64() < mayForceUntil && !(altMatters && altLifted); }
static void Refused(ULONGLONG took) { altMatters = took < 1000; mayForceUntil = GetTickCount64() + 2000; }      // after a long wait nobody is still holding Alt, so then the press alone counts
static void Close() { PostMessageW(gameWindow, WM_CLOSE, 0, 0); }
static DWORD WINAPI Worker(void*) {
	for (;;) {
		WaitForSingleObject(pressed, INFINITE);
		if (SecondPress()) { Log("second press: closing without saving"); Close(); }
		else if (!gameLoaded) { Log("no game loaded: closing"); Close(); }
		else {
			FILETIME ft; GetSystemTimeAsFileTime(&ft); ULONGLONG from = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime, t0 = GetTickCount64(); saveSeen = 0; altLifted = 0;
			bool ok = OnGameThread(Announce); if (ok) { Sleep(400); ok = OnGameThread(Quicksave); }      // time for the message to show before the game pauses to save
			for (int i = 0; ok && !saveSeen && i < 240; i++) Sleep(50);      // up to 12 s: the game can start a save late
			if (ok && saveSeen && WaitForFile(from)) { Log("saved \"%s\" in %llu ms: closing", saveName, GetTickCount64() - t0); Close(); }
			else { Log("no save (requested %d, started %ld): staying open", ok, saveSeen); Refused(GetTickCount64() - t0); MessageBeep(MB_ICONEXCLAMATION); tasks->AddTask(new NoteTask); }
		}
		InterlockedExchange(&busy, 0);
	}
}

// ---------------------------------------------------------------- Alt+F4
// Two ways to see it, because it depends on how the game opened the keyboard. Normally Skyrim keeps the keyboard to itself, its
// window gets no key messages, and only its own copy of the key state shows the press (WatchKeys). When the keyboard is shared,
// as Auto Borderless does so the Windows key works, Windows also sends Alt+F4 to the window and would close the game at once.
// WindowProc takes that message out first. Both report here; one press counts once, and two quick presses count as two.
static volatile LONGLONG lastPress[2]; static WNDPROC gameProc;
static void AltF4(HWND h, const char* how) {
	LONGLONG t = (LONGLONG)GetTickCount64(); int way = *how == 'k'; if (t - lastPress[!way] < 500) return; InterlockedExchange64(&lastPress[way], t);      // the other way just reported this same press
	gameWindow = h; Log("Alt+F4 (%s)", how); if (InterlockedCompareExchange(&busy, 1, 0) == 0) SetEvent(pressed);
}
static LRESULT CALLBACK WindowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
	if (m == WM_SYSKEYDOWN && w == VK_F4 && (l & (1 << 29))) { if (!(l & (1 << 30))) AltF4(h, "window"); return 0; }      // bit 29: Alt is down, bit 30: key repeat
	if (m == WM_SYSCOMMAND && (w & 0xFFF0) == SC_CLOSE && (GetAsyncKeyState(VK_F4) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000)) { AltF4(h, "system"); return 0; }
	return IsWindowUnicode(h) ? CallWindowProcW(gameProc, h, m, w, l) : CallWindowProcA(gameProc, h, m, w, l);
}
static void TakeWindow(HWND h) {
	gameProc = (WNDPROC)(IsWindowUnicode(h) ? GetWindowLongPtrW(h, GWLP_WNDPROC) : GetWindowLongPtrA(h, GWLP_WNDPROC)); if (!gameProc) { Log("window not taken"); return; }
	LONG_PTR old = IsWindowUnicode(h) ? SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)WindowProc) : SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)WindowProc); Log(old ? "window ready" : "window not taken");
}
static BOOL CALLBACK FindWindowOfGame(HWND h, LPARAM out) {
	DWORD pid = 0; GetWindowThreadProcessId(h, &pid); wchar_t c[64] = L""; GetClassNameW(h, c, 64);
	if (pid != GetCurrentProcessId() || wcscmp(c, L"Skyrim Special Edition") || !IsWindowVisible(h)) return TRUE; *(HWND*)out = h; return FALSE;
}
static DWORD WINAPI WatchKeys(void*) {
	enum { kF4 = 0x3E, kLeftAlt = 0x38, kRightAlt = 0xB8 }; bool was = true, reported = false; HWND taken = nullptr;
	for (;; Sleep(8)) {
		if (!taken) { EnumWindows(FindWindowOfGame, (LPARAM)&taken); if (taken) TakeWindow(taken); }
		uint8_t* manager = *(uint8_t**)inputManager; uint8_t *keyboard = nullptr, *any = nullptr;
		if (manager) for (int o = 0x60; o <= 0x78; o += 8) { uint8_t* d = *(uint8_t**)(manager + o); if (!d) continue; any = d; if (*(void**)d == keyboardVtable) { keyboard = d; break; } }     // the four input devices
		bool held = (GetAsyncKeyState(VK_MENU) & 0x8000) || (keyboard && ((keyboard[0x268 + kLeftAlt] | keyboard[0x268 + kRightAlt]) & 0x80)); if (!held) altLifted = 1;
		if (!keyboard) { if (any && !reported) { reported = true; Log("keyboard not recognised"); } continue; }
		if (!reported) { reported = true; Log("ready"); }
		const uint8_t* key = keyboard + 0x268; bool f4 = key[kF4] & 0x80, alt = (key[kLeftAlt] | key[kRightAlt]) & 0x80, now = f4 && alt;
		if (now && !was) { DWORD pid = 0; HWND h = GetForegroundWindow(); GetWindowThreadProcessId(h, &pid);
			if (pid == GetCurrentProcessId()) AltF4(h, "keyboard"); }
		was = f4;
	}
}

static void OnMessage(Message* m) {
	if (m->type == kPostLoadGame) { if (m->data) gameLoaded = 1; }
	else if (m->type == kNewGame) gameLoaded = 1;
	else if (m->type == kSaveGame && m->data) { size_t n = m->dataLen < sizeof saveName - 1 ? m->dataLen : sizeof saveName - 1; memcpy(saveName, m->data, n); saveName[n] = 0; InterlockedExchange(&saveSeen, 1); }
	else if (m->type == kDataLoaded) { pressed = CreateEventW(nullptr, FALSE, FALSE, nullptr); CloseHandle(CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr)); CloseHandle(CreateThread(nullptr, 0, WatchKeys, nullptr, 0, nullptr)); }
}

extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || (skse->runtimeVersion != kRuntime16 && skse->runtimeVersion != kRuntime17)) return false;
	SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, documents); wcscat(documents, L"\\My Games\\Skyrim Special Edition"); wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\SKSE\\SaveOnAltF4.log", documents); logFile = _wfopen(p, L"w"); Log("Save on Alt+F4 1.3.0");
	const uint64_t ids[] = { 403340, 35734, 35769, 52933, 402776, 236808 }; uint8_t* a[6]; if (!FindAddresses(skse->runtimeVersion, ids, a, 6)) { Log("addresses not found, not loading"); return false; }
	saveManager = (void**)a[0]; CanSave = (decltype(CanSave))a[1]; QueueRequest = (decltype(QueueRequest))a[2]; DebugNotification = (decltype(DebugNotification))a[3]; inputManager = (void**)a[4]; keyboardVtable = a[5];
	tasks = (Tasks*)skse->QueryInterface(kInterface_Task); auto* msg = (Messaging*)skse->QueryInterface(kInterface_Messaging);
	return tasks && msg && msg->RegisterListener(skse->GetPluginHandle(), "SKSE", OnMessage);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
