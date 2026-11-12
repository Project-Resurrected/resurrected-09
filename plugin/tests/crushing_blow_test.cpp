// crushing_blow::BossBase: the base handed to D2RCore's sink so its boss doubling lands on 1.09d's divisor.
#include <cstdint>
#include <cstdio>

namespace crushing_blow {
auto BossBase(int targetType, bool pet, bool boss, int32_t base, int32_t bossDivisor) noexcept -> int32_t;
}

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using crushing_blow::BossBase;
	Check(BossBase(1, false, true, 4, 10) == 5, "a boss monster is fed 5 (doubled to 10 by the sink)");
	Check(BossBase(1, false, false, 4, 10) == 4, "a normal monster keeps 4");
	Check(BossBase(1, true, true, 4, 10) == 4, "a pet keeps 4 (the sink uses its pet divisor)");
	Check(BossBase(0, false, true, 4, 10) == 4, "a player keeps 4 (the sink uses its player divisor)");
	Check(BossBase(2, false, true, 4, 10) == 4, "another unit type keeps 4");
	Check(BossBase(1, false, true, 4, 9) == 4, "an odd boss divisor cannot be reached by doubling: unchanged");
	Check(BossBase(1, false, true, 4, 0) == 4, "a missing boss divisor: unchanged");
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
