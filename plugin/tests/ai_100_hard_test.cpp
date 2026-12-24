// ai_100_hard: the pure decisions of the Vampire, BatDemon and Fetish AIs, and the part's signature entries.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai100hard {
enum class Pick { ShootNearest, Sk2, Sk3, Approach };
auto VampEngages(int32_t lifePct) noexcept -> bool;
auto VampRecovers(int32_t lifePct) noexcept -> bool;
auto VampMinDist(int32_t minDist, int32_t dist) noexcept -> int32_t;
auto VampFleesNow(int32_t dist, int32_t minDist) noexcept -> bool;
auto VampRunBonus(int32_t walk, int32_t run) noexcept -> int32_t;
auto VampShotIsSk1(int32_t roll) noexcept -> bool;
auto VampWeight(int32_t flags) noexcept -> int32_t;
auto VampPick(int32_t roll, bool actOne, int32_t nearestDist, int32_t flags) noexcept -> Pick;
auto ActOne(int32_t level) noexcept -> bool;
auto BatAttacks(bool melee, bool haveTarget, int32_t roll, int32_t dist, int32_t lifePct) noexcept -> bool;
auto BatCanFlee(int32_t fled, int32_t lifePct) noexcept -> bool;
auto BatFleeRoll(int32_t roll) noexcept -> bool;
auto BatWanders(int32_t roll) noexcept -> bool;
auto BatAppro(int32_t dist) noexcept -> bool;
auto FetishAttackContact(int32_t counter, int32_t targetLifePct) noexcept -> bool;
auto FetishCalmsDown(int32_t counter, int32_t targetLifePct) noexcept -> bool;
struct UnitRef {
	int32_t type;
	int32_t id;
};
auto AlarmUnit(const uint8_t* ev) noexcept -> UnitRef;
auto FetishStrikes(int32_t roll) noexcept -> bool;
}  // namespace ai100hard

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace ai100hard;

	// Vampire
	Check(VampEngages(0x20) && !VampEngages(0x21), "engages below 33 percent life");
	Check(VampRecovers(0x4c) && !VampRecovers(0x4b), "recovers above 75 percent (D2R 74)");
	Check(VampMinDist(5, 9) == 9 && VampMinDist(9, 5) == 9 && VampMinDist(5, 0x14) == 5, "the distance kept below 20 only");
	Check(VampFleesNow(0xd, 0) && !VampFleesNow(0xe, 0) && VampFleesNow(0xe, 0xe), "flees under 14 or within the distance kept");
	Check(VampRunBonus(0, 10) == 0 && VampRunBonus(100, 90) == 0 && VampRunBonus(100, 150) == 50 && VampRunBonus(100, 400) == 0x78,
	      "run bonus: 0 to 120 percent over walking");
	Check(VampShotIsSk1(0x31) && !VampShotIsSk1(0x32), "the shot is Sk1 under 50, else Sk4");
	Check(VampWeight(0) == 0 && VampWeight(1) == 0x32 && VampWeight(2) == 0x19 && VampWeight(7) == 0x64 && VampWeight(6) == 0x32,
	      "weights: 50, 25, 25 by aip5 bit");
	Check(VampPick(0x31, false, 0x14, 1) == Pick::ShootNearest, "roll under 50, nearest in range, aip5 bit 0: shoot");
	Check(VampPick(0x31, false, 0x15, 3) == Pick::Sk2, "nearest out of range, bit 1: Sk2");
	Check(VampPick(0x31, false, 0x15, 4) == Pick::Sk3, "bit 2 only: Sk3");
	Check(VampPick(0x31, false, 0x15, 0) == Pick::Approach, "no bits: approach");
	Check(VampPick(0x4b, false, 0x15, 2) == Pick::Approach, "roll 75 or more with bit 1 only: approach");
	Check(VampPick(0x4b, false, 0x15, 6) == Pick::Sk3, "roll 75 or more with bits 1 and 2: Sk3");
	Check(VampPick(0x60, true, 0x14, 1) == Pick::ShootNearest, "Act I: roll counts as 0");
	Check(ActOne(1) && ActOne(39) && !ActOne(40) && !ActOne(-1), "Act I is levels 1 to 39");

	// BatDemon
	Check(BatAttacks(true, false, 0, 99, 100), "melee contact: attack");
	Check(BatAttacks(false, true, 0x50, 5, 0), "roll 80, within 5: attack at any life");
	Check(!BatAttacks(false, true, 0x4f, 5, 100), "roll under 80: hover");
	Check(!BatAttacks(false, true, 0x50, 6, 0x36) && BatAttacks(false, true, 0x50, 6, 0x37), "farther than 5: only above 54 percent life");
	Check(!BatAttacks(false, false, 0x60, 1, 100), "no target: hover");
	Check(BatCanFlee(0x13, 0x1d) && !BatCanFlee(0x14, 0x1d) && !BatCanFlee(0, 0x1e), "flee: under 20 times and under 30 percent life");
	Check(BatFleeRoll(0x20) && !BatFleeRoll(0x21), "flee roll 33");
	Check(BatWanders(0xe) && !BatWanders(0xf), "wander roll 15");
	Check(BatAppro(0xa) && !BatAppro(0xb), "circle until closer than 11");

	// Fetish
	Check(FetishAttackContact(4, 100) && FetishAttackContact(9, 0x21) && !FetishAttackContact(5, 0x22), "melee until the 5th contact and the target above 33 percent");
	Check(FetishCalmsDown(5, 0x22) && !FetishCalmsDown(4, 0x22) && !FetishCalmsDown(5, 0x21), "retreat state: counter over 4, target above 33");
	Check(FetishStrikes(0x13) && !FetishStrikes(0x14), "far retreat: strike roll 20");

	uint8_t ev[0x20] = {};
	const int32_t type = 1, id = 0x1234;
	std::memcpy(ev + 0x14, &type, 4);
	std::memcpy(ev + 0x18, &id, 4);
	Check(AlarmUnit(ev).type == 1 && AlarmUnit(ev).id == 0x1234, "the alarm lookup takes both the unit type (+0x14) and the id (+0x18)");

	// The part registered its signature entries: 14 of its own, 9 shared ones (this repo's SetSkillLevel among them, UnitStat) and the record offsets; every pattern parses
	const auto uses = own_sigs::UsesOf("ai100hard");
	Check(uses.size() == 24, "ai100hard registered 24 entries in its uses");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
