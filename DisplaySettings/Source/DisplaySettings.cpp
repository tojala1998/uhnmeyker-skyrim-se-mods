// Display Settings (was Auto Borderless) - SKSE plugin for Skyrim Special Edition 1.6.x and 1.7.x
// Highest frame rate, VRR, V-Sync and the kind of window, set in Mod Configuration > Display Settings or in DisplaySettings.txt. SSE Display Tweaks does the frame rate and V-Sync.
// When Skyrim reads its window settings at startup, this answers with "borderless, at the main screen's current size", or the kind of window chosen.
// Nothing is written to the ini files, so switching the mod off brings the old window settings back.
// When you switch to another window it lets go of the mouse: the game's hold on it is dropped and the pointer is no longer kept inside the game.
// The game also asks Windows for the mouse all to itself, which hides the pointer everywhere, sometimes after you've left. It now shares it.
// It also lets the Windows key through: Skyrim takes the keyboard for itself and asks Windows to block that key.
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>

struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; };
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
// independenceEx 1 = uses no game structures, independence 2 = no fixed addresses: only Windows functions the game imports are used
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 3, "DisplaySettings", "", "", 1, 2, { 0 }, 0 };

static FILE* logFile;
static void Log(const char* f, ...) { if (!logFile) return; va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a); fputc('\n', logFile); fflush(logFile); }

static struct Forced { const char* key; char value[12]; bool seen; } forced[] = {
	{ "iSize W", "", false }, { "iSize H", "", false }, { "bFull Screen", "0", false }, { "bBorderless", "1", false }, { "iLocation X", "0", false }, { "iLocation Y", "0", false } };
static Forced* Find(const char* section, const char* key) {
	if (section && key && _stricmp(section, "Display") == 0) for (auto& s : forced) if (_stricmp(key, s.key) == 0) return &s;
	return nullptr;
}

static decltype(&GetPrivateProfileStringA) readString; static decltype(&GetPrivateProfileIntA) readInt; static decltype(&WritePrivateProfileStringA) writeString;
static DWORD WINAPI ReadString(LPCSTR section, LPCSTR key, LPCSTR fallback, LPSTR out, DWORD size, LPCSTR file) {
	Forced* s = Find(section, key); if (!s || !out || size <= strlen(s->value)) return readString(section, key, fallback, out, size, file);
	if (!s->seen) { s->seen = true; char was[64]; readString(section, key, "(not set)", was, sizeof was, file); Log("%s: %s instead of %s", s->key, s->value, was); }
	strcpy(out, s->value); return (DWORD)strlen(s->value);
}
static UINT WINAPI ReadInt(LPCSTR section, LPCSTR key, INT fallback, LPCSTR file) {
	Forced* s = Find(section, key); if (!s) return readInt(section, key, fallback, file);
	if (!s->seen) { s->seen = true; Log("%s: %s instead of %d", s->key, s->value, (int)readInt(section, key, fallback, file)); }
	return (UINT)atoi(s->value);
}
// The game saves its settings again later; keep the user's own window settings in the file.
static BOOL WINAPI WriteString(LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR file) { return Find(section, key) ? TRUE : writeString(section, key, value, file); }

template <class F> static bool Hook(const char* name, F replacement, F& original) {
	auto* base = (uint8_t*)GetModuleHandleW(nullptr); auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
	auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
	for (; d->Name; d++) {
		if (_stricmp((char*)base + d->Name, "KERNEL32.dll") != 0 || !d->OriginalFirstThunk) continue;
		auto* names = (IMAGE_THUNK_DATA*)(base + d->OriginalFirstThunk); auto* slots = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
		for (; names->u1.AddressOfData; names++, slots++) {
			if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) || strcmp(((IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData))->Name, name) != 0) continue;
			DWORD old; if (!VirtualProtect(&slots->u1.Function, 8, PAGE_READWRITE, &old)) return false;
			original = (F)slots->u1.Function; slots->u1.Function = (ULONGLONG)replacement; VirtualProtect(&slots->u1.Function, 8, old, &old); return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------- Windows key
// Every keyboard object in dinput8.dll shares one function table, so changing it here also covers the keyboard the game opens later.
typedef HRESULT (STDMETHODCALLTYPE *SetCoopFn)(void*, HWND, DWORD);
static SetCoopFn setCoop[2]; static void** patched[2];
static IDirectInputDevice8A* held[4]; static HWND gameWindow;           // devices the game only wants while its window is in front
static void Remember(void* device, HWND window, DWORD flags) {
	if (!window || !(flags & DISCL_FOREGROUND)) return; gameWindow = GetAncestor(window, GA_ROOT); auto* d = (IDirectInputDevice8A*)device;
	for (auto*& h : held) { if (h == d) return; if (!h) { d->AddRef(); h = d; return; } }
}
// Taking a device back is up to the game: it already does that whenever Windows takes one away, but only while its window is in front.
extern "C" __declspec(dllexport) void ReleaseMouse() { for (auto* h : held) if (h) h->Unacquire(); ClipCursor(nullptr); }
static bool InFront() { DWORD pid = 0; HWND f = GetForegroundWindow(); if (f) GetWindowThreadProcessId(f, &pid); return pid == GetCurrentProcessId(); }
static bool IsMouse(void* device) { DIDEVCAPS c{}; c.dwSize = sizeof c; return SUCCEEDED(((IDirectInputDevice8A*)device)->GetCapabilities(&c)) && (c.dwDevType & 0xFF) == DI8DEVTYPE_MOUSE; }
// With a shared mouse, Windows also sends the game's window mouse messages, which it never got before, and shows its own pointer there.
static bool sharedMouse; static WNDPROC gameProc;
static LRESULT CALLBACK WindowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
	if (m == WM_SETCURSOR && LOWORD(l) == HTCLIENT) { SetCursor(InFront() ? nullptr : LoadCursor(nullptr, IDC_ARROW)); return TRUE; }
	return CallWindowProcW(gameProc, h, m, w, l);
}
static LRESULT CALLBACK NoMouseMessages(int code, WPARAM w, LPARAM l) {
	auto* m = (MSG*)l; if (code == HC_ACTION && m->hwnd == gameWindow && m->message >= WM_MOUSEFIRST && m->message <= WM_MOUSELAST) m->message = WM_NULL;
	return CallNextHookEx(nullptr, code, w, l);
}
static void TakeWindow() {                       // once, a few seconds after the game opened its mouse
	if (gameProc || !sharedMouse || !IsWindow(gameWindow)) return; static int wait = 0; if (++wait < 60) return;
	gameProc = (WNDPROC)GetWindowLongPtrW(gameWindow, GWLP_WNDPROC); if (!gameProc) return; SetWindowLongPtrW(gameWindow, GWLP_WNDPROC, (LONG_PTR)WindowProc);
	HHOOK k = SetWindowsHookExW(WH_GETMESSAGE, NoMouseMessages, nullptr, GetWindowThreadProcessId(gameWindow, nullptr)); Log("pointer: hidden only while the game is in front%s", k ? "" : " (mouse messages not filtered)");
}
// The game never gives its window an icon, so Windows shows an empty one. This uses the one inside the game's program file.
static void GiveIcon() {                                                                         // the window can't answer while the game loads, so it's asked again until the icon is really there, and now and then afterwards
	static HICON big = nullptr, small_ = nullptr; static HWND had = nullptr; static bool none = false; static ULONGLONG next = 0; if (none || !IsWindow(gameWindow) || GetTickCount64() < next) return; next = GetTickCount64() + 1000; wchar_t exe[MAX_PATH];
	if (!big) { GetModuleFileNameW(nullptr, exe, MAX_PATH); if (!ExtractIconExW(exe, 0, &big, &small_, 1) || !big) { none = true; Log("icon: none in the game's program file"); return; } if (!small_) small_ = big; }
	auto ask = [](UINT m, WPARAM w, LPARAM l, DWORD_PTR& r) { r = 0; return SendMessageTimeoutW(gameWindow, m, w, l, SMTO_ABORTIFHUNG, 200, &r) != 0; }; DWORD_PTR r, b, s;
	if (!ask(WM_GETICON, ICON_BIG, 0, b) || !ask(WM_GETICON, ICON_SMALL, 0, s)) return; if (b && s) { next += 9000; return; }
	if (!b) ask(WM_SETICON, ICON_BIG, (LPARAM)big, r); if (!s) ask(WM_SETICON, ICON_SMALL, (LPARAM)small_, r); if (ask(WM_GETICON, ICON_BIG, 0, b) && b && had != gameWindow) { had = gameWindow; Log("icon: set, and the window has it"); }
}
static void FollowChoices(); static void ModeWorks();
static DWORD WINAPI WatchFocus(void*) {
	bool was = false; int again = 0, times = 0;
	for (;; Sleep(50)) {
		static int beat; if (++beat % 10 == 0) FollowChoices();
		ModeWorks(); TakeWindow(); GiveIcon(); bool now = InFront(); if (was != now && ++times <= 200) { SYSTEMTIME t; GetLocalTime(&t); Log("%02d:%02d:%02d.%03d %s", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, now ? "Skyrim is in front" : "switched away: mouse released"); } if (was && !now) again = 20;
		if (now) again = 0; else if (again > 0) { again--; if (!InFront()) ReleaseMouse(); }           // for a second, in case something grabs it again right after
		was = now;
	}
}
template <int I> static HRESULT STDMETHODCALLTYPE SetCoop(void* device, HWND window, DWORD flags) {
	Remember(device, window, flags);
	if ((flags & DISCL_EXCLUSIVE) && IsMouse(device)) {
		DWORD share = (flags & ~(DWORD)DISCL_EXCLUSIVE) | DISCL_NONEXCLUSIVE; HRESULT r = setCoop[I](device, window, share); Log("mouse: mode 0x%lx instead of 0x%lx, result 0x%lx", share, flags, (unsigned long)r);
		if (SUCCEEDED(r)) { sharedMouse = true; return r; }
	}
	if (!(flags & DISCL_NOWINKEY)) return setCoop[I](device, window, flags);
	DWORD open = (flags & ~(DWORD)(DISCL_NOWINKEY | DISCL_EXCLUSIVE)) | DISCL_NONEXCLUSIVE;
	HRESULT r = setCoop[I](device, window, open); Log("Windows key: keyboard mode 0x%lx instead of 0x%lx, result 0x%lx", open, flags, (unsigned long)r);
	return SUCCEEDED(r) ? r : setCoop[I](device, window, flags);
}
static bool AllowWindowsKey(int i, REFIID version, SetCoopFn replacement) {
	auto create = (HRESULT (WINAPI*)(HINSTANCE, DWORD, REFIID, void**, IUnknown*))GetProcAddress(LoadLibraryW(L"dinput8.dll"), "DirectInput8Create");
	IDirectInput8A* input = nullptr; IDirectInputDevice8A* keyboard = nullptr; bool ok = false;
	if (create && SUCCEEDED(create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, version, (void**)&input, nullptr)) && SUCCEEDED(input->CreateDevice(GUID_SysKeyboard, &keyboard, nullptr))) {
		void** slot = *(void***)keyboard + 13; DWORD old;      // SetCooperativeLevel
		if (i && slot == patched[0]) ok = true;
		else if (VirtualProtect(slot, 8, PAGE_EXECUTE_READWRITE, &old)) { setCoop[i] = (SetCoopFn)*slot; *slot = (void*)replacement; patched[i] = slot; VirtualProtect(slot, 8, old, &old); ok = true; }
	}
	if (keyboard) keyboard->Release();
	if (input) input->Release();
	return ok;
}

// ---------------------------------------------------------------- frame limit
// Can the main screen vary its refresh rate (VRR)? Only the driver of the chip that drives that screen knows. Anything but a clear yes counts as no.
#include "igcl_api.h"
struct Vrr { bool yes = false; float low = 0, high = 0; const char* who = "nobody"; };
static Vrr screenVrr; static float screenRate = 60;
static Vrr AskIntel(UINT32 target) {
	Vrr v; HMODULE m = LoadLibraryExW(L"ControlLib.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return v;
#define F(n) auto n##_ = (decltype(&n))GetProcAddress(m, #n)
	F(ctlInit); F(ctlClose); F(ctlEnumerateDevices); F(ctlEnumerateDisplayOutputs); F(ctlGetDisplayProperties); F(ctlGetIntelArcSyncInfoForMonitor);
#undef F
	if (!ctlInit_ || !ctlClose_ || !ctlEnumerateDevices_ || !ctlEnumerateDisplayOutputs_ || !ctlGetDisplayProperties_ || !ctlGetIntelArcSyncInfoForMonitor_) return v;
	ctl_init_args_t a = {}; a.Size = sizeof a; a.AppVersion = CTL_IMPL_VERSION; ctl_api_handle_t h = nullptr; if (ctlInit_(&a, &h) != CTL_RESULT_SUCCESS) return v;
	ctl_device_adapter_handle_t d[8] = {}; uint32_t nd = 0; ctlEnumerateDevices_(h, &nd, nullptr); if (nd > 8) nd = 8; if (nd) ctlEnumerateDevices_(h, &nd, d);
	for (uint32_t i = 0; i < nd; i++) {
		ctl_display_output_handle_t o[32] = {}; uint32_t no = 0; ctlEnumerateDisplayOutputs_(d[i], &no, nullptr); if (no > 32) no = 32; if (no) ctlEnumerateDisplayOutputs_(d[i], &no, o);
		for (uint32_t k = 0; k < no; k++) {
			ctl_display_properties_t p = {}; p.Size = sizeof p; if (ctlGetDisplayProperties_(o[k], &p) != CTL_RESULT_SUCCESS || !(p.DisplayConfigFlags & CTL_DISPLAY_CONFIG_FLAG_DISPLAY_ACTIVE) || p.Os_display_encoder_handle.WindowsDisplayEncoderID != target) continue;
			ctl_intel_arc_sync_monitor_params_t s = {}; s.Size = sizeof s; if (ctlGetIntelArcSyncInfoForMonitor_(o[k], &s) != CTL_RESULT_SUCCESS) continue;
			v.who = "Intel"; v.yes = s.IsIntelArcSyncSupported; v.low = s.MinimumRefreshRateInHz; v.high = s.MaximumRefreshRateInHz;
		}
	}
	ctlClose_(h); return v;
}
static Vrr AskNvidia(const wchar_t* screen) {
	Vrr v; HMODULE m = LoadLibraryExW(L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return v; auto q = (void* (*)(unsigned))GetProcAddress(m, "nvapi_QueryInterface"); if (!q) return v;
	auto init = (int (*)())q(0x0150E828); auto id = (int (*)(const char*, unsigned*))q(0xAE457190); struct Info { unsigned version, bits, rest[4]; } info = {}; info.version = sizeof info | (1 << 16); auto get = (int (*)(unsigned, Info*))q(0xDF8FDA57);
	char n[64]; WideCharToMultiByte(CP_ACP, 0, screen, -1, n, sizeof n, nullptr, nullptr); unsigned d = 0; if (!init || !id || !get || init() || id(n, &d) || get(d, &info)) return v;
	v.who = "NVIDIA"; v.yes = info.bits >> 1 & 1; return v;                      // possible, not "active right now"
}
static int FrameLimit(const wchar_t* screen, float refresh) {
	UINT32 target = 0; bool found = false; UINT32 np = 0, nm = 0; static DISPLAYCONFIG_PATH_INFO p[32]; static DISPLAYCONFIG_MODE_INFO m[96];
	if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) == ERROR_SUCCESS && np <= 32 && nm <= 96 && QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p, &nm, m, nullptr) == ERROR_SUCCESS)
		for (UINT32 i = 0; i < np && !found; i++) {
			DISPLAYCONFIG_SOURCE_DEVICE_NAME s = {}; s.header = { DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof s, p[i].sourceInfo.adapterId, p[i].sourceInfo.id };
			if (DisplayConfigGetDeviceInfo(&s.header) == ERROR_SUCCESS && !_wcsicmp(s.viewGdiDeviceName, screen)) { found = true; target = p[i].targetInfo.id; if (p[i].targetInfo.refreshRate.Denominator) refresh = (float)p[i].targetInfo.refreshRate.Numerator / p[i].targetInfo.refreshRate.Denominator; }
		}
	Vrr v; if (found) v = AskIntel(target); if (!v.yes) { Vrr n = AskNvidia(screen); if (n.yes) v = n; }
	float top = v.high > 0 && v.high < refresh ? v.high : refresh; int limit = v.yes ? (int)(top + 0.5f) - (top > 100 ? 4 : 3) : 60; if (limit < 30) limit = 60;
	if (refresh < 76) limit = (int)(refresh * 1.1f + 0.5f);                      // V-Sync sets the pace there; a limit just under the refresh rate would skip a refresh now and then
	char range[48] = ""; if (v.high > 0) snprintf(range, sizeof range, ", range %.0f-%.0f Hz", v.low, v.high);
	screenRate = refresh; screenVrr = v; Log("frame limit for this screen %d: screen %ls at %.2f Hz, VRR %s (answered by %s%s)", limit, screen, refresh, v.yes ? "yes" : "no", v.who, range); return limit;
}
// The player's choices, in DisplaySettings.txt next to this plugin. The page in Mod Configuration writes the same file.
struct Choices { int highest = 0, vrr = 1, vsync = 1, mode = 0; bool operator==(const Choices&) const = default; }; static Choices want, atStart;        // highest 0 = automatic; mode 0 = borderless, 1 = window, 2 = exclusive fullscreen
static wchar_t folder[MAX_PATH]; static const wchar_t* Path(const wchar_t* name) { static thread_local wchar_t p[MAX_PATH + 60]; swprintf(p, MAX_PATH + 60, L"%ls%ls", folder, name); return p; }
static Choices ReadChoices() {
	Choices c; FILE* f = _wfopen(Path(L"DisplaySettings.txt"), L"r"); if (!f) return want; char l[300]; int n;
	while (fgets(l, sizeof l, f)) { if (sscanf(l, " highest frame rate = %d", &n) == 1) c.highest = n <= 0 ? 0 : n < 30 ? 30 : n > 500 ? 500 : n; else if (sscanf(l, " fit the vrr range = %d", &n) == 1) c.vrr = n != 0; else if (sscanf(l, " v-sync = %d", &n) == 1) c.vsync = n != 0; else if (sscanf(l, " window mode = %d", &n) == 1) c.mode = n < 0 || n > 2 ? 0 : n; }
	fclose(f); return c;
}
static void WriteChoices(const Choices& c) {
	FILE* f = _wfopen(Path(L"DisplaySettings.txt"), L"w"); if (!f) return;
	fprintf(f, "; Display Settings. Also in the game: Mod Configuration > Display Settings.\n; 30 to 500, or 0 = chosen for your screen\nhighest frame rate = %d\n; 1 = never go over what your screen's VRR (G-Sync, FreeSync, Adaptive Sync) can follow\nfit the vrr range = %d\n; needs a restart. 0 = off, for the least delay; the picture may tear\nv-sync = %d\n; needs a restart. 0 = borderless, 1 = window, 2 = exclusive fullscreen\nwindow mode = %d\n", c.highest, c.vrr, c.vsync, c.mode); fclose(f);
}
static int automatic = 60, limitNow = 0; static char screenText[64]; static bool tweaks;
static int Limit(const Choices& c) { if (!c.vrr) return c.highest ? c.highest : (int)(screenRate + 0.5f); return c.highest && c.highest < automatic ? c.highest : automatic; }
// SSE Display Tweaks keeps the frame rate. It loads after this and reads this extra file on top of its own settings.
static void WriteTweaks() {
	limitNow = Limit(want); FILE* f = _wfopen(Path(L"SSEDisplayTweaks_custom.ini"), L"w"); if (!f) { Log("frame limit: the settings file couldn't be written"); return; }
	fprintf(f, "# Written by Display Settings each time the game starts. Change these in the game (Mod Configuration > Display Settings) or in DisplaySettings.txt; other settings go in SSEDisplayTweaks.ini.\n[Render]\nFramerateLimit=%d\nEnableVSync=%s\nEnableTearing=%s\n", limitNow, want.vsync ? "true" : "false", want.vsync || want.mode == 2 ? "false" : "true"); fclose(f);
	Log("frame limit in use: %d, V-Sync asked for: %s, window mode %d", limitNow, want.vsync ? "yes" : "no", want.mode);
}
// SSE Display Tweaks has no way to change its limit while playing, so its number is found by the code that uses it and only touched if it holds exactly what was set.
static int64_t Micro(int fps) { return (int64_t)(1.0 / fps * 1000000.0); }
static volatile int64_t* FindLimiter(HMODULE m, int fps) {
	if (!m || fps <= 0) return nullptr; auto b = (uint8_t*)m; auto nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); auto s = IMAGE_FIRST_SECTION(nt); uint8_t* hit = nullptr; int n = 0;
	for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if (s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) for (uint8_t *p = b + s[i].VirtualAddress, *e = p + s[i].Misc.VirtualSize; p + 19 <= e; p++)
		if (p[0] == 0x48 && p[1] == 0x89 && p[2] == 0x3D && p[7] == 0x48 && p[8] == 0x8B && p[9] == 0x1D && p[14] == 0x48 && p[15] == 0x85 && p[16] == 0xDB && p[17] == 0x0F && p[18] == 0x8E) { hit = p + 14 + *(int32_t*)(p + 10); n++; }
	if (n != 1 || hit < b || hit + 8 > b + nt->OptionalHeader.SizeOfImage || ((uintptr_t)hit & 7)) return nullptr;
	auto v = (volatile int64_t*)hit; int64_t d = v[-2] - Micro(fps); return d >= -1 && d <= 1 ? v : nullptr;                                             // v[-2] is the limit while playing, v[0] the one in use now (some menus have their own)
}
static volatile int64_t* limiter;
static bool ChangeLimit(int fps) { if (!limiter) limiter = FindLimiter(GetModuleHandleW(L"SSEDisplayTweaks.dll"), limitNow); if (!limiter) return false; int64_t old = limiter[-2]; limiter[-2] = Micro(fps); if (limiter[0] == old) limiter[0] = Micro(fps); limitNow = fps; return true; }
static bool liveWorks = true;
static void WriteStatus() {
	FILE* f = _wfopen(Path(L"DisplaySettings status.txt"), L"w"); if (!f) return;
	fprintf(f, "screen = %s\nvrr = %s\nautomatic = %d\nlimit = %d\nlive = %d\nv-sync = %d\nmode = %d\n", screenText, screenVrr.yes ? screenVrr.who : "no", automatic, limitNow, liveWorks, atStart.vsync, atStart.mode); fclose(f);
}
// Twice a second: did the page change something? A new limit works at once; the rest waits for the next start.
static void FollowChoices() {
	Choices c = ReadChoices(); if (c == want) return; want = c; int l = Limit(c); if (l != limitNow) { liveWorks = ChangeLimit(l); Log(liveWorks ? "frame limit changed to %d while playing" : "frame limit %d will work after a restart", l); } WriteStatus();
}
// A kind of window that doesn't work on this PC could keep the game from starting at all. If the last start with it never got to 20 seconds in front, borderless comes back.
static bool trying;
static void ModeWorks() { static int seen; if (trying && InFront() && ++seen > 400) { trying = false; DeleteFileW(Path(L"DisplaySettings trying.txt")); Log("window mode %d works", atStart.mode); } }
static void CheckMode() {
	if (GetFileAttributesW(Path(L"DisplaySettings trying.txt")) != INVALID_FILE_ATTRIBUTES) { DeleteFileW(Path(L"DisplaySettings trying.txt")); if (want.mode) { Log("window mode %d didn't get going last time: back to borderless", want.mode); want.mode = 0; WriteChoices(want); } }
	if (want.mode) { FILE* f = _wfopen(Path(L"DisplaySettings trying.txt"), L"w"); if (f) { fputs("Removed once the chosen kind of window works.\n", f); fclose(f); } trying = true; }
}

extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor) return false;
	wchar_t p[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p) == S_OK && wcslen(p) < 180) { wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\DisplaySettings.log"); logFile = _wfopen(p, L"w"); }
	Log("Display Settings 2.0.1"); GetModuleFileNameW(nullptr, folder, MAX_PATH - 70); wcscpy(wcsrchr(folder, L'\\') + 1, L"Data\\SKSE\\Plugins\\"); want = ReadChoices(); CheckMode(); atStart = want;
	if (!AllowWindowsKey(0, IID_IDirectInput8A, &SetCoop<0>) || !AllowWindowsKey(1, IID_IDirectInput8W, &SetCoop<1>)) Log("couldn't unblock the Windows key");
	// Without this, Windows display scaling would enlarge the window past the screen. Fails harmlessly if already set.
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	DEVMODEW mode{}; mode.dmSize = sizeof mode;
	if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) || mode.dmPelsWidth < 640 || mode.dmPelsHeight < 480) { Log("couldn't read the screen size, leaving the window settings alone"); return false; }
	snprintf(forced[0].value, sizeof forced[0].value, "%lu", mode.dmPelsWidth); snprintf(forced[1].value, sizeof forced[1].value, "%lu", mode.dmPelsHeight);
	if (want.mode == 1) { snprintf(forced[0].value, 12, "%lu", mode.dmPelsWidth * 3 / 4); snprintf(forced[1].value, 12, "%lu", mode.dmPelsHeight * 3 / 4); snprintf(forced[4].value, 12, "%lu", mode.dmPelsWidth / 8); snprintf(forced[5].value, 12, "%lu", mode.dmPelsHeight / 8); }
	strcpy(forced[2].value, want.mode == 2 ? "1" : "0"); strcpy(forced[3].value, want.mode == 0 ? "1" : "0");
	Log("main screen: %lu x %lu at %lu Hz", mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayFrequency);
	snprintf(screenText, sizeof screenText, "%lu x %lu, %lu Hz", mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayFrequency); tweaks = GetFileAttributesW(Path(L"SSEDisplayTweaks.dll")) != INVALID_FILE_ATTRIBUTES;
	MONITORINFOEXW mi{}; mi.cbSize = sizeof mi; if (tweaks && GetMonitorInfoW(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &mi)) { automatic = FrameLimit(mi.szDevice, (float)mode.dmDisplayFrequency); WriteTweaks(); } else liveWorks = false;
	WriteStatus();
	CloseHandle(CreateThread(nullptr, 0, WatchFocus, nullptr, 0, nullptr));
	// writing first: if that can't be blocked, don't change anything
	if (!Hook("WritePrivateProfileStringA", &WriteString, writeString) || !Hook("GetPrivateProfileStringA", &ReadString, readString) || !Hook("GetPrivateProfileIntA", &ReadInt, readInt)) Log("couldn't attach to the game's settings reader");
	return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
