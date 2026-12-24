// drcap: physical damage reduction capped at 75% on players and hirelings, as in 1.09d (#26).
//
// 1.09d D2Game.dll 0x7e580-0x7e59e: a resist with no max-resist stat gets 0 + 75, at most 95, so damageresist (36)
// caps at 75. D2R starts from the same 75 but loads 50 for stat 36; the patch makes that MOV load 75. The code and its
// address: toolkit knowledge/d2r-93847-addresses.md, "Damage reduction cap".
#include <D2RLPlugin/api.h>

#include "d2r.h"

#include <array>
#include <cstdint>
#include <cstdio>

void InstallDrCap(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	constexpr uint64_t Rva = d2r::rva::DrCapLoad;
	constexpr auto& Expected = d2r::rva::DrCapLoadExpected;
	constexpr auto Patched = [] {
		auto bytes = std::to_array(d2r::rva::DrCapLoadExpected);
		bytes[d2r::rva::DrCapValueOffset] = 75;
		return bytes;
	}();
	if (context->PatchBytes(Rva, Expected, sizeof(Expected), Patched.data(), sizeof(Patched))) {
		std::snprintf(report, size, "on: physical damage reduction capped at 75%% (0x%llx: 50 -> 75)",
		              static_cast<unsigned long long>(Rva + d2r::rva::DrCapValueOffset));
	} else {
		std::snprintf(report, size, "failed: 0x%llx is not D2R's 50%% cap code, left unpatched",
		              static_cast<unsigned long long>(Rva));
	}
}
