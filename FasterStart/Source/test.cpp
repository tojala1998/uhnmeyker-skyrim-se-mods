// Runs the game's own listing code twice inside Mod Organizer, its own way and with the plugin, and compares what it marked. test <Stock Game folder> <report>
// SkyrimSE.exe is only loaded as data here, never started.
#define TEST
#include "FasterStart.cpp"
#include <algorithm>
#include <map>
struct FileRec { uint64_t hash; uint32_t size, offset; }; struct DirRec { uint64_t hash; uint32_t count, pad; FileRec* files; };
#include <filesystem>
#include <thread>
int Extra() { int n = 0; for (auto& e : std::filesystem::recursive_directory_iterator(std::filesystem::exists("Data\\Interface") ? "Data\\Interface" : "Data")) n += e.is_regular_file(); GetFileAttributesA("Data\\not here.txt"); return n; }
static const char* game;
int main(int c, char** v) {
	out = fopen(v[2], "w"); SetCurrentDirectoryA(v[1]); std::string exe = std::string(v[1]) + "\\SkyrimSE.exe"; uint8_t* g = (uint8_t*)LoadLibraryExA(exe.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES); if (!g) { Say("can't load"); return 1; }
	{ auto nt = (IMAGE_NT_HEADERS*)(g + ((IMAGE_DOS_HEADER*)g)->e_lfanew); auto im = (IMAGE_IMPORT_DESCRIPTOR*)(g + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
	  for (; im->Name; im++) { const char* d = (const char*)(g + im->Name); if (_strnicmp(d, "VCRUNTIME", 9) && _strnicmp(d, "api-ms-win-crt", 14) && _stricmp(d, "KERNEL32.dll")) continue; HMODULE m = LoadLibraryA(d); auto names = (uint64_t*)(g + im->OriginalFirstThunk), at = (uint64_t*)(g + im->FirstThunk);
	    for (; m && *names; names++, at++) if (!(*names >> 63)) if (auto f = GetProcAddress(m, (const char*)(g + *names + 2))) { DWORD o; VirtualProtect(at, 8, PAGE_READWRITE, &o); *at = (uint64_t)f; } } }
	auto hash = (void (*)(uint64_t*, const char*, int))(g + 0xEC4230); auto list = (int (*)(void*, const char*, const char*, const FILETIME*))(g + 0xEC4AE0); wcscpy(note, L"C:\\nowhere\\x.txt");
	if (c > 3) {                                                                                         // test <game> <report> <FasterStart.txt>: starts it the way SKSE does, in the mode that file says
		std::string b = std::string(v[2]) + ".recording"; MultiByteToWideChar(CP_ACP, 0, v[3], -1, note, MAX_PATH); recording = std::wstring(b.begin(), b.end()); game = v[1]; where = [](wchar_t* p) { MultiByteToWideChar(CP_ACP, 0, game, -1, p, MAX_PATH); };
		bool on = Begin(g); Message z0 = { "SKSE", 0, 0, nullptr }; Heard(&z0); if (watch) { extern int Extra(); Extra(); } static uint8_t z[0x400]; FILETIME o = {}; double s = Now(); list(z, "Data\\", "", &o); s = Now() - s; Message m = { "SKSE", 8, 0, nullptr }; Heard(&m); Say("on %d, %s, the listing took %.3f s", on, watch ? "watching" : "using the list", s);
		for (int i = 0; i < 550 && on; i++) { Sleep(100); if (watch ? i > 260 : ready == -1) break; } Say("done"); fclose(out); ExitProcess(0);
	}
	wchar_t p[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, v[1], -1, p, MAX_PATH); gameDir = p; GetModuleFileNameW(GetModuleHandleW(L"usvfs_x64.dll"), p, MAX_PATH); if (wchar_t* s = wcsrchr(p, L'\\')) *s = 0; home = p;
	if (c > 2 && !strcmp(v[2] + strlen(v[2]) - 4, ".who")) {                                                // the recorder by itself, also outside Mod Organizer
		who::Begin(); int n = 0; for (int i = 0; i < 40; i++) n += Extra(); std::thread([] { Extra(); }).join(); volatile double z = 1; for (double s = Now(); Now() - s < 1;) z = z * 1.0000001; std::string o = std::string(v[2]) + ".txt"; who::End(std::wstring(o.begin(), o.end())); Say("%d files listed\ndone", n); fclose(out); ExitProcess(0);
	}
	const char* why = GetModuleHandleW(L"usvfs_x64.dll") ? Setup() : "not in Mod Organizer"; if (why) { Say("%s\ndone", why); return 1; } built = CreateEventW(nullptr, TRUE, FALSE, nullptr); Build(nullptr); if (ready != 1) { Say("not built\ndone"); return 1; }
	// a made-up archive that holds every folder and file of the list, and every third one a second time under a name that isn't there
	std::vector<DirRec> dirs; int total = 0; std::map<uint64_t, std::vector<uint64_t>> t; for (auto& d : all) { if (d.first.empty()) continue; uint64_t h; hash(&h, d.first.c_str(), 2); auto& l = t[h]; int n = 0; for (auto& i : d.second.items) if (!(i.attr & 16)) { uint64_t q; hash(&q, i.name.c_str(), 0); l.push_back(q); if (!(n++ % 3)) { hash(&q, ("no_" + i.name).c_str(), 0); l.push_back(q); } } }
	for (auto& d : t) { std::sort(d.second.begin(), d.second.end()); auto f = new FileRec[d.second.size() + 1]; for (size_t i = 0; i < d.second.size(); i++) f[i] = { d.second[i], 100, 0x12345 }; dirs.push_back({ d.first, (uint32_t)d.second.size(), 0, f }); total += (int)d.second.size(); }
	auto run = [&](const char* name, FILETIME when, std::vector<uint32_t>& got) { static uint8_t a[0x400]; memset(a, 0, sizeof a); *(DirRec**)(a + 0x1b8) = dirs.data(); *(uint32_t*)(a + 0x1a0) = (uint32_t)dirs.size(); *(uint64_t*)(a + 0x1d0) = *(uint64_t*)(a + 0x1d8) = ~0ull; for (auto& d : dirs) for (uint32_t i = 0; i < d.count; i++) d.files[i].offset = 0x12345;
		double b = Now(); int n = list(a, "Data\\", "", &when); b = Now() - b; int marked = 0; got.clear(); for (auto& d : dirs) for (uint32_t i = 0; i < d.count; i++) { got.push_back(d.files[i].offset); marked += !d.files[i].offset; } Say("%-28s %d counted, %d of %d marked, %.3f s", name, n, marked, total, b); };
	SYSTEMTIME y = { 2019, 6, 0, 1 }; FILETIME old = {}, mid; SystemTimeToFileTime(&y, &mid); std::vector<uint32_t> a, b, a2, b2; run("the game's own way", old, a); run("the same, files after 2019", mid, a2); if (!Attach(g)) { Say("not attached\ndone"); return 1; }
	InitializeCriticalSection(&lock); std::vector<uint32_t> w; recording = std::wstring(p) + L"x"; { wchar_t q[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, v[2], -1, q, MAX_PATH); recording = std::wstring(q) + L".recording.txt"; }
	run("watching", old, w); Say(w == a ? "same marks while watching" : "DIFFERENT MARKS while watching"); Watched(); { all["meshes"].items[0].name += "x"; all.erase("sound\\fx"); int n = wrong; Say("(two changes made to the list on purpose)"); recording += L"2"; Watched(); Say(wrong > n ? "noticed" : "NOT NOTICED"); all.clear(); found.clear(); found.resize(roots.size()); roots.clear(); Setup(); nextRoot = 0; files = 0; Build(nullptr); } wrong = 0; watch = false; served = 0;
	run("with the plugin", old, b); run("the same, files after 2019", mid, b2); Say("%s, %s; folders answered %d, left to the game %d", a == b ? "same marks" : "DIFFERENT MARKS", a2 == b2 ? "same marks" : "DIFFERENT MARKS", served, passed);
	pause_ = 0; double q = Now(); Compare(""); Say("compared %d of %d files with Mod Organizer: %d differences, %.1f s", seen, files, wrong, Now() - q); { std::string k; Say("paths %d", Key("Data\\*.*", k) && k.empty() && Key("Data\\\\Meshes\\Armor\\*.*", k) && k == "meshes\\armor" && !Key("Saves\\*.*", k) && !Key("Data\\x.esp", k)); }
	WIN32_FIND_DATAA f; HANDLE h = First("Data\\not there\\*.*", &f); Say("a folder that isn't there: %s", h == INVALID_HANDLE_VALUE ? "none, as before" : "WRONG"); Say("done"); fclose(out); ExitProcess(0);
}
