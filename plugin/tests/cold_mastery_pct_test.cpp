// cold_mastery_pct::Apply: Cold Mastery as a percent of the resist (1.09d), from D2R's flat step.
#include <cstdint>
#include <cstdio>

namespace cold_mastery_pct {
auto Apply(int32_t incoming, int32_t reduced) noexcept -> int32_t;
}

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// D2R's flat step as the hook sees it: incoming - flat
int32_t Flat(int32_t resist, int32_t flat) { return resist - flat; }

}  // namespace

int main() {
	using cold_mastery_pct::Apply;
	Check(Apply(50, Flat(50, 23)) == 50 - 23 * 50 / 100, "50% resist at level 1 (23): 39");
	Check(Apply(50, Flat(50, 85)) == 8, "50% resist at level 20 (85): 8, as the review computed");
	Check(Apply(100, Flat(100, 85)) == 15, "a player at 100 takes the percent too");
	Check(Apply(75, Flat(75, 110)) == 75 - 110 * 75 / 100, "a percent above 100 is not clamped here (-7)");
	Check(Apply(1, Flat(1, 23)) == 1, "1 resist: 23 * 1 / 100 is 0, truncated as 1.09d");
	Check(Apply(99, Flat(99, 85)) == 99 - 85 * 99 / 100, "99 resist: 15");
	Check(Apply(100, 100) == 100, "D2R skipped an immune monster (returned it unchanged): still 100");
	Check(Apply(125, 125) == 125, "an over-immune monster is unchanged");
	Check(Apply(0, Flat(0, 85)) == 0, "0 resist: not reduced (D2R would give -85)");
	Check(Apply(-30, Flat(-30, 85)) == -30, "negative resist: not reduced (D2R would push to -115)");
	Check(Apply(50, 50) == 50, "nothing taken off stays");
	Check(Apply(50, Flat(50, -10)) == 60, "a negative flat amount is left as D2R computed it");
	Check(Apply(2000000000, Flat(2000000000, 85)) == 2000000000 - 85 * 20000000, "no overflow on a huge resist");
	return g_failures == 0 ? 0 : 1;
}
