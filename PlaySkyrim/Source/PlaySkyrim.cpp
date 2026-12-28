// Play Skyrim - starts modded Skyrim through Mod Organizer 2 without showing it, and closes MO2 once the game is up.
// MO2 lays the mods over the game's folder inside the game itself, so they stay when MO2 closes. MO2's errors and questions stay visible.
// Skyrim can load for 10 to 45 seconds before it opens a window, so a small "Starting Skyrim" window is shown until then.
// Sits next to ModOrganizer.exe. An MO2 that was already open is used as it is and left open.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <cstdio>
#include <cwchar>
#include <cstdarg>
static wchar_t folder[MAX_PATH], game[64] = L"SkyrimSE.exe", what[1024] = L"\"moshortcut://:SKSE\""; static DWORD mo2; static bool hiding = true; static FILE* logFile;
static void Log(const char* f, ...) { if (!logFile) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(logFile, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds); va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a); fputc('\n', logFile); fflush(logFile); }
static DWORD Find(const wchar_t* name) {
	HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return 0; PROCESSENTRY32W e; e.dwSize = sizeof e; DWORD id = 0;
	for (BOOL ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e)) if (!_wcsicmp(e.szExeFile, name)) { id = e.th32ProcessID; break; } CloseHandle(s); return id;
}
struct Look { DWORD pid; HWND found; int mode; };                                                    // 0 find a real window, 1 hide, 2 show again, 3 find an error or question
static BOOL CALLBACK Each(HWND w, LPARAM l) {
	auto& k = *(Look*)l; DWORD p = 0; GetWindowThreadProcessId(w, &p); if (p != k.pid) return TRUE; bool seen = IsWindowVisible(w); static HWND hid[32]; static int n;
	if (k.mode == 0) { RECT r; if (seen && GetWindowRect(w, &r) && r.right - r.left > 300 && r.bottom - r.top > 200) { k.found = w; return FALSE; } }
	else if (k.mode == 1 && seen) { wchar_t t0[80] = L""; GetWindowTextW(w, t0, 80); if (*t0 && wcscmp(t0, L"ModOrganizer")) return TRUE;       // errors and questions have titles of their own and stay visible
		ShowWindowAsync(w, SW_HIDE); bool known = false; for (int i = 0; i < n; i++) known |= hid[i] == w; if (!known && n < 32) { hid[n++] = w; wchar_t t[80] = L"", c[80] = L""; GetWindowTextW(w, t, 80); GetClassNameW(w, c, 80); Log("hid MO2's window \"%ls\" (%ls)", t, c); } }
	else if (k.mode == 3) { wchar_t t[80] = L""; GetWindowTextW(w, t, 80); if (seen && *t && wcscmp(t, L"ModOrganizer")) { k.found = w; return FALSE; } }
	else if (k.mode == 2) for (int i = 0; i < n; i++) if (hid[i] == w) { ShowWindowAsync(w, SW_SHOWNORMAL); }
	return TRUE;
}
static HWND Windows(DWORD pid, int mode) { Look k = { pid, nullptr, mode }; if (pid) EnumWindows(Each, (LPARAM)&k); return k.found; }
static void CALLBACK Shown(HWINEVENTHOOK, DWORD, HWND w, LONG object, LONG, DWORD, DWORD) { if (hiding && w && object == OBJID_WINDOW) Windows(mo2, 1); }
static void Wait(DWORD ms) { ULONGLONG end = GetTickCount64() + ms; for (;;) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); ULONGLONG now = GetTickCount64(); if (now >= end) return; MsgWaitForMultipleObjects(0, nullptr, FALSE, (DWORD)(end - now), QS_ALLINPUT); } }
static void Shut(); static int Say(const wchar_t* t) { Shut(); Log("told: %ls", t); MessageBoxW(nullptr, t, L"Skyrim", MB_ICONINFORMATION | MB_SETFOREGROUND); return 1; }
static DWORD Steam(const wchar_t* name) { DWORD v = 0, n = 4; RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", name, RRF_RT_REG_DWORD, nullptr, &v, &n); return v; }
// ---- the "Starting Skyrim" window
static HWND splash; static HICON icon; static HFONT big, small_; static const wchar_t* line1 = L"Starting Skyrim"; static ULONGLONG since; static bool aside; static int dpi = 96;
static int X(int v) { return MulDiv(v, dpi, 96); }
static void Paint(HWND w, HDC dc) {
	RECT r; GetClientRect(w, &r); HDC m = CreateCompatibleDC(dc); HBITMAP b = CreateCompatibleBitmap(dc, r.right, r.bottom); HGDIOBJ old = SelectObject(m, b); auto fill = [&](RECT q, COLORREF c) { SetDCBrushColor(m, c); FillRect(m, &q, (HBRUSH)GetStockObject(DC_BRUSH)); };
	fill(r, RGB(24, 25, 28)); if (icon) DrawIconEx(m, X(24), X(24), icon, X(48), X(48), 0, nullptr, DI_NORMAL); SetBkMode(m, TRANSPARENT); RECT t = { X(92), X(22), r.right - X(20), X(52) };
	SelectObject(m, big); SetTextColor(m, RGB(240, 240, 240)); DrawTextW(m, line1, -1, &t, DT_SINGLELINE | DT_LEFT | DT_VCENTER); t = { X(92), X(52), r.right - X(20), X(76) }; SelectObject(m, small_); SetTextColor(m, RGB(165, 168, 175)); DrawTextW(m, L"This can take up to a minute.", -1, &t, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
	RECT track = { X(24), r.bottom - X(24), r.right - X(24), r.bottom - X(20) }; fill(track, RGB(52, 54, 60)); int wide = track.right - track.left, part = wide / 4; double at = ((GetTickCount64() - since) % 1800) / 1800.0; int x = track.left - part + (int)(at * (wide + part)); RECT run = { x < track.left ? track.left : x, track.top, x + part > track.right ? track.right : x + part, track.bottom }; fill(run, RGB(200, 203, 210));
	BitBlt(dc, 0, 0, r.right, r.bottom, m, 0, 0, SRCCOPY); SelectObject(m, old); DeleteObject(b); DeleteDC(m);
}
static LRESULT CALLBACK SplashProc(HWND w, UINT m, WPARAM a, LPARAM b) {
	if (m == WM_TIMER) { InvalidateRect(w, nullptr, FALSE); return 0; } if (m == WM_ERASEBKGND) return 1; if (m == WM_PRINTCLIENT) { Paint(w, (HDC)a); return 0; } if (m == WM_CLOSE) { ShowWindow(w, SW_HIDE); return 0; }
	if (m == WM_PAINT) { PAINTSTRUCT p; Paint(w, BeginPaint(w, &p)); EndPaint(w, &p); return 0; } return DefWindowProcW(w, m, a, b);
}
static void Open() {
	SetProcessDPIAware(); HDC s = GetDC(nullptr); dpi = GetDeviceCaps(s, LOGPIXELSY); ReleaseDC(nullptr, s); since = GetTickCount64(); wchar_t p[MAX_PATH + 40]; swprintf(p, MAX_PATH + 40, L"%ls\\Stock Game\\SkyrimSE.exe", folder); PrivateExtractIconsW(p, 0, X(48), X(48), &icon, nullptr, 1, 0);
	big = CreateFontW(-X(19), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); small_ = CreateFontW(-X(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
	WNDCLASSW c; memset(&c, 0, sizeof c); c.lpfnWndProc = SplashProc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"PlaySkyrim"; c.hCursor = LoadCursorW(nullptr, IDC_APPSTARTING); c.hIcon = icon; RegisterClassW(&c);
	int w = X(380), h = X(120); splash = CreateWindowExW(aside ? WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW : 0, c.lpszClassName, L"Starting Skyrim", WS_POPUP, aside ? -20000 : (GetSystemMetrics(SM_CXSCREEN) - w) / 2, aside ? 0 : (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr, c.hInstance, nullptr);
	SetTimer(splash, 1, 33, nullptr); ShowWindow(splash, aside ? SW_SHOWNOACTIVATE : SW_SHOW); if (!aside) SetForegroundWindow(splash); UpdateWindow(splash);
}
static void Shut() { if (splash) { DestroyWindow(splash); splash = nullptr; Log("starting window closed"); } }
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR line, int) {
	GetModuleFileNameW(nullptr, folder, MAX_PATH); *wcsrchr(folder, L'\\') = 0; wchar_t p[MAX_PATH + 40]; GetTempPathW(MAX_PATH, p); wcscat(p, L"PlaySkyrim.log"); logFile = _wfopen(p, L"w");
	if (!wcsncmp(line, L"--test ", 7)) { wchar_t* g = line + 7; wchar_t* r = wcschr(g, L' '); if (!r) return 2; *r = 0; wcsncpy(game, g, 63); wcsncpy(what, r + 1, 1000); aside = true; }
	CreateMutexW(nullptr, TRUE, L"Local\\PlaySkyrim"); if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;                                          // a second click while it's starting
	if (DWORD g = Find(game)) { if (HWND w = Windows(g, 0)) { if (IsIconic(w)) ShowWindowAsync(w, SW_RESTORE); SetForegroundWindow(w); } Log("already running"); return 0; }
	Open(); if (!Find(L"steam.exe") || !Steam(L"ActiveUser")) {                                                  // without Steam the game would hand over to Steam's own copy
		wchar_t s[MAX_PATH] = L""; DWORD n = sizeof s; RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamExe", RRF_RT_REG_SZ, nullptr, s, &n); line1 = L"Starting Steam first"; Log("starting Steam"); if (!Find(L"steam.exe")) ShellExecuteW(nullptr, L"open", s, L"-silent", nullptr, SW_SHOWNORMAL);
		for (int i = 0; i < 180 && !(Find(L"steam.exe") && Steam(L"ActiveUser")); i++) Wait(500); if (!Steam(L"ActiveUser")) return Say(L"Steam isn't signed in yet. Sign in to Steam, then start Skyrim again."); Wait(3000); line1 = L"Starting Skyrim";
	}
	bool mine = !Find(L"ModOrganizer.exe"); wchar_t cmd[1400]; swprintf(cmd, 1400, L"\"%ls\\ModOrganizer.exe\" %ls", folder, what); STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si; PROCESS_INFORMATION pi;
	if (!CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, mine ? CREATE_SUSPENDED : 0, nullptr, folder, &si, &pi)) return Say(L"Mod Organizer 2 couldn't be started.");
	AllowSetForegroundWindow(ASFW_ANY); mo2 = pi.dwProcessId; if (mine) { SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_SHOW, nullptr, Shown, mo2, 0, WINEVENT_OUTOFCONTEXT); ResumeThread(pi.hThread); } Log("MO2 started%s", mine ? ", hidden" : ", using the one that was open");
	DWORD g = 0; HWND w = nullptr; ULONGLONG start = GetTickCount64(); bool gone = false;
	while (GetTickCount64() - start < 180000) {                                                          // until the game has its window
		if (mine) { Windows(mo2, 1); if (splash && Windows(mo2, 3)) Shut(); gone = WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0; } g = Find(game); if (g && (w = Windows(g, 0))) break; if (!g && GetTickCount64() - start > 25000) break; if (mine && gone && !g) break; Wait(g ? 200 : 50);
	}
	if (!w) { Shut(); hiding = false; Log("no game window (game %lu, MO2 closed %d)", g, gone); if (mine && !gone) Windows(mo2, 2); else if (!g) return Say(L"Skyrim didn't start. Open Mod Organizer 2 and press Run to see why."); return 1; }
	Log("the game's window is up after %.1f s", (GetTickCount64() - start) / 1000.0); if (!aside && GetForegroundWindow() != w) SetForegroundWindow(w); Shut(); if (!mine) return 0;
	HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, g); for (int i = 0; i < 100; i++) { Windows(mo2, 1); if (h && WaitForSingleObject(h, 0) == WAIT_OBJECT_0) break; Wait(100); }        // ten more seconds, so a crash at the start is left to MO2
	if (h && WaitForSingleObject(h, 0) == WAIT_OBJECT_0) { Log("the game closed again right away"); return 0; }
	// MO2 is only waiting for the game now. Its hidden "waiting" window ignores a normal close, so it's ended here; it has nothing left to save.
	bool closed = TerminateProcess(pi.hProcess, 0) && WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0; Log(closed ? "MO2 closed, the game goes on" : "MO2 didn't close, left running in the background"); return 0;
}
