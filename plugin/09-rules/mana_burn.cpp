// manaburn: the Mana Burn unique mod (id 25) drains 4 times the attack's physical damage in mana, as 1.09d (#354).
//
// 1.09d keeps six handlers per unique mod (D2Game 0x6fd0a844, 0x18 bytes per id). Mana Burn has two:
//  - slot 0 (0x6fc62f10) runs on every mode change (0x6fc5d2b6), right after 0x6fc5b290 set the monster's damage for that
//    attack mode, and only on a unique (not on its minions);
//  - slot 5 (0x6fc62f30) runs on a missile the monster creates (0x6fc52fd2).
// Both call 0x6fc62000(unit, stats 62/63, no resist stat, 4): with the maximum damage (stat 22) above 0,
//   mana drain min = (stat 62 + 4 * stat 21) * p / 100, max = (stat 63 + 4 * stat 22) * p / 100,
// p = ChampionDamageBonus of the difficulty: 90, 75, 66. The mods run in the order of the monster's 9 mod bytes, and Extra Strong
// (id 5, the same function with stats 21/22 and 1) sets the damage to 2 * damage * p / 100, so it counts when it comes first.
// The hit rolls min..max apart from the damage roll (a missile takes min) and takes it off the target's mana (0x6fcaec55),
// down to 0. The physical damage is the attack's own, before the target's defences.
//
// Between the two, 1.09d's resist step (0x6fcae350, its Mana row at 0x6fd03954) gives a monster's drain no resist stat but does
// add the difficulty's ResistPenalty on a player or hireling: 0/-40/-100, so x1, x1.4, x2. D2R does the same (0x44df10 and
// 0x4523e0, penalty at 0x45245e). A Hell hit of exactly twice the roll is 1.09d's: do not halve it here.
//
// D2R has the same table (6 qwords per id), runs slot 0 at the same point (0x447771, after 0x588d50 set the damage) and slot 5
// on a new missile (0x537b96), and takes stats 62/63 off the target's mana in the same way (0x44c7fb, 0x44d098). Its Mana Burn
// row is empty: 0x496ce0 adds a percent of monlvl damage to stats 62/63 once, at spawn. The part fills the two slots; the
// monster's own copy of the stats is cleared first, so D2R's spawn value goes away.
//
// Not carried: 1.09d also doubles the attack rating (docs/differences.md, the monumod damage row).
//
// Test word "manaburntrace" in 09-rules-off.txt: logs the drain each handler left on the unit (read back), and per hit of a
// Mana Burn monster the drain and the target's mana and life before and after D2R's hit function.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace mana_burn {

constexpr uint8_t ModStrong = 5;
constexpr uint8_t ModManaBurn = 25;
constexpr int ModCount = 9;

struct Range {
	int32_t min;
	int32_t max;
};

// 1.09d's ChampionDamageBonus by difficulty
auto Percent(uint32_t difficulty) noexcept -> int32_t {
	return difficulty == 0 ? 90 : difficulty == 1 ? 75 : 66;
}

auto HasManaBurn(const uint8_t* mods) noexcept -> bool {
	return mods != nullptr && std::memchr(mods, ModManaBurn, ModCount) != nullptr;
}

// Extra Strong's byte comes before Mana Burn's
auto StrongFirst(const uint8_t* mods) noexcept -> bool {
	for (int i = 0; mods != nullptr && i < ModCount && mods[i] != ModManaBurn; ++i) {
		if (mods[i] == ModStrong) {
			return true;
		}
	}
	return false;
}

// 1.09d 0x6fc62000 for Mana Burn: the drain for an attack with this damage; `own` is the drain the attack has without the mod
auto Drain(Range own, Range damage, bool strongFirst, int32_t percent) noexcept -> Range {
	if (damage.max <= 0) {
		return own;
	}
	const auto one = [&](int64_t base, int64_t hit) noexcept {
		if (strongFirst) {
			hit = 2 * hit * percent / 100;
		}
		return static_cast<int32_t>((base + 4 * hit) * percent / 100);
	};
	return {one(own.min, damage.min), one(own.max, damage.max)};
}

// The table address D2R's slot 0 loop reads (`lea r15, [rip+x]` at +0x45 of `loop`), 0 when another instruction is there
auto LoopTable(const uint8_t* image, uint64_t loop) noexcept -> uint64_t {
	const uint8_t* lea = image + loop + 0x45;
	if (lea[0] != 0x4c || lea[1] != 0x8d || lea[2] != 0x3d) {
		return 0;
	}
	int32_t rel = 0;
	std::memcpy(&rel, lea + 3, sizeof(rel));
	return loop + 0x45 + 7 + rel;
}

}  // namespace mana_burn

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;
using mana_burn::Range;

constexpr int StatLife = 6, StatMana = 8, StatDamageMin = 21, StatDamageMax = 22, StatDrainMin = 62, StatDrainMax = 63;
constexpr int UnitMonster = 1, UnitMissile = 3;
constexpr int MonDataMods = 0x20;  // 9 bytes in the monster's UnitData (0x38e310 returns it)
constexpr int DamagePhysical = 0x18, DamageManaDrain = 0x124;
constexpr uint64_t RowBytes = 0x30, MissileSlot = 5 * 8;

// The handler table, from the slot 5 loop's `lea r15, [table + 0x28]` (0x4991c8)
sigscan::Entry g_table {"UniqueModHandlers", "manaburn", sigscan::Kind::Rip, 5, 9 - 0x28,
                        "33 db 4c 8d 3d ?? ?? ?? ?? 90 44 0f b6 04 3b"};
// The slot 0 loop, from its call on a mode change (0x447771), after the call that sets the attack's damage
sigscan::Entry g_modeLoop {"UniqueModModeLoop", "manaburn", sigscan::Kind::Rip, 12, 16,
                           "e8 ?? ?? ?? ?? 48 8b d3 48 8b cd e8 ?? ?? ?? ?? 41 8b d6 48 8b cb"};
sigscan::Entry* const g_ownEntries[] = {&g_table, &g_modeLoop};
constexpr sigscan::CacheRow Cache93847[] = {{&g_table, 0x2396210}, {&g_modeLoop, 0x499020}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 2}};
sigscan::Entry* const g_uses[] = {&g_table, &g_modeLoop, &d2r::sig::UnitStat, &d2r::sig::SetUnitStat,
                                  &d2r::sig::MissileOwner, &d2r::sig::HitEvents, &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"manaburn", g_uses, g_ownEntries, Caches};

using SetUnitStatFn = void (*)(Unit* unit, int32_t stat, int32_t value, int32_t layer) noexcept;
using MissileOwnerFn = Unit* (*)(Game* game, Unit* missile) noexcept;
using HitEventsFn = void (*)(Game* game, Unit* attacker, Unit* target, int32_t flag, uint8_t* damage) noexcept;

// push rbp / rbx / rsi / rdi / r14 / r15 / lea rbp, [rsp-0x118]
constexpr uint8_t HitEventsEntry[] = {0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57,
                                      0x48, 0x8d, 0xac, 0x24, 0xe8, 0xfe, 0xff, 0xff};

HitEventsFn g_hitEvents = nullptr;  // only under manaburntrace
bool g_trace = false;

auto Stat(Unit* unit, int32_t stat) noexcept -> int32_t {
	return d2r::Engine<d2r::UnitStatFn>(d2r::sig::UnitStat)(unit, stat, 0);
}

void SetDrain(Unit* unit, Range drain) noexcept {
	const auto set = d2r::Engine<SetUnitStatFn>(d2r::sig::SetUnitStat);
	set(unit, StatDrainMin, drain.min, 0);
	set(unit, StatDrainMax, drain.max, 0);
}

auto Mods(Unit* unit) noexcept -> const uint8_t* {
	if (unit == nullptr || At<int32_t>(unit, d2r::rva::UnitType) != UnitMonster) {
		return nullptr;
	}
	const auto* data = At<const uint8_t*>(unit, d2r::rva::UnitData);
	return data != nullptr ? data + MonDataMods : nullptr;
}

void Trace(const char* what, Unit* unit, Range damage, bool strongFirst, int32_t percent) noexcept {
	if (g_trace) {
		plog::Info("manaburntrace: %s class=%u damage=%d..%d strong=%d percent=%d drain=%d..%d", what,
		           At<uint32_t>(unit, d2r::rva::UnitClassId), damage.min, damage.max, strongFirst ? 1 : 0, percent,
		           Stat(unit, StatDrainMin), Stat(unit, StatDrainMax));
	}
}

// Slot 0: the monster changed mode and has that mode's damage. What the attack drains by itself is in a stat list, not in the
// monster's own stats, so clearing those leaves it readable.
void OnMode(Game* game, Unit* unit, int32_t mod, int32_t unique) noexcept {
	(void)mod;
	const uint8_t* mods = Mods(unit);
	if (unique == 0 || game == nullptr || mods == nullptr) {
		return;
	}
	SetDrain(unit, {0, 0});
	const Range own {Stat(unit, StatDrainMin), Stat(unit, StatDrainMax)};
	const Range damage {Stat(unit, StatDamageMin), Stat(unit, StatDamageMax)};
	const bool strong = mana_burn::StrongFirst(mods);
	const int32_t percent = mana_burn::Percent(At<uint8_t>(game, d2r::rva::GameDifficulty));
	const Range drain = mana_burn::Drain(own, damage, strong, percent);
	SetDrain(unit, {drain.min - own.min, drain.max - own.max});
	if (damage.max > 0) {
		Trace("mode", unit, damage, strong, percent);
	}
}

// Slot 5: the monster created this missile
void OnMissile(Game* game, Unit* missile, int32_t mod, int32_t unique) noexcept {
	(void)mod;
	if (unique == 0 || game == nullptr || missile == nullptr || At<int32_t>(missile, d2r::rva::UnitType) != UnitMissile) {
		return;
	}
	const Range own {Stat(missile, StatDrainMin), Stat(missile, StatDrainMax)};
	const Range damage {Stat(missile, StatDamageMin), Stat(missile, StatDamageMax)};
	const bool strong = mana_burn::StrongFirst(Mods(d2r::Engine<MissileOwnerFn>(d2r::sig::MissileOwner)(game, missile)));
	const int32_t percent = mana_burn::Percent(At<uint8_t>(game, d2r::rva::GameDifficulty));
	SetDrain(missile, mana_burn::Drain(own, damage, strong, percent));
	if (damage.max > 0) {
		Trace("missile", missile, damage, strong, percent);
	}
}

// Trace only: a hit of a Mana Burn monster, the target's mana and life before and after D2R applied it
void HookedHitEvents(Game* game, Unit* attacker, Unit* target, int32_t flag, uint8_t* damage) noexcept {
	if (target == nullptr || damage == nullptr || !mana_burn::HasManaBurn(Mods(attacker))) {
		g_hitEvents(game, attacker, target, flag, damage);
		return;
	}
	const int32_t mana = Stat(target, StatMana), life = Stat(target, StatLife);
	g_hitEvents(game, attacker, target, flag, damage);
	plog::Info("manaburntrace: hit target=%d physical=%d drain=%d mana=%d->%d life=%d->%d", At<int32_t>(target, d2r::rva::UnitType),
	           At<int32_t>(damage, DamagePhysical), At<int32_t>(damage, DamageManaDrain), mana, Stat(target, StatMana), life,
	           Stat(target, StatLife));
}

}  // namespace

void InstallManaBurn(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const auto* image = reinterpret_cast<const uint8_t*>(d2r::imageBase);
	if (image == nullptr || mana_burn::LoopTable(image, g_modeLoop.rva) != g_table.rva) {
		std::snprintf(report, size, "FAILED: the loop at 0x%llx does not read the table at 0x%llx, Mana Burn stays D2R's",
		              static_cast<unsigned long long>(g_modeLoop.rva), static_cast<unsigned long long>(g_table.rva));
		return;
	}
	const uint64_t row = g_table.rva + mana_burn::ModManaBurn * RowBytes;
	const uint64_t empty = 0;
	const auto onMissile = reinterpret_cast<uint64_t>(&OnMissile);
	if (!context->PatchWriteU64(row + MissileSlot, &empty, sizeof(empty), onMissile)) {
		std::snprintf(report, size, "FAILED: slot 5 at 0x%llx is not empty, Mana Burn stays D2R's",
		              static_cast<unsigned long long>(row + MissileSlot));
		return;
	}
	if (!context->PatchWriteU64(row, &empty, sizeof(empty), reinterpret_cast<uint64_t>(&OnMode))) {
		const bool undone = context->PatchWriteU64(row + MissileSlot, &onMissile, sizeof(onMissile), 0);
		std::snprintf(report, size, "FAILED: slot 0 at 0x%llx is not empty, Mana Burn stays D2R's%s", static_cast<unsigned long long>(row),
		              undone ? "" : " but for missiles");
		return;
	}
	g_trace = off_switch::Off("manaburntrace");
	if (g_trace && !context->InstallInlineHook(d2r::sig::HitEvents.rva, HitEventsEntry, sizeof(HitEventsEntry), HookedHitEvents,
	                                           &g_hitEvents)) {
		plog::Warn("manaburntrace: bytes differ at 0x%llx, hits are not traced",
		           static_cast<unsigned long long>(d2r::sig::HitEvents.rva));
	}
	std::snprintf(report, size, "on: Mana Burn drains 4 times the attack's physical damage as 1.09d (table row 0x%llx)%s",
	              static_cast<unsigned long long>(row), g_trace ? ", tracing" : "");
}
