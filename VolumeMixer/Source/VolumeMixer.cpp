// Volume Mixer - SKSE plugin for Skyrim SE 1.7.104
// 1. The whole game can be made louder, up to 18 dB. A limiter on the last step keeps loud moments from distorting.
// 2. Every volume slider the game or a mod reports can be set here, is remembered (the game itself only remembers eight), and can go up to 18 dB over its maximum when unlocked.
// 3. Voices can be made a chosen percentage louder.
// Settings: Mod Configuration > Volume Mixer, or VolumeMixer.txt. The plugin fills in the list of sliders.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <mmreg.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cwchar>
#include <cmath>
#include <algorithm>
struct Message { const char* sender; uint32_t type, dataLen; void* data; };
struct Messaging { uint32_t version; bool (*RegisterListener)(uint32_t, const char*, void (*)(Message*)); };
struct SKSEInterface { uint32_t skseVersion, runtimeVersion, editorVersion, isEditor; void* (*QueryInterface)(uint32_t); uint32_t (*GetPluginHandle)(); uint32_t (*GetReleaseIndex)(); };
struct PluginVersionData { uint32_t dataVersion, pluginVersion; char name[256], author[256], supportEmail[252]; uint32_t independenceEx, independence, compatibleVersions[16], seVersionRequired; };
constexpr uint32_t kRuntime17 = (1u << 24) | (7u << 16) | (104u << 4);
extern "C" __declspec(dllexport) PluginVersionData SKSEPlugin_Version = { 1, 0x01000000, "Volume Mixer", "", "", 0, 0, { kRuntime17, 0 }, 0 };
static FILE* out; static volatile LONG lines; static wchar_t settings[MAX_PATH]; static uint8_t* game;
static void Say(const char* f, ...) { if (!out || InterlockedIncrement(&lines) > 600) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(out, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond); va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); fputc('\n', out); fflush(out); }
static float FromDb(float db) { return powf(10.0f, db / 20.0f); }
template <class T> static T& At(void* p, size_t o) { return *(T*)((uint8_t*)p + o); }

// ---- the limiter: everything the game plays goes through here last ----
static volatile float overall = 1.0f, lowestGain = 1.0f, loudest = 0.0f; static volatile LONG blocks;
struct Limiter {                                                                                     // looks 4 ms ahead, so the volume is already down when a peak arrives and nothing goes over the ceiling
	static constexpr int kMax = 1024, kChannels = 16; static constexpr float ceiling = 0.89f;       // -1 dB
	int channels = 0, ahead = 1, at = 0; float back = 0, held = 1, gain = 1, ramp = 0; double sum = 1; float line[kMax * kChannels], want[kMax], box[kMax];
	void Start(int ch, int rate) { channels = std::clamp(ch, 1, kChannels); ahead = std::clamp(rate * 4 / 1000, 1, kMax); back = 1 - expf(-1.0f / (0.20f * rate)); ramp = 1 - expf(-1.0f / (0.05f * rate)); gain = overall; Clear(); }
	void Clear() { at = 0; held = 1; sum = ahead; memset(line, 0, sizeof line); for (int i = 0; i < kMax; i++) want[i] = box[i] = 1; }
	void Run(const float* in, float* to, int frames) {
		float low = 1, top = 0; if (!channels) return;
		for (int n = 0; n < frames; n++, in += channels, to += channels) {
			gain += (overall - gain) * ramp; float peak = 0, *l = line + at * channels, x[kChannels];
			for (int c = 0; c < channels; c++) { float v = in[c] * gain; if (!(v > -1000 && v < 1000)) v = 0; x[c] = v; peak = std::max(peak, fabsf(v)); }
			float least = want[at]; want[at] = peak > ceiling ? ceiling / peak : 1; for (int i = 0; i < ahead; i++) least = std::min(least, want[i]);
			held = least < held ? least : std::min(least, held + (1 - held) * back); sum += held - box[at]; box[at] = held; if (!at) { sum = 0; for (int i = 0; i < ahead; i++) sum += box[i]; }
			float g = (float)(sum / ahead); for (int c = 0; c < channels; c++) { float v = l[c] * g; l[c] = x[c]; to[c] = std::clamp(v, -0.99f, 0.99f); } low = std::min(low, g); top = std::max(top, peak); at = (at + 1) % ahead;
		}
		if (low < lowestGain) lowestGain = low;
		if (top > loudest) loudest = top;
		InterlockedIncrement(&blocks);
	}
};
// XAudio2 2.7's effect interface, which is what Skyrim uses. The order of the functions is fixed.
struct Lock { const WAVEFORMATEX* format; uint32_t maxFrames; } __attribute__((packed)); struct Buffer { void* data; uint32_t flags, frames; } __attribute__((packed));
struct Registration { GUID id; wchar_t name[256], copyright[256]; uint32_t major, minor, flags, minIn, maxIn, minOut, maxOut; } __attribute__((packed));
static const GUID kEffect = { 0xA90BC001, 0xE897, 0xE897, { 0x55, 0xE4, 0x9E, 0x47, 0, 0, 0, 0 } }, kOurs = { 0x6b1f0c52, 0x3a7e, 0x4c19, { 0x9d, 0x21, 0x5e, 0x88, 0x40, 0x7b, 0x16, 0xc3 } };
static bool IsFloat(const WAVEFORMATEX* f) { return f && f->wBitsPerSample == 32 && f->nChannels <= Limiter::kChannels && (f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT || (f->wFormatTag == WAVE_FORMAT_EXTENSIBLE && ((const WAVEFORMATEXTENSIBLE*)f)->SubFormat.Data1 == WAVE_FORMAT_IEEE_FLOAT)); }
struct Effect {
	virtual HRESULT WINAPI QueryInterface(REFIID id, void** p) { if (!p) return E_POINTER; if (IsEqualGUID(id, kEffect) || IsEqualGUID(id, GUID{ 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } })) { *p = this; AddRef(); return S_OK; } *p = nullptr; return E_NOINTERFACE; }
	virtual ULONG WINAPI AddRef() { return InterlockedIncrement(&refs); }
	virtual ULONG WINAPI Release() { LONG n = InterlockedDecrement(&refs); if (!n) { this->~Effect(); HeapFree(GetProcessHeap(), 0, this); } return n; }
	virtual HRESULT WINAPI GetRegistrationProperties(Registration** p) { auto r = (Registration*)CoTaskMemAlloc(sizeof(Registration)); if (!r) return E_OUTOFMEMORY; memset(r, 0, sizeof *r); r->id = kOurs; wcscpy(r->name, L"Volume Mixer"); r->major = 1; r->flags = 0x1F; r->minIn = r->maxIn = r->minOut = r->maxOut = 1; *p = r; return S_OK; }
	virtual HRESULT WINAPI IsInputFormatSupported(const WAVEFORMATEX*, const WAVEFORMATEX* asked, WAVEFORMATEX** other) { if (other) *other = nullptr; return IsFloat(asked) ? S_OK : (HRESULT)0x88970001; }
	virtual HRESULT WINAPI IsOutputFormatSupported(const WAVEFORMATEX*, const WAVEFORMATEX* asked, WAVEFORMATEX** other) { if (other) *other = nullptr; return IsFloat(asked) ? S_OK : (HRESULT)0x88970001; }
	virtual HRESULT WINAPI Initialize(const void*, uint32_t) { return S_OK; }
	virtual void WINAPI Reset() { limiter.Clear(); }
	virtual HRESULT WINAPI LockForProcess(uint32_t, const Lock* in, uint32_t, const Lock*) { if (!in || !IsFloat(in->format)) return E_INVALIDARG; limiter.Start(in->format->nChannels, in->format->nSamplesPerSec); Say("limiter ready: %d channels at %lu Hz", in->format->nChannels, (unsigned long)in->format->nSamplesPerSec); return S_OK; }
	virtual void WINAPI UnlockForProcess() {}
	virtual void WINAPI Process(uint32_t, const Buffer* in, uint32_t, Buffer* to, BOOL on) {
		uint32_t n = in->frames; if (in->flags == 0) { memset(in->data, 0, (size_t)n * limiter.channels * 4); quiet += n; } else quiet = 0;                            // a silent block still has to push the last 4 ms out
		if (on) limiter.Run((const float*)in->data, (float*)to->data, n); else if (in->data != to->data) memcpy(to->data, in->data, (size_t)n * limiter.channels * 4);
		to->frames = n; to->flags = in->flags || quiet < (uint32_t)limiter.ahead + n;
	}
	virtual uint32_t WINAPI CalcInputFrames(uint32_t n) { return n; }
	virtual uint32_t WINAPI CalcOutputFrames(uint32_t n) { return n; }
	~Effect() = default; volatile LONG refs = 1; uint32_t quiet = 1 << 20; Limiter limiter;
};
struct ChainPart { void* effect; BOOL on; uint32_t channels; } __attribute__((packed)); struct Chain { uint32_t count; ChainPart* parts; } __attribute__((packed)); struct VoiceDetails { uint32_t flags, channels, rate; };
typedef HRESULT(WINAPI* CreateMaster_t)(void*, void**, uint32_t, uint32_t, uint32_t, uint32_t, const void*); static CreateMaster_t realMaster;
static HRESULT WINAPI CreateMaster(void* self, void** voice, uint32_t channels, uint32_t rate, uint32_t flags, uint32_t device, const void* chain) {
	HRESULT h = realMaster(self, voice, channels, rate, flags, device, chain); if (FAILED(h) || !voice || !*voice) return h; if (chain) { Say("overall boost: OFF, the sound output already has effects of its own"); return h; }
	void** t = *(void***)*voice; VoiceDetails d{}; ((void(WINAPI*)(void*, VoiceDetails*))t[0])(*voice, &d); if (!d.channels || d.channels > (uint32_t)Limiter::kChannels) { Say("overall boost: OFF, %u sound channels", d.channels); return h; }
	void* m = HeapAlloc(GetProcessHeap(), 0, sizeof(Effect)); if (!m) return h; auto e = new (m) Effect; ChainPart p = { e, TRUE, d.channels }; Chain c = { 1, &p }; HRESULT r = ((HRESULT(WINAPI*)(void*, const Chain*))t[2])(*voice, &c); e->Release();
	Say(SUCCEEDED(r) ? "overall boost: ready" : "overall boost: OFF, the effect was refused (0x%08lx)", (unsigned long)r); return h;
}
static bool HookOutput() {                                                                           // every XAudio2 2.7 object shares one table of functions, so an object of our own leads to it. It's kept, so the library stays loaded.
	static const GUID cls = { 0x5a508685, 0xa254, 0x4fba, { 0x9b, 0x82, 0x9a, 0x24, 0xb0, 0x03, 0x06, 0xaf } }, iid = { 0x8bcf1f58, 0x9fe7, 0x4583, { 0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb } };
	HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED); void* x = nullptr; HRESULT h = CoCreateInstance(cls, nullptr, CLSCTX_INPROC_SERVER, iid, &x); if (FAILED(h) || !x) { Say("overall boost: OFF, no XAudio2 2.7 (0x%08lx)", (unsigned long)h); if (SUCCEEDED(co)) CoUninitialize(); return false; }
	void** s = *(void***)x + 10; DWORD old; if (!VirtualProtect(s, 8, PAGE_READWRITE, &old)) return false; realMaster = (CreateMaster_t)*s; *s = (void*)CreateMaster; VirtualProtect(s, 8, old, &old); return true;
}

// ---- the sliders ----
struct Channel { void* form; void* category; char file[128], name[64]; uint32_t id; int volume, boost; volatile float times; float last; }; static Channel list[64]; static volatile int count; static volatile float voices = 1.0f; static void* voiceCategory;
static int overallDb = 0, voicePercent = 50; static bool voiceOn = false, unlocked = false, accepted = false;
struct Saved { char file[128]; uint32_t id; int volume, boost; }; static Saved saved[64]; static int savedCount;
static void** categoryTable;                                                                         // BGSSoundCategory's second table; the part the sounds point to starts 0x30 into the form
static float Louder(void* category) {
	float m = 1; for (int depth = 0; category && depth < 12 && *(void***)category == categoryTable; depth++) {
		for (int i = 0, n = count; i < n; i++) if (list[i].category == category) { m *= list[i].times; break; }
		if (category == voiceCategory) m *= voices;
		void* parent = At<void*>(category, 0x10); category = parent ? (uint8_t*)parent + 0x30 : nullptr;
	}
	return std::min(m, 16.0f);
}
typedef float (*Volume_t)(void*); static Volume_t SoundVolume; static volatile LONG updates, louderOnes, voiceOnes;
static void UpdateVolume(void* sound) {                                                              // the game's own function, with one more step. The game itself never goes over 100%.
	void* voice = At<void*>(sound, 0x128); if (!voice) return; float v = SoundVolume(sound), m = Louder(At<void*>(sound, 0xB0)); InterlockedIncrement(&updates); if (m != 1) InterlockedIncrement(&louderOnes);
	((HRESULT(WINAPI*)(void*, float, uint32_t))(*(void***)voice)[12])(voice, v * m, 0);
}
static bool HookSounds() {
	static const uint8_t code[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x99, 0x28, 0x01, 0x00, 0x00 }; void** s = (void**)(game + 0x1a21110) + 24; DWORD old;
	if (*s != game + 0xcdad60 || memcmp(game + 0xcdad60, code, sizeof code) || !VirtualProtect(s, 8, PAGE_READWRITE, &old)) return false; SoundVolume = (Volume_t)(game + 0xcd5410); *s = (void*)UpdateVolume; VirtualProtect(s, 8, old, &old); return true;
}
static void Work() { overall = FromDb((float)overallDb); voices = voiceOn ? 1 + voicePercent / 100.0f : 1.0f; for (int i = 0; i < count; i++) list[i].times = unlocked ? FromDb((float)list[i].boost) : 1.0f; }
static char text[32768], before[32768];
static bool ReadText() { FILE* f = _wfopen(settings, L"rb"); if (!f) return false; size_t n = fread(text, 1, sizeof text - 1, f); text[n] = 0; fclose(f); return n > 0; }
static void Parse() {
	savedCount = 0; for (char* l = text; l && *l; ) {
		char* e = strchr(l, '\n'); if (e) *e = 0; int n; if (sscanf(l, "overall boost = %d", &n) == 1) overallDb = std::clamp(n, 0, 18); else if (sscanf(l, "voice enhancer = %d", &n) == 1) voiceOn = n; else if (sscanf(l, "voices louder by = %d", &n) == 1) voicePercent = std::clamp(n, 0, 200); else if (sscanf(l, "unlock sliders = %d", &n) == 1) unlocked = n; else if (sscanf(l, "warning accepted = %d", &n) == 1) accepted = n;
		else if (savedCount < 64) { Saved& s = saved[savedCount]; if (sscanf(l, "slider = %127[^|]|%x|%d|%d", s.file, &s.id, &s.volume, &s.boost) == 4) { s.volume = std::clamp(s.volume, 0, 100); s.boost = std::clamp(s.boost, 0, 18); savedCount++; } }
		if (e) *e = '\n';
		l = e ? e + 1 : nullptr;
	}
}
static int Print(char* t, int size) {
	int n = snprintf(t, size, "; Volume Mixer settings. Also in the game: Mod Configuration > Volume Mixer.\n; decibels added to the whole game, 0 to 18. Peaks are held back so they don't distort, but this adds to the sliders below: 18 here and 18 there is 36, which is very loud\noverall boost = %d\n; 1 = voices are louder by the percentage below, 0 to 200\nvoice enhancer = %d\nvoices louder by = %d\n; 1 = the last number of each slider below is used\nunlock sliders = %d\n; 1 = the warning about loud settings was accepted in the game\nwarning accepted = %d\n; mod|number|volume in percent|decibels over 100%%, 0 to 18|name. The plugin fills in this list\n", overallDb, (int)voiceOn, voicePercent, (int)unlocked, (int)accepted);
	for (int i = 0; i < count && n < size - 300; i++) n += snprintf(t + n, size - n, "slider = %s|%06X|%d|%d|%s\n", list[i].file, list[i].id, list[i].volume, list[i].boost, list[i].name);
	return n;
}
static void Write() { static char t[32768]; int n = Print(t, sizeof t); if (!strcmp(t, before)) return; FILE* f = _wfopen(settings, L"wb"); if (!f) { Say("the settings file can't be written"); return; } fwrite(t, 1, n, f); fclose(f); strcpy(before, t); }
static float Now(Channel& c) { return At<float>(c.form, 0x50); }
static void Set(Channel& c) { float v = c.volume / 100.0f; if (fabsf(Now(c) - v) > 0.004f) ((void (*)(void*, float))(*(void***)c.category)[3])(c.category, v); c.last = Now(c); }
static void Take() { for (int i = 0; i < count; i++) for (int k = 0; k < savedCount; k++) if (saved[k].id == list[i].id && !_stricmp(saved[k].file, list[i].file)) { list[i].volume = saved[k].volume; list[i].boost = saved[k].boost; Set(list[i]); } Work(); }
static void Collect() {
	void* data = *(void**)(game + 0x219ded8); if (!data) return; void** forms = At<void**>(data, 0x10 + 0x18 * 0x82); uint32_t n = At<uint32_t>(data, 0x20 + 0x18 * 0x82); int k = 0;
	for (uint32_t i = 0; forms && i < n && i < 2000 && k < 64; i++) {
		void* f = forms[i]; if (!f || *(void***)((uint8_t*)f + 0x30) != categoryTable) continue; uint32_t id = At<uint32_t>(f, 0x14); if (id == 0x876BD) voiceCategory = (uint8_t*)f + 0x30; if (!(At<uint32_t>(f, 0x38) & 2)) continue;       // 2 = shown in the game's audio settings
		Channel& c = list[k]; const char* name = At<const char*>(f, 0x28); void** files = At<void**>(f, 0x08); const char* file = nullptr; if (files && At<uint32_t>(files, 0x08) && *files) file = (const char*)**(uint8_t***)files + 0x58;
		if (!name || !*name || !file || !*file) continue; c.form = f; c.category = (uint8_t*)f + 0x30; c.id = id >> 24 == 0xFE ? id & 0xFFF : id & 0xFFFFFF; snprintf(c.file, sizeof c.file, "%s", file); snprintf(c.name, sizeof c.name, "%s", name); for (char* p = c.name; *p; p++) if (*p == '|') *p = ' ';
		c.volume = (int)lroundf(std::clamp(Now(c), 0.0f, 1.0f) * 100); c.boost = 0; c.times = 1; c.last = Now(c); k++;
	}
	auto plain = [](const char* s) { return *s == '$' ? s + 1 : s; }; for (int i = 1; i < k; i++) for (int j = i; j > 0 && _stricmp(plain(list[j].name), plain(list[j - 1].name)) < 0; j--) { Channel t; memcpy((void*)&t, (void*)&list[j], sizeof t); memcpy((void*)&list[j], (void*)&list[j - 1], sizeof t); memcpy((void*)&list[j - 1], (void*)&t, sizeof t); }
	count = k; Say("%d volume sliders found", k); for (int i = 0; i < k; i++) Say("  %s (%s %06X): %d%%", list[i].name, list[i].file, list[i].id, list[i].volume);
}
static bool Paused() { void* ui = *(void**)(game + 0x219e5c0); return ui && At<uint32_t>(ui, 0x160) > 0; }
static volatile LONG again;
static void Tick() {
	static bool paused; if (InterlockedExchange(&again, 0)) for (int i = 0; i < count; i++) Set(list[i]);
	if (ReadText() && strcmp(text, before)) { strcpy(before, text); Parse(); Take(); Say("settings: overall +%d dB, voices %s%d%%, sliders %s", overallDb, voiceOn ? "+" : "off, +", voicePercent, unlocked ? "unlocked" : "locked"); }
	bool p = Paused(), changed = false; for (int i = 0; i < count; i++) { Channel& c = list[i]; float v = Now(c); if (v != c.last && p && paused) { c.volume = (int)lroundf(std::clamp(v, 0.0f, 1.0f) * 100); changed = true; Say("%s set to %d%% in the game's own settings", c.name, c.volume); } c.last = v; } paused = p; if (changed) Write();       // a script changing a volume while playing isn't the player's choice, so it isn't kept
}
static DWORD WINAPI Watch(void*) {
	for (int n = 1;; n++) { Tick(); if (n % 120 == 0) { LONG b = InterlockedExchange(&blocks, 0), u = InterlockedExchange(&updates, 0), l = InterlockedExchange(&louderOnes, 0); float g = lowestGain, t = loudest; lowestGain = 1; loudest = 0; if (b) Say("last minute: loudest %.1f dB before the limiter, held back at most %.1f dB, %ld volume updates, %ld boosted", 20 * log10f(std::max(t, 1e-5f)), -20 * log10f(std::max(g, 1e-5f)), u, l); } Sleep(500); }
}
static void Heard(Message* m) {
	static bool started; if (m->type == 8 && !started) { started = true; Collect(); Take(); Write(); CloseHandle(CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr)); }                                                                        // 8 = everything is loaded
	else if (m->type == 3 || m->type == 7) InterlockedExchange(&again, 1);                          // 3 = a save was loaded, 7 = new game
}
#ifndef TEST
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSEInterface* skse) {
	if (skse->isEditor || skse->runtimeVersion != kRuntime17) return false; game = (uint8_t*)GetModuleHandleW(nullptr); categoryTable = (void**)(game + 0x1835048);
	wchar_t p[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p) == S_OK) { wcscat(p, L"\\My Games\\Skyrim Special Edition\\SKSE\\VolumeMixer.log"); out = _wfopen(p, L"w"); }
	GetModuleFileNameW(nullptr, settings, MAX_PATH - 60); wcscpy(wcsrchr(settings, L'\\') + 1, L"Data\\SKSE\\Plugins\\VolumeMixer.txt"); Say("Volume Mixer 1.0.0"); if (ReadText()) Parse(); Work();
	HookOutput(); Say("sliders over 100%% and louder voices: %s", HookSounds() ? "ready" : "OFF, the game's code isn't as expected"); auto m = (Messaging*)skse->QueryInterface(5); if (m) m->RegisterListener(skse->GetPluginHandle(), "SKSE", Heard); return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
#endif
