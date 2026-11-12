// crushing_blow::Classify (which monsters are bosses) and BossBase: the base handed to D2RCore's sink so its boss doubling lands on 1.09d's divisor.
#include <cstdint>
#include <cstdio>

namespace crushing_blow {
using TypeQuery = uint64_t (*)(void* monster, uint16_t mask) noexcept;
struct Kind {
	bool boss;
	bool sinkDoubles;
};
auto Classify(bool bossFlag, void* monster, TypeQuery query) noexcept -> Kind;
auto TypeBits(void* monster, TypeQuery query) noexcept -> int;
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
	using crushing_blow::Classify;
	using crushing_blow::Kind;
	using crushing_blow::TypeBits;
	using crushing_blow::TypeQuery;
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
	// Like D2R 0x38e870: a bool in AL (rest of RAX garbage), whether any bit of the mask is in the monster's flags
	static uint16_t flags = 0;
	TypeQuery query = [](void*, uint16_t mask) noexcept -> uint64_t {
		return ((flags & mask) != 0 ? 1u : 0u) | 0xdead00000000ull;
	};
	auto kind = [&](bool bossFlag, uint16_t f) {
		flags = f;
		return Classify(bossFlag, nullptr, query);
	};
	Check(kind(true, 0).boss && kind(true, 0).sinkDoubles, "the monstats boss flag alone: a boss, the sink doubles");
	Check(kind(false, 0x2).boss && kind(false, 0x2).sinkDoubles, "a super unique: a boss, the sink doubles");
	Check(kind(false, 0x4).boss && !kind(false, 0x4).sinkDoubles, "a champion: a boss, the sink does not double");
	Check(kind(false, 0x8).boss && !kind(false, 0x8).sinkDoubles, "a unique: a boss, the sink does not double");
	Check(!kind(false, 0x10).boss && !kind(false, 0x10).sinkDoubles, "a minion is not a boss (stays /4)");
	Check(!kind(false, 0x600).boss, "a herald or herald minion alone is not a boss");
	Check(kind(false, 0x10 | 0x4).boss, "a champion's minion bit does not cancel the champion");
	Check(!kind(false, 0).boss && !kind(false, 0).sinkDoubles, "a normal monster is not a boss");
	flags = 0x2 | 0x10;
	Check(TypeBits(nullptr, query) == 0x12, "the trace names each flag the monster has");
	flags = 0;
	Check(TypeBits(nullptr, query) == 0, "the trace names none for a normal monster");
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
