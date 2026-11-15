// ai_101_hard1: the pure decisions of the ZakarumPriest and HighPriest ports, and the registered signature entries.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace ai101hard1 {
auto PriestTeleports(bool busyOrMelee, int32_t lifePct, int32_t timer) noexcept -> bool;
auto PriestP1(int32_t p1, int32_t lifePct) noexcept -> int32_t;
auto PastTarget(int32_t own, int32_t target, bool melee) noexcept -> int32_t;
auto PriestCandidate(bool isSelf, int32_t type, bool ally, int32_t alignment, int32_t cls, int32_t mode, int32_t lifePct, bool full,
                     int32_t dist) noexcept -> bool;
auto HighCandidate(int32_t type, bool ally, int32_t alignment, int32_t mode, int32_t lifePct, bool full, int32_t dist,
                   int32_t best) noexcept -> bool;
auto HighSteps(int32_t roll, int32_t p2, int32_t lifePct) noexcept -> bool;
auto HighRegroups(int32_t lifePct, int32_t p4, int32_t count) noexcept -> bool;
}  // namespace ai101hard1

namespace {
int g_failures = 0;
void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}
}  // namespace

int main() {
	using namespace ai101hard1;
	Check(PriestTeleports(true, 32, 0), "priest teleports: busy, 32% life, timer out");
	Check(!PriestTeleports(true, 33, 0), "priest stays at 33% life");
	Check(!PriestTeleports(true, 10, 1), "priest waits for the timer");
	Check(!PriestTeleports(false, 10, 0), "priest does not teleport when free and not in contact");
	Check(PriestP1(30, 100) == 30 && PriestP1(30, 0) == 30, "P1 unchanged at full life and at 0");
	Check(PriestP1(30, 20) == 40, "P1 + (100 - 20) / 8");
	Check(PastTarget(10, 14, false) == 18 && PastTarget(10, 14, true) == 30, "teleport lands past the target, 4x in contact");
	Check(PriestCandidate(false, 1, true, 1, 235, 1, 60, false, 35), "heal a cantor at 60% within 35");
	Check(PriestCandidate(false, 1, true, 0, 235, 1, 50, false, 5), "alignment 0 (an ordinary monster) is healed");
	Check(!PriestCandidate(false, 1, true, 2, 235, 1, 50, false, 5), "alignment 2 is skipped");
	Check(HighCandidate(1, true, 0, 1, 50, false, 5, 100) && !HighCandidate(1, true, 2, 1, 50, false, 5, 100), "high priest skips alignment 2 only");
	Check(!PriestCandidate(true, 1, true, 1, 235, 1, 50, false, 5), "never itself");
	Check(!PriestCandidate(false, 1, true, 1, 234, 1, 50, false, 5), "class 234 is not a zealot or cantor");
	Check(!PriestCandidate(false, 1, true, 1, 241, 12, 50, false, 5), "mode 12 is skipped");
	Check(!PriestCandidate(false, 1, true, 1, 241, 1, 61, false, 5), "above 60% is skipped");
	Check(!PriestCandidate(false, 1, true, 1, 241, 1, 50, true, 5), "full life is skipped");
	Check(!PriestCandidate(false, 1, true, 1, 241, 1, 50, false, 36), "distance 36 is out");
	Check(!PriestCandidate(false, 1, true, 1, 241, 1, 50, false, -1), "a negative metric is huge (unsigned)");
	Check(HighCandidate(1, true, 1, 1, 75, false, 29, 100), "high priest heals a 75% ally within 29");
	Check(!HighCandidate(1, true, 1, 1, 76, false, 29, 100), "above 75% is skipped");
	Check(!HighCandidate(1, true, 1, 1, 50, false, 30, 100), "distance 30 is out");
	Check(!HighCandidate(1, true, 1, 1, 50, false, 5, 50), "not better than the best so far");
	Check(!HighCandidate(1, false, 1, 1, 50, false, 5, 100), "not an ally");
	Check(HighSteps(39, 40, 98) && !HighSteps(39, 40, 99) && !HighSteps(40, 40, 50), "casting step needs roll < P2 and life < 99");
	Check(HighRegroups(10, 20, 4) && !HighRegroups(10, 20, 5) && !HighRegroups(20, 20, 0), "regroup needs life < P4 and fewer than 5");
	const auto uses = own_sigs::UsesOf("ai101hard1");
	Check(uses.size() == 25, "ai101hard1 registered 25 entries in its uses");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
