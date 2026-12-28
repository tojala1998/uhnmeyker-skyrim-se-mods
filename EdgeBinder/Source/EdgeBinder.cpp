// EdgeBinder - SKSE plugin for Skyrim SE 1.7.104
// 1. Reads a DualSense or DualSense Edge directly (USB or Bluetooth) and gives it to the game as its gamepad, with rumble. No Steam Input needed.
//    If it can't be read, or another controller was connected later, the game's usual controller input is left alone.
// 2. The Edge's back and Fn buttons are four more gamepad buttons with numbers of their own, so they can be set in System > Controls.
//    In the MCM page each one can copy a normal button instead.
// 3. Menus show PlayStation buttons while a PlayStation controller is in use, Xbox ones otherwise (or always one of them, from the MCM page).
//    Skyrim only tells menus "keyboard" or "gamepad" (1), and each menu looks "1" up in its own small table (Shared.ButtonChange) to choose the pictures.
//    This changes that table just before the game tells a menu which device is in use. SkyUI's button files and the Controls list read _global.psButtons.
// The controller's report layout and rumble format follow SDL's SDL_hidapi_ps5.c, Copyright (C) 1997-2026 Sam Lantinga, zlib license; this is not SDL itself.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cfgmgr32.h>
#include <hidsdi.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cwchar>
#include <cstdlib>
#include <initializer_list>
struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; };
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 0x01000000, "EdgeBinder", "Uhnmeyker", "", 0, 0, { kRuntime17, 0 }, 0 };
static FILE* out; static volatile LONG ps = 1, choice, lines; static wchar_t settings[MAX_PATH];   // choice: 0 automatic, 1 PlayStation, 2 Xbox
static void Say(const char* f, ...) { if (!out || InterlockedIncrement(&lines) > 400) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(out, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond); va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); fputc('\n', out); fflush(out); }

static const char* extraName[4] = { "back left", "back right", "fn left", "fn right" }; static volatile LONG actsAs[4];   // 0 its own button, otherwise the button it copies
static void ReadChoice() {
	FILE* f = *settings ? _wfopen(settings, L"r") : nullptr; if (!f) return; char l[200], k[64]; int n;
	while (fgets(l, sizeof l, f)) {
		if (*l == ';') continue; if (sscanf(l, "buttons = %d", &n) == 1 && n >= 0 && n <= 2 && n != choice) { choice = n; Say("setting: %s", n == 1 ? "PlayStation" : n == 2 ? "Xbox" : "automatic"); }
		for (int i = 0; i < 4; i++) { snprintf(k, sizeof k, "%s = %%d", extraName[i]); if (sscanf(l, k, &n) == 1 && n >= 0 && n <= 16 && n != actsAs[i]) { actsAs[i] = n; Say("setting: %s copies button %d", extraName[i], n); } }
	}
	fclose(f);
}

// --- which controller is connected: asks Windows' device list, so Steam Input doesn't hide the real one ---
static void Connected(bool& sony, bool& xbox) {
	static const GUID hid = { 0x4D1E55B2, 0xF16F, 0x11CF, { 0x88, 0xCB, 0x00, 0x11, 0x11, 0x00, 0x00, 0x30 } }; sony = xbox = false;
	ULONG n = 0; if (CM_Get_Device_Interface_List_SizeW(&n, (GUID*)&hid, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || n < 2) return;
	wchar_t* b = new wchar_t[n + 64](); if (CM_Get_Device_Interface_ListW((GUID*)&hid, nullptr, b, n, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) == CR_SUCCESS)
		for (wchar_t* p = b; *p; p += wcslen(p) + 1) {
			_wcsupr(p); if (wcsstr(p, L"IG_")) { xbox = true; continue; }
			if (!wcsstr(p, L"VID_054C") && !wcsstr(p, L"VID&0002054C")) continue;
			for (const wchar_t* id : { L"05C4", L"09CC", L"0BA0", L"0CE6", L"0DF2" }) { wchar_t a[16], c[16]; swprintf(a, 16, L"PID_%ls", id); swprintf(c, 16, L"PID&%ls", id); if (wcsstr(p, a) || wcsstr(p, c)) sony = true; }
		}
	delete[] b;
}
static LONG Choose(bool sony, bool xbox, bool wasSony, bool wasXbox, LONG now) { if (sony && !wasSony) return 1; if (xbox && !wasXbox) return 0; if (sony != xbox) return sony; return now; }   // the newest one wins; none connected: keep the last
static DWORD WINAPI Watch(void*) {
	bool a = false, b = false, s, x; for (bool first = true;; first = false) { Connected(s, x); LONG n = Choose(s, x, a, b, ps); if (first || n != ps || s != a || x != b) Say("%s buttons (PlayStation controller %s, Xbox controller %s)", n ? "PlayStation" : "Xbox", s ? "on" : "off", x ? "on" : "off"); ps = n; a = s; b = x; for (int i = 0; i < 4; i++) { ReadChoice(); Sleep(500); } }
}

// --- the controller itself ---
struct Gamepad { uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; }; struct XState { uint32_t packet; Gamepad pad; }; struct XVibration { uint16_t left, right; }; struct XCaps { uint8_t type, subType; uint16_t flags; Gamepad pad; XVibration vibration; };
static SRWLOCK padLock = SRWLOCK_INIT; static Gamepad pad; static uint8_t extras; static uint32_t packets; static volatile LONG live; static volatile LONG rumble;
static int16_t Axis(uint8_t v, bool flip) { int a = ((int)v * 65535 / 255) - 32768; if (v == 127 || v == 128) a = 0; if (flip) a = -a; return (int16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a); }
static uint16_t Buttons(const uint8_t* b) {
	static const uint16_t hat[9] = { 1, 1 | 8, 8, 2 | 8, 2, 2 | 4, 4, 1 | 4, 0 }; uint16_t o = hat[(b[0] & 15) > 8 ? 8 : b[0] & 15];
	if (b[0] & 0x10) o |= 0x4000; if (b[0] & 0x20) o |= 0x1000; if (b[0] & 0x40) o |= 0x2000; if (b[0] & 0x80) o |= 0x8000;
	if (b[1] & 1) o |= 0x100; if (b[1] & 2) o |= 0x200; if (b[1] & 0x10) o |= 0x20; if (b[1] & 0x20) o |= 0x10; if (b[1] & 0x40) o |= 0x40; if (b[1] & 0x80) o |= 0x80;
	if (b[2] & 2) o |= 0x20; return o;                                                                                                                  // pressing the touchpad = the button beside it, as on PlayStation
}
static bool Parse(const uint8_t* r, bool bluetooth, Gamepad& g, uint8_t& e) {
	const uint8_t *p, *b; uint8_t lt, rt;
	if (r[0] == 0x31 && bluetooth) p = r + 2; else if (r[0] == 1) p = r + 1; else return false;
	if (r[0] == 1 && bluetooth) b = p + 4, lt = p[7], rt = p[8]; else b = p + 7, lt = p[4], rt = p[5];
	g = { Buttons(b), lt, rt, Axis(p[0], false), Axis(p[1], true), Axis(p[2], false), Axis(p[3], true) }; uint8_t x = b[2]; e = (x >> 6 & 1) | (x >> 7 & 1) << 1 | (x >> 4 & 1) << 2 | (x >> 5 & 1) << 3; return true;
}
static void Copies(Gamepad& g, uint8_t& e) {
	static const uint16_t as[17] = { 0, 0x1000, 0x2000, 0x4000, 0x8000, 0x100, 0x200, 0, 0, 0x40, 0x80, 1, 2, 4, 8, 0x20, 0x10 };                       // cross circle square triangle L1 R1 L2 R2 L3 R3 up down left right create options
	for (int i = 0; i < 4; i++) if (int n = actsAs[i]) { if (e >> i & 1) { g.buttons |= as[n]; if (n == 7) g.lt = 255; if (n == 8) g.rt = 255; } e &= ~(1 << i); }
}
static uint32_t Crc(uint32_t c, const uint8_t* d, size_t n) { c = ~c; while (n--) { c ^= *d++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
static DWORD RumbleReport(uint8_t* o, bool bluetooth, uint8_t left, uint8_t right) {
	memset(o, 0, 600); uint8_t* e = o + (bluetooth ? 3 : 1); if (bluetooth) { o[0] = 0x31; o[2] = 0x10; } else o[0] = 2;
	e[0] = 2; e[38] = 4; e[2] = right; e[3] = left; if (bluetooth) { uint8_t h = 0xA2; uint32_t c = Crc(Crc(0, &h, 1), o, 74); memcpy(o + 74, &c, 4); return 547; } return 64;                   // Windows wants the length of the longest message the controller takes, zeros after the end
}
static bool InFront() { DWORD id = 0; HWND w = GetForegroundWindow(); if (w) GetWindowThreadProcessId(w, &id); return id == GetCurrentProcessId(); }
// Steam's overlay answers HidD_GetPreparsedData and HidP_GetCaps itself inside the game (seen with Steam Input on at launch), so those aren't used: the device's path says what it is.
static HANDLE Open(bool& bluetooth, bool& edge) {
	GUID hid; HidD_GetHidGuid(&hid); ULONG n = 0; if (CM_Get_Device_Interface_List_SizeW(&n, &hid, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || n < 2) return nullptr;
	wchar_t* b = new wchar_t[n + 64](); HANDLE got = nullptr; static DWORD said; if (CM_Get_Device_Interface_ListW(&hid, nullptr, b, n, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS) *b = 0;
	for (wchar_t* p = b; *p && !got; p += wcslen(p) + 1) {
		wchar_t u[512]; wcsncpy(u, p, 511); u[511] = 0; _wcsupr(u); bluetooth = wcsstr(u, L"VID&0002054C_PID&") != nullptr; if (!bluetooth && !wcsstr(u, L"VID_054C&PID_")) continue; edge = wcsstr(u, L"0DF2") != nullptr; if (!edge && !wcsstr(u, L"0CE6")) continue;
		HANDLE h = CreateFileW(p, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
		if (h == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); if (e != said) Say("the controller can't be opened directly (error %lu), leaving input to Steam or Windows", said = e); continue; }
		said = 0; got = h;
	}
	delete[] b; return got;
}
static bool Finish(HANDLE h, OVERLAPPED& o, DWORD ms) { DWORD k; if (WaitForSingleObject(o.hEvent, ms) == WAIT_OBJECT_0) return GetOverlappedResult(h, &o, &k, FALSE); CancelIoEx(h, &o); GetOverlappedResult(h, &o, &k, TRUE); return false; }
static DWORD WINAPI Read(void*) {
	static uint8_t in[600], send[600]; OVERLAPPED ro{}, wo{}; ro.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr); wo.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr); LONG seen = 0;
	for (;; Sleep(1000)) {
		bool bt = false, edge = false; HANDLE h = Open(bt, edge); if (!h) continue; uint8_t f[64] = { 5 };
		bool full = !bt || HidD_GetFeature(h, f, 41); DWORD fe = full ? 0 : GetLastError();                                                                                                          // over Bluetooth this switches it to full reports, which the extra buttons need
		Say("%s opened directly over %s", edge ? "DualSense Edge" : "DualSense", bt ? "Bluetooth" : "USB"); if (!full) Say("asking for full reports failed (error %lu)", fe); LONG sent = 0; ULONGLONG lastSend = 0; bool first = true; in[0] = 0;
		for (;;) {
			ResetEvent(ro.hEvent); if (!ReadFile(h, in, sizeof in, nullptr, &ro) && GetLastError() != ERROR_IO_PENDING) { DWORD e = GetLastError(); if (e != ERROR_DEVICE_NOT_CONNECTED) Say("reading failed (error %lu)", e); break; }
			if (!Finish(h, ro, 1500)) { if (bt && in[0] == 1) continue; break; } Gamepad g; uint8_t e; if (!Parse(in, bt, g, e)) continue;
			for (int i = 0; i < 4; i++) if ((e >> i & 1) && !(seen >> i & 1)) { seen |= 1 << i; Say("first press: %s", extraName[i]); }
			AcquireSRWLockExclusive(&padLock); if (memcmp(&pad, &g, sizeof g)) packets++; pad = g; extras = e; ReleaseSRWLockExclusive(&padLock); InterlockedExchange(&live, 1);
			if (first) { first = false; Say("reading it: report 0x%02x", in[0]); }
			LONG want = InFront() ? rumble : 0; ULONGLONG now = GetTickCount64();
			if (want != sent && now - lastSend >= 10) { DWORD n = RumbleReport(send, bt, (uint8_t)(want >> 8), (uint8_t)want); ResetEvent(wo.hEvent); lastSend = now; sent = want; if (WriteFile(h, send, n, nullptr, &wo) || GetLastError() == ERROR_IO_PENDING) { if (!Finish(h, wo, 100)) Say("rumble not accepted"); } else Say("rumble not accepted (error %lu)", GetLastError()); }
		}
		InterlockedExchange(&live, 0); CloseHandle(h); Say("controller gone");
	}
}
static bool Direct() { return live && ps; }
typedef DWORD (WINAPI *GetState_t)(DWORD, XState*); typedef DWORD (WINAPI *SetState_t)(DWORD, XVibration*); typedef DWORD (WINAPI *GetCaps_t)(DWORD, DWORD, XCaps*); static GetState_t realGet; static SetState_t realSet; static GetCaps_t realCaps;
static DWORD WINAPI GetState(DWORD user, XState* s) {
	if (!Direct()) return realGet(user, s); if (user || !s) return ERROR_DEVICE_NOT_CONNECTED; uint8_t e;
	AcquireSRWLockShared(&padLock); s->packet = packets; s->pad = pad; e = extras; ReleaseSRWLockShared(&padLock); if (InFront()) Copies(s->pad, e); else s->pad = {}; return 0;
}
static DWORD WINAPI SetState(DWORD user, XVibration* v) { if (!Direct()) return realSet(user, v); if (user || !v) return ERROR_DEVICE_NOT_CONNECTED; InterlockedExchange(&rumble, (v->left >> 8) << 8 | v->right >> 8); return 0; }
static DWORD WINAPI GetCaps(DWORD user, DWORD flags, XCaps* c) { if (!Direct()) return realCaps(user, flags, c); if (user || !c) return ERROR_DEVICE_NOT_CONNECTED; *c = { 1, 1, 0, { 0xF3FF, 255, 255, 32767, 32767, 32767, 32767 }, { 65535, 65535 } }; return 0; }

// The game handles its 14 buttons in a loop. The four extra ones go through the same function first.
constexpr uint32_t kExtraId[4] = { 0x0400, 0x0800, 0x000D, 0x000E };                                                                                     // the same numbers as in gamepad.txt and controlmap.txt
typedef void (*Poll_t)(void* device, float dt); typedef void (*Button_t)(void* device, uint32_t id, float dt, bool was, bool is); static Poll_t nextPoll; static Button_t button;
static void Poll(void* device, float dt) {
	static uint8_t was; uint8_t is = 0; Gamepad g{}; if (Direct() && InFront()) { AcquireSRWLockShared(&padLock); is = extras; ReleaseSRWLockShared(&padLock); Copies(g, is); }
	for (int i = 0; i < 4; i++) if ((was | is) >> i & 1) button(device, kExtraId[i], dt, was >> i & 1, is >> i & 1);
	was = is; nextPoll(device, dt);                                                                                                                      // last: this may delete the device
}

// --- the menus ---
struct Value { void* owner = nullptr; uint32_t type = 0, pad = 0; union { double number; bool flag; void* p; } u{}; };           // Scaleform's GFxValue: 0 undefined, 2 yes/no, 3 number
struct View { void** vt; bool Get(Value* v, const char* path) { return ((bool (*)(View*, Value*, const char*))vt[0x11])(this, v, path); } void Set(const char* path, const Value& v) { ((bool (*)(View*, const char*, const Value&, uint32_t))vt[0x10])(this, path, v, 0); } };
#define T "_global.Shared.ButtonChange."
static double Number(View* v, const char* path) { Value r; return v->Get(&r, path) && r.type == 3 ? r.u.number : -1; }
static void SetNumber(View* v, const char* path, double n) { Value r; r.type = 3; r.u.number = n; v->Set(path, r); }
// The complete PlayStation set is the one the tables call PS3; the PS5 one is missing pictures in most menus.
static void Pictures(View* v) {
	bool on = choice ? choice == 1 : ps != 0; Value f; f.type = 2; f.u.flag = on; v->Set("_global.psButtons", f);
	double pc = Number(v, T "PLATFORM_PC_GAMEPAD"), x360 = Number(v, T "PLATFORM_360"), three = Number(v, T "PLATFORM_PS3"); const char* kind = "no table";
	if ((pc == 1 || pc == 101) && (three == 3 || three == 1)) { SetNumber(v, T "PLATFORM_PC_GAMEPAD", on ? 101 : 1); SetNumber(v, T "PLATFORM_PS3", on ? 1 : 3); kind = Number(v, T "PLATFORM_PS3") == (on ? 1 : 3) ? "changed" : "change refused"; }
	else if (pc == -1 && (x360 == 1 || x360 == 101) && (three == 2 || three == 1)) { SetNumber(v, T "PLATFORM_360", on ? 101 : 1); SetNumber(v, T "PLATFORM_PS3", on ? 1 : 2); kind = Number(v, T "PLATFORM_PS3") == (on ? 1 : 2) ? "changed (older table)" : "change refused"; }
	static LONG told; if (InterlockedIncrement(&told) <= 60) Say("menu %p: %s, %s (gamepad %g, 360 %g, PS3 %g)", (void*)v, on ? "PlayStation" : "Xbox", kind, pc, x360, three);
}
typedef void (*Tell_t)(void*, View*); static Tell_t next1, next2;
static void Tell1(void* menu, View* v) { if (v) Pictures(v); next1(menu, v); }
static void Tell2(void* menu, View* v) { if (v) Pictures(v); next2(menu, v); }

static uint8_t* Near(uint8_t* at) { SYSTEM_INFO s; GetSystemInfo(&s); for (uintptr_t d = s.dwAllocationGranularity; d < 0x70000000; d += s.dwAllocationGranularity) for (int k = 0; k < 2; k++) if (void* p = VirtualAlloc((void*)(((uintptr_t)at & ~(uintptr_t)(s.dwAllocationGranularity - 1)) + (k ? d : 0 - d)), 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)) return (uint8_t*)p; return nullptr; }
static bool Redirect(uint8_t* at, uint8_t op, uint8_t* stub, void* to, Tell_t& next) {                                              // chains to whatever was there
	if (*at != op) return false; int32_t d; memcpy(&d, at + 1, 4); next = (Tell_t)(at + 5 + d); uint8_t j[14] = { 0xFF, 0x25 }; memcpy(j + 6, &to, 8); memcpy(stub, j, 14);
	DWORD old; if (!VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old)) return false; d = (int32_t)(stub - (at + 5)); memcpy(at + 1, &d, 4); VirtualProtect(at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 5); return true;
}
#ifndef TEST
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; wchar_t p[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p) == S_OK) { wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\EdgeBinder.log"); out = _wfopen(p, L"w"); }
	uint8_t* g = (uint8_t*)GetModuleHandleW(nullptr); static const uint8_t body[] = { 0x48, 0x8B, 0xC4, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x70 };
	GetModuleFileNameW(nullptr, settings, MAX_PATH - 60); wcscpy(wcsrchr(settings, L'\\') + 1, L"Data\\SKSE\\Plugins\\EdgeBinder.txt"); Say("EdgeBinder 1.0.1"); ReadChoice(); if (memcmp(g + 0x116EF00, body, sizeof body) || g[0x116EEF4] != 0xE9 || g[0x117016B] != 0xE8) { Say("OFF: the game's code isn't as expected"); return true; }
	uint8_t* s = Near(g + 0x116EF00); if (!s) { Say("OFF: no room for the hook"); return true; }
	bool a = Redirect(g + 0x116EEF4, 0xE9, s, (void*)Tell1, next1), b = Redirect(g + 0x117016B, 0xE8, s + 32, (void*)Tell2, next2); Say("hooks: %s, %s", a ? "ready" : "OFF", b ? "ready" : "OFF");
	void **slots = (void**)(g + 0x17C8C40), **table = (void**)(g + 0x1A3D778) + 2; static const uint8_t press[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10 }; DWORD old;
	if (*table == g + 0xE7ADA0 && !memcmp(g + 0xD6F410, press, sizeof press) && VirtualProtect(slots, 24, PAGE_READWRITE, &old)) {
		realSet = (SetState_t)slots[0]; realGet = (GetState_t)slots[1]; realCaps = (GetCaps_t)slots[2]; slots[0] = (void*)SetState; slots[1] = (void*)GetState; slots[2] = (void*)GetCaps; VirtualProtect(slots, 24, old, &old);
		button = (Button_t)(g + 0xD6F410); if (VirtualProtect(table, 8, PAGE_READWRITE, &old)) { nextPoll = (Poll_t)*table; *table = (void*)Poll; VirtualProtect(table, 8, old, &old); } CloseHandle(CreateThread(nullptr, 0, Read, nullptr, 0, nullptr)); Say("controller: ready");
	} else Say("controller: OFF, the game's code isn't as expected");
	CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
#endif
