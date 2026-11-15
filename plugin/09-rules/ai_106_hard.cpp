// ai_106_hard: monster AI part ai106hard (#270): ShadowWarrior and ShadowMaster, each in its own block below.
// Per-row status: docs/differences.md "Monster AI: ai106hard".
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

// ---- ShadowWarrior (#270) ----
// D2R's think 0x5ceea0 is replaced by 1.09d's 0x9da70 with its gate 0x9df90. Pure decisions: tests/ai_106_hard_test.cpp.
namespace ai106hard {

// 1.09d skill and state ids; D2R's skills.txt and states.txt rows have the same ids (merge/ids-skills.tsv, ids-states.tsv).
constexpr int32_t SwThrow = 2, SwShadowWarrior = 268, SwShadowMaster = 279, SwAssassin = 6, SwMelee = 1;
constexpr int32_t SwIdle = 25, SwFatigueCap = 0x2000, SwFatigueMin = 5;

// Target dropped when it is farther than aip1 or the owner farther than aip2 (both builds).
auto SwKeepsTarget(int32_t dist, int32_t ownerDist, int32_t p1, int32_t p2) noexcept -> bool { return dist <= p1 && ownerDist <= p2; }
// Per think: fatigue - 1, out of 0..0x2000 -> 0 (1.09d 0x9daa4; D2R takes 1 + aip4 and caps at 64 * aip8(H)).
auto SwFatigueTick(int32_t f) noexcept -> int32_t {
	--f;
	return f < 0 || f > SwFatigueCap ? 0 : f;
}
// The self-buff each buff skill tests: Blade Shield/bladeshield, Fade/fade, Burst of Speed/quickness, Venom/venomclaws.
auto SwBuffState(int32_t skill) noexcept -> int32_t {
	switch (skill) {
	case 277: return 158;
	case 267: return 159;
	case 258: return 157;
	case 278: return 31;
	default: return -1;
	}
}
// No target: 0 none, 1 the left skill, 2 the right one (tested second, so it wins).
auto SwBuffPick(int32_t left, bool leftHas, int32_t right, bool rightHas) noexcept -> int {
	if (SwBuffState(right) >= 0 && !rightHas) {
		return 2;
	}
	return SwBuffState(left) >= 0 && !leftHas ? 1 : 0;
}
// Level the shadow gets of an owner skill: max(1, SW/3 + level/2).
auto SwGiveLevel(int32_t sw, int32_t level) noexcept -> int32_t {
	const int32_t l = sw / 3 + level / 2;
	return l > 1 ? l : 1;
}
// Chance of the normal attack in melee: 60 - 8*difficulty - SW, outside 10..100 -> 10 (unsigned compare at 0x9ddd4).
auto SwAttackChance(int32_t difficulty, int32_t sw) noexcept -> int32_t {
	const int32_t c = 60 - 8 * difficulty - sw;
	return c < 10 || c > 100 ? 10 : c;
}
// Gate filter: not Throw, Shadow Warrior or Shadow Master; an Assassin skill; a ranged one only out of melee.
auto SwFiltered(int32_t skill, int32_t charClass, int32_t rangeType, bool inMelee) noexcept -> bool {
	return skill != SwThrow && skill != SwShadowWarrior && skill != SwShadowMaster && charClass == SwAssassin && (rangeType == SwMelee || !inMelee);
}
auto SwManaPasses(int32_t roll, int32_t mana) noexcept -> bool { return roll <= 100 - mana * 160 / 100; }
auto SwFatigueFloor(int32_t f) noexcept -> int32_t { return f < SwFatigueMin || f > SwFatigueCap ? SwFatigueMin : f; }
auto SwFatiguePasses(uint32_t fatigueRoll, uint32_t roll) noexcept -> bool { return fatigueRoll <= roll; }
auto SwFatigueAdd(int32_t sw, int32_t mana) noexcept -> int32_t { return (320 - sw) * mana / (sw + 100); }
auto SwCooldown(int32_t frame, int32_t delay) noexcept -> int32_t { return frame + 18 + delay / 3; }

}  // namespace ai106hard

// ---- ShadowMaster (#270) ----
// ShadowMaster (D2R init 0x5cec80, think 0x5cd740) plays 1.09d's think 0x9e130 (gate 0x9f280, special-target test 0x9f0d0,
// scan callbacks 0x9f1d0 sentries, 0x9f180 enemies, 0x9f220 special, run by 0xa4c50). Research row 106. D2R's data-driven
// scorer is gone: the init only clears the cooldown/fatigue and marks the first think; the think is 1.09d's tree.
// Ids (skills, states, monster classes) are the same rows in 1.09d and D2R (merge/ids-*.tsv, D2R 3.x tables).
// Test word in 09-rules-off.txt: ai106smtrace logs every decision, not only the sampled ones.
namespace ai106sm {

// Pure decisions (tests/ai_106_hard_test.cpp).
constexpr int32_t SmSkillShadowMaster = 279;
// 1.09d's first-think list, in its order (0x9e1cd..0x9e84f): Mind Blast, Cloak of Shadows, Blade Shield, Lightning
// Sentry, Inferno Sentry, Blade Fury, Blades of Ice, Cobra Strike, Dragon Flight, Dragon Tail, Claw Mastery, Weapon
// Block, Quickness (Burst of Speed), Fade, Venom; then Attack at level 1 when missing.
extern const int32_t SmList[15];
const int32_t SmList[15] = {273, 264, 277, 271, 272, 266, 274, 265, 275, 270, 252, 263, 258, 267, 278};
// The four no-target self-buffs: skill, the state it gives (skip while the shadow has it), roll below
struct SmBuff {
	int32_t skill, state, below;
};
constexpr SmBuff SmBuffs[4] = {{277, 0x9e, 5}, {267, 0x9f, 6}, {258, 0x9d, 7}, {278, 0x1f, 8}};
constexpr int32_t SmSentryA = 412, SmSentryB = 415;  // lightningsentry, infernosentry (monstats rows)
constexpr int32_t SmChargeFirst = 122, SmChargeLast = 127;  // progressive_* states: 1.09d's D2Common 11234 bits

// clamp(L/2 + SM/2 + difficulty, 3, 24) (0x9e230)
auto SmLevel(int32_t own, int32_t sm, int32_t diff) noexcept -> int32_t {
	const int32_t v = own / 2 + sm / 2 + diff;
	return v <= 3 ? 3 : (v >= 24 ? 24 : v);
}
// fatigue -4 per think, < 0 or > 0x2000 -> 0 (0x9e166)
auto SmFatigueTick(int32_t f) noexcept -> int32_t {
	f -= 4;
	return f < 0 || f > 0x2000 ? 0 : f;
}
// 50 - 10*difficulty - SM, outside 10..100 -> 10 (0x9eb1e)
auto SmAttackChance(int32_t diff, int32_t sm) noexcept -> int32_t {
	const int32_t c = 50 - 10 * diff - sm;
	return c > 100 || c < 10 ? 10 : c;
}
auto SmTrap(int32_t roll2) noexcept -> int32_t { return roll2 != 0 ? 272 : 271; }
auto SmOffset(int32_t roll20) noexcept -> int32_t { return 10 - roll20; }
// 1.09d's distance (0xa4150/0xa4210): max + min/2
auto SmDist(int32_t dx, int32_t dy) noexcept -> int32_t {
	dx = dx < 0 ? -dx : dx;
	dy = dy < 0 ? -dy : dy;
	return dx > dy ? (2 * dx + dy) / 2 : (2 * dy + dx) / 2;
}
// D2Common 10368: life * 100 / max life (whole points), 0 without max life
auto SmLifePct(int32_t life256, int32_t max256) noexcept -> int32_t {
	const int32_t mx = max256 >> 8;
	return mx == 0 ? 0 : (life256 >> 8) * 100 / mx;
}
// 10968's owner bonus on a skill the shadow has: +1 under Battle Command (state 51), +2 under a skill shrine (state 134)
auto SmOwnerBonus(bool battleCommand, bool skillShrine) noexcept -> int32_t { return (battleCommand ? 1 : 0) + (skillShrine ? 2 : 0); }
auto SmBuffRolls(int i, int32_t roll, bool hasState) noexcept -> bool { return roll < SmBuffs[i].below && !hasState; }
// Gate (0x9f280): mana roll, fatigue floor, fatigue added, cooldown
auto SmManaPasses(int32_t roll, int32_t mana) noexcept -> bool { return roll <= 100 - 140 * mana / 100; }
auto SmFatigueFloor(int32_t f) noexcept -> int32_t { return f < 5 || f > 0x2000 ? 5 : f; }
auto SmFatigueAdd(int32_t sm, int32_t mana) noexcept -> int32_t { return (280 - sm) * mana / (sm + 100); }
auto SmCooldown(int32_t frame, int32_t delay) noexcept -> int32_t { return frame + 16 + delay / 3; }
// Charge-ups while uncharged, X found within 0x30 (0x9ec82): more than 6 enemies -> 25 / 80 split
auto SmClearCrowd(int32_t r) noexcept -> int32_t { return r < 25 ? 266 : (r < 80 ? 273 : 264); }
// Uncharged, no X, crowd (0x9edd3): 65 / 90 split
auto SmClearCrowdNoX(int32_t r) noexcept -> int32_t { return r < 65 ? 266 : (r < 90 ? 273 : 264); }
// rand(2) ? Blades of Ice : Cobra Strike, Cobra Strike below the life threshold
auto SmChargeUp(int32_t roll2, int32_t life, int32_t below) noexcept -> int32_t { return life < below || roll2 == 0 ? 265 : 274; }
// Charged, X found (0x9eec4): within 0x30 Dragon Flight from 8 on, Dragon Tail closer; else K
auto SmFinisher(int32_t dist, int32_t k) noexcept -> int32_t { return dist < 0x30 ? (dist >= 8 ? 275 : 270) : k; }
// Charged, no X, crowd (0x9f01c): 33 / 66 split
auto SmSetCrowd(int32_t r) noexcept -> int32_t { return r < 33 ? 266 : (r < 66 ? 273 : 264); }
auto SmSetFar(bool melee) noexcept -> int32_t { return melee ? 270 : 275; }

}  // namespace ai106sm

namespace {

using Unit = void;
using Game = void;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

// 09's own entries: the function's first bytes (rip-relative displacements and branch targets wild), found exactly once on
// the loader image 0x6ab3782c (checked on its dump); the cache row gives the RVA there.
sigscan::Entry g_smThink {"Ai106SmThink", "ai106hard", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8d ac 24 10 fb ff ff 48 81 ec f0 05 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4 "
                          "48 89 85 e0 04 00 00"};
sigscan::Entry g_smInit {"Ai106SmInit", "ai106hard", sigscan::Kind::Code, 0, 0,
                         "48 89 5c 24 18 55 56 57 41 56 41 57 48 83 ec 30 49 8b 28 4c 8b f9 33 ff 48 8b ca 4d 8b f0 48 8b f2 48 89 7d 44 c7 45 4c 01 00 00 00"};
// (unit) -> its owner or null (1.09d 0x8c860)
sigscan::Entry g_smOwner {"Ai106SmOwner", "ai106hard", sigscan::Kind::Code, 0, 0,
                          "40 53 48 83 ec 20 48 8b d9 e8 ?? ?? ?? ?? 83 f8 01 0f 85 ?? ?? ?? ?? 48 85 db 74 0d 48 8b cb e8 ?? ?? ?? ??"};
// (game, unit, target, owner, melee, ctx, 0, 6) -> non-zero when it acted (1.09d 0x90050)
sigscan::Entry g_smFollow {"Ai106SmFollow", "ai106hard", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 10 48 89 6c 24 18 48 89 74 24 20 48 89 4c 24 08 57 41 54 41 55 41 56 41 57 48 83 ec 60"};
// (game, unit, target): run at the target (1.09d 0x8d5f0)
sigscan::Entry g_smRun {"Ai106SmRunApproach", "ai106hard", sigscan::Kind::Code, 0, 0,
                        "48 83 ec 48 33 c0 66 89 44 24 38 c6 44 24 30 01 89 44 24 28 44 8d 48 0f 89 44 24 20 e8 ?? ?? ?? ??"};
// (unitSkill) -> the skill's monster mode (1.09d 10975)
sigscan::Entry g_smMode {"Ai106SmSkillMode", "ai106hard", sigscan::Kind::Code, 0, 0,
                         "48 83 ec 28 48 85 c9 75 1a 88 4c 24 30 48 8d 4c 24 30 e8 ?? ?? ?? ?? 84 c0 74 01 cc 33 c0 48 83 c4 28 c3 8b 41 10 48 83 c4 28 c3 cc cc cc"};
// (unit, unitSkill) -> range type, 1 = melee (1.09d 11016)
sigscan::Entry g_smRange {"Ai106SmRangeType", "ai106hard", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 08 57 48 83 ec 20 48 8b da 48 8b f9 48 85 d2 75 0f 33 db 8b c3 48 8b 5c 24 30 48 83 c4 20"};
// (dataFlag, skill id, level) -> mana cost (1.09d 11027)
sigscan::Entry g_smMana {"Ai106SmManaCost", "ai106hard", sigscan::Kind::Code, 0, 0,
                         "48 89 5c 24 08 57 48 83 ec 20 41 8b f8 e8 ?? ?? ?? ?? 48 8b d8 48 85 c0 75 13 48 8d 4c 24 40 88 44 24 40"};
// (unit, skill id, -1) -> the unit's skill or null (1.09d 10949)
sigscan::Entry g_smSkill {"Ai106SmSkillById", "ai106hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 57 48 83 ec 20 41 8b d8 8b fa e8 ?? ?? ?? ?? 48 85 c0 75 20"};
// (unit, skill id, level, 0, file, line): gives the skill at that level (1.09d 10953)
sigscan::Entry g_smAdd {"Ai106SmAddSkill", "ai106hard", sigscan::Kind::Code, 0, 0,
                        "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 48 83 ec 30 41 8b e8 8b fa 48 8b f1 45 85 c0 0f 85 ?? ?? ?? ??"};
// (unit, skill id, -1): left and right skill (1.09d 10961, 10962); the two bodies differ only in the slot (+8, +0x10)
#define SM_HAND(slot)                                                                                                     \
	"48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 57 48 83 ec 20 41 8b f0 8b da 48 8b e9 e8 ?? ?? ?? ?? 0f b6 c8 8b d3 e8 ?? ?? ?? ?? " \
	"48 8b f8 48 85 c0 75 13 48 8d 4c 24 48 88 44 24 48 e8 ?? ?? ?? ?? 84 c0 74 01 cc 48 8b cd e8 ?? ?? ?? ?? 48 8b d8 33 c0 48 85 db " \
	"74 2e 85 c0 75 1e 48 39 3b 75 0c 39 73 4c 75 07 b8 01 00 00 00 eb 04 48 8b 5b 08 48 85 db 75 e2 85 c0 74 0c 48 8b cd e8 ?? ?? ?? ?? " \
	"48 89 58 " slot
sigscan::Entry g_smLeft {"Ai106SmSetLeft", "ai106hard", sigscan::Kind::Code, 0, 0, SM_HAND("08")};
sigscan::Entry g_smRight {"Ai106SmSetRight", "ai106hard", sigscan::Kind::Code, 0, 0, SM_HAND("10")};
#undef SM_HAND
// (game, unit, out, callback, kind): kind 1 runs callback(game, unit, other, out) on the units of the rooms near the unit
// (1.09d 0xa4c50 kind 1)
sigscan::Entry g_smScan {"Ai106SmScan", "ai106hard", sigscan::Kind::Code, 0, 0, "40 55 53 56 57 41 54 41 56 41 57 48 8d 6c 24 e1 48 81 ec 90 00 00 00 49 8b d9"};
// (self, other) -> non-zero for a target worth the heavy branch: D2R's own rewrite of 1.09d 0x9f0d0 (monster part)
sigscan::Entry g_smSpecial {"Ai106SmSpecial", "ai106hard", sigscan::Kind::Code, 0, 0,
                            "48 89 74 24 10 57 48 83 ec 20 48 8b fa 48 8b f1 48 85 d2 0f 84 ?? ?? ?? ?? 48 3b ca 0f 84 ?? ?? ?? ?? 48 8b ca e8 ?? ?? ?? ?? "
                            "83 f8 01 0f 85 ?? ?? ?? ??"};
// (game, unit, other) -> non-zero when the unit may attack the other (D2R's SM think picks targets with it)
sigscan::Entry g_smHostile {"Ai106SmHostile", "ai106hard", sigscan::Kind::Code, 0, 0, "41 b1 01 e9 ?? ?? ?? ?? cc cc cc cc cc cc cc cc 45 33 c9 e9 ?? ?? ?? ??"};
constexpr sigscan::CacheRow SmCache[] = {{&g_smThink, 0x5cd740}, {&g_smInit, 0x5cec80},  {&g_smOwner, 0x4a53c0}, {&g_smFollow, 0x5bd1e0},
                                         {&g_smRun, 0x4a74a0},   {&g_smMode, 0x33d900},  {&g_smRange, 0x33f790}, {&g_smMana, 0x33d480},
                                         {&g_smSkill, 0x33dcd0}, {&g_smAdd, 0x33efb0},   {&g_smLeft, 0x33ec70},  {&g_smRight, 0x33ef10},
                                         {&g_smScan, 0x596340},  {&g_smSpecial, 0x5d0f10}, {&g_smHostile, 0x48e460}};
#define SM_OWN                                                                                                                       \
	&g_smThink, &g_smInit, &g_smOwner, &g_smFollow, &g_smRun, &g_smMode, &g_smRange, &g_smMana, &g_smSkill, &g_smAdd, &g_smLeft, \
	    &g_smRight, &g_smScan, &g_smSpecial, &g_smHostile
#define SM_USES                                                                                                                  \
	SM_OWN, &d2r::sig::AiIdle, &d2r::sig::AiUseSkill, &d2r::sig::UnitSeed, &d2r::sig::UnitHasState, &d2r::sig::UnitSkillLevel, \
	    &d2r::sig::SetUnitStat, &d2r::sig::UnitStatNoParam, &d2r::sig::UnitMaxLife, &d2r::sig::SkillTargetUnit, &d2r::sig::UnitDead, \
	    &d2r::sig::UnitModeOf, &d2r::sig::GetSkillRecord, &d2r::sig::EvalSkillCalc, &d2r::sig::RecordOffsets

template <typename T>
auto Fld(const uint8_t* p, int off) noexcept -> T {
	return d2r::At<T>(p, off);
}
template <typename T>
auto& Ref(uint8_t* p, int off) noexcept {
	return *reinterpret_cast<T*>(p + off);
}

// D2R's think context: +0 control, +0x10 target, +0x20 its distance, +0x24 non-zero in melee, +0x28 monstats record,
// +0x38 difficulty. Control: +0x44 cooldown frame (1.09d +0x14), +0x48 fatigue (1.09d +0x18), +0x4c D2R's SM level, here
// 0 until the first think ran (1.09d +0x1c).
constexpr int SmCtlCooldown = 0x44, SmCtlFatigue = 0x48, SmCtlFirst = 0x4c;

std::atomic<uint32_t> g_smHits[24];
bool g_smTrace = false;
void SmHit(int slot, const char* what, int32_t skill) noexcept {
	if (plog::Sample(g_smHits[slot]) || g_smTrace) {
		plog::Info("ai106hard: ShadowMaster %s, skill %d (%u so far)", what, skill, g_smHits[slot].load());
	}
}

auto SmRoll(Unit* u, uint32_t n) noexcept -> int32_t {
	return static_cast<int32_t>(d2r::RandomBelow(d2r::Engine<Fn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(u), n));
}
auto SmType(Unit* u) noexcept -> int32_t { return d2r::At<int32_t>(u, d2r::rva::UnitType); }
auto SmClass(Unit* u) noexcept -> int32_t { return d2r::At<int32_t>(u, d2r::rva::UnitClassId); }
auto SmHas(Unit* u, int state) noexcept -> bool { return d2r::Engine<Fn<int32_t, Unit*, int>>(d2r::sig::UnitHasState)(u, state) != 0; }
auto SmOwnerOf(Unit* u) noexcept -> Unit* { return d2r::Engine<Fn<Unit*, Unit*>>(g_smOwner)(u); }
auto SmSkillOf(Unit* u, int id) noexcept -> void* { return d2r::Engine<Fn<void*, Unit*, int, int>>(g_smSkill)(u, id, -1); }
auto SmLevelOf(Unit* u, void* sk) noexcept -> int32_t {
	return sk == nullptr ? 0 : d2r::Engine<Fn<int32_t, Unit*, void*, int, int>>(d2r::sig::UnitSkillLevel)(u, sk, 1, 0);
}
auto SmOf(Unit* owner) noexcept -> int32_t { return SmLevelOf(owner, SmSkillOf(owner, ai106sm::SmSkillShadowMaster)); }
auto SmAlive(Unit* u) noexcept -> bool {
	const uint32_t mode = d2r::Engine<Fn<uint32_t, Unit*>>(d2r::sig::UnitModeOf)(u);
	return mode != 0 && mode != 12;
}
auto SmDistXY(Unit* u, int32_t x, int32_t y) noexcept -> int32_t {
	int32_t ux = 0, uy = 0;
	d2r::UnitXY(static_cast<d2r::Unit*>(u), &ux, &uy);
	return ai106sm::SmDist(ux - x, uy - y);
}
auto SmDistTo(Unit* a, Unit* b) noexcept -> int32_t {
	int32_t x = 0, y = 0;
	d2r::UnitXY(static_cast<d2r::Unit*>(b), &x, &y);
	return SmDistXY(a, x, y);
}
// 1.09d 0x9f0d0: a player, or (D2R's own test) a monster worth the heavy branch
auto SmSpecial(Unit* self, Unit* other) noexcept -> bool {
	if (other == nullptr || other == self) {
		return false;
	}
	return SmType(other) == 0 || d2r::Engine<Fn<int32_t, Unit*, Unit*>>(g_smSpecial)(self, other) != 0;
}

struct SmOut {
	Unit* hit;
	int32_t count;
};
// 0x9f1d0: live lightning or inferno sentries within 0x80
auto SmCbSentry(Game*, Unit* self, Unit* other, SmOut* out) noexcept -> int64_t {
	if (other != self && SmType(other) == 1 && SmAlive(other) && SmDistTo(self, other) <= 0x80 &&
	    (SmClass(other) == ai106sm::SmSentryA || SmClass(other) == ai106sm::SmSentryB)) {
		++out->count;
	}
	return 0;
}
// 0x9f180: live enemy monsters within 0x40 (D2R's hostility test for 1.09d's ally and alignment tests)
auto SmCbEnemy(Game* g, Unit* self, Unit* other, SmOut* out) noexcept -> int64_t {
	if (other != self && SmType(other) == 1 && SmAlive(other) && d2r::Engine<Fn<int32_t, Game*, Unit*, Unit*>>(g_smHostile)(g, self, other) != 0 &&
	    SmDistTo(self, other) <= 0x40) {
		++out->count;
	}
	return 0;
}
// 0x9f220: live special monsters within 0x40, the last one kept
auto SmCbSpecial(Game*, Unit* self, Unit* other, SmOut* out) noexcept -> int64_t {
	if (other != self && SmType(other) == 1 && SmAlive(other) && SmSpecial(self, other) && SmDistTo(self, other) <= 0x40) {
		out->hit = other;
		++out->count;
	}
	return 0;
}
using SmCb = int64_t (*)(Game*, Unit*, Unit*, SmOut*) noexcept;
auto SmScan(Game* g, Unit* u, SmCb cb) noexcept -> SmOut {
	SmOut out {nullptr, 0};
	d2r::Engine<Fn<void, Game*, Unit*, void*, void*, int>>(g_smScan)(g, u, &out, reinterpret_cast<void*>(cb), 1);
	return out;
}

struct SmThinkState {
	Game* g;
	Unit* u;
	Unit* owner;
	uint8_t* ctl;
	uint8_t* ctx;
	bool melee;
	int32_t sm;
};

void SmUse(const SmThinkState& s, int mode, int skill, Unit* target, int32_t x, int32_t y) noexcept {
	d2r::Engine<Fn<int32_t, Game*, Unit*, uint8_t, int, Unit*, int, int, uint8_t>>(d2r::sig::AiUseSkill)(s.g, s.u, static_cast<uint8_t>(mode), skill,
	                                                                                                        target, x, y, 0);
}
// 1.09d's plain attack after a refused gate in melee (mode 4, skill 0)
auto SmPlain(const SmThinkState& s, Unit* target) noexcept -> bool {
	if (target == nullptr) {
		// shortcut: reached when the target was dropped (owner more than aip2 (25) away) while ctx still says melee: 1.09d swings at
		// nothing (mode 4, no target); the port refuses and moves on to the next branch, since D2R's AiUseSkill is not given a null target
		return false;
	}
	SmHit(20, "gate refused in melee: plain attack", 0);
	SmUse(s, 4, 0, target, 0, 0);
	return true;
}

// 1.09d 0x9f280 (skill, melee, target, x, y). True when it cast, attacked or ran.
// shortcut: true once the command is sent; 1.09d returns the engine call's result (0 when the mode change is refused).
auto SmGate(const SmThinkState& s, int skill, Unit* target, int32_t x, int32_t y, int slot, const char* what) noexcept -> bool {
	using namespace ai106sm;
	if (target != nullptr && (target == s.owner || target == s.u)) {
		return false;
	}
	void* const sk = SmSkillOf(s.u, skill);
	if (sk == nullptr) {
		return false;  // 1.09d asserts; every skill here was given on the first think
	}
	const bool meleeSkill = d2r::Engine<Fn<int32_t, Unit*, void*>>(g_smRange)(s.u, sk) == 1;
	if (!meleeSkill && s.melee) {
		return SmPlain(s, target);
	}
	const int32_t level = SmLevelOf(s.u, sk);
	if (skill != 0) {
		const uint32_t df = d2r::DataFlag(static_cast<d2r::Game*>(s.g));
		const int32_t mana = d2r::Engine<Fn<int32_t, uint32_t, int, int>>(g_smMana)(df, skill, level);
		bool ok = SmManaPasses(SmRoll(s.u, 100), mana) && Ref<int32_t>(s.ctl, SmCtlCooldown) <= d2r::At<int32_t>(s.g, d2r::rva::GameFrame);
		if (ok) {
			const int32_t f = SmFatigueFloor(Ref<int32_t>(s.ctl, SmCtlFatigue));
			Ref<int32_t>(s.ctl, SmCtlFatigue) = f;
			const uint32_t rf = static_cast<uint32_t>(SmRoll(s.u, static_cast<uint32_t>(f)));
			ok = rf <= static_cast<uint32_t>(SmRoll(s.u, 100));
		}
		if (!ok) {
			return s.melee ? SmPlain(s, target) : false;
		}
		Ref<int32_t>(s.ctl, SmCtlFatigue) += SmFatigueAdd(s.sm, mana);
	}
	if (meleeSkill && !s.melee) {
		if (target == nullptr) {
			return false;
		}
		SmHit(21, "melee skill out of melee: runs at the target", skill);
		d2r::Engine<Fn<void, Game*, Unit*, Unit*>>(g_smRun)(s.g, s.u, target);
		return true;
	}
	// cooldown = frame + 16 + delay/3; D2R's delay is the calc at skills record +0x234 (1.09d's plain +0xd0)
	const uint32_t df = d2r::DataFlag(static_cast<d2r::Game*>(s.g));
	const uint8_t* rec = d2r::Engine<Fn<const uint8_t*, uint32_t, int>>(d2r::sig::GetSkillRecord)(df, skill);
	int32_t delay = 0;
	if (rec != nullptr) {
		delay = d2r::Engine<Fn<int32_t, uint32_t, Unit*, int32_t, int, int32_t>>(d2r::sig::EvalSkillCalc)(df, s.u, Fld<int32_t>(rec, 0x234), skill,
		                                                                                                     level > 1 ? level : 1);
	}
	Ref<int32_t>(s.ctl, SmCtlCooldown) = SmCooldown(d2r::At<int32_t>(s.g, d2r::rva::GameFrame), delay);
	SmHit(slot, what, skill);
	const int mode = static_cast<uint8_t>(d2r::Engine<Fn<int32_t, void*>>(g_smMode)(sk));
	SmUse(s, mode, skill, target, x, y);
	return true;
}

void SmFirstThink(Game* g, Unit* u, Unit* owner, int32_t sm, int32_t diff) noexcept {
	(void)g;
	auto* const setStat = d2r::Engine<Fn<void, Unit*, int, int, int>>(d2r::sig::SetUnitStat);
	setStat(u, 0, 10 * sm, 0);  // strength
	setStat(u, 2, 10 * sm, 0);  // dexterity
	auto* const add = d2r::Engine<Fn<void, Unit*, int, int, int, const char*, int>>(g_smAdd);
	int32_t last = 0;
	for (int32_t id : ai106sm::SmList) {
		// 1.09d's L is the shadow's own level of the skill before the list (0 when it lacks it), not the owner's
		void* const sk = SmSkillOf(u, id);
		const int32_t own = sk == nullptr ? 0 : SmLevelOf(u, sk) + ai106sm::SmOwnerBonus(SmHas(owner, 51), SmHas(owner, 134));
		last = ai106sm::SmLevel(own, sm, diff);
		add(u, id, last, 0, __FILE__, __LINE__);
	}
	if (SmSkillOf(u, 0) == nullptr) {
		add(u, 0, 1, 0, __FILE__, __LINE__);
	}
	d2r::Engine<Fn<void, Unit*, int, int>>(g_smLeft)(u, 0, -1);
	d2r::Engine<Fn<void, Unit*, int, int>>(g_smRight)(u, 0, -1);
	plog::Info("ai106hard: ShadowMaster first think: SM %d, difficulty %d, 15 skills at %d (Venom), str/dex %d", sm, diff, last, 10 * sm);
}

auto SmFollow(const SmThinkState& s, Unit* target) noexcept -> bool {
	return d2r::Engine<Fn<int32_t, Game*, Unit*, Unit*, Unit*, int32_t, uint8_t*, int32_t, int32_t>>(g_smFollow)(
	           s.g, s.u, target, s.owner, Fld<int32_t>(s.ctx, 0x24), s.ctx, 0, 6) != 0;
}

// The trap point: base + (10 - rand(20)) per axis
void SmPoint(Unit* u, Unit* base, int32_t* x, int32_t* y) noexcept {
	int32_t bx = 0, by = 0;
	d2r::UnitXY(static_cast<d2r::Unit*>(base), &bx, &by);
	*x = bx + ai106sm::SmOffset(SmRoll(u, 20));
	*y = by + ai106sm::SmOffset(SmRoll(u, 20));
}

// 1.09d 0x9e130
void SmThink(Game* g, Unit* u, uint8_t* ctx) noexcept {
	using namespace ai106sm;
	uint8_t* const ctl = Fld<uint8_t*>(ctx, 0);
	Ref<int32_t>(ctl, SmCtlFatigue) = SmFatigueTick(Ref<int32_t>(ctl, SmCtlFatigue));
	Unit* const owner = SmOwnerOf(u);
	if (owner == nullptr) {
		SmHit(0, "no owner: idle 20", 0);
		d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, 20);
		return;
	}
	const uint8_t* rec = Fld<const uint8_t*>(ctx, 0x28);
	const int32_t diff = Fld<uint8_t>(ctx, 0x38);
	auto aip = [&](int n) noexcept { return static_cast<int32_t>(Fld<int16_t>(rec, 0x90 + (n - 1) * 6 + diff * 2)); };
	Unit* target = Fld<Unit*>(ctx, 0x10);
	if (target != nullptr && (Fld<int32_t>(ctx, 0x20) > aip(1) || SmDistTo(u, owner) > aip(2))) {
		target = nullptr;
	}
	const int32_t sm = SmOf(owner);
	if (Ref<int32_t>(ctl, SmCtlFirst) == 0) {
		Ref<int32_t>(ctl, SmCtlFirst) = 1;
		SmFirstThink(g, u, owner, sm, diff);
	}
	const int32_t life = SmLifePct(d2r::Engine<Fn<int32_t, Unit*, int>>(d2r::sig::UnitStatNoParam)(u, 6),
	                               d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitMaxLife)(u));
	const SmThinkState s {g, u, owner, ctl, ctx, Fld<int32_t>(ctx, 0x24) != 0, sm};
	int32_t k = 0;  // 1.09d's ebx: the skill a charged think falls back to

	if (target == nullptr) {
		k = SmTrap(SmRoll(u, 2));
		if (SmRoll(u, 100) < 8 && SmScan(g, u, SmCbSentry).count < 4) {
			int32_t x = 0, y = 0;
			SmPoint(u, owner, &x, &y);
			if (SmDistXY(u, x, y) >= 5 && SmDistXY(owner, x, y) >= 5 && SmGate(s, k, nullptr, x, y, 1, "no target: trap near the owner")) {
				return;
			}
		}
		for (int i = 0; i < 4; ++i) {
			if (SmBuffRolls(i, SmRoll(u, 100), SmHas(u, SmBuffs[i].state))) {
				k = SmBuffs[i].skill;
				if (SmGate(s, k, nullptr, 0, 0, 2 + i, "no target: self-buff")) {
					return;
				}
			}
		}
		Unit* const t = d2r::Engine<Fn<Unit*, Game*, Unit*>>(d2r::sig::SkillTargetUnit)(g, owner);
		if (t == nullptr || SmType(t) != 1 || d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitDead)(t) != 0) {
			SmHit(6, "no target: follows the owner", 0);
			SmFollow(s, nullptr);
			return;
		}
		SmHit(7, "no target: takes the owner's target", k);
		target = t;
	}
	if (SmFollow(s, target)) {
		return;
	}
	if (s.melee && SmRoll(u, 100) < SmAttackChance(diff, sm)) {
		k = 0;
		if (SmGate(s, 0, target, 0, 0, 8, "attack roll")) {
			return;
		}
	}
	bool charged = false;
	for (int st = SmChargeFirst; st <= SmChargeLast; ++st) {
		charged = charged || SmHas(u, st);
	}
	Unit* x = SmSpecial(u, target) ? target : SmOwnerOf(target);
	if (x == nullptr) {
		const SmOut o = SmScan(g, u, SmCbSpecial);
		x = o.count != 0 ? o.hit : nullptr;
	}
	bool done = false;
	if (!charged) {
		if (x != nullptr) {
			const int32_t d = SmDistTo(u, x);
			if (d > 0x20 && !SmHas(u, 0x9e)) {
				done = SmGate(s, 277, nullptr, 0, 0, 9, "uncharged, X far: Blade Shield");
			} else if (d < 0x30) {
				const int32_t sk = SmScan(g, u, SmCbEnemy).count > 6 ? SmClearCrowd(SmRoll(u, 100)) : SmChargeUp(SmRoll(u, 2), life, 66);
				done = SmGate(s, sk, x, 0, 0, 10, "uncharged, X near");
			}
		} else if (SmScan(g, u, SmCbEnemy).count > 6) {
			if (SmRoll(u, 100) < 5) {
				if (SmScan(g, u, SmCbSentry).count < 3) {
					int32_t px = 0, py = 0;
					SmPoint(u, owner, &px, &py);
					done = SmGate(s, SmTrap(SmRoll(u, 2)), nullptr, px, py, 11, "uncharged, crowd: trap near the owner");
				}
			} else if (SmRoll(u, 100) < 25) {
				done = SmGate(s, SmClearCrowdNoX(SmRoll(u, 100)), target, 0, 0, 12, "uncharged, crowd");
			}
		}
		if (!done) {
			done = SmGate(s, SmChargeUp(SmRoll(u, 2), life, 40), target, 0, 0, 13, "uncharged: charge-up");
		}
	} else if (x != nullptr) {
		const int32_t sk = SmFinisher(SmDistTo(u, x), k);
		done = SmGate(s, sk, x, 0, 0, 14, "charged, X: finisher") || SmGate(s, sk, target, 0, 0, 15, "charged, X refused: same skill on the target");
	} else {
		const int32_t r = SmRoll(u, 100);
		int32_t sk = k;
		if (r < 20) {
			if (SmScan(g, u, SmCbEnemy).count > 4) {
				if (SmScan(g, u, SmCbSentry).count < 2 && SmRoll(u, 100) < 7) {
					sk = SmTrap(SmRoll(u, 2));
					int32_t px = 0, py = 0;
					SmPoint(u, target, &px, &py);
					done = SmGate(s, sk, nullptr, px, py, 16, "charged, crowd: trap near the target");
				} else {
					sk = SmSetCrowd(SmRoll(u, 100));
				}
			}
		} else if (r < 80) {
			sk = SmChargeUp(SmRoll(u, 2), life, 66);
		} else {
			sk = SmSetFar(s.melee);
		}
		done = done || SmGate(s, sk, target, 0, 0, 17, "charged");
	}
	if (!done) {
		SmHit(18, "every cast refused: idle 20", 0);
		d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, 20);
	}
}

// D2R's init gave the shadow every owner-class skill at D2R's level; 1.09d gives its list on the first think instead.
void SmInit(Game*, Unit*, uint8_t* ctx) noexcept {
	uint8_t* const ctl = Fld<uint8_t*>(ctx, 0);
	Ref<int32_t>(ctl, SmCtlCooldown) = 0;
	Ref<int32_t>(ctl, SmCtlFatigue) = 0;
	Ref<int32_t>(ctl, SmCtlFirst) = 0;
}

// Expected bytes: think mov [rsp+0x20],rbx / push rbp / push rsi / push rdi; init mov [rsp+0x18],rbx / push rbp / push rsi / push rdi
constexpr uint8_t SmThinkEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57};
constexpr uint8_t SmInitEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x55, 0x56, 0x57};
void* g_smThinkOrig = nullptr;
void* g_smInitOrig = nullptr;

void SmInstall(const D2RL::PluginContext* context, char* on, size_t onCap, char* bad, size_t badCap) noexcept {
	auto add = [](char* list, size_t cap, const char* name) noexcept {
		const size_t n = std::strlen(list);
		std::snprintf(list + n, cap - n, "%s%s", n ? ", " : "", name);
	};
	g_smTrace = off_switch::Off("ai106smtrace");
	// the think first: without it the init must stay D2R's (D2R's think reads the SM level the init sets)
	if (!context->InstallInlineHook(g_smThink.rva, SmThinkEntry, sizeof(SmThinkEntry), reinterpret_cast<void*>(SmThink), &g_smThinkOrig)) {
		add(bad, badCap, "ShadowMaster");
	} else if (!context->InstallInlineHook(g_smInit.rva, SmInitEntry, sizeof(SmInitEntry), reinterpret_cast<void*>(SmInit), &g_smInitOrig)) {
		add(on, onCap, "ShadowMaster 1.09d think");
		add(bad, badCap, "ShadowMaster init (D2R's skill levels kept, no 1.09d list)");
	} else {
		add(on, onCap, "ShadowMaster 1.09d think and init");
	}
}
// ---- end ShadowMaster ----

// ---- ShadowWarrior (#270) ----
using SwAiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;

// Own entries: function entries or call sites (Rip) found exactly once on the loader image's dump. The owner, follow,
// add-skill, skill-by-id, mana, range, mode and run entries are ShadowMaster's (g_sm*).
// (game, unit, ctx): the think, 1.09d 0x9da70
sigscan::Entry g_swThink {"SwThink", "ai106hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 55 56 57 41 54 41 55 41 56 41 57 48 83 ec 60 49 8b 68 28"};
// (unit) -> left / right skill (1.09d 0xc4de2 / 0xc4dee), through the think's two calls at 0x5cefd9 / 0x5cefe4
sigscan::Entry g_swLeft {"SwLeftSkill", "ai106hard", sigscan::Kind::Rip, 4, 8, "49 8b cc e8 ?? ?? ?? ?? 49 8b cc 48 8b d8 e8 ?? ?? ?? ?? 48 8b f8 48 85 db"};
sigscan::Entry g_swRight {"SwRightSkill", "ai106hard", sigscan::Kind::Rip, 15, 19, "49 8b cc e8 ?? ?? ?? ?? 49 8b cc 48 8b d8 e8 ?? ?? ?? ?? 48 8b f8 48 85 db"};
// (dataFlag, skill id) -> skills.txt charclass (1.09d D2Common 11008)
sigscan::Entry g_swCharClass {"SwSkillCharClass", "ai106hard", sigscan::Kind::Code, 0, 0, "48 83 ec 28 e8 ?? ?? ?? ?? 48 85 c0 74 08 0f be 40 2c"};

constexpr char SwFile[] = "ai_106_hard.cpp";

// D2R's think context: +0 control (+0x44 cooldown, +0x48 fatigue), +0x10 target, +0x20 its distance, +0x24 in melee,
// +0x28 monstats record, +0x38 difficulty. Game: +0x106 data flag, +0x170 frame.
struct SwCtx {
	uint8_t* c;
	auto Ctrl() const noexcept -> uint8_t* { return Fld<uint8_t*>(c, 0); }
	auto Target() const noexcept -> Unit* { return Fld<Unit*>(c, 0x10); }
	auto Dist() const noexcept -> int32_t { return Fld<int32_t>(c, 0x20); }
	auto InMelee() const noexcept -> int32_t { return Fld<int32_t>(c, 0x24); }
	auto Diff() const noexcept -> int32_t { return Fld<uint8_t>(c, 0x38); }
	auto P(int n) const noexcept -> int32_t { return Fld<int16_t>(Fld<const uint8_t*>(c, 0x28), 0x90 + (n - 1) * 6 + Diff() * 2); }
	auto Fatigue() const noexcept -> int32_t& { return *reinterpret_cast<int32_t*>(Ctrl() + 0x48); }
	auto Cooldown() const noexcept -> int32_t& { return *reinterpret_cast<int32_t*>(Ctrl() + 0x44); }
};
auto SwFlag(Game* g) noexcept -> uint32_t { return Fld<uint8_t>(static_cast<const uint8_t*>(g), 0x106); }
auto SwFrame(Game* g) noexcept -> int32_t { return Fld<int32_t>(static_cast<const uint8_t*>(g), 0x170); }

auto SwRoll(Unit* u, uint32_t n) noexcept -> uint32_t { return d2r::RandomBelow(d2r::Engine<Fn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(u), n); }
void SwIdleFor(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, n); }
auto SwId(void* sk) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, void*, const char*, int>>(d2r::sig::UnitSkillId)(sk, SwFile, __LINE__); }
auto SwLevel(Unit* u, void* sk) noexcept -> int32_t {
	return sk == nullptr ? 0 : d2r::Engine<Fn<int32_t, Unit*, void*, int, int>>(d2r::sig::UnitSkillLevel)(u, sk, 1, 0);
}
auto SwSkill(Unit* u, int32_t id) noexcept -> void* { return d2r::Engine<Fn<void*, Unit*, int32_t, int32_t>>(g_smSkill)(u, id, -1); }
void SwGive(Unit* u, int32_t id, int32_t level) noexcept {
	d2r::Engine<Fn<void, Unit*, int32_t, int32_t, int32_t, const char*, int>>(g_smAdd)(u, id, level, 0, SwFile, __LINE__);
}
auto SwHas(Unit* u, int32_t state) noexcept -> bool { return d2r::Engine<Fn<int32_t, Unit*, int32_t>>(d2r::sig::UnitHasState)(u, state) != 0; }
// The owner's Shadow Warrior level with bonuses, read each think (1.09d 0x9dcc9; D2R reads ctrl+0x4c, set once at init).
auto SwOf(Unit* owner) noexcept -> int32_t { return SwLevel(owner, SwSkill(owner, ai106hard::SwShadowWarrior)); }

std::atomic<uint32_t> g_swHits[8];
bool g_swTrace = false;
// One log line the first time (and at 100, 10,000...) a branch is taken; the test word ai106swtrace logs every hit.
void SwHit(int slot, const char* what, int32_t a, int32_t b) noexcept {
	if (plog::Sample(g_swHits[slot]) || g_swTrace) {
		plog::Info("ai106hard: ShadowWarrior %s (%d, %d) (%u so far)", what, a, b, g_swHits[slot].load());
	}
}

// 1.09d's gate 0x9df90. sk may be the owner's skill (the no-target buffs pass it, as 1.09d does).
auto SwGate(Game* g, Unit* u, Unit* owner, void* sk, bool inMelee, const SwCtx& x) noexcept -> bool {
	using namespace ai106hard;
	if (sk == nullptr) {
		return false;
	}
	const int32_t id = SwId(sk);
	const int32_t cls = d2r::Engine<Fn<int32_t, uint32_t, int32_t>>(g_swCharClass)(SwFlag(g), id);
	if (!SwFiltered(id, cls, d2r::Engine<Fn<int32_t, Unit*, void*>>(g_smRange)(u, sk), inMelee)) {
		return false;
	}
	if (SwBuffState(id) >= 0 && SwHas(u, SwBuffState(id))) {
		return false;
	}
	if (id == 0) {
		return true;
	}
	const int32_t mana = d2r::Engine<Fn<int32_t, uint32_t, int32_t, int32_t>>(g_smMana)(SwFlag(g), id, SwLevel(u, sk));
	if (!SwManaPasses(static_cast<int32_t>(SwRoll(u, 100)), mana) || x.Cooldown() > SwFrame(g)) {
		return false;
	}
	x.Fatigue() = SwFatigueFloor(x.Fatigue());
	const uint32_t fatigueRoll = SwRoll(u, static_cast<uint32_t>(x.Fatigue()));
	if (!SwFatiguePasses(fatigueRoll, SwRoll(u, 100))) {
		return false;
	}
	x.Fatigue() += SwFatigueAdd(SwOf(owner), mana);
	return true;
}

void SwCast(Game* g, Unit* u, void* sk, Unit* target) noexcept {
	const int32_t mode = d2r::Engine<Fn<uint8_t, void*>>(g_smMode)(sk);
	d2r::Engine<Fn<int32_t, Game*, Unit*, int32_t, int32_t, Unit*, int32_t, int32_t, uint8_t>>(d2r::sig::AiUseSkill)(g, u, mode, SwId(sk), target, 0, 0, 0);
}

SwAiFn g_swOrig = nullptr;

void SwThink(Game* g, Unit* u, uint8_t* raw) noexcept {
	using namespace ai106hard;
	const SwCtx x {raw};
	if (x.Ctrl() == nullptr) {
		g_swOrig(g, u, raw);
		return;
	}
	// D2R's entry call kept: it drops the unit's pending event 2 (1.09d has no such call)
	d2r::Engine<Fn<void, Game*, Unit*, int, int>>(d2r::sig::RemoveUnitEvent)(g, u, 2, 0);
	Unit* const owner = d2r::Engine<Fn<Unit*, Unit*>>(g_smOwner)(u);
	x.Fatigue() = SwFatigueTick(x.Fatigue());
	if (owner == nullptr) {
		SwHit(0, "no owner: idle 25", 0, 0);
		SwIdleFor(g, u, SwIdle);
		return;
	}
	const int32_t ownerDist = d2r::Engine<Fn<int32_t, Unit*, Unit*>>(d2r::sig::UnitDistance)(u, owner);
	Unit* target = x.Target();
	if (!SwKeepsTarget(x.Dist(), ownerDist, x.P(1), x.P(2))) {
		target = nullptr;
	}
	const bool inMelee = x.InMelee() != 0;
	if (d2r::Engine<Fn<int32_t, Game*, Unit*, Unit*, Unit*, int32_t, uint8_t*, int32_t, int32_t>>(g_smFollow)(g, u, target, owner, x.InMelee(), raw, 0, 6) != 0) {
		SwHit(6, "follows its owner: target, owner distance", target != nullptr, ownerDist);
		return;
	}
	void* const left = d2r::Engine<Fn<void*, Unit*>>(g_swLeft)(owner);
	void* const right = d2r::Engine<Fn<void*, Unit*>>(g_swRight)(owner);
	if (left == nullptr || right == nullptr) {
		SwHit(7, "owner has no left or right skill: idle 25", left != nullptr, right != nullptr);
		SwIdleFor(g, u, SwIdle);
		return;
	}
	const int32_t leftId = SwId(left);
	const int32_t rightId = SwId(right);
	if (target == nullptr) {
		const bool leftHas = SwBuffState(leftId) >= 0 && SwHas(u, SwBuffState(leftId));
		const bool rightHas = SwBuffState(rightId) >= 0 && SwHas(u, SwBuffState(rightId));
		const int pick = SwBuffPick(leftId, leftHas, rightId, rightHas);
		void* const buff = pick == 2 ? right : pick == 1 ? left : nullptr;
		if (buff != nullptr && SwGate(g, u, owner, buff, inMelee, x)) {
			SwHit(1, "no target: self-buff, skill", SwId(buff), pick);
			SwCast(g, u, buff, nullptr);  // no cooldown set, as 1.09d
			return;
		}
		SwHit(2, "no target: no buff, idle 25", leftId, rightId);
		SwIdleFor(g, u, SwIdle);
		return;
	}
	const int32_t sw = SwOf(owner);
	SwGive(u, leftId, SwGiveLevel(sw, SwLevel(owner, left)));
	SwGive(u, rightId, SwGiveLevel(sw, SwLevel(owner, right)));
	void* const mineL = SwSkill(u, leftId);
	void* const mineR = SwSkill(u, rightId);
	void* sk = SwRoll(u, 2) == 0 ? mineL : mineR;
	const int32_t chance = SwAttackChance(x.Diff(), sw);
	if (inMelee && static_cast<int32_t>(SwRoll(u, 100)) < chance) {
		sk = SwSkill(u, 0);
	}
	if (!SwGate(g, u, owner, sk, inMelee, x)) {
		sk = sk == mineR ? mineL : mineR;
		if (!SwGate(g, u, owner, sk, inMelee, x)) {
			sk = SwSkill(u, 0);
			if (sk == nullptr) {
				SwGive(u, 0, 1);
				sk = SwSkill(u, 0);
			}
			if (sk == nullptr) {
				SwIdleFor(g, u, SwIdle);
				return;
			}
			SwHit(3, "gate refused both skills: plain attack, chance", chance, sw);
		}
	}
	const int32_t id = SwId(sk);
	if (d2r::Engine<Fn<int32_t, Unit*, void*>>(g_smRange)(u, sk) == SwMelee && !inMelee) {
		SwHit(4, "melee skill out of melee: run at the target, skill", id, 0);
		d2r::Engine<Fn<void, Game*, Unit*, Unit*>>(g_smRun)(g, u, target);
		return;
	}
	SwCast(g, u, sk, target);
	// cooldown X: the skill's globaldelay calc, which holds 1.09d's Delay (record +0xd0) on rows 0-318 (#39)
	const uint8_t* rec = d2r::Engine<Fn<const uint8_t*, uint32_t, int32_t>>(d2r::sig::GetSkillRecord)(SwFlag(g), id);
	int32_t delay = 0;
	if (rec != nullptr) {
		const int32_t lvl = SwLevel(u, sk);
		delay = d2r::Engine<Fn<int32_t, uint32_t, Unit*, int32_t, int32_t, int32_t>>(d2r::sig::EvalSkillCalc)(SwFlag(g), u, Fld<int32_t>(rec, 0x234), id,
		                                                                                                       lvl > 1 ? lvl : 1);
	}
	x.Cooldown() = SwCooldown(SwFrame(g), delay);
	SwHit(5, "casts on the target: skill, fatigue", id, x.Fatigue());
}

// mov [rsp+8],rbx / push rbp / push rsi / push rdi
constexpr uint8_t SwThinkEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57};
void SwInstall(const D2RL::PluginContext* context, char* on, size_t onCap, char* bad, size_t badCap) noexcept {
	g_swTrace = off_switch::Off("ai106swtrace");
	const bool ok = context->InstallInlineHook(g_swThink.rva, SwThinkEntry, sizeof(SwThinkEntry), reinterpret_cast<void*>(SwThink),
	                                           reinterpret_cast<void**>(&g_swOrig));
	const size_t n = std::strlen(ok ? on : bad);
	std::snprintf((ok ? on : bad) + n, (ok ? onCap : badCap) - n, "%sShadowWarrior%s", n ? ", " : "", ok ? " 1.09d think" : "");
}
constexpr sigscan::CacheRow SwCache[] = {{&g_swThink, 0x5ceea0}, {&g_swLeft, 0x34b400}, {&g_swRight, 0x34a540}, {&g_swCharClass, 0x337d80}};
sigscan::Entry* const g_swOwn[] = {&g_swThink, &g_swLeft, &g_swRight, &g_swCharClass};
constexpr sigscan::Cache SwCaches[] = {{0x6ab3782c, SwCache, sizeof(SwCache) / sizeof(SwCache[0])}};
// Its own word ai106sw: a missing ShadowWarrior entry leaves ShadowMaster on.
sigscan::Entry* const g_swUses[] = {&g_swThink, &g_swLeft, &g_swRight, &g_swCharClass, &g_smOwner, &g_smFollow, &g_smAdd, &g_smSkill, &g_smMana,
                                    &g_smRange, &g_smMode, &g_smRun, &d2r::sig::UnitSeed, &d2r::sig::AiIdle, &d2r::sig::UnitSkillId,
                                    &d2r::sig::UnitSkillLevel, &d2r::sig::UnitHasState, &d2r::sig::UnitDistance, &d2r::sig::RemoveUnitEvent,
                                    &d2r::sig::AiUseSkill, &d2r::sig::GetSkillRecord, &d2r::sig::EvalSkillCalc};
const own_sigs::Register g_swRegister {"ai106sw", g_swUses, g_swOwn, SwCaches};
// ---- end ShadowWarrior ----


// ---- Pet trace (#270) ----
// Log only: D2R's pet AI functions are kept (docs/differences.md, owner's decision); each hook logs the pet's class,
// its mode before and after the call, Skill1, the target and the owner's life and mana, then D2R's code does all the work.
// Its own part ai106pet, idle unless the test word ai106pettrace is in the off-file (players never get the hooks); then a
// sampled line per hook (first, 100th, 10,000th) and a line for every think that changed the mode.
sigscan::Entry g_ptColInit {"Ai106PtColInit", "ai106hard", sigscan::Kind::Code, 0, 0,
                            "49 8b 00 c7 40 44 00 00 00 00 c3 cc cc cc cc cc 48 89 5c 24 10 48 89 6c 24 18 56 57 41 56"};
sigscan::Entry g_ptColThink {"Ai106PtColThink", "ai106hard", sigscan::Kind::Code, 0, 0,
                             "40 53 55 56 57 41 54 41 57 48 83 ec 78 49 8b 00 48 8b f1 49 8b 68 28 48 8b ca 45 0f b6 78 38 49 8b d8"};
sigscan::Entry g_ptNecro {"Ai106PtNecroPet", "ai106hard", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 45 33 c9 49 8b d8 48 8b fa 48 8b f1 45 8d 41 02 e8 ?? ?? ?? ?? 48 8b 03"};
sigscan::Entry g_ptWolf {"Ai106PtDruidWolf", "ai106hard", sigscan::Kind::Code, 0, 0,
                         "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 48 8b da 49 8b f8 48 8b f1 48 8d 15 ?? ?? ?? ?? 48 8b cb 41 b8 6a 13 00 00"};
constexpr sigscan::CacheRow PtCache[] = {{&g_ptColInit, 0x5d0880}, {&g_ptColThink, 0x5c83c0}, {&g_ptNecro, 0x5c1400}, {&g_ptWolf, 0x5ca610}};
#define PT_OWN &g_ptColInit, &g_ptColThink, &g_ptNecro, &g_ptWolf

using PtAiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
struct PtHook {
	const char* name;
	sigscan::Entry* entry;
	uint8_t bytes[8];
	PtAiFn orig;
	std::atomic<uint32_t> hits;
};
// Expected bytes: mov rax,[r8] / mov dword [rax+0x44],0 (init); push rbx..rdi (CoL think); mov [rsp+8],rbx / mov [rsp+0x10],rsi (the two others)
PtHook g_pt[4] = {{"CycleOfLife init", &g_ptColInit, {0x49, 0x8b, 0x00, 0xc7, 0x40, 0x44, 0x00, 0x00}, nullptr, {}},
                  {"CycleOfLife think", &g_ptColThink, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41}, nullptr, {}},
                  {"NecroPet", &g_ptNecro, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, nullptr, {}},
                  {"DruidWolf", &g_ptWolf, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, nullptr, {}}};

auto PtMode(Unit* u) noexcept -> uint32_t { return d2r::Engine<Fn<uint32_t, Unit*>>(d2r::sig::UnitModeOf)(u); }
// (unit, stat, 0): the read D2R's CycleOfLife think makes (0x5c83c0)
auto PtStat(Unit* u, int stat) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*, int, int>>(d2r::sig::UnitStat)(u, stat, 0) >> 8; }

template <int I>
void PtThink(Game* g, Unit* u, uint8_t* ctx) noexcept {
	PtHook& h = g_pt[I];
	const uint32_t before = PtMode(u);
	h.orig(g, u, ctx);
	const bool sampled = plog::Sample(h.hits);
	const uint32_t after = PtMode(u);
	if (!sampled && after == before) {
		return;
	}
	Unit* const owner = SmOwnerOf(u);
	const uint8_t* rec = Fld<const uint8_t*>(ctx, 0x28);
	plog::Info("ai106hard: pet %s class %d mode %u -> %u, Skill1 %d, target %d, owner type %d life %d/%d mana %d (%u so far)", h.name, SmClass(u), before, after,
	           rec == nullptr ? -1 : Fld<int16_t>(rec, 0x1c4), Fld<Unit*>(ctx, 0x10) != nullptr, owner ? SmType(owner) : -1, owner ? PtStat(owner, 6) : -1,
	           owner ? d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitMaxLife)(owner) >> 8 : -1, owner ? PtStat(owner, 8) : -1, h.hits.load());
}
constexpr PtAiFn PtFns[4] = {PtThink<0>, PtThink<1>, PtThink<2>, PtThink<3>};

void PtInstall(const D2RL::PluginContext* context, char* on, size_t onCap, char* bad, size_t badCap) noexcept {
	for (int i = 0; i < 4; ++i) {
		PtHook& h = g_pt[i];
		const bool ok = context->InstallInlineHook(h.entry->rva, h.bytes, sizeof(h.bytes), reinterpret_cast<void*>(PtFns[i]), reinterpret_cast<void**>(&h.orig));
		const size_t n = std::strlen(ok ? on : bad);
		std::snprintf((ok ? on : bad) + n, (ok ? onCap : badCap) - n, "%s%s", n ? ", " : "", h.name);
	}
}
sigscan::Entry* const g_ptOwn[] = {PT_OWN};
constexpr sigscan::Cache PtCaches[] = {{0x6ab3782c, PtCache, sizeof(PtCache) / sizeof(PtCache[0])}};
sigscan::Entry* const g_ptUses[] = {PT_OWN, &g_smOwner, &d2r::sig::UnitModeOf, &d2r::sig::UnitStat, &d2r::sig::UnitMaxLife, &d2r::sig::RecordOffsets};
const own_sigs::Register g_ptRegister {"ai106pet", g_ptUses, g_ptOwn, PtCaches};
// ---- end Pet trace ----

sigscan::Entry* const g_ownEntries[] = {SM_OWN};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, SmCache, sizeof(SmCache) / sizeof(SmCache[0])}};
sigscan::Entry* const g_uses[] = {SM_USES};
const own_sigs::Register g_register {"ai106hard", g_uses, g_ownEntries, Caches};

}  // namespace

void InstallAi106Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	char on[320] = "";
	char bad[320] = "";
	SmInstall(context, on, sizeof(on), bad, sizeof(bad));
	std::snprintf(report, size, "%s: %s%s%s; data: patches/270-pet-skills.json", bad[0] ? (on[0] ? "partly on" : "off") : "on", on,
	              bad[0] ? "bytes differ, left as D2R: " : "", bad);
}

void InstallAi106Sw(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	char on[80] = "";
	char bad[80] = "";
	SwInstall(context, on, sizeof(on), bad, sizeof(bad));
	std::snprintf(report, size, "%s: %s%s%s", bad[0] ? "off" : "on", on, bad[0] ? "bytes differ, left as D2R: " : "", bad);
}

// Trace only: idle unless the word ai106pettrace is in the off-file.
void InstallAi106Pet(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	if (!off_switch::Off("ai106pettrace")) {
		std::snprintf(report, size, "idle: the word ai106pettrace in the off-file turns the pet AI trace on");
		return;
	}
	char on[160] = "";
	char bad[160] = "";
	PtInstall(context, on, sizeof(on), bad, sizeof(bad));
	std::snprintf(report, size, "%s: pet trace %s%s%s", bad[0] ? (on[0] ? "partly on" : "off") : "on", on, bad[0] ? "; bytes differ, not hooked: " : "", bad);
}
