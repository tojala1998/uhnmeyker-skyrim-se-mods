#include "MovementTweaks.cpp"
#include <cstdlib>
static float got; static void fakeClip(void*, void*, float dt) { got = dt; } static void fakeUpdate(void*, float) {}
static float shown[4000]; static int shownN; static float ft = 0.01f;
static void gameThird(void* self, void*) { float& c = At<float>(self, 0xCC); c += 2 * ft * At<float>(self, 0xD0); c = c < 0 ? 0 : c > 1 ? 1 : c; shown[shownN++] = c; }        // the game's own arithmetic
static void Camera() {
	static uint8_t pl[0x400], cam[0x200]; void* me = pl; player = &me; frameTime = &ft; nextThird = gameThird; float &mix = At<float>(cam, 0xCC), &sp = At<float>(cam, 0xD0); auto& fl = At<uint32_t>(pl, 0xC8);
	auto go = [&](const char* w, int n) { int a = shownN; float big = 0; for (int i = 0; i < n; i++) { ThirdPerson(cam, nullptr); float p = shownN > 1 ? shown[shownN - 2] : 0, d = shown[shownN - 1] - p; if (d < 0) d = -d; if (d > big) big = d; } printf("  %-44s %.2f -> %.2f, game's own %.2f, largest step %.3f\n", w, shown[a], shown[shownN - 1], mix, big); };
	puts("camera:"); sp = -1; go("standing", 20); fl = 0x100; mix = 0; sp = 1; go("sprint", 100); fl = 0; go("sprint flag drops first", 10); sp = -1; go("fades out", 80); mix = 0; sp = 1; go("another animated camera", 100); fl = 0x100; go("sprint during it", 60); fl = 0; go("sprint over, other camera stays", 100); bobbing = 0; mix = 0; fl = 0x100; go("0%", 60); bobbing = 1; go("100%", 60); fl = 0; bobbing = 0.35f;
}
int main() { logFile = stdout; Camera(); Sprint s; float v[2] = { 77, 356 }; float biggest = 0, prev = 356; const float dt = 1 / 100.f;
	auto run = [&](const char* w, bool sp, int n, float a, float b) { v[0] = a; v[1] = b; printf("%s:", w); for (int i = 0; i < n; i++) { s.Step(v, sp, dt, 1.5f); float j = v[1] > prev ? v[1] - prev : prev - v[1]; if (j > biggest) biggest = j; prev = v[1]; if (i % 10 == 0 || i == n - 1) printf(" %.0f(%.2f)", v[1], pace); } puts(""); };
	run("run", false, 5, 77, 356); run("sprint", true, 80, 482, 482); run("back to run", false, 60, 77, 356); printf("largest step in one frame %.1f; walk speed back to %.0f\n", biggest, v[0]);
	run("sprint", true, 80, 482, 482); v[0] = v[1] = 500; s.Step(v, true, dt, 1.5f); printf("game refreshes the speed mid-sprint: %.0f (want 750)\n", v[1]); run("cut short", false, 10, 77, 356); run("sprint again", true, 60, 482, 482); run("stop to walk", false, 60, 77, 356);
	Sprint z; float w[2] = { 500, 500 }; for (int i = 0; i < 50; i++) z.Step(w, true, dt, 1.f); printf("at 100%%: %.0f pace %.2f (want 500, 1)\n", w[1], pace);
	// whole path with stand-in objects
	static uint8_t pl[0x400], ctl[0x40], data[0x600], ch[0x200], npc[0x200], clip[0x100]; void* me = pl; player = &me; nextUpdate = fakeUpdate; nextClip = fakeClip; At<void*>(pl, 0xF8) = ctl; At<void*>(ctl, 0x10) = data; At<const char*>(data, 0xF0) = "NPCDefault"; At<float>(data, 0x108) = 77; At<float>(data, 0x10C) = 356;
	Update(pl, dt); At<const char*>(data, 0xF0) = "NPCSprinting"; At<float>(data, 0x108) = At<float>(data, 0x10C) = 500; for (int i = 0; i < 60; i++) Update(pl, dt); At<void*>(ch, 0x150) = pl; void* cm[1] = { ch }; void* cn[1] = { npc }; printf("stored speed %.0f, sideways untouched %.0f\n", At<float>(data, 0x10C), At<float>(data, 0xFC));
	auto play = [&](const char* n, void* c) { alignas(16) static char nm[80]; strcpy(nm, n); At<uintptr_t>(clip, 0x48) = (uintptr_t)nm | 1; got = 0; Clip(clip, c, 0.01f); printf("  %-38s x%.2f\n", n, got / 0.01f); };
	play("Animations\\male\\MT_SprintForward.hkx", cm); play("Animations\\Bow_Sprint.hkx", cm); play("Animations\\Tor_1stP_Run.hkx", cm); play("Animations\\1HM_AttackPower_FwdSprint.hkx", cm); play("Animations\\MT_RunForward.hkx", cm); puts("  someone else:"); play("Animations\\male\\MT_SprintForward.hkx", cn);
	wcscpy(settingsPath, L"MovementTweaks.txt"); ReadSettings();
	// the hooks, against the game's own file with another mod's change at the second call
	FILE* f = fopen(getenv("SKYRIM_EXE"), "rb"); static uint8_t hd[4096]; fread(hd, 1, 4096, f); auto nt = (IMAGE_NT_HEADERS64*)(hd + ((IMAGE_DOS_HEADER*)hd)->e_lfanew); uint8_t* b = (uint8_t*)VirtualAlloc(nullptr, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); auto sc = IMAGE_FIRST_SECTION(nt);
	for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) { fseek(f, sc[i].PointerToRawData, SEEK_SET); fread(b + sc[i].VirtualAddress, 1, sc[i].SizeOfRawData, f); } fclose(f); int32_t rel = -0x1000; memcpy(b + kCallB + 1, &rel, 4);
	bool h = HookSpeeds(b), q = HookSprint(b), c3 = HookThird(b); printf("camera hook %d, next 0x%llx (want 1408fd590)\n", c3, (unsigned long long)nextThird); printf("hooks: speeds %d, sprint %d; next A is the game's %d, next B is the other mod's %d; update was 0x%llx (want 140745200), clip 0x%llx (want 140ae8210)\n", h, q, (uint8_t*)nextSpeeds[0] == b + kSpeeds, (uint8_t*)nextSpeeds[1] == b + kCallB + 5 - 0x1000, (unsigned long long)nextUpdate, (unsigned long long)nextClip); fflush(stdout); _exit(0); }
