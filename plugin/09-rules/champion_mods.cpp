// Three kinds of unique monster mods as in 1.09d (#354). D2R runs a mod's handler (unit, mod, unique) once when the monster spawns,
// from a table with one pointer per mod; unique is 1 for a leader or champion and 0 for a follower.
//
// champtypes: Ghostly, Fanatic and Possessed champions are not champions with an extra.
//   1.09d's mods 36, 37 and 38 give a speed of -50 (0x6fc62760), +150 (0x6fc627b0) and none, and no champion damage or attack rating
//   (its event table at 0x6fd0a844 has no other row for them that adds one). D2R's (0x495720, 0x495930, 0x4959b0) end or begin with
//   a call of the plain champion's handler (0x495500), which gives 35% damage and attack rating and 0, up to 100 and 20 speed.
//   The part takes the three calls out and adds the two speeds. Plain champions (16) and Berserkers (39) do not use those calls.
// extrafast: Extra Fast (mod 6) makes the monster up to 60 faster, not 100, and its leader also attacks at twice the speed.
//   1.09d 0x6fc621c0: 0x800 / velocity - 0x80, at most 60, on stat 0x43, and with the unique flag 100 on stat 0x44 (attack rate).
// auraench: Aura Enchanted (mod 30) gives 1.09d's auras at 1.09d's levels.
//   1.09d (0x6fc61db0, table 0x6fd0a700): the Paladin's own aura at monster level / 4 (Might, Conviction, Fanaticism, and Holy Shock
//   from monster level 20), / 2 (Holy Fire, Holy Freeze) or / 1 (Blessed Aim), each as likely. D2R divides by 5 to 8 and has weaker
//   monster versions of the three elemental auras. The loader puts its own handler with the same numbers in the mod's cell; the part
//   writes 1.09d's numbers over the exe's table (0x1d1de70) and the exe's own handler (0x495cd0) back in the cell.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace champion_mods {

struct Aura {
	int32_t minLevel, weight, add, multiply, divide, skill;  // level = (monster level + add) * multiply / divide, 1 to 99
};
constexpr size_t AuraCount = 7;
extern const Aura Original[AuraCount];
extern const Aura Patched[AuraCount];
const Aura Original[AuraCount] = {{0, 1, 0, 1, 6, 98},  {0, 1, 0, 1, 6, 368}, {0, 1, 0, 1, 5, 108}, {0, 1, 0, 1, 7, 365},
                                  {0, 1, 0, 1, 8, 123}, {0, 1, 0, 1, 8, 122}, {20, 1, 0, 1, 8, 369}};
const Aura Patched[AuraCount] = {{0, 1, 0, 1, 4, 98},  {0, 1, 0, 1, 2, 102}, {0, 1, 0, 1, 1, 108}, {0, 1, 0, 1, 2, 114},
                                 {0, 1, 0, 1, 4, 123}, {0, 1, 0, 1, 4, 122}, {20, 1, 0, 1, 4, 118}};

}  // namespace champion_mods

namespace {

using d2r::Unit;
using ModFn = void (*)(Unit* unit, int32_t mod, int32_t unique) noexcept;
using BaseStatFn = int32_t (*)(Unit* unit, int32_t stat, int32_t layer) noexcept;
using SetStatFn = void (*)(Unit* unit, int32_t stat, int32_t value, int32_t layer) noexcept;

constexpr int32_t StatVelocity = 0x43;
constexpr int32_t StatAttackRate = 0x44;
constexpr int32_t ModFast = 6, ModAura = 30, ModGhostly = 36, ModFanatic = 37;

auto Cell(int32_t mod) noexcept -> uint64_t {
	return own_sigs::UniqueModSpawnHandlers.rva + static_cast<uint64_t>(mod) * 8;
}

void AddStat(Unit* unit, int32_t stat, int32_t value) noexcept {
	const int32_t now = d2r::Engine<BaseStatFn>(d2r::sig::UnitBaseStat)(unit, stat, 0);
	d2r::Engine<SetStatFn>(d2r::sig::SetUnitStat)(unit, stat, now + value, 0);
}

// Puts `ours` in the mod's cell, which must hold the exe's handler; that one goes to `original`.
auto Wrap(const D2RL::PluginContext* context, int32_t mod, const sigscan::Entry& handler, ModFn ours, ModFn& original) noexcept -> bool {
	const uint64_t address = context->exeBase + handler.rva;
	original = reinterpret_cast<ModFn>(address);
	return context->PatchWriteU64(Cell(mod), &address, sizeof(address), reinterpret_cast<uint64_t>(ours));
}

// extrafast -------------------------------------------------------------------------------------------------------------------------

sigscan::Entry g_fast {"UniqueModFast", "extrafast", sigscan::Kind::Code, -0x85, 0,
                       "41 b8 64 00 00 00 b8 00 08 00 00 99 f7 f9 b9 0a 00 00 00 83 c0 80 3b c1 0f 4f c8 41 3b c8 44 0f 4c c1 "
                       "45 33 c9 48 8b cf 41 8d 51 43"};
constexpr uint64_t FastCapAt = 0x85;
constexpr uint8_t FastCapOriginal[] = {0x41, 0xb8, 100, 0, 0, 0};  // mov r8d,100
constexpr uint8_t FastCapPatched[] = {0x41, 0xb8, 60, 0, 0, 0};
sigscan::Entry* const g_fastOwn[] = {&g_fast};
constexpr sigscan::CacheRow FastCache93847[] = {{&g_fast, 0x496300}};
constexpr sigscan::Cache FastCaches[] = {{0x6ab3782c, FastCache93847, 1}};
sigscan::Entry* const g_fastUses[] = {&g_fast, &own_sigs::UniqueModSpawnHandlers, &d2r::sig::UnitBaseStat, &d2r::sig::SetUnitStat};
const own_sigs::Register g_fastRegister {"extrafast", g_fastUses, g_fastOwn, FastCaches};

ModFn g_fastOriginal = nullptr;

void OnFast(Unit* unit, int32_t mod, int32_t unique) noexcept {
	g_fastOriginal(unit, mod, unique);
	if (unit != nullptr && unique != 0) {
		AddStat(unit, StatAttackRate, 100);
	}
}

// champtypes ------------------------------------------------------------------------------------------------------------------------

sigscan::Entry g_champion {"UniqueModChampion", "champtypes", sigscan::Kind::Code, 0, 0,
                           "40 55 56 57 48 83 ec 40 41 8b e8 8b f2 48 8b f9 48 85 c9 74 0a"};
// The three handlers, each from its call of the champion's
sigscan::Entry g_ghostly {"UniqueModGhostly", "champtypes", sigscan::Kind::Code, -0xca, 0,
                          "41 8d 51 24 45 8d 41 50 e8 ?? ?? ?? ?? 44 8b c3 8b d7 48 8b ce e8"};
sigscan::Entry g_fanatic {"UniqueModFanatic", "champtypes", sigscan::Kind::Code, -0x53, 0,
                          "8d 50 0f 44 8d 40 b9 48 8b cb e8 ?? ?? ?? ?? 44 8b c7 8b d6 48 8b cb e8"};
sigscan::Entry g_possessed {"UniqueModPossessed", "champtypes", sigscan::Kind::Code, -0x5f, 0,
                            "ba 64 00 00 00 48 8b cb e8 ?? ?? ?? ?? 44 8b c7 8b d6 48 8b cb e8"};
constexpr uint64_t GhostlyCallAt = 0xdf, FanaticCallAt = 0x6a, PossessedCallAt = 0x74;
sigscan::Entry* const g_typesOwn[] = {&g_champion, &g_ghostly, &g_fanatic, &g_possessed};
constexpr sigscan::CacheRow TypesCache93847[] = {{&g_champion, 0x495500}, {&g_ghostly, 0x495720}, {&g_fanatic, 0x495930}, {&g_possessed, 0x4959b0}};
constexpr sigscan::Cache TypesCaches[] = {{0x6ab3782c, TypesCache93847, 4}};
sigscan::Entry* const g_typesUses[] = {&g_champion, &g_ghostly, &g_fanatic, &g_possessed, &own_sigs::UniqueModSpawnHandlers,
                                       &d2r::sig::UnitBaseStat, &d2r::sig::SetUnitStat};
const own_sigs::Register g_typesRegister {"champtypes", g_typesUses, g_typesOwn, TypesCaches};

ModFn g_ghostlyOriginal = nullptr;
ModFn g_fanaticOriginal = nullptr;

void OnGhostly(Unit* unit, int32_t mod, int32_t unique) noexcept {
	g_ghostlyOriginal(unit, mod, unique);
	if (unit != nullptr && unique != 0) {
		AddStat(unit, StatVelocity, -50);
	}
}

void OnFanatic(Unit* unit, int32_t mod, int32_t unique) noexcept {
	g_fanaticOriginal(unit, mod, unique);
	if (unit != nullptr && unique != 0) {
		AddStat(unit, StatVelocity, 150);
	}
}

auto DropChampionCall(const D2RL::PluginContext* context, uint64_t site) noexcept -> bool {
	uint8_t call[5] = {0xe8};
	const auto toChampion = static_cast<int32_t>(g_champion.rva - (site + sizeof(call)));
	std::memcpy(call + 1, &toChampion, sizeof(toChampion));
	return context->PatchNop(site, call, sizeof(call), sizeof(call));
}

// auraench --------------------------------------------------------------------------------------------------------------------------

sigscan::Entry g_aura {"UniqueModAura", "auraench", sigscan::Kind::Code, 0, 0,
                       "40 55 53 57 48 8b ec 48 83 ec 70 41 8b d8 48 8b f9 48 85 c9 74 0a"};
// The sum of the weights of the 7 records (the records behind them are another table of 4)
sigscan::Entry g_auraTable {"UniqueModAuraTable", "auraench", sigscan::Kind::Abs, 8, 0,
                            "48 8d 04 49 41 39 b4 c4 ?? ?? ?? ?? 7f 0f 41 8b 84 c4 ?? ?? ?? ?? 85 c0 7e 03 44 03 c8 48 ff c1 48 83 f9 07"};
sigscan::Entry* const g_auraOwn[] = {&g_aura, &g_auraTable};
constexpr sigscan::CacheRow AuraCache93847[] = {{&g_aura, 0x495cd0}, {&g_auraTable, 0x1d1de70}};
constexpr sigscan::Cache AuraCaches[] = {{0x6ab3782c, AuraCache93847, 2}};
sigscan::Entry* const g_auraUses[] = {&g_aura, &g_auraTable, &own_sigs::UniqueModSpawnHandlers};
const own_sigs::Register g_auraRegister {"auraench", g_auraUses, g_auraOwn, AuraCaches};

}  // namespace

void InstallExtraFast(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	if (!context->PatchBytes(g_fast.rva + FastCapAt, FastCapOriginal, sizeof(FastCapOriginal), FastCapPatched, sizeof(FastCapPatched)) ||
	    !Wrap(context, ModFast, g_fast, OnFast, g_fastOriginal)) {
		std::snprintf(report, size, "FAILED: bytes or table cell differ, Extra Fast is not 1.09d's");
		return;
	}
	std::snprintf(report, size, "on: Extra Fast adds up to 60 speed and the leader's attack speed, as 1.09d (0x%llx)",
	              static_cast<unsigned long long>(g_fast.rva));
}

void InstallChampionTypes(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	if (!DropChampionCall(context, g_ghostly.rva + GhostlyCallAt) || !DropChampionCall(context, g_fanatic.rva + FanaticCallAt) ||
	    !DropChampionCall(context, g_possessed.rva + PossessedCallAt) || !Wrap(context, ModGhostly, g_ghostly, OnGhostly, g_ghostlyOriginal) ||
	    !Wrap(context, ModFanatic, g_fanatic, OnFanatic, g_fanaticOriginal)) {
		std::snprintf(report, size, "FAILED: a call or table cell differs, Ghostly, Fanatic and Possessed champions are not all 1.09d's");
		return;
	}
	std::snprintf(report, size, "on: Ghostly -50 speed, Fanatic +150, Possessed none, no champion damage, as 1.09d (0x%llx)",
	              static_cast<unsigned long long>(g_ghostly.rva));
}

void InstallAuraEnchanted(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace champion_mods;
	const uint64_t cell = Cell(ModAura);
	const uint64_t handler = context->exeBase + g_aura.rva;
	uint64_t now = 0;
	std::memcpy(&now, reinterpret_cast<const void*>(context->exeBase + cell), sizeof(now));
	// The loader's handler is reached through a `jmp [rip+x]` in the exe
	const bool loaders = now != 0 && now != handler && std::memcmp(reinterpret_cast<const void*>(now), "\xff\x25", 2) == 0;
	if ((now != handler && !loaders) || !context->PatchBytes(g_auraTable.rva, Original, sizeof(Original), Patched, sizeof(Patched)) ||
	    !context->PatchWriteU64(cell, &now, sizeof(now), handler)) {
		std::snprintf(report, size, "FAILED: table or handler cell differ, Aura Enchanted is not 1.09d's");
		return;
	}
	std::snprintf(report, size, "on: Aura Enchanted gives 1.09d's auras and levels (table 0x%llx)", static_cast<unsigned long long>(g_auraTable.rva));
}
