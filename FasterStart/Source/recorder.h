// The wider recorder, only in "watch" mode. It notes every file listing and file question that Skyrim or a mod makes while the game starts, by passing the
// calls through a counter, and looks 100 times a second at what the game's main thread is doing. It changes no answer. Results: "FasterStart who asks.txt".
#include <psapi.h>
#include <algorithm>
#include <map>
namespace who {
struct Mod { uint8_t* at; uint32_t size; char name[64]; bool shared; }; static Mod mods[512]; static int nmods; static SRWLOCK gate = SRWLOCK_INIT; static std::atomic<bool> on{ false }; static ULONGLONG t0; static HANDLE target; static uint8_t* top;
static bool Shared(const char* n) { return !_strnicmp(n, "msvcp140", 8) || !_stricmp(n, "ucrtbase.dll") || !_stricmp(n, "msvcrt.dll") || !_strnicmp(n, "vcruntime140", 12); }      // the C++ libraries mods list files through
static void Modules() {
	static HMODULE m[512]; DWORD n = 0; if (!K32EnumProcessModules(GetCurrentProcess(), m, sizeof m, &n)) return; n /= sizeof(HMODULE); if (n > 512) n = 512; AcquireSRWLockExclusive(&gate);
	for (DWORD i = 0; i < n; i++) { bool have = false; for (int k = 0; k < nmods; k++) have |= mods[k].at == (uint8_t*)m[i]; if (have || nmods >= 512) continue; auto d = (IMAGE_DOS_HEADER*)m[i]; if (d->e_magic != IMAGE_DOS_SIGNATURE) continue; Mod& q = mods[nmods]; q.at = (uint8_t*)m[i]; q.size = ((IMAGE_NT_HEADERS*)(q.at + d->e_lfanew))->OptionalHeader.SizeOfImage; char p[MAX_PATH] = ""; GetModuleFileNameA(m[i], p, MAX_PATH); const char* s = strrchr(p, '\\'); strncpy(q.name, s ? s + 1 : p, 63); q.shared = Shared(q.name); nmods++; }
	ReleaseSRWLockExclusive(&gate);
}
static const Mod* In(const void* a) { for (int i = 0; i < nmods; i++) if ((uint8_t*)a >= mods[i].at && (uint8_t*)a < mods[i].at + mods[i].size) return &mods[i]; return nullptr; }
struct Ask { uint8_t kind; bool main, none; float at, took; const void* from; std::string path; }; static std::vector<Ask> asks; static DWORD mainId; static double start;
static void Note(int kind, const void* from, std::string p, bool none, double t) { if (!on) return; double n = Now(); AcquireSRWLockExclusive(&gate); if (asks.size() < 600000) asks.push_back({ (uint8_t)kind, GetCurrentThreadId() == mainId, none, (float)(t - start), (float)(n - t), from, std::move(p) }); ReleaseSRWLockExclusive(&gate); }
static std::string N(const wchar_t* w) { return w ? Narrow(w) : ""; } static std::string N(const char* s) { return s ? s : ""; }
namespace real {                                                                                      // Windows itself, never through a counter
static auto FindFirstFileA = (decltype(&::FindFirstFileA))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "FindFirstFileA");
static auto FindFirstFileW = (decltype(&::FindFirstFileW))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "FindFirstFileW");
static auto FindFirstFileExA = (decltype(&::FindFirstFileExA))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "FindFirstFileExA");
static auto FindFirstFileExW = (decltype(&::FindFirstFileExW))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "FindFirstFileExW");
static auto GetFileAttributesA = (decltype(&::GetFileAttributesA))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "GetFileAttributesA");
static auto GetFileAttributesW = (decltype(&::GetFileAttributesW))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "GetFileAttributesW");
static auto GetFileAttributesExA = (decltype(&::GetFileAttributesExA))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "GetFileAttributesExA");
static auto GetFileAttributesExW = (decltype(&::GetFileAttributesExW))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "GetFileAttributesExW");
static auto FindNextFileA = (decltype(&::FindNextFileA))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "FindNextFileA");
static auto FindNextFileW = (decltype(&::FindNextFileW))GetProcAddress(GetModuleHandleW(L"KERNEL32.dll"), "FindNextFileW");
}
static const void* Behind(const void* from) {                                                          // the first caller that isn't one of those libraries
	const Mod* m = In(from); if (!m || !m->shared) return from; void* a[12]; int n = RtlCaptureStackBackTrace(2, 12, a, nullptr); for (int i = 0; i < n; i++) if ((m = In(a[i])) && !m->shared && _strnicmp(m->name, "ntdll", 5) && _strnicmp(m->name, "KERNEL", 6)) { HMODULE me = nullptr; GetModuleHandleExW(6, (LPCWSTR)&Behind, &me); if ((uint8_t*)me != m->at || (uint8_t*)GetModuleHandleW(nullptr) == m->at) return a[i]; } return from;
}
#define FROM Behind(__builtin_return_address(0))
#define KEEP(kind, path, call, bad) double t = Now(); auto r = call; DWORD e = GetLastError(); Note(kind, FROM, N(path), r == bad, t); SetLastError(e); return r;
static HANDLE WINAPI FFA(LPCSTR p, LPWIN32_FIND_DATAA d) { KEEP(0, p, real::FindFirstFileA(p, d), INVALID_HANDLE_VALUE) }
static HANDLE WINAPI FFW(LPCWSTR p, LPWIN32_FIND_DATAW d) { KEEP(0, p, real::FindFirstFileW(p, d), INVALID_HANDLE_VALUE) }
static HANDLE WINAPI FXA(LPCSTR p, FINDEX_INFO_LEVELS l, LPVOID d, FINDEX_SEARCH_OPS o, LPVOID f, DWORD g) { KEEP(0, p, real::FindFirstFileExA(p, l, d, o, f, g), INVALID_HANDLE_VALUE) }
static HANDLE WINAPI FXW(LPCWSTR p, FINDEX_INFO_LEVELS l, LPVOID d, FINDEX_SEARCH_OPS o, LPVOID f, DWORD g) { KEEP(0, p, real::FindFirstFileExW(p, l, d, o, f, g), INVALID_HANDLE_VALUE) }
static DWORD WINAPI GAA(LPCSTR p) { KEEP(1, p, real::GetFileAttributesA(p), INVALID_FILE_ATTRIBUTES) }
static DWORD WINAPI GAW(LPCWSTR p) { KEEP(1, p, real::GetFileAttributesW(p), INVALID_FILE_ATTRIBUTES) }
static BOOL WINAPI GXA(LPCSTR p, GET_FILEEX_INFO_LEVELS l, LPVOID d) { KEEP(1, p, real::GetFileAttributesExA(p, l, d), FALSE) }
static BOOL WINAPI GXW(LPCWSTR p, GET_FILEEX_INFO_LEVELS l, LPVOID d) { KEEP(1, p, real::GetFileAttributesExW(p, l, d), FALSE) }
// next answers are only counted, per place in the code, with the time they took
struct Tally { std::atomic<const void*> from; std::atomic<uint32_t> n; std::atomic<uint64_t> ticks; }; static Tally tally[256];
static void Count(const void* from, uint64_t dt) { if (on) for (unsigned i = ((uintptr_t)from >> 2) & 255, k = 0; k < 256; k++, i = (i + 1) & 255) { const void* q = nullptr; if (tally[i].from == from || tally[i].from.compare_exchange_strong(q, from) || q == from) { tally[i].n++; tally[i].ticks += dt; return; } } }
static uint64_t Tick() { LARGE_INTEGER c; QueryPerformanceCounter(&c); return c.QuadPart; }
static BOOL WINAPI FNA(HANDLE h, LPWIN32_FIND_DATAA d) { uint64_t t = Tick(); BOOL r = real::FindNextFileA(h, d); DWORD e = GetLastError(); Count(FROM, Tick() - t); SetLastError(e); return r; }
static BOOL WINAPI FNW(HANDLE h, LPWIN32_FIND_DATAW d) { uint64_t t = Tick(); BOOL r = real::FindNextFileW(h, d); DWORD e = GetLastError(); Count(FROM, Tick() - t); SetLastError(e); return r; }
static const struct { const char* name; void* to; } calls[] = { { "FindFirstFileA", (void*)FFA }, { "FindFirstFileW", (void*)FFW }, { "FindFirstFileExA", (void*)FXA }, { "FindFirstFileExW", (void*)FXW }, { "GetFileAttributesA", (void*)GAA }, { "GetFileAttributesW", (void*)GAW }, { "GetFileAttributesExA", (void*)GXA }, { "GetFileAttributesExW", (void*)GXW }, { "FindNextFileA", (void*)FNA }, { "FindNextFileW", (void*)FNW } };
static int Listen(uint8_t* b) {                                                                        // sends one program file's own calls through the counters, only where they still go to Windows
	auto nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; if (!dir.VirtualAddress) return 0; int n = 0;
	for (auto im = (IMAGE_IMPORT_DESCRIPTOR*)(b + dir.VirtualAddress); im->Name; im++) { if (!im->OriginalFirstThunk) continue; auto names = (uint64_t*)(b + im->OriginalFirstThunk), at = (uint64_t*)(b + im->FirstThunk);
		for (; *names; names++, at++) if (!(*names >> 63)) for (auto& c : calls) if (!strcmp((const char*)(b + *names + 2), c.name)) { const Mod* m = In((void*)*at); if (!m || _stricmp(m->name, "KERNEL32.dll") && _stricmp(m->name, "KERNELBASE.dll")) continue; DWORD o; if (VirtualProtect(at, 8, PAGE_READWRITE, &o)) { InterlockedExchange64((LONG64*)at, (LONG64)c.to); VirtualProtect(at, 8, o, &o); n++; } } }
	return n;
}
static void ListenAll() {
	Modules(); static bool did[512]; int n = 0, k = 0; HMODULE me = nullptr; GetModuleHandleExW(6, (LPCWSTR)&ListenAll, &me); std::string g = Lower(Narrow(gameDir.c_str())) + "\\";
	for (int i = 0; i < nmods; i++) { if (did[i]) continue; did[i] = true; char p[MAX_PATH] = ""; GetModuleFileNameA((HMODULE)mods[i].at, p, MAX_PATH); std::string s = Lower(p); bool main = mods[i].at == (uint8_t*)GetModuleHandleW(nullptr); if (!main && (mods[i].at == (uint8_t*)me || s.compare(0, g.size(), g) && s.find("\\mods\\") == std::string::npos && !mods[i].shared || !_strnicmp(mods[i].name, "usvfs", 5))) continue; int c = Listen(mods[i].at); n += c; k += c > 0; }
	Say("recording %d kinds of file questions in %d more program files", n, k);
}
// ---- what the main thread is doing: its place and its stack are copied while it's held for a moment, and read afterwards
struct Look { float at; int n; const void* a[24]; }; static std::vector<Look> looks;
static DWORD WINAPI Watch(void*) {
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); static uint64_t copy[4096]; static CONTEXT c; looks.reserve(6000);
	while (on && Now() - start < 60) { Sleep(10); c.ContextFlags = CONTEXT_CONTROL; if (SuspendThread(target) == (DWORD)-1) break; size_t n = 0; if (GetThreadContext(target, &c) && (uint8_t*)c.Rsp < top && (uint8_t*)c.Rsp > top - 0x800000) { n = std::min<size_t>(4096, (top - (uint8_t*)c.Rsp) / 8); memcpy(copy, (void*)c.Rsp, n * 8); } ResumeThread(target); if (!n) continue;
		static int k; if (!(k++ % 50)) Modules(); Look l; l.at = (float)(Now() - start); l.n = 0; l.a[l.n++] = (void*)c.Rip;
		for (size_t i = 0; i < n && l.n < 24; i++) { auto p = (uint8_t*)copy[i]; const Mod* m = In(p); if (!m || p < m->at + 0x1000 + 8) continue; MEMORY_BASIC_INFORMATION q; if (!VirtualQuery(p - 7, &q, sizeof q) || !(q.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) continue; if (p[-5] == 0xE8 || (p[-6] == 0xFF && p[-5] == 0x15) || (p[-2] == 0xFF && (p[-1] & 0xF8) == 0xD0) || (p[-3] == 0xFF && (p[-2] & 0xF8) == 0x50) || (p[-6] == 0xFF && (p[-5] & 0xF8) == 0x90) || (p[-3] == 0x41 && p[-2] == 0xFF)) l.a[l.n++] = p; }
		looks.push_back(l); }
	return 0;
}
static std::string Place(const void* a) { const Mod* m = In(a); char b[100]; if (m) snprintf(b, 100, "%s+%llX", m->name, (unsigned long long)((uint8_t*)a - m->at)); else snprintf(b, 100, "%p", a); return b; }
static void Begin() { start = Now(); mainId = GetCurrentThreadId(); ULONG_PTR lo, hi; GetCurrentThreadStackLimits(&lo, &hi); top = (uint8_t*)hi; DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &target, 0, FALSE, DUPLICATE_SAME_ACCESS); on = true; ListenAll(); if (HANDLE h = CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr)) CloseHandle(h); }
static void End(const std::wstring& to) {
	on = false; Sleep(100); Modules(); FILE* f = _wfopen(to.c_str(), L"wb"); if (!f) return; LARGE_INTEGER q; QueryPerformanceFrequency(&q); AcquireSRWLockExclusive(&gate); fprintf(f, "MODULES\n"); for (int i = 0; i < nmods; i++) fprintf(f, "%p %X %s\n", mods[i].at, mods[i].size, mods[i].name);
	struct Sum { int n = 0, none = 0, main = 0; double took = 0, a = 1e9, b = 0; }; std::map<std::pair<int, const void*>, Sum> s; for (auto& a : asks) { auto& x = s[{ a.kind, a.from }]; x.n++; x.none += a.none; x.main += a.main; x.took += a.took; x.a = std::min<double>(x.a, a.at); x.b = std::max<double>(x.b, a.at); }
	fprintf(f, "WHO ASKED (kind, place, times, of them nothing there, on the main thread, seconds, first, last)\n"); for (auto& x : s) fprintf(f, "%s %s %d %d %d %.3f %.2f %.2f\n", x.first.first ? "file" : "list", Place(x.first.second).c_str(), x.second.n, x.second.none, x.second.main, x.second.took, x.second.a, x.second.b);
	for (auto& t : tally) if (t.from) fprintf(f, "next %s %u %.3f\n", Place(t.from).c_str(), t.n.load(), (double)t.ticks / q.QuadPart);
	fprintf(f, "LOOKS\n"); for (auto& l : looks) { fprintf(f, "%.3f", l.at); for (int i = 0; i < l.n; i++) fprintf(f, " %s", Place(l.a[i]).c_str()); fputc('\n', f); }
	fprintf(f, "QUESTIONS\n"); for (auto& a : asks) fprintf(f, "%.3f %.5f %c %s %c %s %s\n", a.at, a.took, a.main ? 'M' : '-', a.kind ? "file" : "list", a.none ? '!' : ' ', Place(a.from).c_str(), a.path.c_str()); size_t n = asks.size(), k = looks.size(); fclose(f); ReleaseSRWLockExclusive(&gate); Say("who asks: %d questions, %d looks at the main thread", (int)n, (int)k);
}
}
