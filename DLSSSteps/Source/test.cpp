// The add-on against the real Community Shaders file, loaded as data without starting it: test <CommunityShaders.dll>
#define TEST
#include "DLSSSteps.cpp"
#include <cmath>
#include <initializer_list>
static int fails, moveTo = -1, seen, lo_, hi_; static char shown[200];
static void check(const char* w, bool ok) { printf("  %-78s %s\n", w, ok ? "ok" : "FAIL"); fails += !ok; }
static bool FakeSlider(const char*, int* v, int lo, int hi, const char* text, int) { seen = *v; lo_ = lo; hi_ = hi; strcpy(shown, text); if (moveTo < 0) return false; *v = moveTo; return true; }
int wmain(int c, wchar_t** v) {
	out = stdout; wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp); swprintf(settings, MAX_PATH, L"%lsDLSSSteps test.txt", tmp); DeleteFileW(settings);
	check("no Community Shaders: left alone", Attach(nullptr) != nullptr); check("another program: left alone", Attach((uint8_t*)GetModuleHandleW(L"kernel32.dll")) != nullptr);
	auto m = (uint8_t*)LoadLibraryExW(v[1], nullptr, DONT_RESOLVE_DLL_REFERENCES); if (!m) { printf("couldn't open it (%lu)\n", GetLastError()); return 1; }
	auto size_ = (float (*)(int))(m + kRatio); const float plain[] = { 1, 1.5f, 1.7f, 2, 3 }; bool ok = true; for (int i = 0; i < 5; i++) ok = ok && size_(i) == plain[i]; check("before: the five usual sizes", ok);
	const char* w = Attach(m); if (w) printf("  %s\n", w); check("fits this Community Shaders", !w); if (w) return 1; realSlider = FakeSlider;
	ok = true; for (int i = 0; i < 5; i++) ok = ok && size_(i) == plain[i]; check("no step chosen: the five sizes are the same as before", ok);
	int32_t rel; memcpy(&rel, m + kCall + 1, 4); auto menu = (Slider_t)(m + kCall + 5 + rel); int mode = 0; auto go = [&](int to, const char* text) { moveTo = to; bool r = menu("Upscale Preset", &mode, 0, 4, text, 0x600); moveTo = -1; return r; };
	struct { int to, mode; float share; const char* text; } t[] = { { 1, 1, .88f, "Ultra Quality+ ( 0.88x )" }, { 2, 1, .77f, "Ultra Quality ( 0.88x )" }, { 3, 1, 1 / 1.5f, "Quality ( 0.88x )" }, { 4, 2, 1 / 1.7f, nullptr }, { 5, 3, .5f, nullptr }, { 6, 4, 1 / 3.f, nullptr }, { 2, 1, .77f, nullptr }, { 0, 0, 1, nullptr } };
	for (auto& x : t) { go(x.to, mode == 0 ? "DLAA ( 1.00x )" : "Quality ( 0.88x )"); bool a = mode == x.mode && fabsf(1 / size_(mode) - x.share) < .0001f; menu("Upscale Preset", &mode, 0, 4, "Quality ( 0.88x )", 0x600); char l[160]; snprintf(l, sizeof l, "slider at %d: mode %d, %.1f%% (%dx%d, 4K %dx%d), stays there", x.to, mode, 100 / size_(mode), (int)(2560 / size_(mode)), (int)(1440 / size_(mode)), (int)(3840 / size_(mode)), (int)(2160 / size_(mode))); check(l, a && seen == x.to && lo_ == 0 && hi_ == 6 && (!x.text || !strcmp(shown, x.text))); }
	go(1, "DLAA ( 1.00x )"); step = 0; Use(0); Read(); Use(step); check("remembered for the next start", step == 2 && fabsf(1 / size_(1) - .88f) < .0001f);
	ok = true; for (int i : { 0, 2, 3, 4 }) ok = ok && size_(i) == plain[i]; check("the other modes keep their size while a step is on", ok);
	int other = 3; menu("Something else", &other, 0, 10, "%d", 0); check("a slider with another range is passed on as it is", seen == 3 && hi_ == 10);
	FILE* f = _wfopen(settings, L"w"); fputs("lower step = 5\nupper step = 90\nin use = 9\n", f); fclose(f); size[1] = 77; step = 0; Read(); check("settings file: a good size is used, nonsense is ignored", size[1] == 77 && size[2] == 90 && step == 0);
	DeleteFileW(settings); printf("%d failed\n", fails); return fails;
}
