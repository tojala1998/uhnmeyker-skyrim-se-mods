
#include "PlantsStayVisible.cpp"
// runs the game's own bytes (read from SkyrimSE.exe) around both sites, patched the way the plugin does it
int main(int c, char** v) {
	FILE* f = fopen(v[1], "rb"); int bad = 0; uint8_t* img = (uint8_t*)VirtualAlloc(0, 0x1000000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
	for (const Site& s : sites) { fseek(f, (long)(s.rva - 0x1000 + strtol(v[2], 0, 16)), SEEK_SET); fread(img + s.rva, 1, 27, f); img[s.rva + 22] = s.after[0]; }
	printf("bytes match: %d %d\n", Matches(img, sites[0]), Matches(img, sites[1])); uint8_t* code = MakeStub(img); printf("stub %+lld from image\n", (long long)(code - img)); if (!Patch(img, code)) return 1;
	printf("patched twice refused: %d\n", !Matches(img, sites[0]) && !Matches(img, sites[1]));
	for (int k = 0; k < 2; k++) {
		img[sites[k].rva + 22] = 0xC3;                                             // return right after the call
		alignas(16) float g[32] = {}; g[7] = 10; g[8] = 20; g[9] = -999; g[10] = 777; g[14] = 888; void* fn = img + sites[k].rva; uint64_t rbx = 0x1234, rsi = 0x5678; float z = 100, x = 30, y = 40, h = 5;
		asm volatile("movss %[z],%%xmm8\n movss %[x],%%xmm7\n movss %[y],%%xmm10\n movss %[y],%%xmm11\n movss %[h],%%xmm6\n mov %[g],%%rdi\n mov %[fn],%%rax\n sub $256,%%rsp\n call *%%rax\n add $256,%%rsp"
			: "+b"(rbx), "+S"(rsi) : [z]"m"(z), [x]"m"(x), [y]"m"(y), [h]"m"(h), [g]"r"(g), [fn]"r"(fn) : "rax", "rdi", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm6", "xmm7", "xmm8", "xmm10", "xmm11", "memory");
		bool ok = g[7] == 10 && g[8] == 20 && g[9] == 300 && g[11] == 230 && g[12] == 240 && g[13] == 205 && g[10] == 777 && g[14] == 888 && rbx == 0x1234 && rsi == 0x5678; bad += !ok;
		printf("site %d: middle z %.0f, half %.0f %.0f %.0f %s\n", k, g[9], g[11], g[12], g[13], ok ? "ok" : "WRONG");
	}
	printf("box covers ground %.0f to %.0f (plants stood 95 to 105)\nfailures %d\n", 300.f - 205, 300.f + 205, bad); return bad;
}