#include "SmoothMoves.cpp"
static uint8_t pl[0x1000], who3[0x300], who1[0x300], npc[0x300]; static void* me = pl; static int fails;
static void check(const char* w, bool ok) { printf("  %-92s %s\n", w, ok ? "ok" : "FAIL"); if (!ok) fails++; }
struct Anim { uint8_t clip[0x110] = {}, control[0x100] = {}, binding[0x40] = {}, anim[0x40] = {}; float d; Feet f;
	Anim(const char* own, float dur) : d(dur) { At<const char*>(clip, 0x38) = At<const char*>(clip, 0x48) = _strdup(own); At<void*>(clip, 0x88) = control; At<void*>(control, 0x38) = binding; At<void*>(binding, 0x18) = anim; At<float>(anim, 0x14) = dur; f = FeetOf(own); }
	float& t() { return At<float>(clip, 0xF0); } float gait() { return Gait(f, t() / d); } };
static void gameClip(void* c, void*, float dt) { float& t = At<float>(c, 0xF0); t += dt; float d = Length(c); while (t >= d) t -= d; }
static float apart(float a, float b) { return fabsf(Off(a - b)); }
int main() {
	logFile = stdout; player = &me; nextClip = gameClip; At<void*>(who3, 0xB0) = me; At<void*>(who1, 0xB0) = me; void *c3 = who3, *c1 = who1, *cn = npc; const float dt = 1 / 116.f; auto tick = [] { frameCount = frameCount + 1; };
	auto fresh = [] { strides[0] = strides[1] = Stride(); strides[0].times = strides[1].times = 99; };
	bool none = true; for (const char* n : { "MT_RunForwardCameraBob", "MT_SprintForward_CameraControl", "SneakRun ForwardRoll", "StaffMagic_1stP_Run", "shd BlockBashSprint", "MT_Idle", "1HM_AttackPowerForwardSprint", "HorseSprint", "MT_TurnLeft" }) none = none && !FeetOf(n).kind; check("camera, sneak, attack and first-person ones are left alone", none);
	for (int on = 0; on < 2; on++) for (const char* sn : { "MT_SprintForward", "Sprint2HM", "DW_SprintForwardSword" }) for (const char* rn : { "MT_RunForward", "MT_WalkForward", "1HM_RunForward" }) for (int order = 0; order < 2; order++) for (int engine = 0; engine < 2; engine++) {
		matchSteps = on; pace = 1.1f; float worst = 0, jump = 0, stop = 0; for (int i = 0; i < 40; i++) { fresh(); Anim r(rn, strstr(rn, "Walk") ? 1.1333f : .6333f), s(sn, .6f); r.t() = i / 40.f * r.d; for (int k = 0; k < 9; k++) { tick(); Clip(r.clip, &c3, dt); }
			for (int k = 0; k < 70; k++) { tick(); float was = s.t(); if (k < 23 && !order) Clip(r.clip, &c3, dt); Clip(s.clip, &c3, dt); if (k < 23 && order) Clip(r.clip, &c3, dt); if (k > 1) jump = fmaxf(jump, fabsf(Off((s.t() - was) / .6f) * .6f - dt * 1.1f)); if (k == 1) worst = fmaxf(worst, apart(r.gait(), s.gait())); if (!k && engine) s.t() = .3f; }
			r.t() = 0; for (int k = 0; k < 23; k++) { tick(); float a = r.t(); Clip(r.clip, &c3, dt); Clip(s.clip, &c3, dt); stop = fmaxf(stop, fabsf(r.t() - a - dt)); } }
		if (on ? worst > .045f || jump > 1e-4f || stop > 1e-4f : worst < .4f || jump > 1e-4f) { printf("%s %s order %d engine %d: %.3f %.5f %.5f\n", sn, rn, order, engine, worst, jump, stop); check(on ? "lined up from every place, then left alone, stop untouched" : "without it, up to half a stride off", false); } }
	check("9 pairs, both orders, with and without the game moving it: lined up, then not touched", !fails);
	matchSteps = true; pace = 1; { fresh(); Anim s("MT_SprintForward", .6f); tick(); Clip(s.clip, &c3, dt); check("a sprint from standing starts as the game does it", s.t() == dt); }
	{ fresh(); Anim s("MT_SprintForward", .6f), r("MT_RunForward", .6333f); r.t() = .3f; tick(); Clip(r.clip, &cn, dt); Clip(s.clip, &cn, dt); check("other people are left alone", s.t() == dt); }
	{ fresh(); Anim a("MT_RunForward", .6333f), b("MT_RunForward", .6333f), s("MT_SprintForward", .6f); a.t() = .1f; b.t() = .4f; for (int k = 0; k < 5; k++) { tick(); Clip(a.clip, &c3, dt); Clip(b.clip, &c1, dt); } tick(); Clip(a.clip, &c3, dt); Clip(b.clip, &c1, dt); Clip(s.clip, &c3, dt); check("first and third person keep their own stride", apart(s.gait(), a.gait()) < .03f); }
	{ fresh(); Anim s("MT_SprintForward", .6f), r("MT_RunForward", .6333f); r.t() = .2f; tick(); Clip(r.clip, &c3, dt); void* c = s.control; At<void*>(s.clip, 0x88) = nullptr; nextClip = [](void*, void*, float) {}; tick(); Clip(s.clip, &c3, dt); check("an animation that isn't loaded yet is no problem", c != nullptr); nextClip = gameClip; }
	puts("the log lines, for a 23-frame mix and for none:"); for (int n : { 23, 0 }) { fresh(); strides[0].times = strides[1].times = 0; Anim r("MT_RunForward", .6333f), s("MT_SprintForward", .6f); r.t() = .3f; for (int k = 0; k < 9; k++) { tick(); Clip(r.clip, &c3, dt); } for (int k = 0; k < 40; k++) { tick(); if (k < n) Clip(r.clip, &c3, dt); Clip(s.clip, &c3, dt); } }
	printf("%d failed\n", fails); return fails; }
