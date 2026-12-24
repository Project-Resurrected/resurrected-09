// absorborder: Energy Shield, Bone Armor and Cyclone Armor absorb a hit after the target's resists, as in 1.09d.
//
// 1.09d's hit (D2Game 0x6fcae350) runs flat reduction and resists per damage type, then Bone Armor (0x6fce9190, physical) and
// Cyclone Armor (0x6fce0360: fire, cold, lightning), then sums the damage, then Energy Shield takes its share (0x6fcf1050).
//
// D2R's hit (0x44df10) raises event 11, absorbdamage, before the resist loop, so the three skills (event functions 24, 22 and
// 25, the same damage types as 1.09d) take unresisted damage. After the loop it stores the summed damage (block +0x134, what
// the target loses) and then raises event 16, absorbresisteddamage, too late to lower that sum: a table cell alone does not do.
//
// Two patches in place: the first call raises 16 and the second 11, and the sum is stored after the second call instead of
// before it. Flat reduction, resists and item absorb run in the loop between the two calls; block is decided before the hit,
// and the PvP and mercenary damage factors stay before both calls. The other listeners are Warlock skills, which nobody can
// use here: Psychic Ward and Health Link (11), Blood Oath (16).
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace absorb_order {

// mov edx,11 / mov edx,16
extern const uint8_t FirstExpected[5] = {0xba, 0x0b, 0x00, 0x00, 0x00};
extern const uint8_t FirstPatched[5] = {0xba, 0x10, 0x00, 0x00, 0x00};
// The sum of the six damage fields into +0x134, mixed with the arguments of the call that ends it: raise event 16
extern const uint8_t SecondExpected[57] = {
	0x41, 0x8b, 0x47, 0x30, 0x4d, 0x8b, 0xcd, 0x41, 0x03, 0x47, 0x34, 0x4c, 0x8b, 0xc6, 0x41, 0x03, 0x47, 0x18, 0xba,
	0x10, 0x00, 0x00, 0x00, 0x41, 0x03, 0x47, 0x2c, 0x41, 0x03, 0x47, 0x38, 0x41, 0x03, 0x47, 0x20, 0x48, 0x8b, 0x4c,
	0x24, 0x30, 0x41, 0x89, 0x87, 0x34, 0x01, 0x00, 0x00, 0x4c, 0x89, 0x7c, 0x24, 0x20, 0xe8, 0xc6, 0xe8, 0xff, 0xff};
// The same instructions, the call first with event 11; its displacement follows it 31 bytes back
extern const uint8_t SecondPatched[57] = {
	0x48, 0x8b, 0x4c, 0x24, 0x30, 0x4d, 0x8b, 0xcd, 0x4c, 0x8b, 0xc6, 0xba, 0x0b, 0x00, 0x00, 0x00, 0x4c, 0x89, 0x7c,
	0x24, 0x20, 0xe8, 0xe5, 0xe8, 0xff, 0xff, 0x41, 0x8b, 0x47, 0x30, 0x41, 0x03, 0x47, 0x34, 0x41, 0x03, 0x47, 0x18,
	0x41, 0x03, 0x47, 0x2c, 0x41, 0x03, 0x47, 0x38, 0x41, 0x03, 0x47, 0x20, 0x41, 0x89, 0x87, 0x34, 0x01, 0x00, 0x00};

}  // namespace absorb_order

namespace {

sigscan::Entry g_first {"AbsorbDamageEvent", "absorborder", sigscan::Kind::Code, 16, 0,
                        "48 8b 4c 24 30 4d 8b cd 4c 8b c6 4c 89 7c 24 20 ba 0b 00 00 00 e8 ?? ?? ?? ?? 49 8d 9f 1c 01 00 00"};
sigscan::Entry g_second {"DamageSumAndEvent", "absorborder", sigscan::Kind::Code, 0, 0,
                         "41 8b 47 30 4d 8b cd 41 03 47 34 4c 8b c6 41 03 47 18 ba 10 00 00 00 41 03 47 2c 41 03 47 38 41 03 47 20 "
                         "48 8b 4c 24 30 41 89 87 34 01 00 00 4c 89 7c 24 20 e8 ?? ?? ?? ?? 45 85 e4 74 0e"};
sigscan::Entry* const g_ownEntries[] = {&g_first, &g_second};
constexpr sigscan::CacheRow Cache93847[] = {{&g_first, 0x44eb35}, {&g_second, 0x44ec71}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 2}};
const own_sigs::Register g_register {"absorborder", g_ownEntries, g_ownEntries, Caches};

}  // namespace

void InstallAbsorbOrder(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace absorb_order;
	if (!context->PatchBytes(g_second.rva, SecondExpected, sizeof(SecondExpected), SecondPatched, sizeof(SecondPatched))) {
		std::snprintf(report, size, "FAILED: bytes differ at the damage sum, the shields absorb before resists");
		return;
	}
	if (!context->PatchBytes(g_first.rva, FirstExpected, sizeof(FirstExpected), FirstPatched, sizeof(FirstPatched))) {
		const bool undone = context->PatchBytes(g_second.rva, SecondPatched, sizeof(SecondPatched), SecondExpected, sizeof(SecondExpected));
		std::snprintf(report, size, "FAILED: bytes differ at the first event, %s",
		              undone ? "the shields absorb before resists" : "and the second patch could not be undone: the shields absorb twice");
		return;
	}
	std::snprintf(report, size, "on: Energy Shield, Bone Armor and Cyclone Armor absorb after resists (0x%llx, 0x%llx)",
	              static_cast<unsigned long long>(g_first.rva), static_cast<unsigned long long>(g_second.rva));
}
