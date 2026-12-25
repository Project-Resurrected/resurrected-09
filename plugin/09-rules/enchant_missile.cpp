// enchantmiss: Enchant adds a third of its fire damage to arrows and other missiles, as in 1.09d.
//
// 1.09d's missile damage (D2Common 0x6fdabc20) asks for the owner's Enchant damage with the ranged flag set (0x6fdac253), and
// 0x6fda58b0 then divides it by 3, minimum and maximum each, cut off, before it adds the owner's Fire Mastery. Only state 16's
// damage is divided: fire damage of items and charms, and that of fire enchanted monsters, is added in full. It goes to every
// missile with a source damage (SrcDamage, or its skill's SrcDam): bows, thrown weapons, and skill and monster missiles alike.
//
// D2R's (0x3bf9b0) adds the owner's stats 48 and 49 in 0x3c08a0, Enchant's in full among them, and raises the sum by the mastery.
// The hook takes the other two thirds off the damage first, so what 0x3c08a0 adds and raises is 1.09d's sum. Its other caller
// passes a source missile, which has no Enchant of its own; that missile's damage already holds the third.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace enchant_missile {

// What a missile does not get of Enchant's `full` damage
auto Excess(int32_t full) noexcept -> int32_t {
	return full - full / 3;
}

}  // namespace enchant_missile

namespace {

using d2r::Unit;

constexpr int32_t StateEnchant = 16, StatFireMin = 48, StatFireMax = 49;
constexpr int FireMin = 0x0c, FireMax = 0x10;  // in the damage block

sigscan::Entry g_addStats {"MissileAddUnitDamage", "enchantmiss", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 10 48 89 74 24 20 57 48 83 ec 30 48 8b f2 41 8b d8 45 33 c0 48 8b f9 48 8b ce 41 8d 50 30"};
sigscan::Entry* const g_ownEntries[] = {&g_addStats};
constexpr sigscan::CacheRow Cache93847[] = {{&g_addStats, 0x3c08a0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 1}};
sigscan::Entry* const g_uses[] = {&g_addStats, &d2r::sig::UnitStateList, &d2r::sig::ListStatValue, &d2r::sig::UnitDataFlag};
const own_sigs::Register g_register {"enchantmiss", g_uses, g_ownEntries, Caches};

// mov [rsp+0x10],rbx / mov [rsp+0x20],rsi / push rdi / sub rsp,0x30 / mov rsi,rdx
constexpr uint8_t AddStatsEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8b, 0xf2};

using AddStatsFn = void (*)(uint8_t* damage, Unit* unit, int32_t shift) noexcept;
using UnitStateListFn = void* (*)(Unit* unit, int32_t state) noexcept;
using ListStatValueFn = int32_t (*)(uint32_t dataFlag, void* list, int32_t stat, int32_t layer) noexcept;

AddStatsFn g_addStatsOrig = nullptr;

void AddStats(uint8_t* damage, Unit* unit, int32_t shift) noexcept {
	if (void* list = d2r::Engine<UnitStateListFn>(d2r::sig::UnitStateList)(unit, StateEnchant)) {
		const uint32_t dataFlag = d2r::Engine<d2r::UnitDataFlagFn>(d2r::sig::UnitDataFlag)(unit);
		const auto value = d2r::Engine<ListStatValueFn>(d2r::sig::ListStatValue);
		*reinterpret_cast<int32_t*>(damage + FireMin) -= enchant_missile::Excess(value(dataFlag, list, StatFireMin, 0)) << shift;
		*reinterpret_cast<int32_t*>(damage + FireMax) -= enchant_missile::Excess(value(dataFlag, list, StatFireMax, 0)) << shift;
	}
	g_addStatsOrig(damage, unit, shift);
}

}  // namespace

void InstallEnchantMissile(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const bool on = context->InstallInlineHook(g_addStats.rva, AddStatsEntry, sizeof(AddStatsEntry), AddStats, &g_addStatsOrig);
	std::snprintf(report, size, on ? "on: missiles get a third of Enchant's damage (0x%llx)" : "FAILED: bytes differ at 0x%llx, missiles get all of Enchant's damage",
	              static_cast<unsigned long long>(g_addStats.rva));
}
