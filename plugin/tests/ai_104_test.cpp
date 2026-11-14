// ai_104: the spawner and nest AIs (#104): every branch of the C++ AI functions against a model of the 1.09d functions, and the
// table-slot install with its byte checks.
#include <D2RLPlugin/api.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

void InstallAi104(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace ai104 {
using Ctl = uint64_t;
using ThinkFn = void (*)(void* game, void* unit, Ctl* ctl) noexcept;
struct Api {
	int (*unitMode)(void* unit) noexcept;
	void (*setMode)(void* game, void* unit, int mode, int a, uint64_t b) noexcept;
	void (*idle)(void* game, void* unit, int frames) noexcept;
	void (*delay)(void* game, void* unit, int frames) noexcept;
	void* (*skillRec)(uint32_t diff, int skill) noexcept;
	ThinkFn evilHoleThink;
	ThinkFn invisoThink;
	ThinkFn nestThink;
	ThinkFn minionThink;
};
extern Api g_api;
void BoneWallInit(void*, void*, Ctl*) noexcept;
void BoneWallThink(void*, void*, Ctl*) noexcept;
void EvilHoleInit(void*, void*, Ctl*) noexcept;
void EvilHoleThink(void*, void*, Ctl*) noexcept;
void InvisoInit(void*, void*, Ctl*) noexcept;
void InvisoThink(void*, void*, Ctl*) noexcept;
void NestThink(void*, void*, Ctl*) noexcept;
void NestInit(void*, void*, Ctl*) noexcept;
void MinionInit(void*, void*, Ctl*) noexcept;
void MinionThink(void*, void*, Ctl*) noexcept;
constexpr uint64_t TableRva = 0x2396e90;
}  // namespace ai104

namespace {

using namespace ai104;

int g_failures = 0;
void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// The calls an AI function made, as text: "mode10 delay20".
std::string g_calls;
int g_unitMode = 0;
char g_skillRec[0x200];
bool g_noSkillRec = false;
int g_engineCalls = 0;
int g_engineT0 = 0;

int FakeUnitMode(void*) noexcept { return g_unitMode; }
void FakeSetMode(void*, void*, int mode, int, uint64_t) noexcept { g_calls += "mode" + std::to_string(mode) + " "; }
void FakeIdle(void*, void*, int n) noexcept { g_calls += "idle" + std::to_string(n) + " "; }
void FakeDelay(void*, void*, int n) noexcept { g_calls += "delay" + std::to_string(n) + " "; }
void* FakeSkillRec(uint32_t, int skill) noexcept { return (skill == 78 && !g_noSkillRec) ? g_skillRec : nullptr; }
char g_state[0x80];
void FakeEngine(void*, void*, Ctl* ctl) noexcept {
	++g_engineCalls;
	g_engineT0 = *reinterpret_cast<int*>(reinterpret_cast<char*>(ctl[0]) + 0x44);
	g_calls += "engine ";
}

struct World {
	char game[0x200] {};
	char unit[0x20] {};
	char row[0x200] {};
	Ctl ctl[8] {};
	World(int frame, uint32_t cls) {
		*reinterpret_cast<int*>(game + 0x170) = frame;
		*reinterpret_cast<uint32_t*>(unit + 4) = cls;
		std::memset(g_state, 0, sizeof(g_state));
		ctl[0] = reinterpret_cast<uint64_t>(g_state);
		ctl[5] = reinterpret_cast<uint64_t>(row);
		g_calls.clear();
		g_engineCalls = 0;
	}
	void Aip(int n, int16_t v) { *reinterpret_cast<int16_t*>(row + 0x90 + 6 * (n - 1)) = v; }
	int& T0() { return *reinterpret_cast<int*>(g_state + 0x44); }
	int& Count() { return *reinterpret_cast<int*>(g_state + 0x48); }
	void Run(void (*fn)(void*, void*, Ctl*) noexcept) { fn(game, unit, ctl); }
};

std::vector<uint8_t>* g_image = nullptr;
uint64_t g_refuse = 0;
bool __cdecl FakePatchWrite(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, uint64_t value,
                            uint32_t size) noexcept {
	if (rva == g_refuse || size != 8 || expectedSize != 8 || rva + 8 > g_image->size() || std::memcmp(g_image->data() + rva, expected, 8) != 0) {
		return false;
	}
	std::memcpy(g_image->data() + rva, &value, 8);
	return true;
}

void TestBoneWall() {
	World w(1000, 344);
	*reinterpret_cast<int*>(g_skillRec + 0x1bc) = 1200;
	w.Run(BoneWallInit);
	Check(w.T0() == 2200, "BoneWall init: skill 78's Param2 (1200) + frame");
	g_noSkillRec = true;
	w.Run(BoneWallInit);
	Check(w.T0() == 1000, "BoneWall init: no skill record, lifetime 0 as D2R");
	g_noSkillRec = false;
	w.T0() = 2200;
	w.Run(BoneWallThink);
	Check(g_calls == "idle10 ", "BoneWall think: alive, idles 10 (D2R 15)");
	g_calls.clear();
	w.T0() = 999;
	w.Run(BoneWallThink);
	Check(g_calls == "mode0 ", "BoneWall think: past its lifetime, dies");
	g_calls.clear();
	w.T0() = 1000;
	w.Run(BoneWallThink);
	Check(g_calls == "idle10 ", "BoneWall think: timer equal to the frame still lives (1.09d: t0 < frame)");
}

void TestEvilHole() {
	World w(500, 321);
	w.Aip(2, 50);
	w.Run(EvilHoleInit);
	Check(w.T0() == 500 && w.Count() == 10, "EvilHole init: t0 = frame, count 10");
	World d(500, 0x2c7);
	d.Run(EvilHoleInit);
	Check(d.T0() == 0 && d.Count() == 0, "EvilHole init: demonhole (0x2c7) left to D2R's lazy init");
	d.Run(EvilHoleThink);
	Check(g_calls == "engine " && g_engineCalls == 1, "EvilHole think: demonhole runs D2R's think untouched");

	struct Case {
		int mode, dist;
		const char* want;
		const char* what;
	};
	const Case cases[] = {
	    {1, 10, "mode10 delay20 ", "mode 1, distance 10: opens (D2R needed 5)"},
	    {1, 5, "mode10 delay20 ", "mode 1, distance 5: opens"},
	    {1, 11, "idle5 ", "mode 1, distance 11: idles 5"},
	    {10, 99, "mode11 delay20 ", "mode 10: goes to mode 11"},
	    {10, 0, "mode11 delay20 ", "mode 10 near: goes to mode 11"},
	    {0, 3, "delay1 ", "stray mode 0: waits a frame (D2R killed it)"},
	    {4, 3, "delay1 ", "stray mode 4: waits a frame"},
	};
	for (const Case& c : cases) {
		World e(500, 321);
		e.Aip(2, 50);
		e.ctl[4] = static_cast<uint64_t>(c.dist);
		g_unitMode = c.mode;
		e.Run(EvilHoleThink);
		Check(g_calls == c.want, c.what);
	}

	g_unitMode = 0xb;
	World z(500, 321);
	z.Aip(2, 50);
	z.Count() = 0;
	z.T0() = 0;
	z.Run(EvilHoleThink);
	Check(g_calls == "mode0 ", "EvilHole mode 11, count 0: dies");

	World n(500, 321);
	n.Aip(2, 50);
	n.Count() = 3;
	n.T0() = 451;  // gap 49
	n.Run(EvilHoleThink);
	Check(g_calls == "delay50 " && g_engineCalls == 0 && n.T0() == 451, "EvilHole mode 11, gap 49: no spawn, delay 50");

	World s(500, 321);
	s.Aip(2, 50);
	s.Count() = 3;
	s.T0() = 450;  // gap 50
	s.Run(EvilHoleThink);
	Check(g_calls == "engine " && g_engineCalls == 1 && g_engineT0 == 499 && s.T0() == 500,
	      "EvilHole mode 11, gap 50: D2R's spawn runs with its timer one back, t0 = frame afterwards");
	Check(g_calls.find("delay") == std::string::npos, "EvilHole spawn: the only delay is the engine's own");

	World a(500, 321);
	a.Aip(2, 50);
	a.Count() = 3;
	a.T0() = 550;  // gap -50, the 1.09d absolute value
	a.Run(EvilHoleThink);
	Check(g_engineCalls == 1, "EvilHole mode 11, gap -50: spawns (absolute gap, as 1.09d)");

	World y(1, 321);
	y.Aip(2, 1);
	y.Count() = 3;
	y.T0() = 0;
	y.Run(EvilHoleThink);
	Check(g_engineCalls == 0 && g_calls == "delay1 ", "EvilHole frame 1: no engine call (its timer would read as unset)");
}

void TestInviso() {
	World w(1000, 332);
	w.Aip(1, 4);
	w.Run(InvisoInit);
	Check(w.T0() == 1125 && w.Count() == 4, "InvisoSpawner init: t0 = frame + 125 (first spawn after 125 frames), count aip1 (4)");
}

// A fake D2R think: records itself, then does what the case says to the state.
int g_nestAction = 0;  // 0: idles (D2R's 25), 1: casts (count + 1), 2: nothing
void FakeNestThink(void*, void*, Ctl* ctl) noexcept {
	g_calls += "orig ";
	if (g_nestAction == 1) {
		++*reinterpret_cast<int*>(reinterpret_cast<char*>(ctl[0]) + 0x48);
	}
}

void TestIdles() {
	g_api.invisoThink = FakeNestThink;
	g_api.nestThink = FakeNestThink;
	World a(1000, 332);
	a.Aip(2, 5);
	a.ctl[4] = 3;
	a.Count() = 2;
	a.Run(InvisoThink);
	Check(g_calls == "orig idle10 ", "InvisoSpawner think: D2R's think, then idle 10 (D2R 15)");
	World b(1000, 332);
	b.Aip(2, 5);
	b.ctl[4] = 9;
	b.Count() = 0;
	b.Run(InvisoThink);
	Check(g_calls == "orig idle10 ", "InvisoSpawner think: out of range, idle 10");
	World c(1000, 332);
	c.Aip(2, 5);
	c.ctl[4] = 5;
	c.Count() = 0;
	c.Run(InvisoThink);
	Check(g_calls == "orig ", "InvisoSpawner think: count 0 in range dies, no idle");

	World d(1000, 334);
	d.Aip(1, 16);
	d.Aip(2, 25);
	d.ctl[4] = 30;
	d.Count() = 3;
	g_nestAction = 0;
	d.Run(NestThink);
	Check(g_calls == "orig idle20 ", "MosquitoNest think: out of range, idle 20 (D2R 25)");
	World e(1000, 334);
	e.Aip(1, 16);
	e.Aip(2, 25);
	e.ctl[4] = 25;
	e.Count() = 3;
	g_nestAction = 0;
	e.Run(NestThink);
	Check(g_calls == "orig idle20 ", "MosquitoNest think: in range, no cast, idle 20");
	World f(1000, 334);
	f.Aip(1, 16);
	f.Aip(2, 25);
	f.ctl[4] = 25;
	f.Count() = 3;
	g_nestAction = 1;
	f.Run(NestThink);
	Check(g_calls == "orig ", "MosquitoNest think: it cast (count went up), no idle");
	World g(1000, 334);
	g.Aip(1, 16);
	g.Aip(2, 25);
	g.ctl[4] = 10;
	g.Count() = 17;
	g_nestAction = 2;
	g.Run(NestThink);
	Check(g_calls == "orig ", "MosquitoNest think: more than 16 in range, dies, no idle");
	World h(1000, 334);
	h.Aip(1, 16);
	h.Aip(2, 25);
	h.ctl[4] = 10;
	h.Count() = 16;
	g_nestAction = 0;
	h.Run(NestThink);
	Check(g_calls == "orig idle20 ", "MosquitoNest think: exactly 16 in range does not die (1.09d: 0x10 < count)");
}

void TestNest() {
	World w(1000, 334);
	w.Aip(3, 199);
	w.Count() = 7;
	w.Run(NestInit);
	Check(w.T0() == 1199 && w.Count() == 0, "MosquitoNest init: t0 = frame + aip3 (D2R spawns when t0 < frame: at 1200), count 0");
}

void TestMinion() {
	World w(1000, 484);
	w.Aip(3, 100);
	w.Count() = 7;
	w.Run(MinionInit);
	Check(w.T0() == 1100 && w.Count() == 0, "MinionSpawner init: t0 = frame + aip3 (D2R spawns when t0 < frame: 1.09d's gap of 100 or more), count 0");
	World d(1000, 710);
	d.Aip(3, 100);
	d.Count() = 7;
	d.Run(MinionInit);
	Check(d.T0() == 1000 && d.Count() == 0, "MinionSpawner init: demonspawner (class 710) keeps D2R's t0 = frame");
	g_api.minionThink = FakeEngine;
	World t(1000, 484);
	t.Run(MinionThink);
	Check(g_calls == "engine ", "MinionSpawner think: D2R's think runs untouched (the slot only traces)");
}

void TestInstall() {
	const size_t imageSize = TableRva + 130 * 32;
	std::vector<uint8_t> image(imageSize, 0);
	const uint64_t base = reinterpret_cast<uint64_t>(image.data());
	const auto Put = [&](int row, int off, uint64_t rva) {
		const uint64_t v = rva ? base + rva : 0;
		std::memcpy(image.data() + TableRva + row * 32 + off, &v, 8);
	};
	const auto Fresh = [&]() {
		std::fill(image.begin(), image.end(), uint8_t {0});
		Put(76, 0x10, 0x5ae410);
		Put(82, 0x10, 0x5c00d0);
		Put(83, 0x10, 0x5c0ba0);
		Put(84, 8, 0x5bbdf0);
		Put(84, 0x10, 0x5bbdb0);
		Put(121, 8, 0x5b28e0);
		Put(121, 0x10, 0x5c0a70);
		g_refuse = 0;
	};
	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchWrite = FakePatchWrite;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	ctx.exeBase = reinterpret_cast<uintptr_t>(image.data());
	g_image = &image;
	char report[256];
	const auto Slot = [&](int row, int off) {
		uint64_t v = 0;
		std::memcpy(&v, image.data() + TableRva + row * 32 + off, 8);
		return v;
	};

	Fresh();
	const std::vector<uint8_t> stock = image;
	InstallAi104(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "install: reports on");
	Check(Slot(84, 8) == reinterpret_cast<uint64_t>(&BoneWallInit) && Slot(84, 0x10) == reinterpret_cast<uint64_t>(&BoneWallThink),
	      "install: BoneWall init and think");
	Check(Slot(76, 8) == reinterpret_cast<uint64_t>(&EvilHoleInit) && Slot(76, 0x10) == reinterpret_cast<uint64_t>(&EvilHoleThink),
	      "install: EvilHole init and think");
	Check(Slot(82, 8) == reinterpret_cast<uint64_t>(&InvisoInit) && Slot(82, 0x10) == reinterpret_cast<uint64_t>(&InvisoThink),
	      "install: InvisoSpawner init and think");
	Check(Slot(83, 8) == reinterpret_cast<uint64_t>(&NestInit) && Slot(83, 0x10) == reinterpret_cast<uint64_t>(&NestThink),
	      "install: MosquitoNest init and think");
	Check(g_api.invisoThink == reinterpret_cast<ThinkFn>(base + 0x5c00d0) && g_api.nestThink == reinterpret_cast<ThinkFn>(base + 0x5c0ba0),
	      "install: the originals kept for the wrappers are D2R's");
	Check(Slot(121, 8) == reinterpret_cast<uint64_t>(&MinionInit) && Slot(121, 0x10) == reinterpret_cast<uint64_t>(&MinionThink),
	      "install: MinionSpawner init and think");
	Check(g_api.minionThink == reinterpret_cast<ThinkFn>(base + 0x5c0a70), "install: the original MinionSpawner think is D2R's");
	Check(g_api.evilHoleThink == reinterpret_cast<ThinkFn>(base + 0x5ae410), "install: the spawn engine is D2R's EvilHole think");

	// A slot that holds something else is left alone and reported; the others still go in.
	Fresh();
	Put(83, 8, 0x1234);
	InstallAi104(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && Slot(83, 8) == base + 0x1234, "install: a taken init slot is left and reported FAILED");
	Check(Slot(84, 0x10) == reinterpret_cast<uint64_t>(&BoneWallThink), "install: the other AIs are still written");

	Fresh();
	Put(76, 0x10, 0x5ae411);
	InstallAi104(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && Slot(76, 0x10) == base + 0x5ae411, "install: a different EvilHole think pointer is left");

	ctx.exeBase = 0;
	InstallAi104(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "install: no image, FAILED");
	(void)stock;
}

}  // namespace

int main() {
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	TestInstall();  // first: it sets g_api, the tests below replace it with fakes
	g_api.unitMode = FakeUnitMode;
	g_api.setMode = FakeSetMode;
	g_api.idle = FakeIdle;
	g_api.delay = FakeDelay;
	g_api.skillRec = FakeSkillRec;
	g_api.evilHoleThink = FakeEngine;
	TestBoneWall();
	TestEvilHole();
	TestInviso();
	TestNest();
	TestMinion();
	TestIdles();
	std::printf("%s (%d failure(s))\n", g_failures == 0 ? "PASS" : "FAIL", g_failures);
	return g_failures == 0 ? 0 : 1;
}
