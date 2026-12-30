// The reader: several messages per read, short messages, very quick presses, disconnects. test3 [seconds]: also reads the real controller for that long.
#define TEST
#include <windows.h>
static HWND mine; static HWND Front() { return mine ? mine : GetForegroundWindow(); }
#define GetForegroundWindow Front
#include "EdgeBinder.cpp"
static int bad, n; static void Ck(const char* s, bool ok) { n++; bad += !ok; printf("%s %s\n", ok ? "ok  " : "FAIL", s); }
static void Bt(uint8_t* r, uint8_t b0, uint8_t b2, uint8_t lx = 128) { memset(r, 0, 78); r[0] = 0x31; r[2] = lx; r[3] = r[4] = r[5] = 128; r[9] = 8 | b0; r[11] = b2; }
static void Fr(const Gamepad& g, uint8_t e) { Take(g, e, true); }
static uint8_t extraSeen, extraEnd; static DWORD WINAPI none(DWORD, XState*) { return 1167; }
int main(int c, char** v) {
	out = stdout; realGet = none; ps = 1; LONG seen = 31; uint8_t m[600]; Gamepad g; uint8_t e;
	Bt(m, 0x20, 0); Bt(m + 78, 0, 0x40, 200); Bt(m + 156, 0, 0, 255); Ck("three messages in one read are all used", TakeAll(m, 234, true, seen) == 3);
	Ck("the newest one gives sticks and buttons", pad.lx == 32767 && !pad.buttons && !extras);
	tapped = tappedExtras = 0; pad = {}; extras = 0; tapped = 0; Bt(m, 0x20, 0); Bt(m + 78, 0, 0x40); Bt(m + 156, 0, 0); for (int i = 0; i < 3; i++) { Parse(m + 78 * i, 78, true, g, e); Fr(g, e); }
	uint8_t x = NextFrame(); Ck("a back button pressed and released inside one read counts", x == 1); Ck("so does cross", frameTapped == 0x1000); Ck("both only for one frame", NextFrame() == 0 && frameTapped == 0);
	Bt(m, 0x20, 0x80); Parse(m, 78, true, g, e); Fr(g, e); Ck("a held button stays held", NextFrame() == 2 && NextFrame() == 2 && NextFrame() == 2 && pad.buttons == 0x1000);
	Bt(m, 0, 0); Parse(m, 78, true, g, e); Fr(g, e); Ck("and lets go", NextFrame() == 0 && !frameTapped && !pad.buttons);
	Bt(m, 0x20, 0x40); Parse(m, 78, true, g, e); Fr(g, e); Bt(m, 0, 0); Parse(m, 78, true, g, e); Fr(g, e); Sleep(400); Ck("a tap during a loading screen doesn't come out later", NextFrame() == 0 && !frameTapped);
	Bt(m, 0x20, 0x40); Parse(m, 78, true, g, e); Take(g, e, false); Bt(m, 0, 0); Parse(m, 78, true, g, e); Take(g, e, false); Ck("nor one made in another program", NextFrame() == 0 && !frameTapped);
	uint32_t p = packets; Bt(m, 0x20, 0); Parse(m, 78, true, g, e); Fr(g, e); Bt(m, 0, 0); Parse(m, 78, true, g, e); Fr(g, e); NextFrame(); uint32_t q = packets; NextFrame(); Ck("the change counter moves for a tap and its end", q > p && packets > q); NextFrame(); Ck("and rests afterwards", packets == q + 1);
	uint8_t s[78] = { 1, 128, 128, 128, 128, 8, 0, 0xF0 }; Ck("short message: its counter isn't four extra buttons", Parse(s, 78, true, g, e) && e == 0); s[7] = 0xFE; Ck("its touchpad click still counts", Parse(s, 78, true, g, e) && e == 16);
	uint8_t u[128] = { 1, 128, 128, 128, 128, 0, 0, 0, 8, 0, 0x40 }; memcpy(u + 64, u, 64); u[74] = 0x80; u[72] = 8; pad = {}; extras = 0; Ck("USB: two messages in one read", TakeAll(u, 128, false, seen) == 2 && extras == 2);
	Bt(m, 0x20, 0x40); Ck("cut off messages are refused", !Parse(m, 11, true, g, e) && !Parse(u, 10, false, g, e) && !Parse(s, 9, true, g, e)); Ck("smallest usable sizes pass", Parse(m, 12, true, g, e) && Parse(u, 11, false, g, e) && Parse(s, 10, true, g, e));
	Bt(m + 78, 0, 0x80); extras = 0; pad = {}; Ck("a cut off second message is left out", TakeAll(m, 83, true, seen) == 1 && extras == 1); Ck("an empty read changes nothing", !TakeAll(m, 0, true, seen) && extras == 1);
	Fr(pad, 3); Release(); Ck("disconnecting lets go of everything", !pad.buttons && !pad.lx && !extras && !tapped && !tappedExtras && NextFrame() == 0);
	button = [](void*, uint32_t id, float, bool w, bool i) { if (id == 0x0400) { extraSeen += i && !w; extraEnd += w && !i; } }; static XState st; static int cross; nextPoll = [](void*, float) { GetState(0, &st); GetState(0, &st); cross += (st.pad.buttons & 0x1000) != 0; }; live = 1;
	auto tap = [](uint16_t b, uint8_t x) { extraSeen = extraEnd = cross = 0; Gamepad q{}; q.buttons = b; Take(q, x, InFront()); Take({}, 0, InFront()); for (int i = 0; i < 4; i++) Poll(nullptr, 0.01f); };
	tap(0x1000, 1); Ck("another window in front: the game gets nothing", !extraSeen && !cross);
	mine = CreateWindowA("STATIC", "", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, 0, 0); Ck("(the test's window counts as in front)", InFront());
	tap(0x1000, 1); Ck("game in front: a quick back button tap gives one press and one release", extraSeen == 1 && extraEnd == 1); Ck("a quick cross tap reaches the game for exactly one frame", cross == 1);
	actsAs[0] = 1; tap(0, 1); Ck("a back button set to copy cross: cross once, no press of its own", cross == 1 && !extraSeen); actsAs[0] = 0; Poll(nullptr, 0.01f);
	Take({}, 1, true); extraSeen = extraEnd = 0; for (int i = 0; i < 5; i++) Poll(nullptr, 0.01f); Ck("holding gives one press and no release", extraSeen == 1 && !extraEnd); Release(); live = 0; Poll(nullptr, 0.01f); Ck("controller gone while holding: the game gets the release", extraEnd == 1); mine = 0;
	printf("%d checks, %d failed\n", n, bad); int sec = c > 1 ? atoi(v[1]) : 0; if (!sec) return bad;
	Release(); seen = 0; CloseHandle(CreateThread(nullptr, 0, Read, nullptr, 0, nullptr)); uint32_t a = packets; Sleep(sec * 1000); printf("real controller: live %ld, %u changes in %d s, sticks %d %d %d %d, buttons %04x extras %x\n", live, packets - a, sec, pad.lx, pad.ly, pad.rx, pad.ry, pad.buttons, extras); return bad;
}
