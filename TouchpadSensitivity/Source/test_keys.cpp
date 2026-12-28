// The touchpad helper with a stand-in game: test4 <folder with "TouchpadSensitivity helper.exe">. Brings a small window to the front and away again, quits and "crashes", and reads Windows' live touchpad setting each time.
#define TEST
#include "TouchpadSensitivity.cpp"
#include <string>
static int Level() { DWORD p[11] = { 1 }; return SystemParametersInfoW(0xAE, sizeof p, p, 0) ? (int)p[5] : -1; }
static void Pump(int ms) { ULONGLONG e = GetTickCount64() + ms; MSG q; while (GetTickCount64() < e) { while (PeekMessageW(&q, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&q); Sleep(5); } }
static int Game(const wchar_t* dir, const wchar_t* how) {                                              // the stand-in: 0.4 s behind, 0.8 s in front, 0.6 s minimized, 0.6 s in front, then the end
	swprintf(settings, MAX_PATH, L"%ls\\TouchpadSensitivity.txt", dir); HWND w = CreateWindowW(L"STATIC", L"Touchpad Sensitivity test", WS_OVERLAPPEDWINDOW, 60, 60, 320, 140, nullptr, nullptr, nullptr, nullptr); TouchpadHelper(); ShowWindow(w, SW_SHOWMINNOACTIVE); Pump(400); printf("behind %d", Level());
	auto front = [&] { ShowWindow(w, SW_MINIMIZE); ShowWindow(w, SW_RESTORE); SetForegroundWindow(w); }; front(); Pump(800); printf(", in front%s %d", GetForegroundWindow() == w ? "" : " (NOT)", Level()); ShowWindow(w, SW_MINIMIZE); Pump(600); printf(", away %d", Level()); front(); Pump(600); printf(", in front%s %d", GetForegroundWindow() == w ? "" : " (NOT)", Level()); fflush(stdout);
	if (!wcscmp(how, L"crash")) TerminateProcess(GetCurrentProcess(), 5); if (!wcscmp(how, L"fault")) *(volatile int*)nullptr = 1; return 0;
}
int wmain(int c, wchar_t** v) {
	out = stdout; if (c > 2) { SetErrorMode(SEM_NOGPFAULTERRORBOX); return Game(v[1], v[2]); } int own = Level(), bad = 0; printf("your setting: %d\n", own);
	const wchar_t* how[] = { L"quit", L"crash", L"fault", L"off" }; std::wstring f = std::wstring(v[1]) + L"\\TouchpadSensitivity.txt";
	for (auto h : how) { FILE* t = _wfopen(f.c_str(), L"w"); fprintf(t, "laptop touchpad speed = 300\ntouchpad works while pressing keys = %d\n", wcscmp(h, L"off") != 0); fclose(t); printf("%ls: ", h); fflush(stdout); wchar_t me[MAX_PATH], line[900]; GetModuleFileNameW(nullptr, me, MAX_PATH); swprintf(line, 900, L"\"%ls\" \"%ls\" %ls", me, v[1], h); STARTUPINFOW s = { sizeof s }; PROCESS_INFORMATION p; CreateProcessW(me, line, nullptr, nullptr, TRUE, 0, nullptr, nullptr, &s, &p); WaitForSingleObject(p.hProcess, 15000); int at = Level(); Sleep(500); int l = Level(); bad += l != own; printf(", ended %d, half a second later %d  %s\n", at, l, l == own ? "ok" : "FAILED"); fflush(stdout); }
	printf("%d failed\n", bad); return bad;
}
