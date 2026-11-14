// ai_107_med: the decisions of the ReanimatedHorde and SiegeBeast thinks (1.09d against D2R), as pure functions.
#include <cstdint>
#include <cstdio>

namespace ai107med {
auto ChargeWindow(int32_t dist, int32_t lower, int32_t upper) noexcept -> bool;
constexpr int32_t ChargeLower109d = 2, ChargeLowerD2r = 5, ChargeUpper109d = 10;
enum class MeleeMiss { Idle, GoOn };
auto BeastMeleeMiss(bool patched) noexcept -> MeleeMiss;
}  // namespace ai107med

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace ai107med;

	Check(ChargeWindow(3, ChargeLower109d, ChargeUpper109d) && ChargeWindow(9, ChargeLower109d, ChargeUpper109d),
	      "ReanimatedHorde 1.09d: charges at distance 3 to 9");
	Check(!ChargeWindow(2, ChargeLower109d, ChargeUpper109d) && !ChargeWindow(10, ChargeLower109d, ChargeUpper109d),
	      "ReanimatedHorde 1.09d: not at 2 or 10");
	Check(!ChargeWindow(4, ChargeLowerD2r, 10) && ChargeWindow(6, ChargeLowerD2r, 10),
	      "ReanimatedHorde D2R: nothing below distance 6 (the gap the byte patch closes)");
	Check(BeastMeleeMiss(false) == MeleeMiss::Idle && BeastMeleeMiss(true) == MeleeMiss::GoOn,
	      "SiegeBeast: a missed melee roll idles in D2R, goes on in 1.09d");
	return g_failures == 0 ? 0 : 1;
}
