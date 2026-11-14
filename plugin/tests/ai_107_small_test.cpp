// ai_107_small: the decisions of the Minion, SuicideMinion and FrozenHorror thinks (1.09d against D2R), as pure functions.
#include <cstdint>
#include <cstdio>

namespace ai107small {
auto MinionModeD2r(uint32_t roll, int32_t aip2) noexcept -> int32_t;
auto MinionMode109d() noexcept -> int32_t;
auto SuicideRollsApproach(int32_t timer, int32_t frame, bool inMelee) noexcept -> bool;
auto Approaches(uint32_t roll, int32_t p3) noexcept -> bool;
auto HorrorAttacks(bool inMelee, uint32_t roll, int32_t p1) noexcept -> bool;
}  // namespace ai107small

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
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
	return g_failures == 0 ? 0 : 1;
}
