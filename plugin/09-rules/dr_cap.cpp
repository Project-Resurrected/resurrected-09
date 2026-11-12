// drcap: physical damage reduction capped at 75% on players and hirelings, as in 1.09d (#26).
//
// 1.09d D2Game.dll 0x7e580-0x7e59e: a resist with no max-resist stat gets 0 + 75, at most 95, so damageresist (36)
// caps at 75. D2R 0x4523e0 starts from the same 75 (0x4524a5) but at 0x4524d0 loads 50 for stat 36:
//   CMP dword [R14+8],0x24 / MOV EAX,0x32 / CMOVZ ECX,EAX.  The patch makes that MOV load 75 (0x4b).
#include <D2RLPlugin/api.h>

#include <cstdint>
#include <cstdio>

void InstallDrCap(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	constexpr uint64_t Rva = 0x4524d0;
	constexpr uint8_t Expected[] = {0x41, 0x83, 0x7e, 0x08, 0x24, 0xb8, 0x32, 0x00, 0x00, 0x00, 0x0f, 0x44, 0xc8};
	constexpr uint8_t Patched[] = {0x41, 0x83, 0x7e, 0x08, 0x24, 0xb8, 0x4b, 0x00, 0x00, 0x00, 0x0f, 0x44, 0xc8};
	if (context->PatchBytes(Rva, Expected, sizeof(Expected), Patched, sizeof(Patched))) {
		std::snprintf(report, size, "on: physical damage reduction capped at 75%% (0x%llx: 50 -> 75)",
		              static_cast<unsigned long long>(Rva + 6));
	} else {
		std::snprintf(report, size, "failed: 0x%llx is not D2R's 50%% cap code, left unpatched",
		              static_cast<unsigned long long>(Rva));
	}
}
