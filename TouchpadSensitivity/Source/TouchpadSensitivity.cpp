// Touchpad Sensitivity - SKSE plugin for Skyrim SE 1.7.104
// 1. The laptop's own touchpad can turn the camera faster. Menus, their cursor, a mouse and Windows stay as they are.
// 2. Key presses don't interrupt the touchpad while the game is in front (TouchpadSensitivity helper.exe, touchpad.cpp).
// Settings: Mod Configuration > Touchpad Sensitivity, or TouchpadSensitivity.txt.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cwchar>
struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; };
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 0x01000000, "Touchpad Sensitivity", "", "", 0, 0, { kRuntime17, 0 }, 0 };
static FILE* out; static volatile LONG lines, padSpeed = 100; static wchar_t settings[MAX_PATH];
static void Say(const char* f, ...) { if (!out || InterlockedIncrement(&lines) > 400) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(out, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond); va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); fputc('\n', out); fflush(out); }
static void ReadChoice() {
	FILE* f = *settings ? _wfopen(settings, L"r") : nullptr; if (!f) return; char l[200]; int n;
	while (fgets(l, sizeof l, f)) if (sscanf(l, "laptop touchpad speed = %d", &n) == 1 && n >= 100 && n <= 1000 && n != padSpeed) { padSpeed = n; Say("setting: laptop touchpad speed %d%%", n); }
	fclose(f);
}
// The laptop's touchpad, faster for the camera only. Skyrim reads the mouse through DirectInput, and DirectInput asks Windows for each movement with GetRawInputData.
// A real mouse's movements name their device; Windows makes the touchpad's itself, without one. Here it's only noted which of the two moved last.
// The camera gets each movement through the look handler, which menus and their cursor don't use. Only there, a touchpad's movement is multiplied; what's left of a rounding goes to the next.
typedef UINT(WINAPI* RawData_t)(HRAWINPUT, UINT, LPVOID, PUINT, UINT); static RawData_t realRaw; static volatile LONG padMoves, mouseMoves; static volatile bool padLast; static double padLeft[2];
static LONG Faster(LONG v, int axis) { double d = v * (padSpeed / 100.0) + padLeft[axis]; LONG r = (LONG)d; padLeft[axis] = d - r; return r; }
static UINT WINAPI RawData(HRAWINPUT h, UINT what, LPVOID data, PUINT size, UINT head) {
	UINT n = realRaw(h, what, data, size, head); if (!data || n == (UINT)-1 || what != RID_INPUT || n < sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE)) return n; auto r = (RAWINPUT*)data; if (r->header.dwType != RIM_TYPEMOUSE) return n; auto& m = r->data.mouse;
	if ((m.usFlags & MOUSE_MOVE_ABSOLUTE) || (!m.lLastX && !m.lLastY)) return n; padLast = !r->header.hDevice; if (padLast) padMoves++; else mouseMoves++; return n;
}
typedef void(*LookMove_t)(void*, int32_t*, void*); static LookMove_t nextLook;                         // the movement is two whole numbers at 0x28 in the message; they're put back afterwards, so nothing else sees the change
static void LookMove(void* self, int32_t* e, void* data) { if (!padLast || padSpeed == 100) return nextLook(self, e, data); int32_t x = e[10], y = e[11]; e[10] = Faster(x, 0); e[11] = Faster(y, 1); nextLook(self, e, data); e[10] = x; e[11] = y; }
static bool LookSpeed(uint8_t* g) {
	static const uint8_t copy[] = { 0x8B, 0x42, 0x28, 0x41, 0x89, 0x40, 0x08, 0x8B, 0x42, 0x2C, 0x41, 0x89, 0x40, 0x0C, 0xC3 }; void** at = (void**)(g + 0x1935150) + 4; DWORD old;
	if (*at != g + 0x7B37B0 || memcmp(g + 0x7B37B0, copy, sizeof copy) || !VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false; nextLook = (LookMove_t)*at; *at = (void*)LookMove; VirtualProtect(at, 8, old, &old); return true;
}
static bool TouchpadSpeed() {                                                                        // DirectInput keeps the address of GetRawInputData among its data; it's found by its value
	static bool done; static int tries; if (done) { static bool told[2]; if (!told[0] && padMoves) { told[0] = true; Say("laptop touchpad: moving, at %ld%%", (long)padSpeed); } if (!told[1] && mouseMoves) { told[1] = true; Say("mouse: moving, left as it is"); } return true; } if (tries > 600) return false;
	auto b = (uint8_t*)GetModuleHandleW(L"dinput8.dll"); realRaw = (RawData_t)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetRawInputData"); void** at = nullptr; int n = 0;
	if (b && realRaw) { auto nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); auto s = IMAGE_FIRST_SECTION(nt); for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if ((s[i].Characteristics & IMAGE_SCN_MEM_WRITE) && !(s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)) for (uint8_t *p = b + s[i].VirtualAddress, *e = p + s[i].Misc.VirtualSize; p + 8 <= e; p += 8) if (*(void**)p == (void*)realRaw) { at = (void**)p; n++; } }
	if (n == 1) { InterlockedExchangePointer(at, (void*)RawData); done = true; Say("laptop touchpad: ready, %ld%%", (long)padSpeed); } else if (++tries > 600) Say("laptop touchpad: OFF, DirectInput isn't as expected (%d)", n); return done;
}
// Keeps the laptop's touchpad working while keys are pressed. A small program of its own does it, so the player's setting also comes back if the game crashes. See touchpad.cpp.
static void TouchpadHelper() {
	wchar_t exe[MAX_PATH], line[900]; wcscpy(exe, settings); wcscpy(wcsrchr(exe, L'\\') + 1, L"TouchpadSensitivity helper.exe"); swprintf(line, 900, L"\"%ls\" %lu \"%ls\"", exe, GetCurrentProcessId(), settings); STARTUPINFOW s = { sizeof s }; PROCESS_INFORMATION p;
	if (!CreateProcessW(exe, line, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p)) { Say("touchpad while pressing keys: OFF, its program didn't start (%lu)", GetLastError()); return; }
	DWORD r = WaitForSingleObject(p.hProcess, 300) == WAIT_OBJECT_0 && GetExitCodeProcess(p.hProcess, &r) ? r : 0; Say(r ? "touchpad while pressing keys: OFF, no touchpad with a sensitivity setting (%lu)" : "touchpad while pressing keys: ready", r); CloseHandle(p.hThread); CloseHandle(p.hProcess);
}
#ifndef TEST
static DWORD WINAPI Watch(void*) { TouchpadHelper(); for (;;) { ReadChoice(); TouchpadSpeed(); Sleep(500); } }
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; wchar_t p[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p) == S_OK) { wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\TouchpadSensitivity.log"); out = _wfopen(p, L"w"); }
	GetModuleFileNameW(nullptr, settings, MAX_PATH - 60); wcscpy(wcsrchr(settings, L'\\') + 1, L"Data\\SKSE\\Plugins\\TouchpadSensitivity.txt"); Say("Touchpad Sensitivity 1.0.0"); ReadChoice();
	Say("touchpad speed for the camera: %s", LookSpeed((uint8_t*)GetModuleHandleW(nullptr)) ? "ready" : "OFF, the game's code isn't as expected"); CloseHandle(CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr)); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
#endif
