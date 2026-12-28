// Movement Tweaks - SKSE plugin for Skyrim Special Edition 1.7.104
// 1. Three walk speeds for the player. The game keeps a walk and a run speed for every stance; this moves only the player's walk some of the
//    way toward the run, so blocking, sneaking and carrying too much keep their own limits. People and creatures are left alone.
// 2. The run key and Always Run (Caps Lock) can't get stuck or be flipped by typing. The game swaps run and walk on every press and release,
//    so a missed release left them swapped. Now a release is noticed even in another window, and presses in the console and menus are ignored.
// 3. No FOV change while sprinting in third person. The sprint animation moves a camera bone whose third number is added to the FOV; it's left
//    out from the start of a sprint until it has eased back. First person has its own code and isn't touched.
// 4. A faster sprint for the player only, 130% by default. The game keeps the player's current speeds with the movement controller; the forward one
//    is raised there while the game itself uses its sprint speeds, and eased in and out. The sprint animation is played at the matching pace.
// 5. Less camera bobbing in a third-person sprint. The sprint animation has a camera track that the game mixes into the view; only a share of it
//    is let through while sprinting and until it has faded out. Other animated cameras stay as they are.
// 6. The sprint button. Held or pressed once, chosen separately for keyboard/mouse and controller. Pressed once, it lasts until you stop, press it again or
//    pull the stick back: the game does that itself, but True Directional Movement turns you around and hides the pull, so the stick is read here.
//    This replaces the script of the mod Hold to Sprint, which couldn't tell a controller from a keyboard.
// 7. A tap of Toggle POV in third person always switches the view. The game ignores the tap when the camera moved meanwhile (hold and move is its zoom),
//    which a click of the right stick easily does.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cmath>

struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 1, "MovementTweaks", "", "", 0, 0, { kRuntime17, 0 }, 0 };

// where things are in 1.7.104
constexpr uint32_t kSpeeds = 0x6AE3E0, kCallA = 0x6AE3AF, kCallB = 0x6AE706, kRunTable = 0x1935458, kRunKey = 0x7B3930, kToggleTable = 0x1935418, kToggleKey = 0x7B3C60;
constexpr uint32_t kFov = 0x8FD790, kPlayerUpdate = 0x19296C0 + 8 * 0xAD, kClipUpdate = 0x19E3418 + 8 * 5, kThirdPerson = 0x18ECC20, kThirdPersonUpdate = 0x8FD590, kFrameTime = 0x3275608;
constexpr uint32_t kIdUI = 400327, kIdPlayer = 403521;

template <class T> static T& At(void* p, size_t o) { return *(T*)((uint8_t*)p + o); }
static FILE* logFile; static CRITICAL_SECTION lock; static void **player, **ui; static wchar_t settingsPath[MAX_PATH];
static int walk = 1; static float share[4] = { 0, 0, 0.15f, 0.75f }; static volatile float wanted = 0;       // how far the walk moves toward the run
static void Log(const char* f, ...) {
	if (!logFile) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(logFile, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
	va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a); fputc('\n', logFile); fflush(logFile);
}

// ---------------------------------------------------------------- walk speed
typedef bool (*Speeds_t)(void* actor, void* movement, void* out); static Speeds_t nextSpeeds[2];      // the two places that ask for the speeds; another mod may have changed one of them, so each keeps its own next
template <int N> static bool Speeds(void* actor, void* movement, void* out) {
	bool ok = nextSpeeds[N](actor, movement, out); float w = wanted;
	if (ok && w > 0 && player && actor == *player) for (int i = 0; i < 4; i++) {        // left, right, forward, back: walk then run
		float& slow = At<float>(out, 8 + 8 * i); float fast = At<float>(out, 12 + 8 * i); if (slow > 0 && fast > slow) slow += w * (fast - slow);
	}
	return ok;
}

// ---------------------------------------------------------------- sprint speed
static volatile float sprintGain = 1.3f, easeIn = 0.5f, easeOut = 0.4f, pace = 1;             // pace: how fast sprint animations play right now
struct Sprint {
	bool on = false, moving = false; float base[2] = {}, put[2] = {}, sprintBase = 500, last = 0, from = 0, t = 1, length = 1;
	// now: the stored forward walk and run speeds. Whatever isn't what we put there last is a fresh value from the game.
	void Step(float* now, bool sprinting, float dt, float gain) {
		for (int i = 0; i < 2; i++) if (now[i] != put[i] || !moving) base[i] = now[i];
		if (!moving && !(sprinting && gain > 1.001f)) { last = base[1]; pace = 1; on = false; return; }
		if (sprinting) sprintBase = base[1] > 1 ? base[1] : 500; float target = sprinting ? base[1] * gain : base[1];
		if (sprinting != on) { on = sprinting; t = 0; length = on ? easeIn : easeOut; float start = last; if (on && start < 0.7f * sprintBase) start = 0.7f * sprintBase; if (on && start > target) start = target; from = start - target; }
		t += dt / (length > 0.01f ? length : 0.01f); if (t > 1) t = 1; float left = 1 - t * t * (3 - 2 * t), total = target + from * left; if (total < 0) total = 0;
		moving = on || t < 1; last = total; float p = total / sprintBase; pace = !moving ? 1 : p < 0.7f ? 0.7f : p > gain ? gain : p;
		float add = moving ? total - base[1] : 0; for (int i = 0; i < 2; i++) { put[i] = base[i] + add; if (put[i] < 0) put[i] = 0; now[i] = put[i]; }
	}
};
static void SprintLetGo(); static Sprint sprint; typedef void (*Update_t)(void* self, float dt); static Update_t nextUpdate; static bool sawSprint, sawClip;
static void Update(void* self, float dt) {
	nextUpdate(self, dt); if (!player || self != *player || !(dt > 0) || dt > 1) return; SprintLetGo();
	void* c = At<void*>(self, 0xF8); void* d = c ? At<void*>(c, 0x10) : nullptr; static void* was; if (d != was) { was = d; sprint = Sprint(); pace = 1; } if (!d) return;
	const char* name = At<const char*>(d, 0xF0); bool sprinting = name && !_stricmp(name, "NPCSprinting"); float* now = &At<float>(d, 0x108); float before = now[1];
	sprint.Step(now, sprinting, dt, sprintGain); if (sprinting && !sawSprint) { sawSprint = true; Log("first sprint: the game's speed %.0f, going to %.0f", before, before * sprintGain); }
}
static bool SprintClip(const char* n) {
	auto has = [n](const char* w) { size_t k = strlen(w); for (const char* p = n; *p; p++) if (!_strnicmp(p, w, k)) return true; return false; };
	return (has("sprint") && !has("attack") && !has("horse")) || has("1stP_Run") || has("RunArm");
}
typedef void (*Clip_t)(void* clip, void* context, float dt); static Clip_t nextClip;
static void Clip(void* clip, void* context, float dt) {
	float p = pace;
	if (p != 1 && context && player && *player) if (void* who = At<void*>(context, 0)) {
		const char* n = (const char*)(At<uintptr_t>(clip, 0x48) & ~(uintptr_t)1);                // the lowest bit is a flag
		if (n && SprintClip(n)) for (size_t o = 0xA0; o < 0x190; o += 8) if (At<void*>(who, o) == *player) {            // the graph around this character names its owner
			dt *= p; if (!sawClip) { sawClip = true; Log("first sprint animation: %s (owner at 0x%zx)", n, o + 0xC0); } break;
		}
	}
	nextClip(clip, context, dt);
}

// ---------------------------------------------------------------- third-person sprint FOV
static bool steady = true, leaving;
static float Fov(float change) {
	bool sprinting = player && *player && (At<uint32_t>(*player, 0xC8) & 0x100); if (sprinting) leaving = true; else if (change > -0.05f && change < 0.05f) leaving = false;
	return steady && leaving ? 0.f : change;
}

// ---------------------------------------------------------------- third-person sprint bobbing
typedef void (*Third_t)(void* self, void* next); static volatile float bobbing = 0.35f; static float* frameTime; static Third_t nextThird; static bool sawBob;
struct Bob {
	bool ours = false; float share = 1, away = 0;
	// the share of the camera track to let through this frame. fresh: nothing was showing yet; fading: the game is blending it out
	float Step(bool fresh, bool fading, bool sprinting, float dt, float keep) {
		if (sprinting) { ours = true; away = 0; } else if (ours) { if (!fading) away += dt; if (fresh || away > 0.3f) ours = false; }        // the sprint can end a little before its camera does
		float target = ours ? keep : 1, step = dt / 0.3f;
		if (fresh) share = target; else if (share < target) { share += step; if (share > target) share = target; } else { share -= step; if (share < target) share = target; }
		return share;
	}
};
static Bob bob;
static void ThirdPerson(void* self, void* next) {
	float &mix = At<float>(self, 0xCC), &speed = At<float>(self, 0xD0), dt = *frameTime; if (!player || !*player || !(dt >= 0) || dt > 1) { nextThird(self, next); return; }
	bool sprinting = (At<uint32_t>(*player, 0xC8) & 0x100) != 0; float s = bob.Step(mix <= 0, speed < 0, sprinting, dt, bobbing); if (s >= 1) { nextThird(self, next); return; }
	float was = speed, full = mix + 2 * was * dt; full = full < 0 ? 0 : full > 1 ? 1 : full;                                      // the game's own step for this frame, then only a share of it is shown
	mix = full * s; speed = 0; nextThird(self, next); if (speed == 0) { mix = full; speed = was; }
	if (!sawBob && full > 0.9f) { sawBob = true; Log("first sprint camera: showing %.0f%% of its movement", 100 * s); }
}

// ---------------------------------------------------------------- run key
typedef void (*Key_t)(void* self, void* event, void* data); static Key_t nextRun, nextToggle;
static bool held; static uint32_t heldDevice, heldKey; static void* heldData; static int missed;
static bool Paused() { return ui && *ui && At<uint32_t>(*ui, 0x160) > 0; }                 // the console, menus, naming something
static void RunKey(void* self, void* e, void* data) {
	float value = At<float>(e, 0x28), time = At<float>(e, 0x2C); EnterCriticalSection(&lock);
	if (value != 0 && time == 0) { if (!held && !Paused()) { held = true; missed = 0; heldDevice = At<uint32_t>(e, 8); heldKey = At<uint32_t>(e, 0x20); heldData = data; nextRun(self, e, data); } }
	else if (value == 0 && held) { held = false; At<uint8_t>(heldData, 0x25) ^= 1; }
	LeaveCriticalSection(&lock);
}
static void ToggleKey(void* self, void* e, void* data) { if (!Paused()) nextToggle(self, e, data); }
static bool IsDown(uint32_t device, uint32_t key) {                                         // asks Windows, so it also works in another window
	int vk = 0; static const int mouse[] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2 };
	if (device == 0) vk = MapVirtualKeyW(key & 0x80 ? 0xE000 | (key & 0x7F) : key, MAPVK_VSC_TO_VK_EX); else if (device == 1 && key < 5) vk = mouse[key];
	return !vk || (GetAsyncKeyState(vk) & 0x8000);                                          // unknown keys and controllers are left to the game
}
static void CheckHeld() {                                                                    // called every 50 ms
	EnterCriticalSection(&lock);
	if (held) { missed = IsDown(heldDevice, heldKey) ? 0 : missed + 1; if (missed >= 4) { held = false; At<uint8_t>(heldData, 0x25) ^= 1; Log("the run key was let go while the game wasn't looking, put back"); } }
	LeaveCriticalSection(&lock);
}

// ---------------------------------------------------------------- sprint button
constexpr uint32_t kSprintTable = 0x1935208, kSprintKey = 0x7B3B40, kMoveTable = 0x19351C8, kMoveStick = 0x7B38C0, kViewTable = 0x18ECC90, kViewKey = 0x8FDD20, kEvents = 0x32048D0;
static volatile bool holdKeys = true, holdPad = false; static Key_t nextSprintKey, nextStick, nextView;
static bool sprintHeld, forwardSeen, sawPull, sawTap, sawEase, reached; static volatile float sprintLimit = 0.6f; static ULONGLONG sprintSince; static uint32_t sprintDevice, sprintKey; static int sprintMissed;
static uint8_t& Wants() { return At<uint8_t>(*player, 0xBED); }                             // bit 0: the player wants to sprint; the game clears it when you stop
static void SprintKey(void* self, void* e, void* data) {
	if (!player || !*player) { nextSprintKey(self, e, data); return; } float value = At<float>(e, 0x28), time = At<float>(e, 0x2C); uint32_t device = At<uint32_t>(e, 8); bool hold = device == 2 ? holdPad : holdKeys;
	if (value != 0 && time == 0) { forwardSeen = reached = false; sprintSince = GetTickCount64(); sprintHeld = hold; sprintDevice = device; sprintKey = At<uint32_t>(e, 0x20); sprintMissed = 0; if (hold && (Wants() & 1)) return; }       // held: a press never ends a sprint
	else if (value == 0 && sprintHeld && device == sprintDevice) { sprintHeld = false; Wants() &= ~1; }
	nextSprintKey(self, e, data);
}
static void SprintLetGo() {                                                                  // every frame of play: a release that a menu or another window swallowed
	if (!sprintHeld) return; sprintMissed = IsDown(sprintDevice, sprintKey) ? 0 : sprintMissed + 1; if (sprintMissed >= 3) { sprintHeld = false; Wants() &= ~1; }
}
static void Stick(void* self, void* e, void* data) {
	if (player && *player && !sprintHeld) {
		float y = At<float>(e, 0x2C); if (!(Wants() & 1)) forwardSeen = false; else if (y > -0.1f) forwardSeen = true;        // a sprint started toward the camera goes on until the stick has been forward once
		else if (y < -0.35f && forwardSeen) { forwardSeen = false; Wants() &= ~1; if (!sawPull) { sawPull = true; Log("first sprint ended by pulling the stick back"); } }
	}
	nextStick(self, e, data); if (!player || !*player || !(Wants() & 1)) { reached = false; return; }
	float &x = At<float>(data, 0), &y = At<float>(data, 4), n = sqrtf(x * x + y * y); if (!(n > 0)) return;       // a sprint has one speed: the game would slow it with the stick and keep the animation, down to running on the spot
	if (!sprintHeld) {                                                                          // eased below the limit: the sprint ends and the stick sets the speed again. Clicking L3 nudges the stick, so not in the first moment, nor before it has been past the limit
		if (n >= sprintLimit + 0.03f) { if (GetTickCount64() - sprintSince > 300) reached = true; } else if (reached && n < sprintLimit) { reached = false; Wants() &= ~1; if (!sawPull) { sawPull = true; Log("first sprint ended by easing the stick to %.0f%%", 100 * n); } return; }
	}
	if (n >= 1) return;
	if (n < 0.9f && !sawEase) { sawEase = true; Log("first sprint kept at full speed with the stick at %.0f%%", 100 * n); } x /= n; y /= n;
}

// ---------------------------------------------------------------- Toggle POV in third person
static void** events;
static void View(void* self, void* e, void* data) {
	static float zoom; float value = At<float>(e, 0x28), time = At<float>(e, 0x2C); void* list = events ? *events : nullptr; void** name = ((void** (*)(void*))(*(void***)e)[2])(e);
	if (!list || !name || *name != At<void*>(list, 0x70)) { nextView(self, e, data); return; }
	if (value != 0 && time == 0) zoom = At<float>(self, 0x54);
	bool moved = value == 0 && time < 0.35f && At<uint8_t>(self, 0xC2) && At<float>(self, 0x6C) != 0; uint8_t was = At<uint8_t>(self, 0xBD); if (moved) At<float>(self, 0x6C) = 0;
	nextView(self, e, data); if (moved && !was && At<uint8_t>(self, 0xBD)) { At<float>(self, 0x64) = zoom; if (!sawTap) { sawTap = true; Log("first Toggle POV tap that the moving camera would have cancelled"); } }        // comes back at the distance from before the tap
}

// ---------------------------------------------------------------- settings
static void ReadSettings() {
	FILE* f = _wfopen(settingsPath, L"rb"); if (!f) { Log("no settings file, usual walk"); return; } char b[256];
	while (fgets(b, sizeof b, f)) {
		float x; int n; if (b[0] == ';') continue; if (sscanf(b, "steady sprint = %d", &n) == 1) steady = n != 0; if (sscanf(b, "hold to sprint keyboard = %d", &n) == 1) holdKeys = n != 0; if (sscanf(b, "hold to sprint controller = %d", &n) == 1) holdPad = n != 0; if (sscanf(b, "sprint stick limit = %d", &n) == 1 && n >= 10 && n <= 95) sprintLimit = n / 100.f; if (sscanf(b, "walk = %d", &n) == 1 && n >= 1 && n <= 3) walk = n;
		else if (sscanf(b, "faster = %f", &x) == 1 && x >= 0 && x <= 1) share[2] = x; else if (sscanf(b, "jog = %f", &x) == 1 && x >= 0 && x <= 1) share[3] = x;
		if (sscanf(b, "sprint speed = %d", &n) == 1 && n >= 100 && n <= 200) sprintGain = n / 100.f; else if (sscanf(b, "sprint camera = %d", &n) == 1 && n >= 0 && n <= 100) bobbing = n / 100.f; else if (sscanf(b, "sprint start = %f", &x) == 1 && x >= 0 && x <= 3) easeIn = x; else if (sscanf(b, "sprint stop = %f", &x) == 1 && x >= 0 && x <= 3) easeOut = x;
	}
	fclose(f); wanted = share[walk]; Log("walk speed %d: %.0f%% of the way to a run; third-person sprint FOV change %s; sprint %.0f%%, eased over %.2f s in and %.2f s out, %.0f%% of its camera movement", walk, 100 * wanted, steady ? "off" : "on", 100 * sprintGain, easeIn, easeOut, 100 * bobbing); Log("sprint button: %s on keyboard and mouse, %s on a controller, ends below %.0f%% of the stick", holdKeys ? "hold" : "press once", holdPad ? "hold" : "press once", 100 * sprintLimit);
}
static DWORD WINAPI Watch(void*) {
	WIN32_FILE_ATTRIBUTE_DATA a; FILETIME used = {}, last = {}; if (GetFileAttributesExW(settingsPath, GetFileExInfoStandard, &a)) used = last = a.ftLastWriteTime;
	for (int i = 0;; i++, Sleep(50)) {
		CheckHeld(); if (i % 3 || !GetFileAttributesExW(settingsPath, GetFileExInfoStandard, &a)) continue; bool same = !CompareFileTime(&a.ftLastWriteTime, &last); last = a.ftLastWriteTime;
		if (same && CompareFileTime(&last, &used)) { used = last; ReadSettings(); }
	}
}

// ---------------------------------------------------------------- start
static uint32_t Address(uint32_t id) {           // Address Library, format 5: 96-byte header, then one 32-bit offset per id
	wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); wchar_t* s = wcsrchr(p, L'\\'); if (!s) return 0; wcscpy(s + 1, L"Data\\SKSE\\Plugins\\versionlib-1-7-104-0.bin");
	FILE* f = _wfopen(p, L"rb"); if (!f) return 0; uint32_t h[24], o = 0; bool ok = fread(h, 4, 24, f) == 24 && h[0] == 5 && h[1] == 1 && h[2] == 7 && h[3] == 104 && h[21] == 8 && h[22] == 0 && id < h[23];
	if (ok) { fseek(f, 96 + 4 * id, SEEK_SET); if (fread(&o, 4, 1, f) != 1) o = 0; } fclose(f); return o;
}
static bool Put(void* where, const void* what, size_t n) { DWORD old; if (!VirtualProtect(where, n, PAGE_EXECUTE_READWRITE, &old)) return false; memcpy(where, what, n); VirtualProtect(where, n, old, &old); FlushInstructionCache(GetCurrentProcess(), where, n); return true; }
static bool PutPointer(void* where, void* what) { DWORD old; if (!VirtualProtect(where, 8, PAGE_READWRITE, &old)) return false; *(void* volatile*)where = what; VirtualProtect(where, 8, old, &old); return true; }
static uint8_t* Near(uint8_t* site) {            // a page close enough for a short call
	SYSTEM_INFO si; GetSystemInfo(&si); uintptr_t g = si.dwAllocationGranularity, c = (uintptr_t)site & ~(g - 1);
	for (uintptr_t d = g; d < 0x70000000; d += g) for (int s = 0; s < 2; s++) { uintptr_t p = s ? c + d : c - d; if (void* m = VirtualAlloc((void*)p, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) return (uint8_t*)m; }
	return nullptr;
}
static bool HookSpeeds(uint8_t* base) {
	uint8_t* sites[] = { base + kCallA, base + kCallB }; void* to[] = { (void*)Speeds<0>, (void*)Speeds<1> }; for (uint8_t* s : sites) if (*s != 0xE8) return false;
	uint8_t* stub = Near(base + kSpeeds); if (!stub) return false; for (int i = 0; i < 2; i++) { uint8_t j[14] = { 0xFF, 0x25 }; memcpy(j + 6, &to[i], 8); memcpy(stub + 16 * i, j, 14); nextSpeeds[i] = (Speeds_t)(sites[i] + 5 + At<int32_t>(sites[i], 1)); }
	DWORD old; VirtualProtect(stub, 4096, PAGE_EXECUTE_READ, &old); if ((uint8_t*)nextSpeeds[0] != base + kSpeeds || (uint8_t*)nextSpeeds[1] != base + kSpeeds) Log("walk speeds: working together with another mod's change");
	for (int i = 0; i < 2; i++) { uint8_t c[5] = { 0xE8 }; int32_t rel = (int32_t)(stub + 16 * i - (sites[i] + 5)); memcpy(c + 1, &rel, 4); if (!Put(sites[i], c, 5)) return false; } return true;
}
static bool HookSprint(uint8_t* base) {
	static const uint8_t get[] = { 0x48,0x8B,0x41,0x10,0x4C,0x8B,0xDA,0x48,0x85,0xC0,0x41,0x0F,0x95,0xC2,0x48,0x85,0xC0,0x74,0x3E,0x48,0x05,0xF8,0x00,0x00,0x00 };       // reads the stored speeds: controller +0x10, then +0xF8
	void **u = (void**)(base + kPlayerUpdate), **c = (void**)(base + kClipUpdate); if (memcmp(base + 0x701290, get, sizeof get) || !*u || !*c) return false;
	nextUpdate = (Update_t)*u; nextClip = (Clip_t)*c; return PutPointer(c, (void*)Clip) && PutPointer(u, (void*)Update);
}
static bool HookFov(uint8_t* base) {
	uint8_t* site = base + kFov; static const uint8_t was[] = { 0xF3,0x0F,0x10,0x40,0x74, 0xF3,0x0F,0x11,0x05,0x8B,0x88,0xB3,0x02, 0xF3,0x0F,0x2C,0xD1 };      // xmm0 = bone z; FOV change = xmm0
	if (memcmp(site, was, sizeof was)) return false; uint8_t* stub = Near(site); if (!stub) return false;
	uint8_t c[] = { 0x48,0x83,0xEC,0x48, 0x0F,0x11,0x4C,0x24,0x20, 0x0F,0x11,0x54,0x24,0x30, 0xF3,0x0F,0x10,0x40,0x74, 0x48,0xB8,0,0,0,0,0,0,0,0, 0xFF,0xD0, 0x0F,0x10,0x4C,0x24,0x20, 0x0F,0x10,0x54,0x24,0x30, 0x48,0x83,0xC4,0x48, 0xC3 };
	void* to = (void*)Fov; memcpy(c + 21, &to, 8); memcpy(stub, c, sizeof c); DWORD old; VirtualProtect(stub, 4096, PAGE_EXECUTE_READ, &old);
	uint8_t call[5] = { 0xE8 }; int32_t rel = (int32_t)(stub - (site + 5)); memcpy(call + 1, &rel, 4); return Put(site, call, 5);
}
static bool HookThird(uint8_t* base) {
	static const uint8_t mixing[] = { 0xF3,0x0F,0x59,0x81,0xD0,0x00,0x00,0x00 }, storing[] = { 0xF3,0x0F,0x11,0x81,0xCC,0x00,0x00,0x00 }; if (memcmp(base + 0x8FEE8E, mixing, 8) || memcmp(base + 0x8FEEC7, storing, 8)) return false;
	void** v = (void**)(base + kThirdPerson); if (!*v) return false; frameTime = (float*)(base + kFrameTime); nextThird = (Third_t)*v; if (*v != base + kThirdPersonUpdate) Log("sprint camera: working together with another mod's change"); return PutPointer(v, (void*)ThirdPerson);
}
static bool HookKeys(uint8_t* base) {
	void **run = (void**)(base + kRunTable) + 6, **toggle = (void**)(base + kToggleTable) + 6; if (*run != base + kRunKey || *toggle != base + kToggleKey) return false;
	nextRun = (Key_t)*run; nextToggle = (Key_t)*toggle; return PutPointer(run, (void*)RunKey) && PutPointer(toggle, (void*)ToggleKey);
}
static bool HookSprintKey(uint8_t* base) {
	static const uint8_t flips[] = { 0x0F,0xB6,0x88,0xED,0x0B,0x00,0x00 }, stick[] = { 0x8B,0x42,0x28,0x41,0x89,0x00,0x8B,0x42,0x2C }; void **k = (void**)(base + kSprintTable) + 6, **m = (void**)(base + kMoveTable) + 4;
	if (*k != base + kSprintKey || memcmp(base + 0x7B3B99, flips, sizeof flips) || !*m || memcmp(base + kMoveStick, stick, sizeof stick)) return false; if (*m != base + kMoveStick) Log("movement stick: working together with another mod's change");
	nextSprintKey = (Key_t)*k; nextStick = (Key_t)*m; return PutPointer(m, (void*)Stick) && PutPointer(k, (void*)SprintKey);
}
static bool HookView(uint8_t* base) {
	static const uint8_t moved[] = { 0x0F,0x2E,0x77,0x6C }; void** v = (void**)(base + kViewTable) + 6; if (!*v || memcmp(base + 0x8FDDCE, moved, sizeof moved)) return false; if (*v != base + kViewKey) Log("Toggle POV: working together with another mod's change");
	events = (void**)(base + kEvents); nextView = (Key_t)*v; return PutPointer(v, (void*)View);
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; InitializeCriticalSection(&lock);
	wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p); wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\MovementTweaks.log"); logFile = _wfopen(p, L"w"); Log("Movement Tweaks 1.3.1");
	uint8_t* base = (uint8_t*)GetModuleHandleW(nullptr); uint32_t a = Address(kIdPlayer), b = Address(kIdUI); if (!a || !b) { Log("Address Library entry not found, not loading"); return false; }
	player = (void**)(base + a); ui = (void**)(base + b); GetModuleFileNameW(nullptr, settingsPath, MAX_PATH); wcscpy(wcsrchr(settingsPath, L'\\') + 1, L"Data\\SKSE\\Plugins\\MovementTweaks.txt"); ReadSettings();
	bool s = HookSpeeds(base), k = HookKeys(base), f = HookFov(base), q = HookSprint(base), c = HookThird(base), b2 = HookSprintKey(base), v = HookView(base); Log("sprint button: %s", b2 ? "ready" : "OFF, the game's code isn't as expected"); Log("Toggle POV: %s", v ? "ready" : "OFF, the game's code isn't as expected"); Log("sprint camera: %s", c ? "ready" : "OFF, the game's code isn't as expected"); Log("sprint speed: %s", q ? "ready" : "OFF, the game's code isn't as expected"); Log("walk speeds: %s", s ? "ready" : "OFF, the game's code isn't as expected"); Log("run key: %s", k ? "ready" : "OFF, the game's code isn't as expected");
	Log("third-person sprint FOV: %s", f ? "ready" : "OFF, the game's code isn't as expected"); if (!s && !k && !f && !q && !c && !b2 && !v) return false; CloseHandle(CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr)); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
