// Smooth Lens Flare 1.0.0 for Skyrim SE 1.7.104 (SKSE). The game draws the sun's flare at almost full strength until the sun leaves the
// screen, then drops it in a single frame. This fades the flare out as the sun gets close to the edge. Nothing else about it changes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>

struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 1, "SmoothLensFlare", "", "", 0, 0, { kRuntime17, 0 }, 0 };


// where things are in 1.7.104: the flare code asks where the sun is on screen (0-1), right after setting the flare's strength
constexpr uint32_t kCall = 0x152F97C, kToScreen = 0xEF0FB0, kStrength = 0x20D6DA0;
constexpr float kSides = 0.20f, kTopBottom = 0.12f;       // share of the screen, from the edge in, over which the flare fades

static FILE* logFile; static float* strength;
static void Log(const char* f, ...) {
	if (!logFile) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(logFile, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
	va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a); fputc('\n', logFile); fflush(logFile);
}

typedef bool (*ToScreen_t)(void* camera, const float* point, float* x, float* y, float* z, float tolerance); static ToScreen_t toScreen;
static float Ease(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static float Edge(float x, float y) { float sx = x < 0.5f ? x : 1 - x, sy = y < 0.5f ? y : 1 - y; return Ease(sx / kSides) * Ease(sy / kTopBottom); }
static bool ToScreen(void* camera, const float* point, float* x, float* y, float* z, float tolerance) {
	bool seen = toScreen(camera, point, x, y, z, tolerance); if (seen) *strength *= Edge(*x, *y);          // flares on other lights set their own strength after this
	return seen;
}
static bool Put(void* where, const void* what, size_t n) { DWORD old; if (!VirtualProtect(where, n, PAGE_EXECUTE_READWRITE, &old)) return false; memcpy(where, what, n); VirtualProtect(where, n, old, &old); FlushInstructionCache(GetCurrentProcess(), where, n); return true; }
static uint8_t* Near(uint8_t* site) {            // a page close enough for a short call
	SYSTEM_INFO si; GetSystemInfo(&si); uintptr_t g = si.dwAllocationGranularity, c = (uintptr_t)site & ~(g - 1);
	for (uintptr_t d = g; d < 0x70000000; d += g) for (int s = 0; s < 2; s++) { uintptr_t p = s ? c + d : c - d; if (void* m = VirtualAlloc((void*)p, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) return (uint8_t*)m; }
	return nullptr;
}
static bool Hook(uint8_t* base) {
	uint8_t* s = base + kCall; static const uint8_t after[] = { 0x84, 0xC0, 0x0F, 0x84 }; uint8_t* target = base + kToScreen; int32_t rel; memcpy(&rel, s + 1, 4); if (*s != 0xE8 || s + 5 + rel != target || memcmp(s + 5, after, 4)) return false;
	static const uint8_t set[] = { 0xF3, 0x0F, 0x11, 0x05 }; uint8_t* w = base + 0x152F892; memcpy(&rel, w + 4, 4); if (memcmp(w, set, 4) || w + 8 + rel != base + kStrength) return false;      // strength is written fresh each time
	uint8_t* stub = Near(s); if (!stub) return false; uint8_t j[14] = { 0xFF, 0x25 }; void* to = (void*)ToScreen; memcpy(j + 6, &to, 8); memcpy(stub, j, 14); DWORD old; VirtualProtect(stub, 4096, PAGE_EXECUTE_READ, &old);
	toScreen = (ToScreen_t)target; strength = (float*)(base + kStrength); uint8_t c[5] = { 0xE8 }; rel = (int32_t)(stub - (s + 5)); memcpy(c + 1, &rel, 4); return Put(s, c, 5);
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false;
	wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p); wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\SmoothLensFlare.log"); logFile = _wfopen(p, L"w"); Log("Smooth Lens Flare 1.0.0");
	bool ok = Hook((uint8_t*)GetModuleHandleW(nullptr)); Log(ok ? "ready" : "OFF, the game's code isn't as expected"); return ok;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
