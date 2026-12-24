// ai_107_small: the decisions of the Minion, SuicideMinion, FrozenHorror and Imp thinks (1.09d against D2R), as pure
// functions, and the part's signature entries.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

namespace ai107small {
auto MinionModeD2r(uint32_t roll, int32_t aip2) noexcept -> int32_t;
auto MinionMode109d() noexcept -> int32_t;
auto SuicideRollsApproach(int32_t timer, int32_t frame, bool inMelee) noexcept -> bool;
auto Approaches(uint32_t roll, int32_t p3) noexcept -> bool;
auto HorrorAttacks(bool inMelee, uint32_t roll, int32_t p1) noexcept -> bool;
enum class ImpAct { Idle, Blink, StepAway, Fire, Circle, WanderFar, WanderNear };
auto ImpPick(bool haveTarget, bool inMelee, int32_t dist, int32_t lifePct, const int32_t (&a)[4], const int32_t (&c)[4],
             const int32_t (&d)[4], int32_t (*roll)(void*) noexcept, void* arg) noexcept -> ImpAct;
}  // namespace ai107small

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// Imp on 1.09d's numbers (P1..P4 of Imp1, Imp3 and Imp4): takes the rolls in order; `used` must come out as rolls.size()
struct Rolls {
	std::vector<int32_t> values;
	size_t used = 0;
};
auto Imp(bool melee, int32_t dist, int32_t life, std::vector<int32_t> values, bool target = true) -> int {
	static constexpr int32_t A[4] = {25, 14, 15, 12}, C[4] = {10, 40, 22, 25}, D[4] = {0, 0, 13, 60};
	Rolls rolls {std::move(values)};
	const auto act = ai107small::ImpPick(target, melee, dist, life, A, C, D, [](void* p) noexcept -> int32_t {
		auto& r = *static_cast<Rolls*>(p);
		return r.used < r.values.size() ? r.values[r.used++] : (++r.used, 0);
	}, &rolls);
	return rolls.used == rolls.values.size() ? static_cast<int>(act) : -1;
}

}  // namespace

int main() {
	using namespace ai107small;

	Check(MinionModeD2r(5, 10) == 5 && MinionModeD2r(10, 10) == 4 && MinionModeD2r(99, 0) == 4, "D2R Minion: mode 5 below aip2, else 4");
	Check(MinionMode109d() == 4, "1.09d Minion: mode 4 whatever the roll");

	Check(SuicideRollsApproach(500, 400, false), "SuicideMinion: timer running, nobody in range: roll the approach");
	Check(SuicideRollsApproach(400, 400, false), "SuicideMinion: timer == frame is not expired in D2R (owner keeps `<`): roll");
	Check(!SuicideRollsApproach(399, 400, false), "SuicideMinion: timer past: D2R explodes, no roll");
	Check(!SuicideRollsApproach(0, 400, false), "SuicideMinion: timer not started: D2R's own roll covers it");
	Check(!SuicideRollsApproach(500, 400, true), "SuicideMinion: in melee range: idle as 1.09d");
	Check(Approaches(9, 10) && !Approaches(10, 10) && !Approaches(0, 0), "SuicideMinion: approach below P3");

	Check(HorrorAttacks(true, 0, 30) && HorrorAttacks(true, 29, 30), "FrozenHorror: in range, roll below P1: attack first");
	Check(!HorrorAttacks(true, 30, 30) && !HorrorAttacks(true, 0, 0), "FrozenHorror: roll at or above P1: no attack");
	Check(!HorrorAttacks(false, 0, 100), "FrozenHorror: out of range: no attack roll");

	const auto is = [](int got, ImpAct want) { return got == static_cast<int>(want); };
	Check(is(Imp(false, 99, 100, {}, false), ImpAct::Idle), "Imp: no target: idle, no roll");
	Check(is(Imp(true, 1, 24, {}), ImpAct::Blink), "Imp: in melee range below 25% life: blink, no roll");
	Check(is(Imp(true, 1, 25, {39}), ImpAct::StepAway), "Imp: in melee range at 25% life: no blink roll, steps away below 40");
	Check(is(Imp(false, 30, 100, {14}), ImpAct::Blink), "Imp: healthy, out of melee range: blinks below 15");
	Check(is(Imp(false, 9, 24, {39}), ImpAct::StepAway), "Imp: hurt, out of melee range: no blink roll");
	Check(is(Imp(false, 10, 100, {15, 24}), ImpAct::Fire), "Imp: dist 10 is not near: no step-away roll, fires below 25");
	Check(is(Imp(false, 12, 100, {15, 25, 59}), ImpAct::Fire), "Imp: dist below 13: the second roll fires below 60");
	Check(is(Imp(false, 12, 100, {15, 25, 60, 11}), ImpAct::WanderNear), "Imp: both fire rolls missed: wanders 8 below 12");
	Check(is(Imp(false, 13, 100, {15, 25, 12}), ImpAct::Idle), "Imp: dist 13 has no second fire roll; wander missed: idle");
	Check(is(Imp(false, 22, 100, {15, 12}), ImpAct::Idle), "Imp: dist 22 is out of fire range");
	// Rows where the long range (Imp4) is past the fire range (Imp3): 1.09d circles or wanders 12 between the two
	static constexpr int32_t A[4] = {25, 14, 0, 12}, C[4] = {0, 0, 5, 100}, D[4] = {0, 0, 20, 100};
	const auto between = [](int32_t roll) {
		return ImpPick(true, false, 10, 100, A, C, D, [](void* p) noexcept { return *static_cast<int32_t*>(p); }, &roll);
	};
	Check(between(32) == ImpAct::Circle && between(33) == ImpAct::WanderFar, "Imp: in long range only: circles below 33, else wanders 12");

	const auto uses = own_sigs::UsesOf("ai107small");
	Check(uses.size() == 11, "ai107small registered its eleven shared entries");
	bool parsed = own_sigs::g_count == 1 && own_sigs::g_groups[0].own.size() == 6;
	for (const sigscan::Entry* e : own_sigs::g_groups[0].own) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && sigscan::Parse(e->pattern, bytes, fixedByte) > 0;
	}
	Check(parsed, "the six own entries of Imp parse");
	return g_failures == 0 ? 0 : 1;
}
