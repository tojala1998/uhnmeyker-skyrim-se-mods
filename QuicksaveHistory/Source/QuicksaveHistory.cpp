// Quicksave History - SKSE plugin for Skyrim Special Edition 1.6.1170 and 1.7.104
// The game keeps one quicksave per character and deletes it when the next is made. This keeps copies of the ones before it,
// so the Load menu lists the last few. The copies keep their original dates, so F9 still loads the newest.
// It only ever removes files it made itself (Quicksave1_*). Your saves and the game's own quicksave are never changed.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cwchar>
#include <algorithm>
#include <string>
#include <vector>

struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
struct Message { const char* sender; uint32_t type, dataLen; void* data; };
struct Messaging { uint32_t version; bool (*RegisterListener)(uint32_t, const char*, void (*)(Message*)); };
enum { kInterface_Messaging = 5, kPreLoadGame = 2, kSaveGame = 4 };
constexpr uint32_t kRuntime16 = (1u << 24) | (6u << 16) | (1170u << 4), kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 1, "QuicksaveHistory", "", "", 0, 0, { kRuntime16, kRuntime17, 0 }, 0 };

using W = std::wstring;
static CRITICAL_SECTION lock; static HANDLE wake; static FILE* logFile; static W dir, waiting; static ULONGLONG waitingFrom; static int keep = 5;
struct Guard { Guard() { EnterCriticalSection(&lock); } ~Guard() { LeaveCriticalSection(&lock); } };
static void Log(const wchar_t* f, ...) {
	if (!logFile) return; SYSTEMTIME t; GetLocalTime(&t); fwprintf(logFile, L"%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
	va_list a; va_start(a, f); vfwprintf(logFile, f, a); va_end(a); fputwc(L'\n', logFile); fflush(logFile);
}

// ---------------------------------------------------------------- names: Quicksave0_<character>_<n>_<name>_<place>_<time played>_<date>_<level>_<n>
static const wchar_t *kGame = L"Quicksave0_", *kCopy = L"Quicksave1_";
static bool Starts(const W& s, const wchar_t* p) { return s.compare(0, wcslen(p), p) == 0; }
static bool Exists(const W& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static W Tail(const W& n) { size_t i = n.find(L'_'); return i == W::npos ? L"" : n.substr(i + 1); }                       // everything after "Quicksave0_"
static W Character(const W& n) { W t = Tail(n); size_t i = t.find(L'_'); return i == 8 ? t.substr(0, 8) : L""; }
static W Date(const W& n) { size_t e = n.size(); for (int i = 0; i < 2; i++) { e = n.rfind(L'_', e - 1); if (e == W::npos || !e) return L""; }
	size_t s = n.rfind(L'_', e - 1); if (s == W::npos) return L""; W d = n.substr(s + 1, e - s - 1); return d.size() == 14 && d.find_first_not_of(L"0123456789") == W::npos ? d : L""; }
static bool Valid(const W& n) { return !Character(n).empty() && !Date(n).empty(); }
static std::vector<W> List(const W& start, const wchar_t* ext) {      // newest first, without the extension
	std::vector<W> r; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((dir + start + L"*" + ext).c_str(), &d); size_t x = wcslen(ext); if (h == INVALID_HANDLE_VALUE) return r;
	do { W n = d.cFileName; if (n.size() > x && !_wcsicmp(n.c_str() + n.size() - x, ext)) { n.resize(n.size() - x); if (Valid(n)) r.push_back(n); } } while (FindNextFileW(h, &d)); FindClose(h);
	std::sort(r.begin(), r.end(), [](const W& a, const W& b) { return Date(a) > Date(b); }); return r;
}

// ---------------------------------------------------------------- files
static bool Copy(const W& from, const W& to) {      // via a temporary name, so a half-written copy never shows up; keeps the original dates
	W t = to + L".tmp"; if (!CopyFileW(from.c_str(), t.c_str(), FALSE)) return false;
	WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExW(from.c_str(), GetFileExInfoStandard, &a)) { HANDLE h = CreateFileW(t.c_str(), FILE_WRITE_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, 0, nullptr);
		if (h != INVALID_HANDLE_VALUE) { SetFileTime(h, &a.ftCreationTime, &a.ftLastAccessTime, &a.ftLastWriteTime); CloseHandle(h); } }
	if (MoveFileExW(t.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) return true; DeleteFileW(t.c_str()); return false;
}
static void Remove(const W& copy, const wchar_t* suffix) { if (!Starts(copy, kCopy)) return; for (auto e : { L".ess", L".skse" }) DeleteFileW((dir + copy + e + suffix).c_str()); }

// Each finished quicksave gets a copy straight away, kept out of the Load menu by its ".next" ending. When the following
// quicksave starts, that copy gets its real ending. This way it makes no difference when the game deletes its own file.
static void Prepare(const W& game) {
	W c = kCopy + Tail(game); if (Exists(dir + c + L".ess.next") || !Exists(dir + game + L".ess")) return;
	if (Exists(dir + game + L".skse")) Copy(dir + game + L".skse", dir + c + L".skse.next");
	if (Copy(dir + game + L".ess", dir + c + L".ess.next")) Log(L"ready: %ls", c.c_str()); else Log(L"could not copy %ls (%lu)", game.c_str(), GetLastError());
}
static void Promote(const W& who) {      // a new quicksave is about to be written
	auto g = List(kGame + who + L"_", L".ess"); if (!g.empty()) Prepare(g[0]);
	for (auto& c : List(kCopy + who + L"_", L".ess.next")) {
		MoveFileExW((dir + c + L".skse.next").c_str(), (dir + c + L".skse").c_str(), MOVEFILE_REPLACE_EXISTING);
		if (MoveFileExW((dir + c + L".ess.next").c_str(), (dir + c + L".ess").c_str(), MOVEFILE_REPLACE_EXISTING)) Log(L"kept: %ls", c.c_str());
	}
}
static void Tidy(const W& who) {      // the game's own newest one counts as one of the "keep"
	int n = List(kGame + who + L"_", L".ess").empty() ? 0 : 1;
	for (auto& c : List(kCopy + who + L"_", L".ess")) {
		if (Exists(dir + kGame + Tail(c) + L".ess")) { Remove(c, L""); continue; }      // the game still has this one itself
		if (++n > keep) { Remove(c, L""); Log(L"dropped: %ls", c.c_str()); }
	}
	auto g = List(kGame + who + L"_", L".ess"); for (auto& c : List(kCopy + who + L"_", L".ess.next")) if (g.empty() || Tail(c) != Tail(g[0])) Remove(c, L".next");
}

static bool Finished(const W& name, ULONGLONG from) {      // written after "from", closed, and unchanged for 0.7 s
	ULONGLONG give = GetTickCount64() + 30000, quiet = GetTickCount64(), last = 0;
	while (GetTickCount64() < give) {
		{ Guard g; if (name != waiting) return false; }      // a newer quicksave has started
		Sleep(50); ULONGLONG sig = 0; bool ess = false, open = false;
		for (auto e : { L".ess", L".skse" }) { W p = dir + name + e; WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a)) continue;
			ULONGLONG w = ((ULONGLONG)a.ftLastWriteTime.dwHighDateTime << 32) | a.ftLastWriteTime.dwLowDateTime; if (w < from) continue; sig += w + a.nFileSizeLow;
			HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) open = true; else { CloseHandle(h); if (e[1] == L'e' && a.nFileSizeLow) ess = true; } }
		if (sig != last || open) { last = sig; quiet = GetTickCount64(); }
		if (ess && !open && GetTickCount64() - quiet >= 700) return true;
	}
	return false;
}
static DWORD WINAPI Worker(void*) {
	for (;;) {
		WaitForSingleObject(wake, INFINITE); W name; ULONGLONG from; { Guard g; name = waiting; from = waitingFrom; }
		if (from && !Finished(name, from)) { Log(L"not finished: %ls", name.c_str()); continue; }
		Guard g; if (name != waiting) continue; auto l = List(kGame + Character(name) + L"_", L".ess"); if (!l.empty()) { Prepare(l[0]); } if (from) Tidy(Character(name));
	}
}
static void OnMessage(Message* m) {
	if ((m->type != kSaveGame && m->type != kPreLoadGame) || !m->data) return;
	char s[1024] = ""; wchar_t w[1024] = L""; size_t n = std::min<size_t>(m->dataLen, sizeof s - 1); memcpy(s, m->data, n); s[n] = 0; MultiByteToWideChar(CP_ACP, 0, s, -1, w, 1024);
	W name = w; if (name.size() > 4 && !_wcsicmp(name.c_str() + name.size() - 4, L".ess")) name.resize(name.size() - 4); if (!Valid(name)) return;
	if (m->type == kSaveGame) { if (!Starts(name, kGame)) return; Guard g; Promote(Character(name)); FILETIME f; GetSystemTimeAsFileTime(&f); waiting = name; waitingFrom = ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }
	else { Guard g; waiting = name; waitingFrom = 0; }      // a character was loaded: make sure their last quicksave has its copy
	SetEvent(wake);
}
static void Start(const W& saves) { dir = saves; InitializeCriticalSection(&lock); wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); CloseHandle(CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr)); }

extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || (skse->runtimeVersion != kRuntime16 && skse->runtimeVersion != kRuntime17)) return false;
	wchar_t doc[MAX_PATH], sub[MAX_PATH] = L"", exe[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, doc)) return false; W d = W(doc) + L"\\My Games\\Skyrim Special Edition\\";
	logFile = _wfopen((d + L"SKSE\\QuicksaveHistory.log").c_str(), L"w"); GetModuleFileNameW(nullptr, exe, MAX_PATH); W g = exe; g.resize(g.rfind(L'\\') + 1);
	keep = std::clamp((int)GetPrivateProfileIntW(L"General", L"Keep", 5, (g + L"Data\\SKSE\\Plugins\\QuicksaveHistory.ini").c_str()), 1, 50); Log(L"Quicksave History 1.0.0, keeping %d", keep);
	for (auto f : { L"SkyrimCustom.ini", L"Skyrim.ini" }) { GetPrivateProfileStringW(L"General", L"sLocalSavePath", L"", sub, MAX_PATH, (d + f).c_str()); if (*sub) break; }
	W s = d + (*sub ? sub : L"Saves\\"); if (s.back() != L'\\' && s.back() != L'/') s += L'\\';
	auto* msg = (Messaging*)skse->QueryInterface(kInterface_Messaging); if (!msg) return false; Start(s); return msg->RegisterListener(skse->GetPluginHandle(), "SKSE", OnMessage);
}
