// leech: life and mana leech rounded as 1.09d rounds them (#29).
//
// 1.09d D2Game 0x6fcaf4a0 (SUnitDmg.cpp): when the target is a monster (whoever attacks) the life and mana steal
// percents are integer-divided by the difficulty's LifeStealDivisor / ManaStealDivisor (record +0x28 / +0x2c), then
// damage * percent / 100. 3% in Nightmare (divisor 2) steals 1%.
// D2R 0x450c90 (game, attacker, target, damage): shifts the percents << 6 first (1/64 fixed point) and divides only
// when the attacker is a player (difficultylevels record from 0x300830(game +0x106, game +0x104), +0x1c / +0x20), so
// 3% in Nightmare steals 1.5%.
//
// The hook hands D2R's own code the percent that makes its steps give 1.09d's: pct / d * d for a player's hit on a
// monster ((pct / d * d) << 6 / d = (pct / d) << 6), pct / d for any other attacker on a monster, pct * d for a player's
// hit on a player (1.09d divides only on monsters). Everything else (Drain, the damage cap, the life and mana adds)
// stays D2R's. Afterwards the hook writes back the steal fields stock D2R would have left: its caller (0x44ce80, after
// 0x44d038) drains the target's mana by +0x124 and stamina by +0x128, and that drain stays stock D2R's (not compared
// with 1.09d's caller).
//
// Missile attackers (#94). 1.09d's 0x6fcaf4a0 adds nothing for an attacker of unit type 3, and D2R's 0x450c90 would give
// the missile the flat branch too (its stats go nowhere). The hook feeds such an attacker pct / d, which is harmless:
// 1.09d's only missile route into the leech, the missile hit 0x6fc53310 (call at 0x6fc53481), resolves the missile's
// owner first (0x6fcac060 looks the unit up by the missile's owner type and id, +0xb8 / +0xbc) and passes that owner to
// 0x6fcaeb00 as the attacker, so type 3 does not reach 0x6fcaf4a0 from it. The other 1.09d callers of 0x6fcaeb00 (0x6fc5c490,
// 0x6fceb540, 0x6fcefd50, 0x6fcefe80 and others) pass the skill's caster or a fixed unit. A player's missile leeches as
// the player in 1.09d and the hook leaves D2R's own player branch as it is.
// D2R does the same (the review's reading of the code): its missile hit 0x462e40 gets the owner from 0x490300 (owner
// type +0xe8, owner id +0xec) and calls 0x44ce80(game, owner, target, 1, dmg) at 0x4630ac, which passes the owner
// unchanged to 0x450c90. The area-damage path 0x4576b0 -> 0x464610 also passes the owner. 0x44ce80 has about 37
// callers; 0x462e40 and 0x464610 are the two in the MissMode range.
//
// D2R 0x33a1f0 is not an owner lookup. It is the disguise resolver (it reads the unit's states against a table of
// 0x44-byte records whose +0x2d byte says monster (1) or player (2) and +0x2e is the class), and 0x450c90 calls it for
// an attacker that is neither a player nor a pet with (unit, &type, &class, &mode): the player and pet branch runs when
// the resolved type is 0. So a missile (no such state) and a plain monster resolve to themselves and take the flat
// branch; only a unit in a player-form disguise state takes the player branch. The write-back below asks the same call.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "offset_calibration.h"

#include <atomic>
#include <climits>
#include <cstdint>
#include <cstdio>

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t Leech = 0x450c90;
// PUSH RBP / PUSH RSI / PUSH RDI / PUSH R14 / SUB RSP,0x58 / CMP dword [R9+0x120],0
constexpr uint8_t LeechEntry[] = {0x40, 0x55, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83, 0xec, 0x58,
                                  0x41, 0x83, 0xb9, 0x20, 0x01, 0x00, 0x00, 0x00};
constexpr uint64_t IsPet = 0x3af240;              // (unit) -> non-zero for a pet monster (D2R's leech, 0x450e31)
constexpr uint64_t Disguise = 0x33a1f0;          // (unit, uint32* type, int32* class, uint32* mode): the unit's disguise form
constexpr uint64_t UnitClassId = 0x349860;       // (unit, file, line) -> class id (the assert pair is only used on a bad unit)
constexpr uint64_t UnitMode = 0x34ab60;          // (unit) -> u32, the third value D2R hands 0x33a1f0
constexpr uint64_t DifficultyRecord = 0x300830;  // (dataFlag, difficulty) -> difficultylevels record
constexpr int GameDifficulty = 0x104;            // uint8 0 Normal, 1 Nightmare, 2 Hell
constexpr int DiffLifeDivisor = 0x1c;            // int32 LifeStealDivisor; ManaStealDivisor +0x20
constexpr int DiffManaDivisor = 0x20;
constexpr int UnitData = 0x10;                   // monster: data, its first field the monstats record
constexpr int DmgFlags = 0x00;                   // bit 0x40: the elements count in the leeched damage
constexpr int DmgPhysical = 0x18;
// counted with the physical when flag 0x40 is set, as D2R does at 0x450ebf-0x450ec8
constexpr int DmgElements[] = {0x20, 0x2c, 0x30, 0x34};
constexpr int DmgLifeSteal = 0x120;
constexpr int DmgManaSteal = 0x124;
constexpr int StatLife = 6;
constexpr int StatMana = 8;
constexpr int StatMaxLife = 7;
constexpr int StatMaxMana = 9;

using LeechFn = void (*)(Game* game, Unit* attacker, Unit* target, uint8_t* damage) noexcept;
using DifficultyRecordFn = const uint8_t* (*)(uint32_t dataFlag, uint32_t difficulty) noexcept;
LeechFn g_original = nullptr;
std::atomic<uint32_t> g_hits {0};
bool g_trace = false;  // "leechtrace" in 09-rules-off.txt: log every player hit (the game check turns it on)

auto Field(uint8_t* damage, int offset) noexcept -> int32_t& {
	return *reinterpret_cast<int32_t*>(damage + offset);
}

}  // namespace

namespace leech {

auto Fed(int32_t pct, int32_t divisor, bool playerAttacker, bool monsterTarget) noexcept -> int32_t {
	if (divisor <= 1 || pct <= 0) {
		return pct;  // D2R skips a 0 divisor
	}
	if (monsterTarget) {
		return playerAttacker ? pct / divisor * divisor : pct / divisor;
	}
	return playerAttacker && pct <= INT_MAX / 64 / divisor ? pct * divisor : pct;
}

// The steal field stock D2R leaves on its player and pet branch: << 6, divided only for a player attacker. A pet and an
// attacker resolved to a player through 0x33a1f0 are not divided (D2R divides only when the unit type is 0).
auto Stock(int32_t pct, int32_t divisor, bool playerAttacker) noexcept -> int32_t {
	const auto fixed = static_cast<int32_t>(static_cast<uint32_t>(pct) << 6);
	return playerAttacker && divisor != 0 ? fixed / divisor : fixed;
}

// The steal field the hook leaves for the caller (0x44ce80 reads it for the target's mana and stamina drain). given: the
// attacker's original percent. On stock D2R's player and pet branch that is Stock(); otherwise the given percent, which
// is what D2R leaves after its monster branch (<< 6 and back) or a Drain 0 exit. stockBranch is decided by the hook:
// a fed field D2R changed means it ran the branch; with both fed percents 0 D2R leaves at its entry check, so the hook
// asks the question D2R asks: the attacker is a player, a pet, or resolves to a player through 0x33a1f0, and a monster
// target has Drain above 0.
auto LeftField(int32_t given, int32_t divisor, bool playerAttacker, bool stockBranch) noexcept -> int32_t {
	return stockBranch ? Stock(given, divisor, playerAttacker) : given;
}

}  // namespace leech

namespace {

using leech::Fed;
using leech::LeftField;

auto Drain(const uint8_t* target, uint32_t difficulty) noexcept -> int {
	const uint8_t* data = At<const uint8_t*>(target, UnitData);
	const uint8_t* record = data != nullptr ? At<const uint8_t*>(data, 0) : nullptr;
	const int drain = offsets::Get(offsets::MonDrain);  // uint8 Drain, (N) +1, (H) +2
	return record != nullptr && drain >= 0 && difficulty < 3 ? At<uint8_t>(record, drain + static_cast<int>(difficulty)) : -1;
}

// D2R's test for an attacker that is neither a player nor a pet: the type 0x33a1f0 resolves it to is 0.
auto DisguisedAsPlayer(Unit* attacker, int attackerType) noexcept -> bool {
	uint32_t type = static_cast<uint32_t>(attackerType);
	int32_t classId = d2r::Engine<int32_t (*)(Unit*, const char*, int) noexcept>(UnitClassId)(
		attacker, "D2Game\\src\\Unit\\SUnitDmg.cpp", 0x788);
	uint32_t mode = d2r::Engine<uint32_t (*)(Unit*) noexcept>(UnitMode)(attacker);
	d2r::Engine<void (*)(Unit*, uint32_t*, int32_t*, uint32_t*) noexcept>(Disguise)(attacker, &type, &classId, &mode);
	return type == 0;
}

void ClassicLeech(Game* game, Unit* attacker, Unit* target, uint8_t* damage) noexcept {
	const int32_t life = Field(damage, DmgLifeSteal);
	const int32_t mana = Field(damage, DmgManaSteal);
	// Drain's offset not known (#323): D2R's own leech
	if (game == nullptr || attacker == nullptr || target == nullptr || (life == 0 && mana == 0) ||
	    offsets::Get(offsets::MonDrain) < 0) {
		g_original(game, attacker, target, damage);
		return;
	}
	const uint32_t difficulty = At<uint8_t>(game, GameDifficulty);
	const uint8_t* record = d2r::Engine<DifficultyRecordFn>(DifficultyRecord)(At<uint8_t>(game, d2r::rva::GameDataFlag),
	                                                                          difficulty);
	const int32_t lifeDivisor = record != nullptr ? At<int32_t>(record, DiffLifeDivisor) : 0;
	const int32_t manaDivisor = record != nullptr ? At<int32_t>(record, DiffManaDivisor) : 0;
	const int attackerType = At<int32_t>(attacker, d2r::rva::UnitType);
	const int targetType = At<int32_t>(target, d2r::rva::UnitType);
	const int32_t fedLife = Fed(life, lifeDivisor, attackerType == 0, targetType == 1);
	const int32_t fedMana = Fed(mana, manaDivisor, attackerType == 0, targetType == 1);
	Field(damage, DmgLifeSteal) = fedLife;
	Field(damage, DmgManaSteal) = fedMana;

	const bool logIt = g_trace && attackerType == 0;
	const int32_t lifeBefore = logIt ? d2r::api.unitStat(attacker, StatLife, 0) : 0;
	const int32_t manaBefore = logIt ? d2r::api.unitStat(attacker, StatMana, 0) : 0;
	const int32_t targetLife = logIt ? d2r::api.unitStat(target, StatLife, 0) : 0;
	int32_t hit = Field(damage, DmgPhysical);
	if (logIt && (At<uint8_t>(damage, DmgFlags) & 0x40) != 0) {
		for (int element : DmgElements) {
			hit += Field(damage, element);
		}
	}

	g_original(game, attacker, target, damage);

	// Leave the fields as stock D2R would. Changed fields: D2R ran its player and pet branch, which stock runs too (the
	// branch does not depend on the percents). Unchanged: it left early (Drain 0) or took the monster branch, both of
	// which leave the fields as given, except when both fed percents are 0: then D2R left at its entry check, where
	// stock goes on, so the branch is decided here as D2R decides it.
	bool stockBranch = Field(damage, DmgLifeSteal) != fedLife || Field(damage, DmgManaSteal) != fedMana;
	if (!stockBranch && fedLife == 0 && fedMana == 0) {
		// the branch is decided here as D2R decides it: a player, a pet, or a unit whose disguise form
		// (0x33a1f0) is a player. D2R's per-monster difficulty override for Drain (0x48ff40) is not followed. Upgrade if
		// such a hit with steal below the divisor shows up.
		const bool onBranch = attackerType == 0 || (attackerType == 1 && d2r::Engine<int32_t (*)(Unit*) noexcept>(IsPet)(attacker) != 0) ||
		                      DisguisedAsPlayer(attacker, attackerType);
		stockBranch = onBranch && (targetType != 1 || Drain(reinterpret_cast<const uint8_t*>(target), difficulty) > 0);
	}
	Field(damage, DmgLifeSteal) = LeftField(life, lifeDivisor, attackerType == 0, stockBranch);
	Field(damage, DmgManaSteal) = LeftField(mana, manaDivisor, attackerType == 0, stockBranch);
	if (logIt) {
		const uint32_t n = ++g_hits;
		plog::Info("leech: attacker %d target %d difficulty %u divisors %d/%d drain %d steal %d/%d fed %d/%d left %d/%d "
		           "damage %d target life %d life %d -> %d mana %d -> %d max %d/%d (hit %u)",
		           attackerType, targetType, difficulty, lifeDivisor, manaDivisor,
		           targetType == 1 ? Drain(reinterpret_cast<const uint8_t*>(target), difficulty) : 100, life, mana,
		           fedLife, fedMana, Field(damage, DmgLifeSteal), Field(damage, DmgManaSteal), hit, targetLife,
		           lifeBefore, d2r::api.unitStat(attacker, StatLife, 0),
		           manaBefore, d2r::api.unitStat(attacker, StatMana, 0), d2r::api.unitStat(attacker, StatMaxLife, 0),
		           d2r::api.unitStat(attacker, StatMaxMana, 0), n);
	}
}

}  // namespace

void InstallLeech(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("leechtrace");
	const bool ok = context->InstallInlineHook(Leech, LeechEntry, sizeof(LeechEntry), ClassicLeech, &g_original);
	std::snprintf(report, size, ok ? "on: 1.09d leech rounding (0x%llx)%s" : "FAILED: bytes differ at 0x%llx%s",
	              static_cast<unsigned long long>(Leech), g_trace ? ", tracing hits" : "");
}
