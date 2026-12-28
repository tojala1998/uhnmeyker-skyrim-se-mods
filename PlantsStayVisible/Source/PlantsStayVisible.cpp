// Plants Stay Visible - SKSE plugin for Skyrim Special Edition 1.7.104
// The game draws grass and small plants in clumps and skips a clump when the box around it is off screen. That box is made from the
// points where the plants touch the ground, so it has no height, and a tall plant disappears while it's still in view as soon as its
// base leaves the screen. This gives every box room for the plants' height and width. Nothing goes into the save.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 1, "PlantsStayVisible", "", "", 0, 0, { kRuntime17, 0 }, 0 };

constexpr float kHeight = 400.f, kSide = 200.f;      // game units: room above the ground, and extra room to each side
// Both functions that make a box end by storing its size: half width [rdi+2C], half depth [rdi+30], half height [rdi+34]; the middle is at [rdi+1C].
// The last store is swapped for a call of the same length to the code below, which does that store and then enlarges the box.
struct Site { uint32_t rva; uint8_t before[22], after[5]; };
static const Site sites[2] = {
	{ 0xFE2E77, { 0xF3,0x44,0x0F,0x11,0x47,0x24, 0xF3,0x0F,0x11,0x7F,0x2C, 0xF3,0x44,0x0F,0x11,0x57,0x30, 0xF3,0x0F,0x11,0x77,0x34 }, { 0x89,0x5F,0x48,0x44,0x89 } },
	{ 0xFE350E, { 0xF3,0x44,0x0F,0x11,0x47,0x24, 0xF3,0x0F,0x11,0x7F,0x2C, 0xF3,0x44,0x0F,0x11,0x5F,0x30, 0xF3,0x0F,0x11,0x77,0x34 }, { 0x89,0x5F,0x48,0x44,0x89 } } };
static const uint8_t stub[] = {
	0xF3,0x0F,0x11,0x77,0x34,                         // movss [rdi+34],xmm6      the store that was replaced
	0xF3,0x0F,0x10,0x05,0x53,0x00,0x00,0x00,          // movss xmm0,[half height]
	0xF3,0x0F,0x10,0x4F,0x24, 0xF3,0x0F,0x58,0xC8, 0xF3,0x0F,0x11,0x4F,0x24,      // middle z += half height
	0xF3,0x0F,0x58,0x47,0x34, 0xF3,0x0F,0x11,0x47,0x34,                           // half z += half height
	0xF3,0x0F,0x10,0x05,0x37,0x00,0x00,0x00,          // movss xmm0,[side]
	0xF3,0x0F,0x10,0x4F,0x2C, 0xF3,0x0F,0x58,0xC8, 0xF3,0x0F,0x11,0x4F,0x2C,      // half x += side
	0xF3,0x0F,0x58,0x47,0x30, 0xF3,0x0F,0x11,0x47,0x30, 0xC3 };                   // half y += side, return
static bool Matches(const uint8_t* base, const Site& s) { return !memcmp(base + s.rva, s.before, 22) && !memcmp(base + s.rva + 22, s.after, 5); }
static uint8_t* MakeStub(uint8_t* near_) {           // within reach of a 32-bit call
	SYSTEM_INFO si; GetSystemInfo(&si); uint64_t step = si.dwAllocationGranularity, at = (uint64_t)near_ & ~(step - 1);
	for (uint64_t d = step; d < 0x70000000; d += step) for (int up = 0; up < 2; up++) {
		if (!up && d > at) continue; uint8_t* p = (uint8_t*)VirtualAlloc((void*)(up ? at + d : at - d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!p) continue;
		memset(p, 0xCC, 4096); memcpy(p, stub, sizeof stub); float half = kHeight / 2, side = kSide; memcpy(p + 0x60, &half, 4); memcpy(p + 0x64, &side, 4);      // where the two loads above look (13 + 53h and 45 + 37h)
		DWORD old; if (!VirtualProtect(p, 4096, PAGE_EXECUTE_READ, &old)) return nullptr; FlushInstructionCache(GetCurrentProcess(), p, 4096); return p;
	}
	return nullptr;
}
static bool Patch(uint8_t* base, uint8_t* code) {
	for (const Site& s : sites) {
		uint8_t* at = base + s.rva + 17; int64_t far_ = code - (at + 5); if (far_ != (int32_t)far_) return false; uint8_t b[5] = { 0xE8 }; int32_t rel = (int32_t)far_; memcpy(b + 1, &rel, 4);
		DWORD old; if (!VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old)) return false; memcpy(at, b, 5); VirtualProtect(at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 5);
	}
	return true;
}

static void Log(const char* text) {
	wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p); wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\PlantsStayVisible.log");
	if (FILE* f = _wfopen(p, L"w")) { fprintf(f, "Plants Stay Visible 1.0.0\n%s\n", text); fclose(f); }
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; uint8_t* base = (uint8_t*)GetModuleHandleW(nullptr); auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
	if (nt->OptionalHeader.SizeOfImage < 0x1000000 || !Matches(base, sites[0]) || !Matches(base, sites[1])) { Log("the game's code isn't what was expected, nothing changed"); return false; }
	uint8_t* code = MakeStub(base); if (!code || !Patch(base, code)) { Log("couldn't connect to the game"); return false; }
	Log("ready"); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
