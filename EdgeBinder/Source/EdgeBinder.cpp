// EdgeBinder - SKSE plugin for Skyrim SE 1.7.104
// 1. Reads a DualSense or DualSense Edge directly (USB or Bluetooth) and gives it to the game as its gamepad, with rumble. No Steam Input needed.
//    If it can't be read, or another controller was connected later, the game's usual controller input is left alone.
// 2. The Edge's back and Fn buttons and the touchpad click are five more gamepad buttons with numbers of their own, so they can be set in System > Controls.
//    In the MCM page each one can copy a normal button instead.
// 3. Menus show PlayStation buttons while a PlayStation controller is in use, Xbox ones otherwise (or always one of them, from the MCM page).
//    Skyrim only tells menus "keyboard" or "gamepad" (1), and each menu looks "1" up in its own small table (Shared.ButtonChange) to choose the pictures.
//    This changes that table just before the game tells a menu which device is in use. SkyUI's button files and the Controls list read _global.psButtons.
// 4. System > Controls can clear a button: its menu file asks through _global.ebClear, and the game's own "press a button" step then gets "no button" (0xff).
// 5. On the world map the right stick pans and the D-pad turns and tilts (the game has the stick do that). On the local map, which can't turn, both pan.
//    controlmap.txt gives the D-pad the map's Up, Down, Left and Right.
// 6. A function can have two buttons in System > Controls. The game keeps the older one; the newer one is kept here, in "EdgeBinder second buttons.txt".
//    A press of it gets the function's name right after the game has looked for one and found none, so in a menu the button keeps the menu's own meaning.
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
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 0x01050100, "EdgeBinder", "", "", 0, 0, { kRuntime17, 0 }, 0 };
static FILE* out; static volatile LONG ps = 1, choice, lines; static wchar_t settings[MAX_PATH];   // choice: 0 automatic, 1 PlayStation, 2 Xbox
static void Say(const char* f, ...) { if (!out || InterlockedIncrement(&lines) > 400) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(out, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond); va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); fputc('\n', out); fflush(out); }

static const char* extraName[5] = { "back left", "back right", "fn left", "fn right", "touchpad" }; static volatile LONG actsAs[5], mapSpeed = 150, dead[2] = { 25, 25 }; static float* deadZone[2];   // 0 its own button, otherwise the button it copies
static void ReadChoice() {
	FILE* f = *settings ? _wfopen(settings, L"r") : nullptr; if (!f) return; char l[200], k[64]; int n;
	while (fgets(l, sizeof l, f)) {
		if (*l == ';') continue; if (sscanf(l, "buttons = %d", &n) == 1 && n >= 0 && n <= 2 && n != choice) { choice = n; Say("setting: %s", n == 1 ? "PlayStation" : n == 2 ? "Xbox" : "automatic"); }
		if (sscanf(l, "map speed = %d", &n) == 1 && n >= 50 && n <= 400 && n != mapSpeed) { mapSpeed = n; Say("setting: map speed %d", n); }
		if (sscanf(l, "left stick dead zone = %d", &n) == 1 && n >= 0 && n <= 60) dead[0] = n; if (sscanf(l, "right stick dead zone = %d", &n) == 1 && n >= 0 && n <= 60) dead[1] = n;
		for (int i = 0; i < 5; i++) { snprintf(k, sizeof k, "%s = %%d", extraName[i]); if (sscanf(l, k, &n) == 1 && n >= 0 && n <= 16 && n != actsAs[i]) { actsAs[i] = n; Say("setting: %s copies button %d", extraName[i], n); } }
	}
	fclose(f);
}
// The game has its own dead zone for each stick (25%) and stretches the rest to the full range. It reads the two numbers every time, so changing them is enough.
static void DeadZones() { for (int i = 0; i < 2; i++) if (deadZone[i] && *deadZone[i] != dead[i] / 100.f) { *deadZone[i] = dead[i] / 100.f; Say("%s stick dead zone %ld%%", i ? "right" : "left", (long)dead[i]); } }
static bool FindDeadZones(uint8_t* g) {
	char **l = (char**)(g + 0x20CCD90), **r = (char**)(g + 0x20CCDA8); if (*l != (char*)g + 0x1A23DA0 || *r != (char*)g + 0x1A23DC0 || strcmp(*l, "fLThumbDeadzone:Controls") || strcmp(*r, "fRThumbDeadzone:Controls")) return false;
	deadZone[0] = (float*)(l - 1); deadZone[1] = (float*)(r - 1); return true;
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
	bool a = false, b = false, s, x; for (bool first = true;; first = false) { Connected(s, x); LONG n = Choose(s, x, a, b, ps); if (first || n != ps || s != a || x != b) Say("%s buttons (PlayStation controller %s, Xbox controller %s)", n ? "PlayStation" : "Xbox", s ? "on" : "off", x ? "on" : "off"); ps = n; a = s; b = x; for (int i = 0; i < 4; i++) { ReadChoice(); DeadZones(); Sleep(500); } }
}

// --- the controller itself ---
struct Gamepad { uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; }; struct XState { uint32_t packet; Gamepad pad; }; struct XVibration { uint16_t left, right; }; struct XCaps { uint8_t type, subType; uint16_t flags; Gamepad pad; XVibration vibration; };
static SRWLOCK padLock = SRWLOCK_INIT; static Gamepad pad; static uint8_t extras; static uint32_t packets; static uint16_t tapped; static uint8_t tappedExtras;   // tapped: pressed since the game last asked, so a press shorter than a frame still counts. Poll hands it to one frame (frame...).
static ULONGLONG tapTime; static uint16_t frameTapped; static uint8_t frameExtras; static volatile LONG live; static volatile LONG rumble;
static int16_t Axis(uint8_t v, bool flip) { int a = ((int)v * 65535 / 255) - 32768; if (v == 127 || v == 128) a = 0; if (flip) a = -a; return (int16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a); }
static uint16_t Buttons(const uint8_t* b) {
	static const uint16_t hat[9] = { 1, 1 | 8, 8, 2 | 8, 2, 2 | 4, 4, 1 | 4, 0 }; uint16_t o = hat[(b[0] & 15) > 8 ? 8 : b[0] & 15];
	if (b[0] & 0x10) o |= 0x4000; if (b[0] & 0x20) o |= 0x1000; if (b[0] & 0x40) o |= 0x2000; if (b[0] & 0x80) o |= 0x8000;
	if (b[1] & 1) o |= 0x100; if (b[1] & 2) o |= 0x200; if (b[1] & 0x10) o |= 0x20; if (b[1] & 0x20) o |= 0x10; if (b[1] & 0x40) o |= 0x40; if (b[1] & 0x80) o |= 0x80;
	return o;
}
static bool Parse(const uint8_t* r, size_t n, bool bluetooth, Gamepad& g, uint8_t& e) {
	const uint8_t *p, *b; uint8_t lt, rt; if (n < (r[0] == 0x31 ? 12u : bluetooth ? 10u : 11u)) return false;
	if (r[0] == 0x31 && bluetooth) p = r + 2; else if (r[0] == 1) p = r + 1; else return false;
	if (r[0] == 1 && bluetooth) b = p + 4, lt = p[7], rt = p[8]; else b = p + 7, lt = p[4], rt = p[5];
	g = { Buttons(b), lt, rt, Axis(p[0], false), Axis(p[1], true), Axis(p[2], false), Axis(p[3], true) }; uint8_t x = b[2]; if (r[0] == 1 && bluetooth) x &= 3; e = (x >> 6 & 1) | (x >> 7 & 1) << 1 | (x >> 4 & 1) << 2 | (x >> 5 & 1) << 3 | (x >> 1 & 1) << 4; return true;
}
static void Copies(Gamepad& g, uint8_t& e) {
	static const uint16_t as[17] = { 0, 0x1000, 0x2000, 0x4000, 0x8000, 0x100, 0x200, 0, 0, 0x40, 0x80, 1, 2, 4, 8, 0x20, 0x10 };                       // cross circle square triangle L1 R1 L2 R2 L3 R3 up down left right create options
	for (int i = 0; i < 5; i++) if (int n = actsAs[i]) { if (e >> i & 1) { g.buttons |= as[n]; if (n == 7) g.lt = 255; if (n == 8) g.rt = 255; } e &= ~(1 << i); }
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
static bool Finish(HANDLE h, OVERLAPPED& o, DWORD ms, DWORD& k) { k = 0; if (WaitForSingleObject(o.hEvent, ms) == WAIT_OBJECT_0) return GetOverlappedResult(h, &o, &k, FALSE); CancelIoEx(h, &o); GetOverlappedResult(h, &o, &k, TRUE); return false; }
static bool InFront();
static void Take(const Gamepad& g, uint8_t e, bool front) {
	AcquireSRWLockExclusive(&padLock); if (memcmp(&pad, &g, sizeof g)) packets++; if (front) { uint16_t b = g.buttons & ~pad.buttons; uint8_t x = e & ~extras; tapped |= b; tappedExtras |= x; if (b || x) tapTime = GetTickCount64(); } pad = g; extras = e; ReleaseSRWLockExclusive(&padLock);
}
// Taps older than a quarter second (a loading screen) are dropped. Returns the extra buttons for this frame.
static uint8_t NextFrame() {
	AcquireSRWLockExclusive(&padLock); const uint16_t b = frameTapped; const uint8_t x = frameExtras; const bool fresh = GetTickCount64() - tapTime < 250; frameTapped = fresh ? tapped : 0; frameExtras = fresh ? tappedExtras : 0; tapped = 0; tappedExtras = 0;
	if (b != frameTapped || x != frameExtras) packets++; const uint8_t is = extras | frameExtras; ReleaseSRWLockExclusive(&padLock); return is;
}
static void Release() { AcquireSRWLockExclusive(&padLock); pad = {}; extras = 0; tapped = frameTapped = 0; tappedExtras = frameExtras = 0; packets++; ReleaseSRWLockExclusive(&padLock); }
// One read can bring several messages, oldest first: 3 or 4 of 78 bytes right after connecting over Bluetooth, normally one (about 600 a second). All are used. Returns how many were understood.
static int TakeAll(const uint8_t* r, DWORD n, bool bluetooth, LONG& seen) {
	int used = 0; const bool front = InFront(); const DWORD step = bluetooth ? 78 : 64;
	for (DWORD at = 0; at < n; at += step) {
		Gamepad g; uint8_t e; if (!Parse(r + at, n - at < step ? n - at : step, bluetooth, g, e)) continue;
		for (int i = 0; i < 5; i++) if ((e >> i & 1) && !(seen >> i & 1)) { seen |= 1 << i; Say("first press: %s", extraName[i]); }
		Take(g, e, front); used++;
	}
	return used;
}
static DWORD WINAPI Read(void*) {
	static uint8_t in[600], send[600]; OVERLAPPED ro{}, wo{}; ro.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr); wo.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr); LONG seen = 0;
	for (;; Sleep(1000)) {
		bool bt = false, edge = false; HANDLE h = Open(bt, edge); if (!h) continue; uint8_t f[64] = { 5 };
		bool full = !bt || HidD_GetFeature(h, f, 41); DWORD fe = full ? 0 : GetLastError();                                                                                                          // over Bluetooth this switches it to full reports, which the extra buttons need
		Say("%s opened directly over %s", edge ? "DualSense Edge" : "DualSense", bt ? "Bluetooth" : "USB"); if (!full) Say("asking for full reports failed (error %lu)", fe); LONG sent = 0; ULONGLONG lastSend = 0, lastAsk = GetTickCount64(); bool first = true; DWORD got = 0, wrote, most = 0; in[0] = 0;
		for (;;) {
			ResetEvent(ro.hEvent); if (!ReadFile(h, in, sizeof in, nullptr, &ro) && GetLastError() != ERROR_IO_PENDING) { DWORD e = GetLastError(); if (e != ERROR_DEVICE_NOT_CONNECTED) Say("reading failed (error %lu)", e); break; }
			if (!Finish(h, ro, 1500, got)) { if (bt && in[0] == 1) continue; break; } if (!TakeAll(in, got, bt, seen)) continue; InterlockedExchange(&live, 1);
			if (got > most) { most = got; Say("longest read so far: %lu bytes", got); }
			if (bt && in[0] == 1 && GetTickCount64() - lastAsk >= 2000) { lastAsk = GetTickCount64(); f[0] = 5; HidD_GetFeature(h, f, 41); }                                     // still short messages: ask for the full ones again
			if (first) { first = false; Say("reading it: report 0x%02x", in[0]); }
			LONG want = InFront() ? rumble : 0; ULONGLONG now = GetTickCount64();
			if (want != sent && now - lastSend >= 10) { DWORD n = RumbleReport(send, bt, (uint8_t)(want >> 8), (uint8_t)want); ResetEvent(wo.hEvent); lastSend = now; sent = want; if (WriteFile(h, send, n, nullptr, &wo) || GetLastError() == ERROR_IO_PENDING) { if (!Finish(h, wo, 100, wrote)) Say("rumble not accepted"); } else Say("rumble not accepted (error %lu)", GetLastError()); }
		}
		InterlockedExchange(&live, 0); Release(); CloseHandle(h); Say("controller gone");
	}
}
static bool Direct() { return live && ps; }
typedef DWORD (WINAPI *GetState_t)(DWORD, XState*); typedef DWORD (WINAPI *SetState_t)(DWORD, XVibration*); typedef DWORD (WINAPI *GetCaps_t)(DWORD, DWORD, XCaps*); static GetState_t realGet; static SetState_t realSet; static GetCaps_t realCaps;
static DWORD WINAPI GetState(DWORD user, XState* s) {
	if (!Direct()) return realGet(user, s); if (user || !s) return ERROR_DEVICE_NOT_CONNECTED; uint8_t e;
	AcquireSRWLockShared(&padLock); s->packet = packets; s->pad = pad; s->pad.buttons |= frameTapped; e = extras | frameExtras; ReleaseSRWLockShared(&padLock); if (InFront()) Copies(s->pad, e); else s->pad = {}; return 0;
}
static DWORD WINAPI SetState(DWORD user, XVibration* v) { if (!Direct()) return realSet(user, v); if (user || !v) return ERROR_DEVICE_NOT_CONNECTED; InterlockedExchange(&rumble, (v->left >> 8) << 8 | v->right >> 8); return 0; }
static DWORD WINAPI GetCaps(DWORD user, DWORD flags, XCaps* c) { if (!Direct()) return realCaps(user, flags, c); if (user || !c) return ERROR_DEVICE_NOT_CONNECTED; *c = { 1, 1, 0, { 0xF3FF, 255, 255, 32767, 32767, 32767, 32767 }, { 65535, 65535 } }; return 0; }

// The game handles its 14 buttons in a loop. The extra ones go through the same function first.
constexpr uint32_t kExtraId[5] = { 0x0400, 0x0800, 0x000D, 0x000E, 0x000F };                                                                                     // the same numbers as in gamepad.txt and controlmap.txt
typedef void (*Poll_t)(void* device, float dt); typedef void (*Button_t)(void* device, uint32_t id, float dt, bool was, bool is); static Poll_t nextPoll; static Button_t button; static volatile LONG clearing; static bool Remapping();
static void Poll(void* device, float dt) {
	static uint8_t was; Gamepad g{}; uint8_t is = NextFrame(); if (Direct() && InFront()) Copies(g, is); else is = 0;
	if (InterlockedExchange(&clearing, 0)) { if (Remapping()) { button(device, 0xFF, dt, false, true); Say("cleared a button on the Controls page"); } else Say("clearing: the game wasn't waiting for a button"); }
	for (int i = 0; i < 5; i++) if ((was | is) >> i & 1) button(device, kExtraId[i], dt, was >> i & 1, is >> i & 1);
	was = is; nextPoll(device, dt);                                                                                                                      // last: this may delete the device
}

// --- the menus ---
struct Value { void* owner = nullptr; uint32_t type = 0, pad = 0; union { double number; bool flag; void* p; } u{}; };           // Scaleform's GFxValue: 0 undefined, 2 yes/no, 3 number
struct View { void** vt; bool Get(Value* v, const char* path) { return ((bool (*)(View*, Value*, const char*))vt[0x11])(this, v, path); } void Set(const char* path, const Value& v) { ((bool (*)(View*, const char*, const Value&, uint32_t))vt[0x10])(this, path, v, 0); } };
#define T "_global.Shared.ButtonChange."
static double Number(View* v, const char* path) { Value r; return v->Get(&r, path) && r.type == 3 ? r.u.number : -1; }
static void SetNumber(View* v, const char* path, double n) { Value r; r.type = 3; r.u.number = n; v->Set(path, r); }
// A function the menu file can call. The menu keeps it alive by counting; it is never deleted, so the count starts high.
static uint8_t* game; struct Call { void** vt; volatile int32_t users; }; static void* Keep(Call* c, uint32_t) { return c; } static void Clear(Call*, void*) { InterlockedExchange(&clearing, 1); }
static void* clearTable[] = { (void*)Keep, (void*)Clear }; static Call clearCall = { clearTable, 1 << 24 };
static bool Remapping() { if (!game) return false; uint8_t* controls = *(uint8_t**)(game + 0x31DFD78); return controls && controls[0x82]; }
static void Drop(Value& v) { if (v.type & 0x40) ((void (*)(void*, Value*, void*))(game + 0xCF6890))(v.owner, &v, v.u.p); }
static void OfferClear(View* v) {                                                                                                 // only the pause menu file sets ebJournal
	if (!button || !game || Number(v, "_global.ebJournal") != 1) return; Value f; ((void (*)(View*, Value*, void*, void*))v->vt[0x0F])(v, &f, &clearCall, nullptr);
	v->Set("_global.ebClear", f); static bool told; if (!told) { told = true; Say("Controls page: clearing %s (type 0x%x)", (f.type & 0x8F) >= 6 ? "ready" : "OFF", f.type); } Drop(f);
}
// The complete PlayStation set is the one the tables call PS3; the PS5 one is missing pictures in most menus.
static void Pictures(View* v) {
	bool on = choice ? choice == 1 : ps != 0; Value f; f.type = 2; f.u.flag = on; v->Set("_global.psButtons", f); OfferClear(v);
	double pc = Number(v, T "PLATFORM_PC_GAMEPAD"), x360 = Number(v, T "PLATFORM_360"), three = Number(v, T "PLATFORM_PS3"); const char* kind = "no table";
	if ((pc == 1 || pc == 101) && (three == 3 || three == 1)) { SetNumber(v, T "PLATFORM_PC_GAMEPAD", on ? 101 : 1); SetNumber(v, T "PLATFORM_PS3", on ? 1 : 3); kind = Number(v, T "PLATFORM_PS3") == (on ? 1 : 3) ? "changed" : "change refused"; }
	else if (pc == -1 && (x360 == 1 || x360 == 101) && (three == 2 || three == 1)) { SetNumber(v, T "PLATFORM_360", on ? 101 : 1); SetNumber(v, T "PLATFORM_PS3", on ? 1 : 2); kind = Number(v, T "PLATFORM_PS3") == (on ? 1 : 2) ? "changed (older table)" : "change refused"; }
	static LONG told; if (InterlockedIncrement(&told) <= 60) Say("menu %p: %s, %s (gamepad %g, 360 %g, PS3 %g)", (void*)v, on ? "PlayStation" : "Xbox", kind, pc, x360, three);
}
typedef void (*Tell_t)(void*, View*); static Tell_t next1, next2;
static void Tell1(void* menu, View* v) { if (v) Pictures(v); next1(menu, v); }
static void Tell2(void* menu, View* v) { if (v) Pictures(v); next2(menu, v); }

// The map's own keys move it a fixed step every frame, so faster at a higher frame rate, and not at all on the local map.
// Speed 100 = as fast as pushing the cursor against the edge: the game takes seconds for the world map and 2000 units a second for the local one.
typedef bool (*Press_t)(void* self, void* event); static Press_t nextPress, nextStick; template <class A> static A& At(void* p, size_t o) { return *(A*)((uint8_t*)p + o); }
static double Now() { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart / f.QuadPart; }
static bool Listing(View* v) { Value r; return v && v->Get(&r, "_root.locationFinderFader.locationFinder._bShown") && r.type == 2 && r.u.flag; }                     // SkyUI's list of places uses the D-pad itself
static bool MapPress(void* self, void* event) {
	uint32_t id = At<uint32_t>(event, 0x20); uint8_t* menu = At<uint8_t*>(self, 0x10); if (At<uint32_t>(event, 8) != 2 || !(id == 1 || id == 2 || id == 4 || id == 8) || !menu) return nextPress(self, event);
	static double last[4]; static bool down[4], list; int i = id == 1 ? 0 : id == 2 ? 1 : id == 4 ? 2 : 3; bool is = At<float>(event, 0x28) != 0; double now = Now(), step = now - last[i];
	if (is && !down[i]) step = 0.008, list = Listing(At<View*>(menu, 0x10)); if (step > 0.05) step = 0.05; last[i] = now; down[i] = is; if (!is || list) return true;
	if (!menu[0x3045C] && nextStick) { uint8_t full[0x40] = {}; At<float>(full, i < 2 ? 0x2C : 0x28) = i == 1 || i == 2 ? -1.f : 1.f; return nextStick(self, full); }                              // as if the stick were pushed all the way
	bool local = menu[0x3045C] != 0, slant = i < 2 ? down[2] != down[3] && now - last[down[2] ? 2 : 3] < 0.1 : down[0] != down[1] && now - last[down[0] ? 0 : 1] < 0.1;
	float move = (float)(step * mapSpeed / 100 * (local ? 2000 : 1) * (slant ? 0.7071 : 1) * (i == 1 || i == 2 ? -1 : 1)); At<float>(menu, (local ? 0x30300 : 0x304A0) + (i < 2 ? 0x14 : 0x10)) += move; return true;
}
static bool MapStick(void* self, void* event) {
	uint8_t* menu = At<uint8_t*>(self, 0x10); if (At<uint32_t>(event, 0x20) != 0xC || !menu || menu[0x3045C]) return nextStick(self, event);
	static double last; double now = Now(), step = now - last; last = now; if (step > 0.05) step = 0.008; float k = (float)(step * mapSpeed / 100);
	At<float>(menu, 0x304B0) += At<float>(event, 0x28) * k; At<float>(menu, 0x304B4) += At<float>(event, 0x2C) * k; return true;
}
// --- two buttons for one function ---
struct Bind { const char* name; uint32_t key; int8_t row; bool canChange, linked, pad; uint32_t group, pad2; }; static_assert(sizeof(Bind) == 0x18);          // one line of the game's button map; names are the game's shared strings
static struct Two { char name[40]; uint32_t key; bool held; uint32_t lead; float extra, time; } two[32]; static wchar_t twoFile[MAX_PATH];                                                          // key 0: free
typedef void (*Map_t)(void* map, void* events); typedef bool (*Rebind_t)(void* map, const char** name, uint32_t device, uint32_t key); typedef bool (*Name_t)(void* devices, uint32_t device, uint32_t key, const char** name);
static Map_t nextMap; static Rebind_t nextRebind; static Name_t nextName; static Tell_t nextReset1, nextReset2; static void (*assign)(const char** to, const char* const* from); static void (*make)(const char** to, const char* text); static void (*release)(const char** s);
static Bind* Lines(void* map, uint32_t context, uint32_t& n) { uint8_t* c = context < 18 ? At<uint8_t*>(map, 0x60 + 8 * context) : nullptr; n = c ? At<uint32_t>(c, 0x40) : 0; return n ? At<Bind*>(c, 0x30) : nullptr; }
static Bind* ByKey(void* map, uint32_t context, uint32_t key) { uint32_t n; Bind* b = Lines(map, context, n); for (uint32_t i = 0; i < n; i++) if (b[i].key == key) return b + i; return nullptr; }
static Bind* ByName(void* map, const char* name) { uint32_t n; Bind* b = Lines(map, 0, n); for (uint32_t i = 0; i < n; i++) if (b[i].name && !_stricmp(b[i].name, name)) return b + i; return nullptr; }
static uint32_t Second(const char* name) { for (auto& t : two) if (t.key && !_stricmp(t.name, name)) return t.key; return 0; }
static void SaveTwo() {
	FILE* f = *twoFile ? _wfopen(twoFile, L"wb") : nullptr; if (!f) { Say("second buttons: couldn't be saved"); return; }
	fputs("; EdgeBinder: the second button of each function, set in System > Controls. The first one is in the game's own ControlMap_Custom.txt.\r\n", f); for (auto& t : two) if (t.key) fprintf(f, "%s = 0x%04x\r\n", t.name, t.key); fclose(f);
}
static bool Real(uint32_t k) { for (uint32_t x : { 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000, 9, 10, 13, 14, 15 }) if (x == k) return true; return false; }
static void SetSecond(const char* name, uint32_t key) {
	for (auto& t : two) if (t.key && !_stricmp(t.name, name)) t.key = 0; if (key && strlen(name) < sizeof two[0].name) for (auto& t : two) if (!t.key) { strcpy(t.name, name); t.key = key; t.held = false; break; }
}
static void LoadTwo() {
	FILE* f = *twoFile ? _wfopen(twoFile, L"r") : nullptr; if (!f) return; char l[200], n[40]; unsigned k; int c = 0;
	while (fgets(l, sizeof l, f)) if (*l != ';' && sscanf(l, "%39[^=]= %x", n, &k) == 2 && Real(k)) { for (size_t z = strlen(n); z && n[z - 1] == ' ';) n[--z] = 0; bool used = !*n; for (auto& t : two) if (t.key == k) used = true; if (!used) { SetSecond(n, k); c++; } } fclose(f); Say("second buttons: %d", c);
}
static void Tidy(void* map) {                                                                                                     // after the game's own bindings were changed without this plugin
	bool changed = false; for (auto& t : two) if (t.key) { Bind* b = ByName(map, t.name); if (!b || !b->canChange || ByKey(map, 0, t.key)) { t.key = 0; changed = true; } else if (b->key == 0xFF) { const char* n = b->name; if (nextRebind(map, &n, 2, t.key)) t.key = 0, changed = true; } } if (changed) SaveTwo();
}
// Takes the button away from the function that has it: that one keeps its other button, or has none. False if it can't be spared.
static bool Free(void* map, uint32_t key) {
	uint32_t n; Bind* b = Lines(map, 0, n); for (uint32_t i = 0; i < n; i++) if (b[i].key == key && (!b[i].canChange || (b[i].name && !_stricmp(b[i].name, "Journal") && !Second("Journal")))) return false;
	for (auto& t : two) if (t.key == key) t.key = 0;
	for (int guard = 0; guard < 8; guard++) { Bind* x = ByKey(map, 0, key); if (!x) return true; const char* s = x->name; uint32_t other = Second(s); if (!nextRebind(map, &s, 2, other ? other : 0xFF)) return false; SetSecond(s, 0); } return false;
}
// The new button is always the newest. A third one pushes out the oldest; one of the two again leaves just that one; "none" clears both.
static bool Rebind(void* map, const char** name, uint32_t device, uint32_t key) {
	if (device != 2 || !name || !*name) return nextRebind(map, name, device, key); Tidy(map); Bind* e = ByName(map, *name); if (!e || !e->canChange) return nextRebind(map, name, device, key);
	uint32_t a = e->key, b = Second(*name); bool ok = true;
	if (key == 0xFF) { ok = nextRebind(map, name, 2, 0xFF); if (ok) SetSecond(*name, 0); } else if (key == a) SetSecond(*name, 0); else if (key == b) { ok = nextRebind(map, name, 2, b); if (ok) SetSecond(*name, 0); }
	else if (!Free(map, key)) ok = false; else if (a == 0xFF) ok = nextRebind(map, name, 2, key); else if (!b) SetSecond(*name, key); else { ok = nextRebind(map, name, 2, b); if (ok) SetSecond(*name, key); }
	SaveTwo(); e = ByName(map, *name); Say("Controls page: %s %s, now 0x%x and 0x%x", *name, ok ? "set" : "refused: that button is needed elsewhere", e ? e->key : 0, Second(*name)); return ok;
}
// The two buttons count as one: held from the first press until both are up. Of their messages this frame one goes on, with the time since that first press.
static void Together(Two& t, void* map, void* events) {
	Bind* b = ByName(map, t.name); if (!b) return; void *lead = nullptr, *down = nullptr, *up = nullptr; int n = 0; static const char* none; if (!none) make(&none, "");
	auto ours = [&](void* e) { return At<uint32_t>(e, 8) == 2 && !At<uint32_t>(e, 0xC) && At<const char*>(e, 0x18) == b->name; };
	for (void* e = events; e; e = At<void*>(e, 0x10)) if (ours(e)) { n++; bool isLead = t.held && At<uint32_t>(e, 0x20) == t.lead; if (At<float>(e, 0x28) == 0) { if (!up || isLead) up = e; } else { if (isLead) lead = e; if (!down) down = e; } }
	if (!n) { t.held = false; return; } void* keep = lead ? lead : down ? down : up;                                                 // none: a menu has them, or the window isn't in front
	if (!down) t.held = false; else if (!t.held) { t.held = true; t.lead = At<uint32_t>(keep, 0x20); t.extra = 0; } else if (!lead) { t.lead = At<uint32_t>(keep, 0x20); t.extra = t.time - At<float>(keep, 0x2C); if (t.extra < 0.001f) t.extra = 0.001f; }
	if (At<uint32_t>(keep, 0x20) == t.lead) At<float>(keep, 0x2C) += t.extra; t.time = At<float>(keep, 0x2C); if (!down) t.extra = 0;
	for (void* e = events; e; e = At<void*>(e, 0x10)) if (e != keep && ours(e)) assign(&At<const char*>(e, 0x18), &none);
}
static void MapEvents(void* map, void* events) {
	nextMap(map, events); static bool first = true; if (first && map) { first = false; Tidy(map); } if (!map) return;
	for (void* e = events; e; e = At<void*>(e, 0x10)) {
		if (At<uint32_t>(e, 8) != 2 || At<uint32_t>(e, 0xC) != 0) continue; uint32_t key = At<uint32_t>(e, 0x20); const char* name = nullptr; if (key) for (auto& t : two) if (t.key == key) name = t.name; if (!name) continue;
		uint32_t n = At<uint32_t>(map, 0x118); int32_t* open = At<int32_t*>(map, 0x108); bool play = false, taken = false; while (n-- && !play && !taken) { play = open[n] == 0; taken = ByKey(map, open[n], key) != nullptr; } if (!play || taken) continue;
		Bind* b = ByName(map, name); if (!b) continue; uint32_t g = b->group; bool on = !(g & ~0x10u) || g == ~0u || (!(At<uint8_t>(map, 0x12A) && g & 4) && (At<uint32_t>(map, 0x120) & g) == g); if (on) assign(&At<const char*>(e, 0x18), &b->name);
	}
	for (auto& t : two) if (t.key) Together(t, map, events);
}
static void Reset() { bool any = false; for (auto& t : two) if (t.key) t.key = 0, any = true; if (any) { SaveTwo(); Say("second buttons: cleared, the controls were set back to the defaults"); } }
static void Reset1(void* m, View* v) { Reset(); nextReset1(m, v); }
static void Reset2(void* m, View* v) { Reset(); nextReset2(m, v); }
static bool RowName(void* devices, uint32_t device, uint32_t key, const char** name) {                                           // the menu file draws "first|second"
	bool ok = nextName(devices, device, key, name); if (device != 2 || key == 0xFF || !name || !*name) return ok; void* map = *(void**)(game + 0x31A5690); Bind* b = map ? ByKey(map, 0, key) : nullptr; uint32_t s = b && b->name ? Second(b->name) : 0; if (!s) return ok;
	const char *other = nullptr, *both = nullptr; char t[100]; if (nextName(devices, 2, s, &other) && other) { snprintf(t, sizeof t, "%s|%s", *name, other); make(&both, t); assign(name, &both); release(&both); } release(&other); return ok;
}
static uint8_t* Near(uint8_t* at) { SYSTEM_INFO s; GetSystemInfo(&s); for (uintptr_t d = s.dwAllocationGranularity; d < 0x70000000; d += s.dwAllocationGranularity) for (int k = 0; k < 2; k++) if (void* p = VirtualAlloc((void*)(((uintptr_t)at & ~(uintptr_t)(s.dwAllocationGranularity - 1)) + (k ? d : 0 - d)), 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)) return (uint8_t*)p; return nullptr; }
static bool Redirect(uint8_t* at, uint8_t op, uint8_t* stub, void* to, Tell_t& next) {                                              // chains to whatever was there
	if (*at != op) return false; int32_t d; memcpy(&d, at + 1, 4); next = (Tell_t)(at + 5 + d); uint8_t j[14] = { 0xFF, 0x25 }; memcpy(j + 6, &to, 8); memcpy(stub, j, 14);
	DWORD old; if (!VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old)) return false; d = (int32_t)(stub - (at + 5)); memcpy(at + 1, &d, 4); VirtualProtect(at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 5); return true;
}
template <class F> static void Chain(uint8_t* at, uint8_t* stub, void* to, F& next) { Tell_t n = nullptr; if (Redirect(at, 0xE8, stub, to, n)) next = (F)n; }
static void TwoButtons(uint8_t* g) {
	static const struct { uint32_t at, to; } calls[] = { { 0x9A8BA9, 0xCEEE40 }, { 0xCF9643, 0xCEF3B0 }, { 0x9A8966, 0xCF96C0 }, { 0x9A873B, 0xCEECE0 }, { 0x9A87B3, 0xCEED00 } }; static const uint8_t give[] = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x4C, 0x8B, 0x02 }, build[] = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0xC7, 0x01 };
	bool ok = !memcmp(g + 0xEB11E0, give, sizeof give) && !memcmp(g + 0xEB0F90, build, sizeof build); for (auto& c : calls) { int32_t d; memcpy(&d, g + c.at + 1, 4); if (g[c.at] != 0xE8 || c.at + 5 + d != c.to) ok = false; }
	uint8_t* s = ok ? Near(g + 0x9A8BA9) : nullptr; uint8_t* s2 = s ? Near(g + 0x9A8BA9) : nullptr; if (!s2) { Say("second buttons: OFF, the game's code isn't as expected"); return; }
	assign = (decltype(assign))(g + 0xEB11E0); make = (decltype(make))(g + 0xEB0F90); release = (decltype(release))(g + 0xEB1100); wcscpy(twoFile, settings); wcscpy(wcsrchr(twoFile, L'\\') + 1, L"EdgeBinder second buttons.txt"); LoadTwo();
	Chain(g + 0x9A8BA9, s, (void*)Rebind, nextRebind); Chain(g + 0xCF9643, s + 16, (void*)MapEvents, nextMap); Chain(g + 0x9A8966, s + 32, (void*)RowName, nextName);
	Chain(g + 0x9A873B, s2, (void*)Reset1, nextReset1); Chain(g + 0x9A87B3, s2 + 16, (void*)Reset2, nextReset2); Say("second buttons: ready");
}
#ifndef TEST
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; wchar_t p[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p) == S_OK) { wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\EdgeBinder.log"); out = _wfopen(p, L"w"); }
	uint8_t* g = (uint8_t*)GetModuleHandleW(nullptr); static const uint8_t body[] = { 0x48, 0x8B, 0xC4, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x70 };
	GetModuleFileNameW(nullptr, settings, MAX_PATH - 60); wcscpy(wcsrchr(settings, L'\\') + 1, L"Data\\SKSE\\Plugins\\EdgeBinder.txt"); Say("EdgeBinder 1.5.1"); ReadChoice(); if (memcmp(g + 0x116EF00, body, sizeof body) || g[0x116EEF4] != 0xE9 || g[0x117016B] != 0xE8) { Say("OFF: the game's code isn't as expected"); return true; }
	uint8_t* s = Near(g + 0x116EF00); if (!s) { Say("OFF: no room for the hook"); return true; }
	bool a = Redirect(g + 0x116EEF4, 0xE9, s, (void*)Tell1, next1), b = Redirect(g + 0x117016B, 0xE8, s + 32, (void*)Tell2, next2); Say("hooks: %s, %s", a ? "ready" : "OFF", b ? "ready" : "OFF");
	void **slots = (void**)(g + 0x17C8C40), **table = (void**)(g + 0x1A3D778) + 2; static const uint8_t press[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10 }; DWORD old;
	if (*table == g + 0xE7ADA0 && !memcmp(g + 0xD6F410, press, sizeof press) && VirtualProtect(slots, 24, PAGE_READWRITE, &old)) {
		realSet = (SetState_t)slots[0]; realGet = (GetState_t)slots[1]; realCaps = (GetCaps_t)slots[2]; slots[0] = (void*)SetState; slots[1] = (void*)GetState; slots[2] = (void*)GetCaps; VirtualProtect(slots, 24, old, &old);
		button = (Button_t)(g + 0xD6F410); if (VirtualProtect(table, 8, PAGE_READWRITE, &old)) { nextPoll = (Poll_t)*table; *table = (void*)Poll; VirtualProtect(table, 8, old, &old); }
			static const uint8_t start[] = { 0xC6, 0x80, 0x82, 0x00, 0x00, 0x00, 0x01 }, drop[] = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x42, 0x08 }; if (!memcmp(g + 0x9A8676, start, 7) && !memcmp(g + 0xCF6890, drop, 9)) game = g; else Say("clearing: OFF, the game's code isn't as expected"); if (game) TwoButtons(g); CloseHandle(CreateThread(nullptr, 0, Read, nullptr, 0, nullptr)); Say("controller: ready");
	} else Say("controller: OFF, the game's code isn't as expected");
	void** look = (void**)(g + 0x19871A8); static const uint8_t pan[] = { 0x40, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x30 }, add[] = { 0xF3, 0x0F, 0x58, 0x49, 0x10 };
	if (*look == g + 0x998C10 && !memcmp(g + 0x998C10, pan, sizeof pan) && !memcmp(g + 0x558D80, add, sizeof add) && VirtualProtect(look, 8, PAGE_READWRITE, &old)) { nextPress = (Press_t)*look; *look = (void*)MapPress; VirtualProtect(look, 8, old, &old);
		void** stick = (void**)(g + 0x1987198); static const uint8_t turn[] = { 0x40, 0x57, 0x48, 0x83, 0xEC, 0x30 }; bool s = *stick == g + 0x998E70 && !memcmp(g + 0x998E70, turn, sizeof turn) && VirtualProtect(stick, 8, PAGE_READWRITE, &old);
		if (s) { nextStick = (Press_t)*stick; *stick = (void*)MapStick; VirtualProtect(stick, 8, old, &old); } Say("map: ready, right stick %s", s ? "pans" : "left as it was"); } else Say("map: the game's code isn't as expected, so the D-pad moves it at the game's own speed");
	Say("stick dead zones: %s", FindDeadZones(g) ? "ready" : "OFF, the game's settings aren't as expected");
	CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
#endif
