// ai_106_hard (ShadowMaster, #270): the pure decisions of 1.09d's think 0x9e130 and its gate 0x9f280, and the registered
// signature entries.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai106sm {
extern const int32_t SmList[15];
auto SmLevel(int32_t own, int32_t sm, int32_t diff) noexcept -> int32_t;
auto SmFatigueTick(int32_t f) noexcept -> int32_t;
auto SmAttackChance(int32_t diff, int32_t sm) noexcept -> int32_t;
auto SmTrap(int32_t roll2) noexcept -> int32_t;
auto SmOffset(int32_t roll20) noexcept -> int32_t;
auto SmDist(int32_t dx, int32_t dy) noexcept -> int32_t;
auto SmLifePct(int32_t life256, int32_t max256) noexcept -> int32_t;
auto SmOwnerBonus(bool battleCommand, bool skillShrine) noexcept -> int32_t;
auto SmBuffRolls(int i, int32_t roll, bool hasState) noexcept -> bool;
auto SmManaPasses(int32_t roll, int32_t mana) noexcept -> bool;
auto SmFatigueFloor(int32_t f) noexcept -> int32_t;
auto SmFatigueAdd(int32_t sm, int32_t mana) noexcept -> int32_t;
auto SmCooldown(int32_t frame, int32_t delay) noexcept -> int32_t;
auto SmClearCrowd(int32_t r) noexcept -> int32_t;
auto SmClearCrowdNoX(int32_t r) noexcept -> int32_t;
auto SmChargeUp(int32_t roll2, int32_t life, int32_t below) noexcept -> int32_t;
auto SmFinisher(int32_t dist, int32_t k) noexcept -> int32_t;
auto SmSetCrowd(int32_t r) noexcept -> int32_t;
auto SmSetFar(bool melee) noexcept -> int32_t;
}  // namespace ai106sm

// ---- ShadowWarrior (#270) ----
namespace ai106hard {
auto SwKeepsTarget(int32_t dist, int32_t ownerDist, int32_t p1, int32_t p2) noexcept -> bool;
auto SwFatigueTick(int32_t f) noexcept -> int32_t;
auto SwBuffState(int32_t skill) noexcept -> int32_t;
auto SwBuffPick(int32_t left, bool leftHas, int32_t right, bool rightHas) noexcept -> int;
auto SwGiveLevel(int32_t sw, int32_t level) noexcept -> int32_t;
auto SwAttackChance(int32_t difficulty, int32_t sw) noexcept -> int32_t;
auto SwFiltered(int32_t skill, int32_t charClass, int32_t rangeType, bool inMelee) noexcept -> bool;
auto SwManaPasses(int32_t roll, int32_t mana) noexcept -> bool;
auto SwFatigueFloor(int32_t f) noexcept -> int32_t;
auto SwFatiguePasses(uint32_t fatigueRoll, uint32_t roll) noexcept -> bool;
auto SwFatigueAdd(int32_t sw, int32_t mana) noexcept -> int32_t;
auto SwCooldown(int32_t frame, int32_t delay) noexcept -> int32_t;
}  // namespace ai106hard

namespace {
int g_failures = 0;
void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

void SwTests() {
	using namespace ai106hard;
	Check(SwKeepsTarget(10, 20, 10, 20) && !SwKeepsTarget(11, 20, 10, 20) && !SwKeepsTarget(10, 21, 10, 20), "target kept within aip1 and owner within aip2");
	Check(SwFatigueTick(10) == 9 && SwFatigueTick(0) == 0 && SwFatigueTick(0x2002) == 0 && SwFatigueTick(0x2001) == 0x2000, "fatigue -1 per think, out of 0..0x2000 -> 0");
	Check(SwBuffState(277) == 158 && SwBuffState(267) == 159 && SwBuffState(258) == 157 && SwBuffState(278) == 31 && SwBuffState(0) == -1 && SwBuffState(268) == -1,
	      "Blade Shield, Fade, Burst of Speed, Venom and their states");
	Check(SwBuffPick(277, false, 267, false) == 2, "no target: right buff wins");
	Check(SwBuffPick(277, false, 267, true) == 1, "right already on: left buff");
	Check(SwBuffPick(277, true, 267, true) == 0 && SwBuffPick(0, false, 254, false) == 0, "nothing to buff");
	Check(SwBuffPick(0, false, 278, false) == 2 && SwBuffPick(258, false, 0, false) == 1, "one buff on either side");
	Check(SwGiveLevel(9, 10) == 8 && SwGiveLevel(0, 1) == 1 && SwGiveLevel(1, 0) == 1 && SwGiveLevel(20, 21) == 16, "given level max(1, SW/3 + lvl/2)");
	Check(SwAttackChance(0, 1) == 59 && SwAttackChance(2, 20) == 24, "attack chance 60 - 8*difficulty - SW");
	Check(SwAttackChance(2, 40) == 10 && SwAttackChance(0, 51) == 10 && SwAttackChance(0, 50) == 10 && SwAttackChance(0, -50) == 10 && SwAttackChance(0, -40) == 100,
	      "attack chance outside 10..100 -> 10");
	Check(SwFiltered(254, 6, 1, true) && SwFiltered(271, 6, 0, false), "assassin melee skill in melee, ranged one out of melee");
	Check(!SwFiltered(271, 6, 0, true), "ranged skill refused in melee");
	Check(!SwFiltered(2, 6, 1, true) && !SwFiltered(268, 6, 1, true) && !SwFiltered(279, 6, 1, true), "Throw, Shadow Warrior, Shadow Master refused");
	Check(!SwFiltered(0, -1, 1, true) && !SwFiltered(36, 1, 0, false), "normal attack and other classes fail the class test");
	Check(SwManaPasses(100, 0) && SwManaPasses(84, 10) && !SwManaPasses(85, 10) && SwManaPasses(83, 11) && !SwManaPasses(83, 11 + 1), "mana roll <= 100 - 1.6*mana");
	Check(SwFatigueFloor(4) == 5 && SwFatigueFloor(5) == 5 && SwFatigueFloor(0x2000) == 0x2000 && SwFatigueFloor(0x2001) == 5, "gate fatigue floor 5, cap 0x2000");
	Check(SwFatiguePasses(30, 30) && !SwFatiguePasses(31, 30), "rand(fatigue) <= rand(100)");
	Check(SwFatigueAdd(1, 10) == 31 && SwFatigueAdd(20, 6) == 15 && SwFatigueAdd(0, 0) == 0, "fatigue += (320 - SW)*mana/(SW + 100)");
	Check(SwCooldown(1000, 48) == 1034 && SwCooldown(1000, 0) == 1018, "cooldown frame + 18 + delay/3");
}
}  // namespace

int main() {
	SwTests();
	using namespace ai106sm;
	// first think
	const int32_t list109[15] = {273, 264, 277, 271, 272, 266, 274, 265, 275, 270, 252, 263, 258, 267, 278};  // 0x9e1cd..0x9e84f
	bool same = true;
	for (int i = 0; i < 15; ++i) {
		same = same && SmList[i] == list109[i];
	}
	Check(same, "all 15 list entries in 1.09d's order");
	Check(SmOwnerBonus(false, false) == 0 && SmOwnerBonus(true, false) == 1 && SmOwnerBonus(false, true) == 2 && SmOwnerBonus(true, true) == 3,
	      "owner bonus: Battle Command +1, skill shrine +2");
	Check(SmLevel(4 + SmOwnerBonus(true, true), 10, 2) == 10, "the bonus goes into L before halving");
	Check(SmLevel(0, 1, 0) == 3 && SmLevel(0, 10, 2) == 7 && SmLevel(40, 40, 2) == 24, "level clamp(L/2 + SM/2 + difficulty, 3, 24)");
	Check(SmLevel(5, 5, 0) == 4, "halves truncate separately (2 + 2)");
	// fatigue, attack chance
	Check(SmFatigueTick(10) == 6 && SmFatigueTick(3) == 0 && SmFatigueTick(0x2010) == 0, "fatigue -4, below 0 or above 0x2000 -> 0");
	Check(SmAttackChance(0, 1) == 49 && SmAttackChance(2, 20) == 10 && SmAttackChance(2, 5) == 25, "attack chance 50 - 10*diff - SM, under 10 -> 10");
	Check(SmAttackChance(0, -60) == 10, "attack chance above 100 -> 10");
	// no target
	Check(SmTrap(0) == 271 && SmTrap(1) == 272, "trap: rand(2) ? Inferno : Lightning Sentry");
	Check(SmOffset(0) == 10 && SmOffset(19) == -9, "trap point offset 10 - rand(20)");
	Check(SmBuffRolls(0, 4, false) && !SmBuffRolls(0, 5, false) && !SmBuffRolls(0, 0, true), "Blade Shield below 5 without state 0x9e");
	Check(SmBuffRolls(3, 7, false) && !SmBuffRolls(3, 8, false), "Venom below 8");
	// distance, life
	Check(SmDist(10, 4) == 12 && SmDist(-4, 10) == 12 && SmDist(0, 0) == 0, "distance max + min/2");
	Check(SmLifePct(50 << 8, 100 << 8) == 50 && SmLifePct(1, 0) == 0, "life percent");
	// gate
	Check(SmManaPasses(93, 5) && !SmManaPasses(94, 5), "mana roll <= 100 - 1.4*mana");
	Check(SmFatigueFloor(0) == 5 && SmFatigueFloor(0x2001) == 5 && SmFatigueFloor(100) == 100, "fatigue floor 5, cap 0x2000");
	Check(SmFatigueAdd(10, 11) == 27, "fatigue += (280 - SM)*mana/(SM + 100)");
	Check(SmCooldown(1000, 48) == 1032, "cooldown frame + 16 + delay/3");
	// branches
	Check(SmClearCrowd(24) == 266 && SmClearCrowd(25) == 273 && SmClearCrowd(80) == 264, "uncharged crowd near X: 25 / 80");
	Check(SmClearCrowdNoX(64) == 266 && SmClearCrowdNoX(89) == 273 && SmClearCrowdNoX(90) == 264, "uncharged crowd no X: 65 / 90");
	Check(SmChargeUp(1, 80, 66) == 274 && SmChargeUp(0, 80, 66) == 265 && SmChargeUp(1, 65, 66) == 265, "charge-up, Cobra Strike when hurt");
	Check(SmFinisher(8, 0) == 275 && SmFinisher(7, 0) == 270 && SmFinisher(0x30, 278) == 278, "finisher: Dragon Flight, Dragon Tail, else K");
	Check(SmSetCrowd(32) == 266 && SmSetCrowd(65) == 273 && SmSetCrowd(66) == 264, "charged crowd: 33 / 66");
	Check(SmSetFar(true) == 270 && SmSetFar(false) == 275, "charged, roll 80+: Dragon Tail in melee, Dragon Flight out");
	const auto uses = own_sigs::UsesOf("ai106hard");
	Check(uses.size() == 29, "ai106hard registered 29 entries in its uses");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");
	const auto petUses = own_sigs::UsesOf("ai106pet");
	int pets = 0;
	for (const sigscan::Entry* e : petUses) {
		pets += std::strncmp(e->name, "Ai106Pt", 7) == 0 ? 1 : 0;
	}
	Check(petUses.size() == 9 && pets == 4, "ai106pet registered 9 uses, its 4 own pet trace entries among them");
	const auto swUses = own_sigs::UsesOf("ai106sw");
	Check(swUses.size() == 22, "ai106sw registered 22 entries in its uses");
	return g_failures == 0 ? 0 : 1;
}
