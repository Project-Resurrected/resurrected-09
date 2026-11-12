// corpseexp: a corpse holds 50% of the experience lost at death, as in 1.09d (#41).
//
// The death penalty (difficultylevels DeathExpPenalty: 5% Nightmare, 10% Hell, a table) is stored in the player data
// as "lost experience". When the corpse is made the lost amount is credited to it, and picking the corpse up returns it.
// 1.09d D2Game 0x435ae-0x435cd (PlrModes.cpp): lost = getter 0x34310(playerData); stat 0xd (experience) of the corpse =
// lost / 2 (CDQ / SUB / SAR); the lost field is then cleared (0x342e0). No difficulty test, so 50% in Nightmare and Hell.
// D2R 0x42c70b (the corpse maker 0x42c110, PlrModes.cpp 0x314-0x364): getter 0x484d60, then
//   0x42c71d IMUL R9,RCX,0x4b  (x 75, then / 100 by the 0x5c28f5c28f5c28f5 reciprocal)  ->  stat 0xd of the corpse,
// and the setter 0x486260(playerData, 0). The patch makes that multiplier 0x32 (50).
#include <D2RLPlugin/api.h>

#include <cstdint>
#include <cstdio>

void InstallCorpseExp(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	constexpr uint64_t Rva = 0x42c713;
	// MOV RAX,-0x5c28f5c28f5c28f5 / IMUL R9,RCX,0x4b / MOV RCX,[RSP+0x58] / IMUL R9 / ADD RDX,R9
	constexpr uint8_t Expected[] = {0x48, 0xb8, 0x0b, 0xd7, 0xa3, 0x70, 0x3d, 0x0a, 0xd7, 0xa3, 0x4c, 0x6b, 0xc9, 0x4b,
	                                0x48, 0x8b, 0x4c, 0x24, 0x58, 0x49, 0xf7, 0xe9, 0x49, 0x03, 0xd1};
	constexpr uint8_t Patched[] = {0x48, 0xb8, 0x0b, 0xd7, 0xa3, 0x70, 0x3d, 0x0a, 0xd7, 0xa3, 0x4c, 0x6b, 0xc9, 0x32,
	                               0x48, 0x8b, 0x4c, 0x24, 0x58, 0x49, 0xf7, 0xe9, 0x49, 0x03, 0xd1};
	if (context->PatchBytes(Rva, Expected, sizeof(Expected), Patched, sizeof(Patched))) {
		std::snprintf(report, size, "on: corpse holds 50%% of the lost experience (0x%llx: 75 -> 50)",
		              static_cast<unsigned long long>(Rva + 13));
	} else {
		std::snprintf(report, size, "failed: 0x%llx is not D2R's corpse experience code, left unpatched",
		              static_cast<unsigned long long>(Rva));
	}
}
