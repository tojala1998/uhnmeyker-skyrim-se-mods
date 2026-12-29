// Faster Start - SKSE plugin for Skyrim Special Edition 1.7.104 with Mod Organizer 2
// Before it opens a window, the game lists every loose file in Data, to note which ones replace files in its own archives. Mod Organizer answers
// that one file at a time, about 20 requests each, which takes 5 seconds or more with 50,000 files. This reads the mod folders directly instead,
// on several threads, puts them together in Mod Organizer's order, and answers the game's listing from memory. The list is made anew at every start.
// It has two modes, set in FasterStart.txt. "watch" changes nothing: the game asks Mod Organizer as always, and everything it asks and gets is written to
// "FasterStart recording.txt" and compared with the list made here. "use" answers from the list. Without a clear "mode = use" it only watches.
// 1. Only that one listing is answered here. A folder that isn't in the list, or any doubt about the setup, goes to the game's own way.
// 2. In "use", after the mod list changed (or at every start with "compare = always"), the answer is compared with Mod Organizer's once, slowly, while the main menu is up. If they differ, this stays off for that mod list.
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>
#include <unordered_map>
#include <atomic>
struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
struct Message { const char* sender; uint32_t type, length; void* data; };
struct Messaging { uint32_t version; bool (*RegisterListener)(uint32_t, const char*, void (*)(Message*)); };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 0x01010000, "FasterStart", "", "", 0, 0, { kRuntime17, 0 }, 0 };

static FILE* out; static ULONGLONG began;
static double Since() { FILETIME a, b, c, d, n; GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d); GetSystemTimeAsFileTime(&n); return ((((ULONGLONG)n.dwHighDateTime << 32) | n.dwLowDateTime) - (((ULONGLONG)a.dwHighDateTime << 32) | a.dwLowDateTime)) / 1e7; }
static void Say(const char* f, ...) { if (!out) return; fprintf(out, "%6.2f s  ", Since()); va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); fputc('\n', out); fflush(out); }
static double Now() { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart / f.QuadPart; }

// ---- the list
struct Item { std::string name; uint32_t attr; FILETIME time; uint32_t high, low; };
struct Place { std::vector<Item> items; std::unordered_map<std::string, int> at; };
struct Found { std::string folder; Item item; };                                                     // folder: lower case, "meshes\armor", empty for Data itself
static std::unordered_map<std::string, Place> all; static std::atomic<int> ready{ 0 }; static bool watch = true; static HANDLE built; static int files;
static std::wstring home, gameDir, modList; static uint64_t setup; static std::vector<std::wstring> roots; static std::vector<std::vector<Found>> found; static std::wstring disk; static int own; static std::atomic<int> nextRoot{ 0 }; static std::atomic<bool> failed{ false };
static std::string Lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
static std::string Narrow(const wchar_t* w) { char b[MAX_PATH * 3]; int n = WideCharToMultiByte(CP_ACP, 0, w, -1, b, sizeof b, nullptr, nullptr); return n > 0 ? std::string(b) : std::string(); }
static void Walk(const std::wstring& real, const std::string& rel, std::vector<Found>& to) {          // through a handle, because Mod Organizer breaks a search by the disk's own name
	HANDLE h = CreateFileW(real.c_str(), FILE_LIST_DIRECTORY | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (h == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); if (!failed.exchange(true)) Say("can't read %ls (%lu)", real.c_str(), e); return; } std::vector<uint64_t> room(4096); auto b = (uint8_t*)room.data(); std::vector<std::wstring> sub;
	for (bool start = true;; start = false) {
		if (!GetFileInformationByHandleEx(h, start ? FileFullDirectoryRestartInfo : FileFullDirectoryInfo, b, 32768)) { DWORD e = GetLastError(); if (e != ERROR_NO_MORE_FILES && !failed.exchange(true)) Say("stopped reading %ls (%lu)", real.c_str(), e); break; }
		for (auto f = (FILE_FULL_DIR_INFO*)b;; f = (FILE_FULL_DIR_INFO*)((uint8_t*)f + f->NextEntryOffset)) {
			std::wstring n(f->FileName, f->FileNameLength / 2); bool dir = f->FileAttributes & FILE_ATTRIBUTE_DIRECTORY;
			if (n != L"." && n != L".." && !(dir ? !_wcsicmp(n.c_str(), L".git") : n.size() >= 9 && !_wcsicmp(n.c_str() + n.size() - 9, L".mohidden"))) {                                                 // what Mod Organizer leaves out
				std::string name = Narrow(n.c_str()); if (name.empty()) failed = true; else { to.push_back({ rel, { name, f->FileAttributes, { f->LastWriteTime.LowPart, (DWORD)f->LastWriteTime.HighPart }, (uint32_t)f->EndOfFile.HighPart, f->EndOfFile.LowPart } }); if (dir) sub.push_back(n); }
			} if (!f->NextEntryOffset) break;
		}
	}
	CloseHandle(h); for (auto& n : sub) Walk(real + L"\\" + n, rel.empty() ? Lower(Narrow(n.c_str())) : rel + "\\" + Lower(Narrow(n.c_str())), to);
}
static DWORD WINAPI Walker(void*) { for (int i; (i = nextRoot++) < (int)roots.size();) Walk(roots[i], "", found[i]); return 0; }
static std::string Text(const std::wstring& p) { std::string s; if (FILE* f = _wfopen(p.c_str(), L"rb")) { char b[4096]; for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) s.append(b, n); fclose(f); } return s; }
static std::wstring Wide(const std::string& s) { std::wstring w(s.size() + 1, 0); w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], (int)w.size())); return w; }
static bool Setting(const std::string& ini, const char* key, std::string& v) {                         // from ModOrganizer.ini, with its @ByteArray( ) taken off
	std::string k = std::string("\n") + key + "="; size_t a = ini.find(k); if (a == std::string::npos) return false; a += k.size(); v = ini.substr(a, ini.find_first_of("\r\n", a) - a);
	if (!v.compare(0, 11, "@ByteArray(") && v.back() == ')') v = v.substr(11, v.size() - 12); if (v.size() > 1 && v[0] == '"' && v.back() == '"') v = v.substr(1, v.size() - 2); return true;
}
static const char* Setup() {                                                                           // reads which mods are on and in which order; returns why not, if it can't be sure
	std::string ini = Text(home + L"\\ModOrganizer.ini"), v; if (ini.empty()) return "no ModOrganizer.ini";
	for (auto k : { "base_directory", "mod_directory", "overwrite_directory", "profiles_directory" }) if (Setting(ini, k, v) && !v.empty()) return "Mod Organizer keeps its folders elsewhere";
	if (Setting(ini, "skip_file_suffixes", v) && Lower(v) != ".mohidden") return "Mod Organizer leaves out other files"; if (Setting(ini, "skip_directories", v) && Lower(v) != ".git") return "Mod Organizer leaves out other folders";
	if (!Setting(ini, "gamePath", v)) return "no game folder in ModOrganizer.ini"; std::string g; for (size_t i = 0; i < v.size(); i++) { g += v[i] == '/' ? '\\' : v[i]; if (v[i] == '\\' && i + 1 < v.size() && v[i + 1] == '\\') i++; } if (_wcsicmp(Wide(g).c_str(), gameDir.c_str())) return "Mod Organizer has another game folder";
	if (!Setting(ini, "selected_profile", v) || v.empty() || v.find('\\') != std::string::npos) return "the profile's name isn't clear"; modList = home + L"\\profiles\\" + Wide(v) + L"\\modlist.txt"; std::string l = Text(modList); if (l.empty()) return "no mod list";
	setup = 1469598103934665603ull; for (unsigned char c : l + "|" + v) setup = (setup ^ c) * 1099511628211ull; std::vector<std::wstring> m;
	for (size_t a = 0; a < l.size();) { size_t b = l.find('\n', a); if (b == std::string::npos) b = l.size(); std::string s = l.substr(a, b - a); a = b + 1; if (!s.empty() && s.back() == '\r') s.pop_back(); if (s.size() > 1 && s[0] == '+') m.push_back(home + L"\\mods\\" + Wide(s.substr(1))); }
	if (m.empty()) return "no mods are on"; wchar_t d[64]; if (home.size() < 4 || gameDir.size() < 4 || home[1] != L':' || towlower(home[0]) != towlower(gameDir[0]) || !GetVolumeNameForVolumeMountPointW(home.substr(0, 3).c_str(), d, 64)) return "the folders aren't on one ordinary disk"; disk = d; roots.push_back(gameDir + L"\\Data"); for (size_t i = m.size(); i--;) roots.push_back(m[i]); roots.push_back(home + L"\\overwrite"); return nullptr;            // lowest first
}
static DWORD WINAPI Build(void*) {                                                                 // the disk's own name: Mod Organizer lays its files over "D:\...", so this shows what is really there
	double t = Now(); found.resize(roots.size()); for (auto& r : roots) r = disk + r.substr(3); HANDLE h[8]; int n = 0; for (int i = 0; i < 8; i++) if ((h[n] = CreateThread(nullptr, 0, Walker, nullptr, 0, nullptr))) n++; if (!n) Walker(nullptr); else WaitForMultipleObjects(n, h, TRUE, INFINITE); for (int i = 0; i < n; i++) CloseHandle(h[i]);
	double read = Now() - t; own = (int)found[0].size(); if (!own || files) failed = true; all.reserve(8192); all[""]; for (auto& r : found) { for (auto& f : r) {
		Place& d = all[f.folder]; std::string k = Lower(f.item.name); auto p = d.at.emplace(k, (int)d.items.size()); bool dir = f.item.attr & FILE_ATTRIBUTE_DIRECTORY; if (dir) all[f.folder.empty() ? k : f.folder + "\\" + k];
		if (p.second) { d.items.push_back(std::move(f.item)); files += !dir; } else { Item& o = d.items[p.first->second]; if (bool(o.attr & FILE_ATTRIBUTE_DIRECTORY) != dir) failed = true; else if (!dir) o = std::move(f.item); }
	} std::vector<Found>().swap(r); }
	Say("%d files in %d folders from %d places (%d in the game's own Data folder), read in %.2f s, ready after %.2f s%s", files, (int)all.size(), (int)roots.size(), own, read, Now() - t, failed ? ", but something couldn't be read" : ""); ready = failed ? -1 : 1; SetEvent(built); return 0;
}

// ---- the game's listing: FindFirstFileA, FindNextFileA and FindClose as called from its one listing function
struct Open { std::atomic<bool> used; const Place* folder; size_t next; }; static Open open_[64]; static int served, passed; static double first, last;
static bool Ours(HANDLE h) { return (uint8_t*)h >= (uint8_t*)open_ && (uint8_t*)h < (uint8_t*)(open_ + 64); }
static void Fill(WIN32_FIND_DATAA* d, const Item& i) { memset(d, 0, sizeof *d); d->dwFileAttributes = i.attr; d->ftCreationTime = d->ftLastAccessTime = d->ftLastWriteTime = i.time; d->nFileSizeHigh = i.high; d->nFileSizeLow = i.low; strncpy(d->cFileName, i.name.c_str(), MAX_PATH - 1); }
static bool Key(const char* path, std::string& k) {                                                    // "Data\Meshes\*.*" to "meshes"
	k = Lower(path); for (auto& c : k) if (c == '/') c = '\\'; for (size_t p; (p = k.find("\\\\", 1)) != std::string::npos;) k.erase(p, 1); if (k.size() < 4 || k.compare(k.size() - 4, 4, "\\*.*")) return false; k.resize(k.size() - 4);
	static const std::string g = Lower(Narrow(gameDir.c_str())) + "\\"; if (!k.compare(0, g.size(), g)) k.erase(0, g.size()); if (!k.compare(0, 2, ".\\")) k.erase(0, 2); if (k == "data") k.clear(); else if (!k.compare(0, 5, "data\\")) k.erase(0, 5); else return false; return true;
}
struct Asked { std::string path, key; bool known, none; std::vector<Item> got; }; static std::vector<Asked> asked; static std::unordered_map<HANDLE, int> going; static CRITICAL_SECTION lock;      // watching: every question and every answer, in order
static void Got(int i, const WIN32_FIND_DATAA& d) { asked[i].got.push_back({ d.cFileName, d.dwFileAttributes, d.ftLastWriteTime, d.nFileSizeHigh, d.nFileSizeLow }); }
static HANDLE WatchFirst(const char* path, WIN32_FIND_DATAA* d) {
	if (!served++) { first = Now(); Say("the game's listing starts"); } HANDLE h = FindFirstFileA(path, d); DWORD e = GetLastError(); EnterCriticalSection(&lock); Asked a; a.path = path ? path : ""; a.known = path && Key(path, a.key); a.none = h == INVALID_HANDLE_VALUE;
	asked.push_back(std::move(a)); if (h != INVALID_HANDLE_VALUE) { going[h] = (int)asked.size() - 1; Got((int)asked.size() - 1, *d); } LeaveCriticalSection(&lock); last = Now(); SetLastError(e); return h;
}
static BOOL WatchNext(HANDLE h, WIN32_FIND_DATAA* d) { BOOL ok = FindNextFileA(h, d); DWORD e = GetLastError(); if (ok) { EnterCriticalSection(&lock); auto i = going.find(h); if (i != going.end()) Got(i->second, *d); LeaveCriticalSection(&lock); } last = Now(); SetLastError(e); return ok; }
static HANDLE WINAPI First(const char* path, WIN32_FIND_DATAA* d) {
	if (watch) return WatchFirst(path, d);
	std::string k; if (ready >= 0 && path && Key(path, k)) {
		if (!ready) WaitForSingleObject(built, 20000); if (ready == 1) { auto f = all.find(k); if (f != all.end()) for (auto& o : open_) if (!o.used.exchange(true)) {
			if (!served++) { first = Now(); Say("the game's listing starts"); } last = Now(); o.folder = &f->second; o.next = 0; Fill(d, { ".", FILE_ATTRIBUTE_DIRECTORY, {}, 0, 0 }); return (HANDLE)&o; } }
	}
	passed++; return FindFirstFileA(path, d);
}
static BOOL WINAPI Next(HANDLE h, WIN32_FIND_DATAA* d) { if (watch) return WatchNext(h, d); if (!Ours(h)) return FindNextFileA(h, d); Open& o = *(Open*)h; if (o.next >= o.folder->items.size()) { SetLastError(ERROR_NO_MORE_FILES); return FALSE; } Fill(d, o.folder->items[o.next++]); return TRUE; }
static BOOL WINAPI Close(HANDLE h) { if (watch) { EnterCriticalSection(&lock); going.erase(h); LeaveCriticalSection(&lock); return FindClose(h); } if (!Ours(h)) return FindClose(h); last = Now(); ((Open*)h)->used = false; return TRUE; }

struct Site { uint32_t rva; uint8_t was[6]; void* to; };
static const Site sites[3] = { { 0xEC4B56, { 0xFF, 0x15, 0x3C, 0x37, 0x90, 0x00 }, (void*)First }, { 0xEC4C9A, { 0xFF, 0x15, 0x10, 0x35, 0x90, 0x00 }, (void*)Next }, { 0xEC4CAB, { 0xFF, 0x15, 0xFF, 0x35, 0x90, 0x00 }, (void*)Close } };
static bool Attach(uint8_t* g) {
	for (auto& s : sites) if (memcmp(g + s.rva, s.was, 6)) return false; SYSTEM_INFO si; GetSystemInfo(&si); uint64_t step = si.dwAllocationGranularity, at = (uint64_t)(g + sites[0].rva) & ~(step - 1); uint8_t* p = nullptr;
	for (uint64_t d = step; !p && d < 0x70000000; d += step) { if (d < at) p = (uint8_t*)VirtualAlloc((void*)(at - d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!p) p = (uint8_t*)VirtualAlloc((void*)(at + d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); } if (!p) return false;
	for (int i = 0; i < 3; i++) { uint8_t j[14] = { 0xFF, 0x25 }; memcpy(j + 6, &sites[i].to, 8); memcpy(p + 16 * i, j, 14); } DWORD o; if (!VirtualProtect(p, 4096, PAGE_EXECUTE_READ, &o)) return false; uint8_t* a = g + sites[0].rva; size_t len = sites[2].rva + 6 - sites[0].rva;
	if (!VirtualProtect(a, len, PAGE_EXECUTE_READWRITE, &o)) return false; for (int i = 0; i < 3; i++) { uint8_t c[6] = { 0xE8, 0, 0, 0, 0, 0x90 }; int32_t d = (int32_t)(p + 16 * i - (g + sites[i].rva + 5)); memcpy(c + 1, &d, 4); memcpy(g + sites[i].rva, c, 6); } VirtualProtect(a, len, o, &o); FlushInstructionCache(GetCurrentProcess(), a, len); return true;
}

#include "recorder.h"

// ---- the check against Mod Organizer's own answer
static wchar_t note[MAX_PATH] = L"Data\\SKSE\\Plugins\\FasterStart.txt"; static bool check, always; static const char* head = "; Faster Start. mode: \"watch\" only records what Skyrim asks, \"use\" answers from its own list. compare: \"always\" or \"when the mod list changes\".\r\n; The last line is the mod list it last compared with Mod Organizer's own answer; with \"off\" they differed and it leaves everything to Skyrim.\r\n"; static int wrong, seen, pause_ = 4;
static bool Moving(const std::string& k) { return k.empty() || k == "shadercache" || k == "skse" || !k.compare(0, 5, "skse\\") || !k.compare(0, 12, "shadercache\\"); }      // changes while the game runs
static void Compare(const std::string& k) {
	WIN32_FIND_DATAA f; HANDLE h = FindFirstFileA(k.empty() ? "Data\\*.*" : ("Data\\" + k + "\\*.*").c_str(), &f); auto d = all.find(k); std::vector<std::string> sub; int n = 0; if (h == INVALID_HANDLE_VALUE) { wrong++; return; }
	do { if (!strcmp(f.cFileName, ".") || !strcmp(f.cFileName, "..")) continue; n++; std::string l = Lower(f.cFileName); bool dir = f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY; seen += !dir; std::string s = k.empty() ? l : k + "\\" + l; bool same = false;
		if (d != all.end()) { auto i = d->second.at.find(l); if (i != d->second.at.end()) { Item& t = d->second.items[i->second]; same = dir ? bool(t.attr & FILE_ATTRIBUTE_DIRECTORY) : !CompareFileTime(&t.time, &f.ftLastWriteTime); } }
		if (!same && !Moving(k) && wrong++ < 20) Say("different: %s", s.c_str()); if (dir && !Moving(s)) sub.push_back(s); } while (FindNextFileA(h, &f)); FindClose(h);
	if (!Moving(k) && d != all.end() && n != (int)d->second.items.size()) { if (wrong++ < 20) Say("different: %d files and folders in %s, not %d", n, k.c_str(), (int)d->second.items.size()); } static int turn; if (pause_ && !(++turn % 4)) Sleep(pause_); for (auto& s : sub) Compare(s);
}
static std::wstring recording = L"FasterStart recording.txt";
static void Watched() {                                                                                // what the game asked and got, against the list
	int folders = 0, got = 0, odd = 0, moved = 0, order = 0; std::unordered_map<std::string, int> times; FILE* f = _wfopen(recording.c_str(), L"wb"); if (f) fprintf(f, "What Skyrim asked for while listing loose files, and what it got. [folder it asked for], then: size, time last changed, name (<folder> for a folder).\r\nLines starting with ! are where the list made by Faster Start differs.\r\n");
	for (auto& a : asked) {
		folders++; if (f) fprintf(f, "\r\n[%s]%s\r\n", a.path.c_str(), a.none ? " nothing there" : ""); auto d = a.known ? all.find(a.key) : all.end(); bool loose = a.known && Moving(a.key); auto diff = [&](const char* what, const std::string& n) { (loose ? moved : odd)++; if (f) fprintf(f, "! %s: %s\r\n", what, n.c_str()); if (!loose && odd <= 20) Say("different: %s: %s %s", what, a.path.c_str(), n.c_str()); };
		if (!a.known) diff("a question the list doesn't understand", a.path); else if ((d == all.end()) != a.none) diff(a.none ? "only in the list" : "folder missing from the list", a.key); if (a.known && times[a.key]++) order++;
		std::unordered_map<std::string, int> names; for (auto& i : a.got) {
			if (i.name == "." || i.name == "..") continue; bool dir = i.attr & FILE_ATTRIBUTE_DIRECTORY; got += !dir; SYSTEMTIME s; FileTimeToSystemTime(&i.time, &s); if (f) { if (dir) fprintf(f, "<folder> %s\r\n", i.name.c_str()); else fprintf(f, "%llu  %04d-%02d-%02d %02d:%02d:%02d  %s\r\n", ((unsigned long long)i.high << 32) | i.low, s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond, i.name.c_str()); }
			std::string l = Lower(i.name); if (names[l]++) diff("listed twice by Mod Organizer", i.name); if (d == all.end()) continue; auto p = d->second.at.find(l); if (p == d->second.at.end()) { diff("missing from the list", i.name); continue; } Item& m = d->second.items[p->second];
			if (bool(m.attr & FILE_ATTRIBUTE_DIRECTORY) != dir) diff("a file for one, a folder for the other", i.name); else if (!dir && CompareFileTime(&m.time, &i.time)) diff("another version (time)", i.name); else if (!dir && (m.low != i.low || m.high != i.high)) diff("another version (size)", i.name);
		}
		if (d != all.end()) for (auto& i : d->second.items) if (!names.count(Lower(i.name))) diff("only in the list", i.name);
	}
	for (auto& d : all) if (!times.count(d.first)) { (Moving(d.first) ? moved : odd)++; if (f) fprintf(f, "! folder the game never asked for: %s\r\n", d.first.c_str()); if (!Moving(d.first) && odd <= 20) Say("different: the game never asked for %s", d.first.c_str()); }
	if (f) fclose(f); Say("WATCHED: the game asked for %d folders (%d more than once) and got %d files; the list had %d folders and %d files", folders, order, got, (int)all.size(), files); if (moved) Say("%d differences in places that change while the game starts (its own logs and shader files)", moved); Say(odd ? "RESULT: %d differences" : "RESULT: the list matches everything Skyrim asked for", odd); wrong = odd;
}
static DWORD WINAPI Check(void*) {
	if (watch) { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); Sleep(20000); size_t s = recording.rfind(L'\\'); who::End((s == std::wstring::npos ? L"" : recording.substr(0, s + 1)) + L"FasterStart who asks.txt"); EnterCriticalSection(&lock); if (served) Watched(); else Say("the game never used this listing"); LeaveCriticalSection(&lock); return 0; }
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); if (check) { Compare(""); if (FILE* f = _wfopen(note, L"wb")) { fprintf(f, "%smode = use\r\ncompare = %s\r\n%s = %016llx\r\n", head, always ? "always" : "when the mod list changes", wrong ? "off" : "checked", (unsigned long long)setup); fclose(f); } Say(wrong ? "compared %d files with Mod Organizer: %d differences, so this stays off until the mod list changes" : "compared %d files with Mod Organizer: the same", seen, wrong); }
	Sleep(2000); for (auto& o : open_) if (o.used) return 0; ready = -1; Sleep(2000); all.clear(); all.rehash(0); return 0;           // from here on the game's own way
}
static void Heard(Message* m) { static bool done; if (watch && m && who::on) { Say("message %u", m->type); if (m->type < 2) who::ListenAll(); } if (!m || m->type != 8 || done) return; done = true; Say("main menu ready; the game's listing took %.2f s for %d folders, %d questions left to Mod Organizer", served ? last - first : 0, served, watch ? served : passed); if (ready == 1) if (HANDLE h = CreateThread(nullptr, 0, Check, nullptr, 0, nullptr)) CloseHandle(h); }
static void (*where)(wchar_t*) = [](wchar_t* p) { GetModuleFileNameW(nullptr, p, MAX_PATH); if (wchar_t* s = wcsrchr(p, L'\\')) *s = 0; };                      // the game's folder
static bool Begin(uint8_t* g) {
	wchar_t p[MAX_PATH]; where(p); gameDir = p; HMODULE v = GetModuleHandleW(L"usvfs_x64.dll"); if (!v) { Say("OFF: not started from Mod Organizer"); return false; } GetModuleFileNameW(v, p, MAX_PATH); if (wchar_t* s = wcsrchr(p, L'\\')) *s = 0; home = p;
	if (const char* why = Setup()) { Say("OFF: %s", why); return false; } unsigned long long h = 0; InitializeCriticalSection(&lock); std::string n = "\n" + Text(note); watch = n.find("\nmode = use") == std::string::npos; always = n.find("\ncompare = always") != std::string::npos; size_t a = n.find("\noff = "), b = n.find("\nchecked = "); if (!watch && a != std::string::npos && sscanf(n.c_str() + a, "\noff = %llx", &h) == 1 && h == setup) { Say("OFF: the last comparison found differences with this mod list"); return false; }
	check = always || !(b != std::string::npos && sscanf(n.c_str() + b, "\nchecked = %llx", &h) == 1 && h == setup); built = CreateEventW(nullptr, TRUE, FALSE, nullptr); HANDLE t = built ? CreateThread(nullptr, 0, Build, nullptr, 0, nullptr) : nullptr; if (!t) return false; CloseHandle(t);
	if (watch) who::Begin(); if (!Attach(g)) { Say("OFF: the game's code isn't as expected"); return false; } Say(watch ? "WATCHING only: the game does its own listing" : "USING the list%s", check ? ", will be compared with Mod Organizer after the main menu opens" : ""); return true;
}
#ifndef TEST
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; wchar_t p[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p) == S_OK) { wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\"); recording = std::wstring(p) + L"FasterStart recording.txt"; wcscat(p, L"FasterStart.log"); out = _wfopen(p, L"w"); }
	if (!Begin((uint8_t*)GetModuleHandleW(nullptr))) return true; auto m = (Messaging*)skse->QueryInterface(5); if (m) m->RegisterListener(skse->GetPluginHandle(), "SKSE", Heard); return true;
}
#endif
