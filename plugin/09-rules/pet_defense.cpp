// petdef: the Druid's wolves and spirits and the Necromancer's golems keep their own defense, as in 1.09d (owner decision, 2026-12-25).
//
// 1.09d's handlers (D2Game: golems 0x6fce9240, wolves 0x6fcdefa0 and 0x6fcdf260 with 0x6fcdf0d0, spirits 0x6fcdf6d0) never write
// stat 31. The pet keeps the monstats defense of the difficulty that the monster init sets (0x6fc59818); a wolf gets its percent
// (stat 16) and an Iron Golem its item's defense on top.
//
// D2R's SetPetLevel (0x55fb50) sets the pet's level, then adds the monlvl defense and attack rating of that level to its base stats
// 31 and 19. No table cell stops it: it reads neither noRatio nor the defense. The hook lets it run and puts the base defense back,
// so the level and the attack rating stay D2R's (owner decision #53). The skill's bonuses (0x55ef80) are added after it. An Iron
// Golem's item is attached before it, on a list of its own that the base value does not include; one loaded with its owner's save
// comes through the same function (0x5336c8 -> 0x55b040).
//
// Every other summon (Valkyrie, Decoy, skeletons, mages, ravens, Grizzly, traps) keeps D2R's defense.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace pet_defense {

// monstats rows: Clay, Blood, Iron and Fire Golem; Spirit Wolf, Fenris, Spirit of Barbs, Heart of Wolverine, Oak Sage
auto KeepsOwn(int32_t monster) noexcept -> bool {
	return (monster >= 289 && monster <= 292) || (monster >= 420 && monster <= 424);
}

}  // namespace pet_defense

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr int32_t StatDefense = 31;
constexpr int UnitClass = 0x04;

sigscan::Entry* const g_uses[] = {&d2r::sig::SetPetLevel, &d2r::sig::UnitBaseStat, &d2r::sig::SetUnitStat, &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"petdef", g_uses, {}, {}};

// mov [rsp+0x10],rbx / push rbp / push rsi / push rdi / sub rsp,0x40 / mov rbp,r8 / mov rdi,rdx
constexpr uint8_t PetLevelEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x55, 0x56, 0x57, 0x48, 0x83, 0xec, 0x40, 0x49, 0x8b, 0xe8, 0x48, 0x8b, 0xfa};

using BaseStatFn = int32_t (*)(Unit* unit, int32_t stat, int32_t layer) noexcept;
using SetStatFn = void (*)(Unit* unit, int32_t stat, int32_t value, int32_t layer) noexcept;

d2r::SetPetLevelFn g_petLevelOrig = nullptr;

auto PetLevel(Game* game, Unit* owner, Unit* pet, int32_t level, int32_t skillLevel) noexcept -> int64_t {
	if (!pet_defense::KeepsOwn(At<int32_t>(pet, UnitClass))) {
		return g_petLevelOrig(game, owner, pet, level, skillLevel);
	}
	const int32_t own = d2r::Engine<BaseStatFn>(d2r::sig::UnitBaseStat)(pet, StatDefense, 0);
	const int64_t result = g_petLevelOrig(game, owner, pet, level, skillLevel);
	d2r::Engine<SetStatFn>(d2r::sig::SetUnitStat)(pet, StatDefense, own, 0);
	return result;
}

}  // namespace

void InstallPetDefense(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const uint64_t rva = d2r::sig::SetPetLevel.rva;
	const bool on = context->InstallInlineHook(rva, PetLevelEntry, sizeof(PetLevelEntry), PetLevel, &g_petLevelOrig);
	std::snprintf(report, size, on ? "on: golems, wolves and spirits keep their own defense (0x%llx)" : "FAILED: bytes differ at 0x%llx, golems, wolves and spirits keep D2R's extra defense",
	              static_cast<unsigned long long>(rva));
}
