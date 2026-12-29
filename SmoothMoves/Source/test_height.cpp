#include "SmoothMoves.cpp"
#include <vector>
static int fails; static void check(const char* w, bool ok) { printf("  %-84s %s\n", w, ok ? "ok" : "FAIL"); if (!ok) fails++; }
struct P { float in, out; }; static std::vector<P> run{ {8,0},{16,48},{29,68},{46,76},{66,80},{82,82},{102,144},{164,212},{232,272},{301,321},{306,324} }, spr{ {370,0},{370.0001f,324} };       // the game's own tables, as read
static float game(void*, void*, int st, float, float x) { auto& t = st == 1 ? spr : run; if (st > 1) return 7; for (size_t i = 0; i < t.size(); i++) if (x <= t[i].in) { P p = i ? t[i - 1] : P{ 0, 0 }; float w = (t[i].in - x) / (t[i].in - p.in); return (1 - w) * t[i].out + w * p.out; } return x; }
int main() {
	logFile = stdout; nextSample = game; static uint8_t who[0x200], beh[0x100], gr[0x400]; void* ctx = who; At<void*>(who, 0x58) = beh; At<void*>(beh, 0x30) = gr; auto name = [](const char* n) { At<const char*>(gr, 0x1F0) = n; };
	for (const char* n : { "DefaultFemale", "DefaultMale" }) { name(n); bool same = true, jump = false; for (int h = 800; h <= 1140; h++) for (float base : { 380.812f, 82.454f, 140.f, 250.f }) { float x = base * h / 1000, a = Sample(0, &ctx, 0, 0, x), b = Sample(0, &ctx, 1, 0, x); if (fabsf(a - b) > .01f) same = false; if (x > 371 && b != game(0, 0, 1, 0, x)) jump = true; }
		check(n, same); check("  above 370 it is still exactly the game's own answer", !jump); }
	check("the game alone does give 0 at .97 and the right speed at 1", game(0, 0, 1, 0, 369.4f) < 1 && game(0, 0, 1, 0, 380.8f) == 380.8f);
	check("standing still stays 0", Sample(0, &ctx, 1, 0, 0) == 0); check("other states untouched", Sample(0, &ctx, 7, 0, 300) == 7);
	name("WolfProject"); check("animals untouched", Sample(0, &ctx, 1, 0, 300) == 0); name(nullptr); check("no name", Sample(0, &ctx, 1, 0, 300) == 0); At<void*>(who, 0x58) = nullptr; check("no graph", Sample(0, &ctx, 1, 0, 300) == 0); void* no = nullptr; check("no character", Sample(0, &no, 1, 0, 300) == 0 && Sample(0, nullptr, 1, 0, 300) == 0);
	// hooking: right code is taken over, changed code is refused
	uint8_t* b = (uint8_t*)VirtualAlloc(nullptr, 0x1A09000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); FILE* f = fopen(getenv("SKYRIM_EXE"), "rb"); static uint8_t hd[4096]; fread(hd, 1, 4096, f); auto nt = (IMAGE_NT_HEADERS64*)(hd + ((IMAGE_DOS_HEADER*)hd)->e_lfanew); auto text = IMAGE_FIRST_SECTION(nt); fseek(f, text->PointerToRawData + kSample - text->VirtualAddress, SEEK_SET); fread(b + kSample, 1, 64, f); fclose(f); At<void*>(b, kSampleTable) = b + kSample;
	check("hook goes in on the real game's code", HookSample(b) && At<void*>(b, kSampleTable) == (void*)Sample && (void*)nextSample == b + kSample); b[kSample] ^= 1; At<void*>(b, kSampleTable) = b + kSample; check("and is refused on different code", !HookSample(b) && At<void*>(b, kSampleTable) == b + kSample);
	printf("%d failed\n", fails); return fails; }
