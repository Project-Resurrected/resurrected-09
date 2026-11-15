// ai_101_unres: the pure decisions of the scripted-action fix and the FetishShaman port, and the registered signature entries.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace ai101unres {
auto RearmRolls(int32_t cls, bool acted, bool slot4, int32_t actionBefore, int32_t countBefore, int32_t countAfter) noexcept -> bool;
auto Rearms(int32_t roll) noexcept -> bool;
auto Breathes(bool hasSkill1, int32_t counter, int32_t level, bool inState) noexcept -> bool;
auto CastBelow(int32_t p1, int32_t corpses) noexcept -> int32_t;
auto ClosesIn(int32_t metric) noexcept -> bool;
auto Strikes(int32_t roll) noexcept -> bool;
}  // namespace ai101unres

namespace {
int g_failures = 0;
void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}
}  // namespace

int main() {
	using namespace ai101unres;
	// Fix B
	Check(RearmRolls(178, true, false, 8, 0, 0), "class 178 rolls after a slot-5 action");
	Check(!RearmRolls(177, true, false, 8, 0, 0), "other classes do not roll");
	Check(!RearmRolls(178, false, false, 8, 0, 0), "no action (D2R rolled already, returns 0): no second roll");
	Check(!RearmRolls(178, true, true, 8, 0, 0), "the slot-4 block returns first");
	Check(!RearmRolls(178, true, false, 8, 3, 2), "the scripted walk (count 3 to 2) returns first");
	Check(RearmRolls(178, true, false, 8, 3, 3) && RearmRolls(178, true, false, 11, 0, 0), "a count that stays is an action path");
	Check(!RearmRolls(178, true, false, 12, 0, 0) && !RearmRolls(178, true, false, 0, 0, 0),
	      "an action outside 8..11 (D2R 0x5c5a3b idle, 1.09d 0x992fd) does not roll");
	Check(Rearms(65) && !Rearms(66), "re-arm below 0x42 (66)");
	// FetishShaman
	Check(Breathes(true, 1, 2, false), "breathes while the counter is below its skill level");
	Check(!Breathes(true, 2, 2, false), "no breath at the limit");
	Check(!Breathes(true, 0, 2, true), "no breath while in state 12");
	Check(!Breathes(false, 0, 1, false), "no breath without skill 1");
	Check(CastBelow(30, 0) == 30 && CastBelow(30, 3) == 54, "cast roll is P1 + 8 per corpse");
	Check(ClosesIn(16) && !ClosesIn(15), "walks closer above 15");
	Check(Strikes(65) && !Strikes(66), "strike below 0x42");
	const auto uses = own_sigs::UsesOf("ai101unres");
	Check(uses.size() == 18, "ai101unres registered 18 entries in its uses");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
