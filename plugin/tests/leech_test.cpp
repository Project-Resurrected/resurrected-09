// leech::Fed, Stock and LeftField: the percents handed to D2R's leech and the steal fields left for its caller.
#include <cstdint>
#include <cstdio>

namespace leech {
auto Fed(int32_t pct, int32_t divisor, bool playerAttacker, bool monsterTarget) noexcept -> int32_t;
auto Stock(int32_t pct, int32_t divisor, bool playerAttacker) noexcept -> int32_t;
auto LeftField(int32_t given, int32_t divisor, bool playerAttacker, bool stockBranch) noexcept -> int32_t;
}  // namespace leech

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace leech;
	Check(Fed(5, 3, true, true) == 3, "player on monster, Hell 5%: fed 3 (D2R's steps give 1%)");
	Check(Fed(2, 3, true, true) == 0, "player on monster, steal below the divisor: fed 0");
	Check(Fed(5, 3, false, true) == 1, "pet or monster on monster: pct / divisor");
	Check(Fed(5, 3, true, false) == 15, "player on player: pct * divisor, divided back by D2R");
	Check(Fed(5, 1, true, true) == 5, "divisor 1 (Normal): unchanged");
	Check(Fed(0, 3, true, true) == 0, "no steal: unchanged");
	Check(Stock(2, 3, true) == (2 << 6) / 3, "player: stock shifts << 6 and divides");
	Check(Stock(2, 3, false) == 2 << 6, "pet, or a unit resolved to a player: shifted, not divided");
	Check(Stock(2, 0, true) == 2 << 6, "a 0 divisor: not divided");
	Check(LeftField(2, 3, false, true) == 128, "stock branch, attacker resolved to a player through 0x33a1f0: pct << 6");
	Check(LeftField(2, 3, true, true) == 42, "stock branch, player: (pct << 6) / divisor");
	Check(LeftField(2, 3, false, false) == 2, "off the branch: the given percent");
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
