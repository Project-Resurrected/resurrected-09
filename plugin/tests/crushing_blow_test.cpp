// crushing_blow::IsBossKind (which monsters are bosses) and BossBase: the base handed to D2RCore's sink so its boss doubling lands on 1.09d's divisor.
#include <cstdint>
#include <cstdio>

namespace crushing_blow {
auto IsBossKind(bool bossFlag, uint16_t typeFlags) noexcept -> bool;
auto SinkDoubles(bool bossFlag, uint16_t typeFlags) noexcept -> bool;
auto BossBase(int targetType, bool pet, bool boss, bool sinkDoubles, int32_t base, int32_t bossDivisor) noexcept -> int32_t;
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
	using crushing_blow::IsBossKind;
	using crushing_blow::SinkDoubles;
	Check(BossBase(1, false, true, true, 4, 10) == 5, "a boss monster is fed 5 (doubled to 10 by the sink)");
	Check(BossBase(1, false, false, true, 4, 10) == 4, "a normal monster keeps 4");
	Check(BossBase(1, true, true, true, 4, 10) == 4, "a pet keeps 4 (the sink uses its pet divisor)");
	Check(BossBase(0, false, true, true, 4, 10) == 4, "a player keeps 4 (the sink uses its player divisor)");
	Check(BossBase(2, false, true, true, 4, 10) == 4, "another unit type keeps 4");
	Check(BossBase(1, false, true, true, 4, 9) == 4, "an odd boss divisor cannot be reached by doubling: unchanged");
	Check(BossBase(1, false, true, true, 4, 0) == 4, "a missing boss divisor: unchanged");
	Check(BossBase(1, false, true, false, 4, 10) == 10, "a champion or unique (not doubled by the sink) is fed 10");
	Check(BossBase(1, false, false, false, 4, 10) == 4, "a minion or normal monster keeps 4");
	Check(BossBase(1, true, true, false, 4, 10) == 4, "a pet champion keeps 4");
	Check(SinkDoubles(true, 0) && SinkDoubles(false, 0x2), "the sink doubles for the boss flag and for a super unique");
	Check(!SinkDoubles(false, 0x4) && !SinkDoubles(false, 0x8) && !SinkDoubles(false, 0x10), "not for a champion, unique or minion");
	Check(IsBossKind(true, 0), "the monstats boss flag alone makes a boss");
	Check(IsBossKind(false, 0x2), "a super unique is a boss");
	Check(IsBossKind(false, 0x4), "a champion is a boss");
	Check(IsBossKind(false, 0x8), "a unique is a boss");
	Check(!IsBossKind(false, 0x10), "a minion is not a boss (stays /4)");
	Check(!IsBossKind(false, 0x10 | 0x200 | 0x400), "a herald or herald minion alone is not a boss");
	Check(IsBossKind(false, 0x10 | 0x4), "a champion's minion bit does not cancel the champion");
	Check(!IsBossKind(false, 0), "a normal monster is not a boss");
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
