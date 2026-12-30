// tests the plugin with made-up people and items: g++ -std=c++17 -O1 -w -static -DTEST -o test.exe test_UnderwearBySex.cpp -lshell32 -lole32
#include "UnderwearBySex.cpp"
#include <set>
#include <cassert>
#include <thread>
struct Form { alignas(16) uint8_t b[0x400] = {}; }; struct Node { void* i; Node* n; }; struct Extra { void* vt; void* next; void* changes; }; struct Changes { Node* first; void* owner; };
static uint32_t T15(void*) { return 0x15; } static uint32_t T2(void*) { return 2; } static void* vt15[2] = { nullptr, (void*)T15 }; static void* vt2[2] = { nullptr, (void*)T2 };
static int checks, bad; static void Is(bool ok, const char* w) { checks++; if (!ok) { bad++; printf("FAILED %s\n", w); } }
static std::map<uint32_t, void*> all; static void* Find(uint32_t id) { auto i = all.find(id); return i == all.end() ? nullptr : i->second; }
static void* Thing(const char* name, uint32_t id, uint32_t slots = 4) { Form* f = new Form; At<uint8_t>(f, 0x1A) = kArmor; At<uint32_t>(f, 0x14) = id; At<const char*>(f, 0x38) = name; At<uint32_t>(f, 0x1B0) = 0xABBE69B0; At<uint32_t>(f, 0x1B8) = slots;       // as read from the running game
	all[id] = f; return f; }
static int given; static void* lastGiven; static bool child;
struct Person_ { Form a, npc, race, kw; Changes ch{}; Extra e1{}, e2{}; void* kws[1]; void** vt; uint8_t biped[0x1000] = {}; };
static void Put(void* actor, void* form) { Person_* p = (Person_*)actor; uint8_t* it = (uint8_t*)calloc(1, 0x20); At<void*>(it, 0) = form; At<int32_t>(it, 0x10) = 1; p->ch.first = new Node{ it, p->ch.first }; }
static void AddV(void* a, void* f, void* x, int32_t n, void* from) { given++; lastGiven = f; Is(!x && n == 1 && !from, "add arguments"); Put(a, f); }
static bool ChildV(void*) { return child; } static void* BipedV(void* a) { return (uint8_t*)a + 0x268; }
static int removed, away; static void* RemV(void* a, void* r, void* f, int32_t n, uint32_t w, void* x, void* to, const void* at, const void* turn) {
	if (!to) { Is(!w && !x && !at && !turn && n > 0, "take-away arguments"); int left = n; for (Node* e = ((Person_*)a)->ch.first; e; e = e->n) if (e->i && At<void*>(e->i, 0) == f && left > 0) { int32_t& c = At<int32_t>(e->i, 0x10); int t = c < left ? c : left; c -= t; left -= t; } Is(!left, "had that many"); away += n; return r; }
	removed++; Is(n == 3 && w == 7 && x == (void*)5 && at == (void*)8 && turn == (void*)9, "remove arguments passed on"); return r; }
static void* vtable[0x100];
static Person_* Make(int sex, uint32_t id, bool follower = false, bool person = true) {
	Person_* p = new Person_; At<void*>(&p->a, 0) = vtable; At<uint32_t>(&p->a, 0x14) = id; At<uint8_t>(&p->a, 0x1A) = kActor; At<void*>(&p->a, 0x40) = &p->npc; At<uint8_t>(&p->npc, 0x1A) = kNpc; At<uint32_t>(&p->npc, 0x38) = 0x10 | sex; At<void*>(&p->npc, 0x158) = &p->race;
	At<uint8_t>(&p->race, 0x1A) = 14; At<uint32_t>(&p->kw, 0x14) = person ? 0x13794 : 0x13796; p->kws[0] = &p->kw; At<void*>(&p->race, 0x78) = p->kws; At<uint32_t>(&p->race, 0x80) = 1; At<uint32_t>(&p->a, 0xE8) = follower ? 1u << 26 : 0;
	p->ch.owner = p; p->e2 = { vt15, nullptr, &p->ch }; p->e1 = { vt2, &p->e2, nullptr }; At<void*>(&p->a, 0x78) = &p->e1; At<void*>(&p->a, 0x268) = p->biped; return p;
}
static void Wear(Person_* p, void* f) { At<void*>(p->biped, 0x10 + 2 * 0x78) = f; }
static int worn; static void* lastWorn; static uint64_t sum;
static void Real(void* m, void* a, void* f, void* x, uint32_t c, const void* s, bool q, bool fo, bool so, bool n) { worn++; lastWorn = f; sum = (uint64_t)m + c + (uint64_t)s + q + 2 * fo + 4 * so + 8 * n; }
static int boxes; static std::string text; static void Box(const char* t, void* cb, uint32_t a, uint32_t b, uint32_t c, const char* ok, const char* none) { boxes++; text = t; Is(!cb && !a && b == 4 && c == 10 && !strcmp(ok, "OK") && !none, "box arguments"); }
static void Run(TaskDelegate* t) { t->Run(); t->Dispose(); }
static int Has(Person_* p, void* f) { int n = 0; for (Node* e = p->ch.first; e; e = e->n) if (At<void*>(e->i, 0) == f) n += At<int32_t>(e->i, 0x10); return n; }
static uint32_t TWorn(void*) { return 0x16; }
int main() {
	InitializeCriticalSection(&lock); static Tasks t{ 1, Run }; tasks = &t; ShowBox = Box; for (auto& v : vtable) v = nullptr; vtable[0x5A] = (void*)AddV; vtable[0x5E] = (void*)ChildV; vtable[0x7F] = (void*)BipedV; vtable[0x56] = (void*)RemV; FindForm = Find; characterVt = vtable; nextRemove = RemV;
	void* clothes = Thing("Farm Clothes", 0x100), *boots = Thing("Boots", 0x101, 0x80), *none = Thing("No Underwear", 0x102); nothing = none; std::set<void*> men, women;
	for (int i = 0; i < 39; i++) { char* n = new char[64]; sprintf(n, "Undergarments - Boxers, %d", i); void* f = Thing(n, 0x1000 + i); items[0].push_back({ 0, 1, n, f, 0, nullptr }); men.insert(f); }
	for (int i = 0; i < 100; i++) { char* n = new char[64]; sprintf(n, "UNDERGARMENTS - Lace %d", i); void* f = Thing(n, 0x2000 + i); items[1].push_back({ 0, 2, n, f, 0, Thing(n, 0x4000 + i, 0x4400000) }); women.insert(f); }
	ready = true; Person_* you = Make(1, 0x14);
	// the hook, on a stand-in with the same first bytes as the game's function
	uint8_t* code = (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); static const uint8_t k[] = { 0x48,0x85,0xD2,0x0F,0x84,0xC3,0x01,0,0,0x48,0x8B,0xC4,0xFF,0x25,0,0,0,0 }; memcpy(code, k, sizeof k); void* r = (void*)Real; memcpy(code + sizeof k, &r, 8); code[9 + 0x1C3] = 0xC3;
	Equip_t game = (Equip_t)code; game((void*)1, you, clothes, nullptr, 1, nullptr, 0, 0, 0, 0); Is(worn == 1, "stand-in works"); Is(HookEquip(code), "hook goes in"); Is(!HookEquip(code), "won't go in twice");
	game((void*)1000, you, clothes, nullptr, 7, (void*)100, true, false, true, true); Is(worn == 2 && lastWorn == clothes && sum == 1000 + 7 + 100 + 1 + 4 + 8, "ordinary clothes pass through with every argument"); game((void*)1, nullptr, clothes, nullptr, 1, nullptr, 0, 0, 0, 0); game((void*)1, you, nullptr, nullptr, 1, nullptr, 0, 0, 0, 0); Is(worn == 3, "no person: nothing, no item: passed on");
	// you
	void* boxers = *men.begin(), *lace = *women.begin(); auto put = [&](Person_* p, void* f) { int w = worn; game((void*)1, p, f, nullptr, 1, nullptr, 1, 0, 1, 0); return worn > w; };
	Is(put(you, lace) && lastWorn == Under(lace) && lastWorn && given == 1, "your set goes on under your clothes"); given = 0; paid.clear(); Is(!put(you, boxers) && boxes == 1 && text == TOLD_WOMAN, "woman, boxers: message"); put(you, boxers); Is(boxes == 1, "double press: one message"); Sleep(750); put(you, boxers); Is(boxes == 2, "trying again shows it again"); Is(put(you, none), "going without is fine");
	Person_* him = Make(0, 0x14); Sleep(750); int b0 = boxes; for (const char* n : { "Bra - Tank Top Red", "Underwear - Shorts Blue", "Garter Belt - Red Lace", "Stockings - Red Lace", "Undergarments - Red Lace Set" }) { Is(!put(him, Thing(n, 0x3000)), n); Is(boxes == ++b0 && text == TOLD_MAN, "man: message"); Sleep(750); } Is(put(him, boxers), "man wears boxers");
	// followers
	Person_* pal = Make(0, 0x500, true); Is(!put(pal, lace) && boxes == b0 + 1 && !given, "follower: message, nothing swapped"); Sleep(750); Is(!put(pal, lace) && boxes == b0 + 1, "follower keeps trying: told once"); BeforeRemove(pal, clothes, you); Is(!given, "follower gets nothing");
	// everyone else
	for (int s = 0; s < 2; s++) {
		int without = 0; std::set<void*> seen; for (int i = 0; i < 20000; i++) {
			given = 0; Person_* p = Make(s, 0x600 + i); Wear(p, clothes); void* ret = (void*)4; int rm = removed; Is(RemoveItem(p, ret, clothes, 3, 7, (void*)5, you, (void*)8, (void*)9) == ret && removed == rm + 1, "removal goes on");
			Is(given == 1, "gets one item"); if (lastGiven == none) without++; else { Is((s ? women : men).count(lastGiven), "right kind"); seen.insert(lastGiven); }
			if (i < 300) { Wear(p, lastGiven); void* f = lastGiven; BeforeRemove(p, f, you); Is(given == 1, "taking the underwear gives nothing new"); Wear(p, clothes); BeforeRemove(p, clothes, you); Is(given == 1, "dressed and robbed again: no second one"); }
			for (Node* n = p->ch.first; n;) { Node* x = n->n; free(n->i); delete n; n = x; } delete p;
		}
		Is(seen.size() == (s ? women : men).size(), "every item turns up"); Is(without > 1800 && without < 2200, "about one in ten without"); printf("%s: %zu different, %.1f%% without\n", s ? "women" : "men", seen.size(), without / 200.0);
	}
	auto nope = [&](Person_* p, void* f, void* to, const char* w) { given = 0; BeforeRemove(p, f, to); Is(!given, w); };
	Person_* p = Make(0, 0x700); nope(p, clothes, you, "clothes that weren't worn"); Wear(p, clothes); nope(p, clothes, nullptr, "not taken by you"); nope(p, clothes, pal, "taken by someone else"); nope(p, boots, you, "boots"); child = true; nope(p, clothes, you, "child"); child = false; Person_* d = Make(0, 0x701, false, false); Wear(d, clothes); nope(d, clothes, you, "draugr"); At<void*>(&p->a, 0x268) = nullptr; nope(p, clothes, you, "not loaded");
	Person_* g = Make(0, 0x702); all[0x702] = g; Put(g, lace); away = 0; b0 = boxes; given = 0; Is(put(g, lace) && men.count(lastWorn) && given == 1 && boxes == b0, "guard with a women's set gets boxers, no message"); void* first = lastWorn; Is(put(g, lace) && lastWorn == first && given == 1, "and keeps the same ones"); Is(away == 1 && !Has(g, lace) && Has(g, first) == 1, "the women's set is gone from the guard"); Is(!put(g, Thing("Bra - X", 9)) && given == 1, "single women's piece on a man: nothing");
	Person_* w = Make(1, 0x703); given = 0; Is(put(w, boxers) && women.count(lastWorn) && given == 1, "woman with boxers gets a women's set");
	// the player's sets
	Person_* me = Make(1, 0x14); void* mp = me; playerPtr = &mp; Form ui; void* up = &ui; uiPtr = &up; void* mgr = (void*)1; managerPtr = &mgr; At<void*>(&me->a, 0x68) = me; void *s1 = items[1][3].form, *u1 = items[1][3].under, *s2 = items[1][4].form, *u2 = items[1][4].under; auto it = women.begin(); (void)it;
	Put(me, clothes); Put(me, s1); At<int32_t>(me->ch.first->i, 0x10) = 3; Put(me, s2); given = away = 0; int ww = worn; At<uint32_t>(&ui, 0x160) = 1; SwapSets(); Is(!given && !away, "nothing moves while a menu is open"); At<uint32_t>(&ui, 0x160) = 0;
	SwapSets(); SwapSets(); SwapSets(); SwapSets(); Is(!Has(me, s1) && !Has(me, s2) && Has(me, u1) == 3 && Has(me, u2) == 1 && Has(me, clothes) == 1 && given == 4 && away == 4 && worn == ww, "sets are swapped one for one, clothes stay");
	Put(me, s1); At<uint32_t>(&ui, 0x160) = 1; for (Node* e = me->ch.first; e; e = e->n) if (At<void*>(e->i, 0) == u1) At<int32_t>(e->i, 0x10) = 0; given = away = 0; Is(put(me, s1) && lastWorn == u1 && put(me, s1) && lastWorn == u1 && given == 1, "put on in the loot menu: goes under, given once"); At<uint32_t>(&ui, 0x160) = 0; SwapSets(); Is(Has(me, u1) == 1 && !Has(me, s1) && given == 1 && away == 1, "no second one after the menu closes"); SwapSets(); Is(paid.empty(), "nothing owed");
	Put(me, s2); void* wv[2] = { nullptr, (void*)TWorn }; struct X { void* vt; void* next; } wx{ wv, nullptr }; struct L { void* vt; void* first; } wl{ nullptr, &wx }; Node wn{ &wl, nullptr }; At<void*>(me->ch.first->i, 8) = &wn; ww = worn; SwapSets(); Is(worn == ww + 1 && lastWorn == u2, "a set you're wearing now stays on, under your clothes"); Is(put(me, u2) && lastWorn == u2, "the under-clothes version is worn as it is");
	// everyone has a fixed set
	auto pick = [&](uint32_t id, int s) { Person_* x = Make(s, id); void* f = Pick(x, s, true); delete x; return f; };
	std::map<void*, int> times; int moved = 0, other = 0, wrongWay = 0; void* before[20000]; for (int i = 0; i < 20000; i++) { before[i] = pick(0x10000 + i, 1); times[before[i]]++; Is(pick(0x10000 + i, 1) == before[i], "same person, same set"); }
	for (int i = 0; i < 500; i++) { Is(pick(0x05010000 + i, 1) == pick(0x2A010000 + i, 1), "load order doesn't matter"); Is(pick(0xFE001800 + i, 1) == pick(0xFE0C3800 + i, 1), "nor for light plugins"); if (pick(0xFF000800 + i, 1) != pick(0xFF000801 + i, 1)) other++; } Is(other > 400, "neighbors differ");
	for (auto& t : times) if (t.first != none) Is(t.second > 110 && t.second < 250, "sets are spread evenly");
	// a new game shuffles, the save remembers, old saves keep the plain order
	static std::vector<uint32_t> file; static bool read; static Saver sv{}; sv.WriteRecord = [](uint32_t t, uint32_t v, const void* d, uint32_t n) { file = { t, v, n, *(const uint32_t*)d }; read = false; return true; };
	sv.GetNextRecordInfo = [](uint32_t* t, uint32_t* v, uint32_t* n) { if (read || file.empty()) return false; *t = file[0]; *v = file[1]; *n = file[2]; read = true; return true; }; sv.ReadRecordData = [](void* d, uint32_t n) { memcpy(d, &file[3], 4); return n; };
	std::set<uint32_t> numbers; double sameSets = 0; for (int g = 0; g < 20; g++) {
		NewShuffle(); numbers.insert(shuffle); uint32_t mine = shuffle; std::vector<void*> now; int nude = 0; for (int i = 0; i < 2000; i++) { now.push_back(pick(0x10000 + i, 1)); sameSets += now[i] == before[i]; nude += now[i] == none; } Is(nude > 130 && nude < 270, "one in ten in every game");
		OnSave(&sv); shuffle = 0; OnLoad(&sv); Is(shuffle == mine, "the save remembers"); for (int i = 0; i < 2000; i++) Is(pick(0x10000 + i, 1) == now[i], "same after a reload"); }
	Is(numbers.size() == 20, "every game its own number"); Is(sameSets / 40000 < .04, "games differ"); printf("same set in another game: %.1f%%\n", sameSets / 400);
	file.clear(); shuffle = 0; OnLoad(&sv); Is(shuffle == 0 && pick(0x10000, 1) == before[0], "old saves");
	void* extra = Thing("Undergarments - Extra", 0x9000); items[1].push_back({ 0, 2, "Undergarments - Extra", extra, 0, nullptr }); for (int i = 0; i < 20000; i++) { void* f = pick(0x10000 + i, 1); if (f != before[i]) { moved++; if (f != extra) wrongWay++; } } Is(moved > 110 && moved < 250 && !wrongWay, "a new set only changes who gets it");
	items[1].back().weight = 20; int heavy = 0; for (int i = 0; i < 20000; i++) heavy += pick(0x10000 + i, 1) == extra; Is(heavy > 1450 && heavy < 1850, "heavier sets come up more often"); items[1].pop_back();
	printf("%d checks, %d failed\n", checks, bad); return bad;
}
