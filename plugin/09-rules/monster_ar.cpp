// monster_ar: a monster's stat 19 (attack rating) counts four times in the to-hit roll, as in 1.09d (#367).
//
// Both builds put the monstats A1TH / A2TH / S1TH of the difficulty into stat 19 once, unscaled, when the attack starts
// (1.09d D2Game 0x6fc5b290, D2R 0x588d50), and both copy a monster's stat 19 to its missile and hand it to the roll as the
// bonus (1.09d 0x6fcec3c4 and 0x6fc59382, D2R 0x4333f0 and 0x463c43). The roll differs for an attacker that is no player:
//   1.09d 0x6fcb0649: rating = bonus + 4 * stat 19
//   D2R   0x44bc14:   rating = bonus + stat 19 + 5 * dexterity (stat 2)
// So 1.09d uses the table value 4 times in melee and 5 times for a missile, D2R 1 and 2 times. A table value cannot carry
// it (times 4 would give a missile 8). Everything after that (percent, defense, level term, 5..95) is the same.
//
// The hook changes only the bonus, by 3 * stat 19 - 5 * dexterity, so D2R's own sum comes out as 1.09d's.
//
// Left as D2R's (owner decision #53): summons whose attack rating D2R takes from monlvl.txt. 0x55fb50 adds it to the
// unit's BASE stat 19, sized for D2R's single use. They are the monsters with a base stat 19 and an owner that are not
// mercenaries. The others with a base stat 19 are 1.09d's too: mercenaries (hireling AR) and the level traps (both builds
// set min(level + 50, 90): 1.09d 0x6fc6383d, D2R 0x49de1a). A revived monster has no base stat 19.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace monster_ar {

// D2R's own attack rating from monlvl: a summon that is no mercenary
auto KeepsD2r(int32_t baseRating, bool hasOwner, bool mercenary) noexcept -> bool {
	return baseRating != 0 && hasOwner && !mercenary;
}

// The bonus that makes D2R's `bonus + rating + 5 * dexterity` 1.09d's `bonus + 4 * rating` (32-bit, wraps as both do)
auto Bonus(int32_t bonus, int32_t rating, int32_t dexterity) noexcept -> int32_t {
	return static_cast<int32_t>(static_cast<uint32_t>(bonus) + 3u * static_cast<uint32_t>(rating) -
	                            5u * static_cast<uint32_t>(dexterity));
}

}  // namespace monster_ar

namespace {

using d2r::At;
using d2r::Unit;

// The roll (attacker, defender, bonus, is missile) -> hit; its first bytes, found exactly once on the image
sigscan::Entry g_roll {"MonsterArRoll", "monsterar", sigscan::Kind::Code, 0, 0,
                       "4c 8b dc 53 55 56 41 56 41 57 48 81 ec 90 04 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4 48 89 84 24 70 04 00 00 "
                       "41 8b e9 45 8b f8 4c 8b f2 48 8b f1"};
// (monster) -> its owner or null (1.09d 0x6fcbc860); the pattern ai_106_hard.cpp uses
sigscan::Entry g_owner {"MonsterArOwner", "monsterar", sigscan::Kind::Code, 0, 0,
                        "40 53 48 83 ec 20 48 8b d9 e8 ?? ?? ?? ?? 83 f8 01 0f 85 ?? ?? ?? ?? 48 85 db 74 0d 48 8b cb e8 ?? ?? ?? ??"};
sigscan::Entry* const g_ownEntries[] = {&g_roll, &g_owner};
constexpr sigscan::CacheRow Cache93847[] = {{&g_roll, 0x44ba60}, {&g_owner, 0x4a53c0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 2}};
sigscan::Entry* const g_uses[] = {&g_roll, &g_owner, &d2r::sig::UnitStat, &d2r::sig::UnitBaseStat, &d2r::sig::IsPet,
                                  &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"monsterar", g_uses, g_ownEntries, Caches};

// mov r11,rsp / push rbx / push rbp / push rsi / push r14 / push r15 / sub rsp,0x490 (none position dependent)
constexpr uint8_t RollEntry[] = {0x4c, 0x8b, 0xdc, 0x53, 0x55, 0x56, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0x90, 0x04, 0x00, 0x00};
constexpr int32_t StatDexterity = 2;
constexpr int32_t StatLevel = 12;
constexpr int32_t StatRating = 19;
constexpr int UnitClass = 0x04;

using RollFn = int32_t (*)(Unit* attacker, Unit* defender, int32_t bonus, int32_t missile) noexcept;
using BaseStatFn = int32_t (*)(Unit* unit, int32_t stat, int32_t layer) noexcept;
using OwnerFn = Unit* (*)(Unit* monster) noexcept;
using IsMercenaryFn = int32_t (*)(Unit* unit) noexcept;  // the toolkit's IsPet: a hireling.txt class

RollFn g_original = nullptr;
bool g_trace = false;  // "artrace" in 09-rules-off.txt: log every roll of a monster (the game check turns it on)

auto Hooked(Unit* attacker, Unit* defender, int32_t bonus, int32_t missile) noexcept -> int32_t {
	if (attacker == nullptr || defender == nullptr || At<int32_t>(attacker, d2r::rva::UnitType) != 1) {
		return g_original(attacker, defender, bonus, missile);
	}
	const int32_t rating = d2r::api.unitStat(attacker, StatRating, 0);
	const int32_t dexterity = d2r::api.unitStat(attacker, StatDexterity, 0);
	const int32_t base = d2r::Engine<BaseStatFn>(d2r::sig::UnitBaseStat)(attacker, StatRating, 0);
	const bool kept = base != 0 && monster_ar::KeepsD2r(base, d2r::Engine<OwnerFn>(g_owner)(attacker) != nullptr,
	                                                    d2r::Engine<IsMercenaryFn>(d2r::sig::IsPet)(attacker) != 0);
	const int32_t used = kept ? bonus : monster_ar::Bonus(bonus, rating, dexterity);
	const int32_t hit = g_original(attacker, defender, used, missile);
	if (g_trace) {
		plog::Info("monsterar: class %d level %d rating %d base %d dex %d bonus %d -> %d missile %d kept %d target %d level %d "
		           "defense %d dex %d hit %d",
		           At<int32_t>(attacker, UnitClass), d2r::api.unitStat(attacker, StatLevel, 0), rating, base, dexterity, bonus,
		           used, missile, kept, At<int32_t>(defender, d2r::rva::UnitType), d2r::api.unitStat(defender, StatLevel, 0),
		           d2r::api.unitStat(defender, 31, 0), d2r::api.unitStat(defender, StatDexterity, 0), hit != 0);
	}
	return hit;
}

}  // namespace

void InstallMonsterAr(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("artrace");
	const bool ok = context->InstallInlineHook(g_roll.rva, RollEntry, sizeof(RollEntry), Hooked, &g_original);
	std::snprintf(report, size, ok ? "on: a monster's attack rating counts four times, as in 1.09d (0x%llx)%s"
	                               : "FAILED: bytes differ at 0x%llx, monster attack rating stays D2R's%s",
	              static_cast<unsigned long long>(g_roll.rva), g_trace ? ", tracing rolls" : "");
}
