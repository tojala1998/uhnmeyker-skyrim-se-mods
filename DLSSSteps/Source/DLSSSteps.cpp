// DLSS Steps - SKSE plugin for Community Shaders 2.1.5 with its Upscaling add-on
// Adds two steps between DLAA and Quality to Community Shaders' own menu (End > Upscaling > Upscale Preset): 77% and 88% of the screen's width and height.
// To Community Shaders and DLSS both steps are "Quality" with a larger picture, so nothing it saves is ever out of the ordinary, and without this plugin they're plain Quality.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cwchar>
struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); };
struct Messaging { uint32_t version; bool (*RegisterListener)(uint32_t, const char*, void*); };
struct Message { const char* sender; uint32_t type; };
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 0x01000000, "DLSS Steps", "", "", 0, 0, { kRuntime17, 0 }, 0 };
static FILE* out; static wchar_t settings[MAX_PATH];
static void Say(const char* f, ...) { static int n; if (!out || ++n > 300) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(out, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond); va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); fputc('\n', out); fflush(out); }

static int size[3] = { 0, 77, 88 }, step;                                                             // step 0 = plain Quality, 1 and 2 = ours
static volatile float* ratio;                                                                         // screen size divided by picture size, read by Community Shaders every frame while the mode is Quality
static void Use(int s) { step = s; if (ratio) *ratio = s ? 100.0f / size[s] : 1.5f; }
static void Read() {
	FILE* f = *settings ? _wfopen(settings, L"r") : nullptr; if (!f) return; char l[200]; int n;
	while (fgets(l, sizeof l, f)) { if (sscanf(l, "lower step = %d", &n) == 1 && n > 67 && n < 100) size[1] = n; else if (sscanf(l, "upper step = %d", &n) == 1 && n > 67 && n < 100) size[2] = n; else if (sscanf(l, "in use = %d", &n) == 1 && n >= 0 && n < 3) step = n; }
	fclose(f);
}
static void Write() {
	FILE* f = *settings ? _wfopen(settings, L"w") : nullptr; if (!f) return;
	fprintf(f, "; DLSS Steps. Choose a step in the game: End > Upscaling > Upscale Preset.\n; The size of the two extra steps, in percent of the screen's width and height (68 to 99). Needs a restart.\nlower step = %d\nupper step = %d\n; Set by the menu: 0 = plain Quality, 1 = lower step, 2 = upper step\nin use = %d\n", size[1], size[2], step); fclose(f);
}
// Community Shaders' slider goes 0 DLAA, 1 Quality, 2 Balanced, 3 Performance, 4 Ultra Performance. The one shown goes 0 DLAA, 1 upper, 2 lower, 3 Quality, 4, 5, 6.
typedef bool (*Slider_t)(const char*, int*, int, int, const char*, int); static Slider_t realSlider;
static bool Slider(const char* label, int* mode, int lo, int hi, const char* text, int flags) {
	if (lo != 0 || hi != 4 || *mode < 0 || *mode > 4) return realSlider(label, mode, lo, hi, text, flags);
	int at = *mode == 0 ? 0 : *mode == 1 ? 3 - step : *mode + 2, was = at; char own[120]; const char* scale = strstr(text, " ( ");
	if (*mode == 1 && step) { snprintf(own, sizeof own, "Ultra Quality%s%s", step == 2 ? "+" : "", scale ? scale : ""); text = own; }
	bool r = realSlider(label, &at, 0, 6, text, flags); if (at == was || at < 0 || at > 6) return r;
	*mode = at == 0 ? 0 : at <= 3 ? 1 : at - 2; Use(at == 1 ? 2 : at == 2 ? 1 : 0); Write(); static const char* name[] = { "DLAA", "upper step", "lower step", "Quality", "Balanced", "Performance", "Ultra Performance" }; Say("chosen: %s", name[at]); return r;
}
// Only this exact build of Community Shaders is touched, and only if both places hold exactly what's expected.
constexpr uint32_t kStamp = 0x6B301983, kRatio = 0x3D5E80, kCall = 0xE194F4, kSlider = 0x466ED0;
static uint8_t* Near(uint8_t* m) {                                                                    // a little memory within reach of Community Shaders' code
	SYSTEM_INFO s; GetSystemInfo(&s); uintptr_t g = s.dwAllocationGranularity, a = (uintptr_t)m & ~(g - 1);
	for (uintptr_t d = g; d < 0x70000000; d += g) if (a > d) if (auto p = (uint8_t*)VirtualAlloc((void*)(a - d), 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)) return p;
	return nullptr;
}
static bool Put(uint8_t* at, int32_t v) { DWORD old; if (!VirtualProtect(at, 4, PAGE_EXECUTE_READWRITE, &old)) return false; memcpy(at, &v, 4); VirtualProtect(at, 4, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 4); return true; }
static const char* Attach(uint8_t* m) {
	static const uint8_t code[] = { 0x85, 0xC9, 0x74, 0x3C, 0x83, 0xE9, 0x01, 0x74, 0x2E, 0x83, 0xE9, 0x01, 0x74, 0x20, 0x83, 0xE9, 0x01, 0x74, 0x12, 0x83, 0xF9, 0x01, 0x74, 0x04, 0x0F, 0x57, 0xC0, 0xC3 };
	if (!m) return "Community Shaders isn't loaded"; auto nt = (IMAGE_NT_HEADERS*)(m + ((IMAGE_DOS_HEADER*)m)->e_lfanew); if (nt->FileHeader.TimeDateStamp != kStamp) return "this is another version of Community Shaders";
	uint8_t *load = m + kRatio + 0x37, *call = m + kCall; int32_t to, slider; memcpy(&to, load + 4, 4); memcpy(&slider, call + 1, 4); static const uint8_t movss[] = { 0xF3, 0x0F, 0x10, 0x05 }; float was;
	if (memcmp(m + kRatio, code, sizeof code) || memcmp(load, movss, 4) || load[8] != 0xC3 || *call != 0xE8 || call + 5 + slider != m + kSlider) return "Community Shaders' code isn't as expected"; memcpy(&was, load + 8 + to, 4); if (was != 1.5f) return "Quality isn't the size expected";
	uint8_t* p = Near(m); if (!p) return "no memory within reach"; ratio = (float*)p; Use(step); uint8_t jump[14] = { 0xFF, 0x25 }; void* t = (void*)&Slider; memcpy(jump + 6, &t, 8); memcpy(p + 16, jump, 14); realSlider = (Slider_t)(m + kSlider);
	if (!Put(call + 1, (int32_t)(p + 16 - (call + 5)))) return "the menu couldn't be changed"; if (!Put(load + 4, (int32_t)(p - (load + 8)))) { Put(call + 1, slider); return "the size couldn't be changed"; } return nullptr;
}
#ifndef TEST
static bool Start(bool last) {
	static bool done; if (done) return true; auto m = (uint8_t*)GetModuleHandleW(L"CommunityShaders.dll"); if (!m && !last) return false; done = true;
	const char* wrong = Attach(m); if (wrong) Say("OFF: %s", wrong); else Say("ready: %d%% and %d%%, in use: %s", size[1], size[2], step == 2 ? "upper step" : step == 1 ? "lower step" : "none"); return true;
}
static void OnMessage(Message* m) { if (m->type <= 1) Start(m->type == 1); }                          // 0 = every plugin is loaded, 1 = and has had its turn
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; wchar_t p[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p) == S_OK && wcslen(p) < 180) { wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\DLSSSteps.log"); out = _wfopen(p, L"w"); }
	GetModuleFileNameW(nullptr, settings, MAX_PATH - 60); wcscpy(wcsrchr(settings, L'\\') + 1, L"Data\\SKSE\\Plugins\\DLSSSteps.txt"); Say("DLSS Steps 1.0.0"); Read(); if (Start(false)) return true;
	auto g = (Messaging*)skse->QueryInterface(5); if (!g || !g->RegisterListener(skse->GetPluginHandle(), "SKSE", (void*)&OnMessage)) Say("OFF: SKSE's messages aren't available"); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
#endif
