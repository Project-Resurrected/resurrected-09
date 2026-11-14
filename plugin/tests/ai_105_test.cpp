// ai_105: the decisions of the trap and tower thinks (1.09d), as pure functions.
#include <cstdint>
#include <cstdio>

namespace ai105 {
enum class TowerStep { CastSequence, Attack, Rest };
auto IdleAfterTrapDeath(bool hasTarget, int32_t dist, int32_t aip1) noexcept -> bool;
auto TowerAction(int32_t s14, int32_t s18) noexcept -> TowerStep;
auto TowerNext14(TowerStep step) noexcept -> int32_t;
auto TowerNext18(TowerStep step, int32_t s18) noexcept -> int32_t;
auto TurretPlan(int32_t skill1, int32_t timer) noexcept -> int32_t;
}  // namespace ai105

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace ai105;

	Check(IdleAfterTrapDeath(true, 20, 19), "trap: target past aip1 19 (1.09d dist >= 20): idle 40 after the dissolve");
	Check(!IdleAfterTrapDeath(true, 19, 19), "trap: target at 19: dissolve is the cast path, no idle");
	Check(!IdleAfterTrapDeath(false, 50, 19), "trap: no target: dissolve, no idle (1.09d returns without idling)");

	// one full cycle of 1.09d's ArcaneTower: cast, rest, attack, rest, cast ...
	int32_t s14 = 0, s18 = 0;
	TowerStep seen[5];
	for (auto& out : seen) {
		out = TowerAction(s14, s18);
		const int32_t n18 = TowerNext18(out, s18);
		s14 = TowerNext14(out);
		s18 = n18;
	}
	Check(seen[0] == TowerStep::CastSequence, "tower: first think casts the sequence");
	Check(seen[1] == TowerStep::Rest, "tower: after the cast it rests 150");
	Check(seen[2] == TowerStep::Attack, "tower: then attacks");
	Check(seen[3] == TowerStep::Rest && seen[4] == TowerStep::CastSequence, "tower: rests 150 again, then casts again");
	Check(TowerNext14(TowerStep::CastSequence) == 1 && TowerNext18(TowerStep::CastSequence, 0) == 1, "tower: cast sets s14 1, s18 1");
	Check(TowerNext14(TowerStep::Attack) == 1 && TowerNext18(TowerStep::Attack, 1) == 0, "tower: attack sets s14 1, s18 0");
	Check(TowerNext14(TowerStep::Rest) == 0 && TowerNext18(TowerStep::Rest, 0) == 0, "tower: rest clears s14, keeps s18");

	Check(TurretPlan(-1, 0) == 0 && TurretPlan(-1, 500) == 0, "turret: no skill: D2R think unchanged");
	Check(TurretPlan(203, 0) == 1, "turret: skill, timer not set: first cast, idle P5");
	Check(TurretPlan(203, 500) == 2, "turret: skill, timer set: think, SetDelay P5");
	return g_failures == 0 ? 0 : 1;
}
