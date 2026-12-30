// tests the hiding with made-up people, laid out as in the running game: g++ -std=c++17 -O1 -w -static -DTEST -o test.exe test_UnderwearUnderClothes.cpp -lshell32 -lole32
#include "UnderwearUnderClothes.cpp"
static int checks, bad; static void Is(bool ok, const char* w) { checks++; if (!ok) { bad++; printf("FAILED %s\n", w); } }
static uint8_t game[4096]; static std::map<uint32_t, void*> forms; static void* Find(uint32_t i) { auto x = forms.find(i); return x == forms.end() ? nullptr : x->second; }
static void* vt[0x100]; static void* Biped(void* a) { return (uint8_t*)a + 0x268; } static uint8_t* New(int type) { uint8_t* f = (uint8_t*)calloc(1, 0x400); f[0x1A] = type; return f; }
static uint8_t* Cloth(const char* n) { uint8_t* f = New(kArmor); *(void**)(f + 0x30) = game; *(const char**)(f + 0x38) = n; return f; }
struct P { uint8_t* a; Worn* w; }; static P Make(uint32_t id) { P p; p.a = New(62); *(void**)p.a = vt; *(uint32_t*)(p.a + 0x14) = id; *(void**)(p.a + 0x68) = game; uint8_t* b = (uint8_t*)calloc(1, 0x2000); *(void**)(p.a + 0x268) = b; p.w = (Worn*)(b + 0x10); forms[id] = p.a; return p; }
static void Put(P p, int slot, uint8_t* it) { Worn& w = p.w[slot - 30]; w.item = it; w.addon = New(kArmature); w.node = New(0); *(void**)w.node = game; *(uint32_t*)(w.node + 0xF4) = 0x400000E; }
static bool Hidden(P p, int slot) { return *(uint32_t*)(p.w[slot - 30].node + 0xF4) & 1; } static void* Real(void* a, bool) { return a; }
int main() {
	InitializeCriticalSection(&lock); base = (uint8_t*)GetModuleHandleW(nullptr); auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew); end = base + nt->OptionalHeader.SizeOfImage; vt[0x7F] = (void*)Biped; characterVt = vt; FindForm = Find; nextLoad = Real; logFile = stdout;
	uint8_t *armor = Cloth("Solitude Guard's Armor"), *set = Cloth("Undergarments - Vintage Black Lace, Brief"), *bra = Cloth("Bra - Red Lace"), *boots = Cloth("Boots");
	P you = Make(0x14), pal = Make(0x500), fem = Make(0x501), corpse = Make(0x502); void* pp = you.a; playerPtr = &pp; for (P p : { pal, fem, corpse }) Is(Load3D(p.a, false) == p.a, "load goes on");
	for (P p : { you, pal }) { Put(p, 32, armor); Put(p, 52, set); Put(p, 56, set); Put(p, 37, boots); } Put(fem, 32, armor); Put(fem, 56, bra); Put(corpse, 32, set); Put(corpse, 52, set); Put(corpse, 56, set);
	for (int i = 0; i < 6; i++) Update(); for (P p : { you, pal }) Is(Hidden(p, 52) && Hidden(p, 56) && !Hidden(p, 32) && !Hidden(p, 37), "hidden under armor, armor and boots shown"); Is(Hidden(fem, 56), "single bra on a follower hidden"); Is(!Hidden(corpse, 52) && !Hidden(corpse, 56) && !Hidden(corpse, 32), "a set in the body slot shows");
	uint8_t* skin = Cloth("Skin"); *(uint32_t*)(skin + 0x10) = 4; for (P p : { you, pal }) Put(p, 32, skin); for (int i = 0; i < 6; i++) Update(); for (P p : { you, pal }) Is(!Hidden(p, 52) && !Hidden(p, 56), "shows when the armor comes off"); Is(*(uint32_t*)(pal.w[22].node + 0xF4) == 0x400000E, "nothing else changed on the model");
	*(void**)(pal.a + 0x68) = nullptr; forms.erase(0x501); for (int i = 0; i < 6; i++) Update(); Is(around.size() == 1 && around.count(0x502), "people who left are forgotten"); *(void**)(pal.a + 0x68) = game; Load3D(pal.a, true); Put(pal, 32, armor); for (int i = 0; i < 6; i++) Update(); Is(Hidden(pal, 52), "and picked up again");
	hide = false; for (int i = 0; i < 6; i++) Update(); Is(!Hidden(pal, 52) && !Hidden(you, 52), "the menu's off switch works for everyone"); hide = true;
	for (int i = 0; i < 80; i++) { P p = Make(0x1000 + i); Load3D(p.a, false); for (int s = 30; s < 72; s++) Put(p, s, boots); if (i < 10) Put(p, 52, set); } LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); logFile = nullptr; Update(); QueryPerformanceCounter(&a); for (int i = 0; i < 1000; i++) Update(); QueryPerformanceCounter(&b); printf("80 people nearby: %.3f ms per check\n", 1000.0 * (b.QuadPart - a.QuadPart) / f.QuadPart / 1000);
	printf("%d checks, %d failed\n", checks, bad); return bad; }
