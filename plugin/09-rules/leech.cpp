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
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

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
constexpr uint64_t DifficultyRecord = 0x300830;  // (dataFlag, difficulty) -> difficultylevels record
constexpr int GameDifficulty = 0x104;            // uint8 0 Normal, 1 Nightmare, 2 Hell
constexpr int DiffLifeDivisor = 0x1c;            // int32 LifeStealDivisor; ManaStealDivisor +0x20
constexpr int DiffManaDivisor = 0x20;
constexpr int UnitData = 0x10;                   // monster: data, its first field the monstats record
constexpr int MonDrain = 0xf2;                   // uint8 Drain(N), (NM) +1, (H) +2
constexpr int DmgFlags = 0x00;                   // bit 0x40: the elements count in the leeched damage
constexpr int DmgPhysical = 0x18;
// counted with the physical when flag 0x40 is set, as D2R does at 0x450ebf-0x450ec8
constexpr int DmgElements[] = {0x20, 0x2c, 0x30, 0x34};
constexpr int DmgLifeSteal = 0x120;
constexpr int DmgManaSteal = 0x124;
constexpr int StatLife = 6;
constexpr int StatMana = 8;

using LeechFn = void (*)(Game* game, Unit* attacker, Unit* target, uint8_t* damage) noexcept;
using DifficultyRecordFn = const uint8_t* (*)(uint32_t dataFlag, uint32_t difficulty) noexcept;
LeechFn g_original = nullptr;
std::atomic<uint32_t> g_hits {0};
bool g_trace = false;  // "leechtrace" in 09-rules-off.txt: log every player hit (the game check turns it on)

auto Field(uint8_t* damage, int offset) noexcept -> int32_t& {
	return *reinterpret_cast<int32_t*>(damage + offset);
}

auto Fed(int32_t pct, int32_t divisor, bool playerAttacker, bool monsterTarget) noexcept -> int32_t {
	if (divisor <= 1 || pct <= 0) {
		return pct;  // D2R skips a 0 divisor
	}
	if (monsterTarget) {
		return playerAttacker ? pct / divisor * divisor : pct / divisor;
	}
	return playerAttacker && pct <= INT_MAX / 64 / divisor ? pct * divisor : pct;
}

// The steal field stock D2R leaves on its player and pet branch: << 6, divided only for a player attacker
auto Stock(int32_t pct, int32_t divisor, bool playerAttacker) noexcept -> int32_t {
	const auto fixed = static_cast<int32_t>(static_cast<uint32_t>(pct) << 6);
	return playerAttacker && divisor != 0 ? fixed / divisor : fixed;
}

auto Drain(const uint8_t* target, uint32_t difficulty) noexcept -> int {
	const uint8_t* data = At<const uint8_t*>(target, UnitData);
	const uint8_t* record = data != nullptr ? At<const uint8_t*>(data, 0) : nullptr;
	return record != nullptr && difficulty < 3 ? At<uint8_t>(record, MonDrain + static_cast<int>(difficulty)) : -1;
}

void ClassicLeech(Game* game, Unit* attacker, Unit* target, uint8_t* damage) noexcept {
	const int32_t life = Field(damage, DmgLifeSteal);
	const int32_t mana = Field(damage, DmgManaSteal);
	if (game == nullptr || attacker == nullptr || target == nullptr || (life == 0 && mana == 0)) {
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
		// shortcut: an attacker that is neither player nor monster counts as off the branch (D2R resolves its owner
		// through 0x33a1f0); D2R's per-monster difficulty override for Drain (0x48ff40) is not followed. Upgrade if
		// such a hit with steal below the divisor shows up.
		const bool petOrPlayer =
			attackerType == 0 || (attackerType == 1 && d2r::Engine<int32_t (*)(Unit*) noexcept>(IsPet)(attacker) != 0);
		stockBranch = petOrPlayer && (targetType != 1 || Drain(reinterpret_cast<const uint8_t*>(target), difficulty) > 0);
	}
	Field(damage, DmgLifeSteal) = stockBranch ? Stock(life, lifeDivisor, attackerType == 0) : life;
	Field(damage, DmgManaSteal) = stockBranch ? Stock(mana, manaDivisor, attackerType == 0) : mana;
	if (logIt) {
		const uint32_t n = ++g_hits;
		plog::Info("leech: attacker %d target %d difficulty %u divisors %d/%d drain %d steal %d/%d fed %d/%d left %d/%d "
		           "damage %d target life %d life %d -> %d mana %d -> %d (hit %u)",
		           attackerType, targetType, difficulty, lifeDivisor, manaDivisor,
		           targetType == 1 ? Drain(reinterpret_cast<const uint8_t*>(target), difficulty) : 100, life, mana,
		           fedLife, fedMana, Field(damage, DmgLifeSteal), Field(damage, DmgManaSteal), hit, targetLife,
		           lifeBefore, d2r::api.unitStat(attacker, StatLife, 0),
		           manaBefore, d2r::api.unitStat(attacker, StatMana, 0), n);
	}
}

}  // namespace

void InstallLeech(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("leechtrace");
	const bool ok = context->InstallInlineHook(Leech, LeechEntry, sizeof(LeechEntry), ClassicLeech, &g_original);
	std::snprintf(report, size, ok ? "on: 1.09d leech rounding (0x%llx)%s" : "FAILED: bytes differ at 0x%llx%s",
	              static_cast<unsigned long long>(Leech), g_trace ? ", tracing hits" : "");
}
