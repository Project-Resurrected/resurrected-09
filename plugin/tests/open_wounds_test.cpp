// open_wounds::Amount: 1.09d's open wounds life regen, -(9 * clvl + 40), halved on players and bosses.
#include <cstdint>
#include <cstdio>

namespace open_wounds {
auto Amount(int32_t level, int targetType, bool boss) noexcept -> int32_t;
}

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using open_wounds::Amount;
	Check(Amount(1, 1, false) == 49, "level 1 on a monster: 9 + 40 (D2R: 40)");
	Check(Amount(0, 1, false) == 49, "level 0 counts as level 1");
	Check(Amount(-5, 1, false) == 49, "a negative level counts as level 1");
	Check(Amount(15, 1, false) == 175, "level 15 on a monster: 175 (D2R: 166)");
	Check(Amount(31, 1, false) == 319, "level 31 on a monster: 319 (D2R: 463)");
	Check(Amount(61, 1, false) == 589, "level 61 on a monster: 589 (D2R: 1426)");
	Check(Amount(99, 1, false) == 931, "level 99 on a monster: 931 (D2R: 3136)");
	Check(Amount(30, 1, true) == 155, "level 30 on a boss: 310 / 2");
	Check(Amount(1, 1, true) == 24, "level 1 on a boss: 49 / 2 rounds toward zero");
	Check(Amount(30, 0, false) == 155, "level 30 on a player: 310 / 2 (D2R: / 8 melee, / 4 other)");
	Check(Amount(30, 0, true) == 155, "a player is halved once, boss or not");
	Check(Amount(30, 2, true) == 310, "another unit type is not halved");
	Check(Amount(99, 0, false) == 465, "level 99 on a player: 931 / 2 rounds toward zero");
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
