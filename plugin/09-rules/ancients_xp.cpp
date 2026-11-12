// ancientsxp: the Ancients' experience is the quest's whole budget, as in 1.09d (#51).
//
// Completing the Ancients quest grants experience from a budget that depends on the difficulty (1,400,000 Normal,
// 20,000,000 Nightmare, 40,000,000 Hell). The loop spends the budget level by level (to the next level's threshold
// while the budget lasts, the rest on the last level) until the budget is gone or the player is at the maximum level.
// 1.09d D2Game 0x6fca7530 (0x77530): EBX = the difficulty budget, then the loop. Nothing else touches it.
// D2R 0x550c20 (D2Game\src\Quests\a5q5.cpp in its asserts) has the same loop, but clamps the budget once before it:
//   0x550cd9 SUB EBX,EAX     EBX = threshold(level + 1) - threshold(level), one level's worth
//   0x550cdb CMP ESI,EBX     ESI = the difficulty budget
//   0x550cdd CMOVLE EBX,ESI  EBX = min(budget, one level's worth)
// so D2R grants at most one level and never more than the gap. The patch makes the loop start from the budget itself:
//   0x550cdb MOV EBX,ESI / NOP x3
// Everything after it (TEST EBX,EBX at 0x550ce0 and the loop body 0x550ce8-0x550d77) is 1.09d's loop, instruction for
// instruction, so the grant is 1.09d's. The two calls above the patch only compute the dropped gap and have no effect.
#include <D2RLPlugin/api.h>

#include <cstdint>
#include <cstdio>

void InstallAncientsXp(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	constexpr uint64_t Rva = 0x550cd9;
	// SUB EBX,EAX / CMP ESI,EBX / CMOVLE EBX,ESI / TEST EBX,EBX
	constexpr uint8_t Expected[] = {0x2b, 0xd8, 0x3b, 0xf3, 0x0f, 0x4e, 0xde, 0x85, 0xdb};
	// SUB EBX,EAX / MOV EBX,ESI / NOP x3 / TEST EBX,EBX
	constexpr uint8_t Patched[] = {0x2b, 0xd8, 0x8b, 0xde, 0x90, 0x90, 0x90, 0x85, 0xdb};
	if (context->PatchBytes(Rva, Expected, sizeof(Expected), Patched, sizeof(Patched))) {
		std::snprintf(report, size, "on: the Ancients grant their whole difficulty budget (0x%llx: min(budget, one level) -> budget)",
		              static_cast<unsigned long long>(Rva + 2));
	} else {
		std::snprintf(report, size, "failed: 0x%llx is not D2R's Ancients experience code, left unpatched",
		              static_cast<unsigned long long>(Rva));
	}
}
