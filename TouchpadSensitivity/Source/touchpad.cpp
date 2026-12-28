// TouchpadSensitivity helper.exe <process id> <TouchpadSensitivity.txt>. Touchpad Sensitivity starts it with the game.
// Windows ignores the laptop's touchpad for a moment after a key press, unless its sensitivity is "Most sensitive". This sets that while the game's window is in front
// and puts the player's own setting back when it isn't, and when the game ends in any way. The change is never saved in Windows, so signing in again undoes it as well.
#include <windows.h>
#include <cstdio>
struct Pad { DWORD version, contacts, legacy, state, options, sensitivity, speed, feedback, force, zoneW, zoneH; };      // TOUCHPAD_PARAMETERS, version 1
static bool Get(Pad& p) { p = { 1 }; return SystemParametersInfoW(0xAE, sizeof p, &p, 0) && p.contacts && p.sensitivity <= 4; }   // SPI_GETTOUCHPADPARAMETERS
static bool Put(DWORD level) { Pad p; if (!Get(p)) return false; if (p.sensitivity == level) return true; p.sensitivity = level; return SystemParametersInfoW(0xAF, sizeof p, &p, 0); }   // SPI_SETTOUCHPADPARAMETERS, not saved
static DWORD Own() { DWORD v = 2, s = sizeof v; if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\PrecisionTouchPad", L"AAPThreshold", RRF_RT_DWORD, nullptr, &v, &s) || v > 4) return 2; return v; }   // the player's own choice; medium is Windows' own
static bool Wanted(const wchar_t* file) { FILE* f = _wfopen(file, L"r"); if (!f) return true; char l[200]; int n = 1; while (fgets(l, sizeof l, f)) sscanf(l, "touchpad works while pressing keys = %d", &n); fclose(f); return n != 0; }
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
	if (__argc < 3) return 1; DWORD id = wcstoul(__wargv[1], nullptr, 10); HANDLE game = OpenProcess(SYNCHRONIZE, FALSE, id); if (!game) return 2; bool on = false, want = true; int n = 0; Pad p; if (!Get(p)) return 3;
	while (WaitForSingleObject(game, 100) == WAIT_TIMEOUT) {
		if (!(n++ % 10)) want = Wanted(__wargv[2]); DWORD w = 0; GetWindowThreadProcessId(GetForegroundWindow(), &w); bool now = want && w == id; if (now == on) continue; on = now; Put(on ? 0 : Own());
	}
	if (on) Put(Own()); return 0;
}
