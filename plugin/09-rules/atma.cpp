// atma: Atma does not heal when talked to, as in 1.09d (#50).
//
// 1.09d D2Game.dll 0x6fcb8d60 (SUNITNPC.CPP, called from 0x6fc5a9d0 when a player talks to an NPC) heals only for NPC
// classes 0x94 (148), 0xb2 (178), 0xff (255), 0x195 (405) and 0x201 (513); Atma (176) is not in the list.
// D2R 0x53fc50 (SUnitNpc.cpp) heals when byte +6 of the NPC's record is set. The records are a built-in table of 43
// entries of 0x1c bytes at RVA 0x237ea60 (class id u16 at +0), found by 0x3971a0(version, class), which ignores `version`:
// the one table covers Classic, Expansion and Reign of the Warlock. Byte +6 is read
// only by 0x53fc50. It is set for exactly 148, 176, 178, 255, 405 and 513: 1.09d's five plus Atma.
// The patch clears it for Atma's record (0x237eb40, class 176): byte 0x237eb46, 1 -> 0.
#include <D2RLPlugin/api.h>

#include <cstdint>
#include <cstdio>

void InstallAtma(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	constexpr uint64_t Rva = 0x237eb40;  // Atma's NPC record: class 176 (u16), flags, heal flag at +6
	constexpr uint8_t Expected[] = {0xb0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01};
	constexpr uint8_t Patched[] = {0xb0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
	if (context->PatchBytes(Rva, Expected, sizeof(Expected), Patched, sizeof(Patched))) {
		std::snprintf(report, size, "on: Atma does not heal on talk (0x%llx: heal flag 1 -> 0)",
		              static_cast<unsigned long long>(Rva + 6));
	} else {
		std::snprintf(report, size, "failed: 0x%llx is not D2R's Atma NPC record, left unpatched",
		              static_cast<unsigned long long>(Rva));
	}
}
