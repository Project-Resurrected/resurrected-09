// ai_101_hard2: Summoner's 1.09d decisions (step away, fire flag, the pick tree, the shared toggle) and the part's signature entries.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace ai101hard2 {
enum class Pick { Cold, Fire, Weaken, Wander };
auto SummonerSteps(int32_t dist, int32_t roll, int32_t p5) noexcept -> bool;
auto SummonerFireFlag(bool haveTarget, int32_t fireRes, int32_t coldRes) noexcept -> bool;
auto SummonerPick(bool fire, int32_t p1, int32_t p2, int32_t p3, int32_t (*roll)(void*) noexcept, void* arg) noexcept -> Pick;
auto SummonerColdSkill(bool& toggle, int32_t dist) noexcept -> int32_t;
auto SummonerFireSkill(bool& toggle) noexcept -> int32_t;
auto AbyssMissileLevel(int32_t roll) noexcept -> int32_t;
}  // namespace ai101hard2

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// A scripted roller: the rolls come back in order, the number taken is counted.
struct Script {
	int32_t rolls[8];
	int taken;
};
auto Next(void* p) noexcept -> int32_t {
	auto* s = static_cast<Script*>(p);
	return s->rolls[s->taken++];
}

using ai101hard2::Pick;
auto Run(bool fire, Script s, int* taken = nullptr) -> Pick {
	const Pick r = ai101hard2::SummonerPick(fire, 40, 50, 20, Next, &s);  // Summoner data: P1 40, P2 50, P3 20
	if (taken != nullptr) {
		*taken = s.taken;
	}
	return r;
}

}  // namespace

int main() {
	using namespace ai101hard2;

	Check(SummonerSteps(4, 10, 30) && !SummonerSteps(5, 10, 30) && !SummonerSteps(4, 30, 30), "steps away only when dist < 5 and roll < P5");
	Check(!SummonerSteps(0, 0, 0), "P5 0 (the data): never steps away");

	Check(SummonerFireFlag(true, 50, 50) && SummonerFireFlag(true, 60, 50) && !SummonerFireFlag(true, 40, 50), "fire flag: fire res >= cold res");
	Check(SummonerFireFlag(true, -20, -50) && !SummonerFireFlag(true, -50, -20), "fire flag compares signed");
	Check(SummonerFireFlag(false, 0, 999), "no target: the flag stays set");

	int n = 0;
	Check(Run(false, {{39}}, &n) == Pick::Cold && n == 1, "roll < P1: cold, one roll");
	Check(Run(true, {{99, 32}}, &n) == Pick::Cold && n == 2, "fire flag: a second roll < 33 is cold too");
	Check(Run(true, {{99, 33, 49}}, &n) == Pick::Fire && n == 3, "fire flag, extra roll missed, roll < P2: fire");
	Check(Run(false, {{99, 49}}, &n) == Pick::Fire && n == 2, "no fire flag: no extra cold roll, roll < P2: fire");
	Check(Run(false, {{99, 99, 32}}, &n) == Pick::Fire && n == 3, "no fire flag: the extra roll < 33 is fire");
	Check(Run(false, {{99, 99, 33, 19}}, &n) == Pick::Weaken && n == 4, "nothing before, roll < P3: Weaken");
	Check(Run(true, {{99, 99, 99, 20}}, &n) == Pick::Wander && n == 4, "no roll hits: wander");

	bool t = false;
	Check(SummonerColdSkill(t, 3) == 44 && t, "cold: toggle on and dist < 4: Frost Nova");
	Check(SummonerColdSkill(t, 3) == 55 && !t, "cold: the toggle flips each cast: Glacial Spike");
	t = false;
	Check(SummonerColdSkill(t, 4) == 55 && t, "cold: toggle on but dist 4: Glacial Spike");
	t = false;
	Check(SummonerFireSkill(t) == 47 && t, "fire: toggle on: Fire Ball");
	Check(SummonerFireSkill(t) == 51 && !t, "fire: toggle off: Fire Wall");
	t = false;
	SummonerColdSkill(t, 9);
	Check(SummonerFireSkill(t) == 51, "cold and fire share the one toggle");

	Check(AbyssMissileLevel(0) == 323 && AbyssMissileLevel(3) == 326 && AbyssMissileLevel(4) == 0 && AbyssMissileLevel(-1) == 0,
	      "AbyssKnight: level 323 + the spawn roll 0-3, nothing else");

	// The part registered its signature entries: four of its own, five shared ones (SetSkillLevel, UnitSeed, AiUseSkill, UnitStat,
	// RecordOffsets)
	const auto uses = own_sigs::UsesOf("ai101hard2");
	Check(uses.size() == 9, "ai101hard2 registered nine entries in its uses");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
