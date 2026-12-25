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
// and the PvP and mercenary damage factors stay before both calls.
//
// Item absorb now runs before Energy Shield, so its heal (block +0x130, added at 0x450765 and 0x45078e) comes from the damage
// before the shield. 1.09d's shield lowers that heal by the share it takes (0x6fcf10cb-0x6fcf1100); D2R's (0x552060) does not, so
// a hook on it does. 1.09d's Bone Armor and Cyclone Armor leave the heal alone. The hook goes in last: it cannot be taken out.
//
// The other listeners are Warlock skills, which nobody can
// use here: Psychic Ward and Health Link (11), Blood Oath (16).
#include <D2RLPlugin/api.h>

#include "d2r.h"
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

// What is left of item absorb's heal after the shield took a hit's damage from `before` to `after`: 1.09d's two divisions, cut off.
auto HealLeft(int32_t heal, int64_t before, int64_t after) noexcept -> int32_t {
	if (heal == 0 || before <= 0 || after >= before) {
		return heal;
	}
	return static_cast<int32_t>(heal * (after * 100 / before) / 100);
}

}  // namespace absorb_order

namespace {

constexpr int Heal = 0x130;
// mov [rsp+0x10],rbx / push rbp, rsi, rdi, r12-r15: whole instructions, none position dependent
constexpr uint8_t ShieldEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57};

// An aura event function: D2RCore's dispatcher passes nine arguments
using EventFn = int32_t (*)(void* game, int32_t event, void* unit, void* attacker, uint8_t* damage, uint64_t skill, uint64_t level,
                            uint64_t a8, void* a9) noexcept;
EventFn g_shield = nullptr;

// The damage the shield takes from: physical, fire, lightning, magic, cold. Poison and a monster's life steal are in 1.09d's total
// too; leaving them out moves the share only when the mana runs out on that hit.
auto Damage(uint8_t* block) noexcept -> int64_t {
	int64_t sum = 0;
	for (const int field : {0x18, 0x20, 0x2c, 0x30, 0x34}) {
		sum += d2r::At<int32_t>(block, field);
	}
	return sum;
}

auto Shield(void* game, int32_t event, void* unit, void* attacker, uint8_t* damage, uint64_t skill, uint64_t level, uint64_t a8,
            void* a9) noexcept -> int32_t {
	const int64_t before = damage != nullptr ? Damage(damage) : 0;
	const int32_t result = g_shield(game, event, unit, attacker, damage, skill, level, a8, a9);
	if (damage != nullptr) {
		auto& heal = *reinterpret_cast<int32_t*>(damage + Heal);
		heal = absorb_order::HealLeft(heal, before, Damage(damage));
	}
	return result;
}

sigscan::Entry g_first {"AbsorbDamageEvent", "absorborder", sigscan::Kind::Code, 16, 0,
                        "48 8b 4c 24 30 4d 8b cd 4c 8b c6 4c 89 7c 24 20 ba 0b 00 00 00 e8 ?? ?? ?? ?? 49 8d 9f 1c 01 00 00"};
sigscan::Entry g_second {"DamageSumAndEvent", "absorborder", sigscan::Kind::Code, 0, 0,
                         "41 8b 47 30 4d 8b cd 41 03 47 34 4c 8b c6 41 03 47 18 ba 10 00 00 00 41 03 47 2c 41 03 47 38 41 03 47 20 "
                         "48 8b 4c 24 30 41 89 87 34 01 00 00 4c 89 7c 24 20 e8 ?? ?? ?? ?? 45 85 e4 74 0e"};
sigscan::Entry g_shieldEvent {"EnergyShieldEvent", "absorborder", sigscan::Kind::Code, 0, 0,
                              "48 89 5c 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8d 6c 24 f9 48 81 ec f0 00 00 00 48 8b 05 ?? ?? ?? ?? "
                              "48 33 c4 48 89 45 f7 48 8b 55 67 4d 8b e0 4c 89 4c 24 50 48 8b f9 48 89 4c 24 40"};
sigscan::Entry* const g_ownEntries[] = {&g_first, &g_second, &g_shieldEvent};
constexpr sigscan::CacheRow Cache93847[] = {{&g_first, 0x44eb35}, {&g_second, 0x44ec71}, {&g_shieldEvent, 0x552060}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 3}};
const own_sigs::Register g_register {"absorborder", g_ownEntries, g_ownEntries, Caches};

}  // namespace

void InstallAbsorbOrder(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace absorb_order;
	const bool second = context->PatchBytes(g_second.rva, SecondExpected, sizeof(SecondExpected), SecondPatched, sizeof(SecondPatched));
	const bool first = second && context->PatchBytes(g_first.rva, FirstExpected, sizeof(FirstExpected), FirstPatched, sizeof(FirstPatched));
	if (!first || !context->InstallInlineHook(g_shieldEvent.rva, ShieldEntry, sizeof(ShieldEntry), Shield, &g_shield)) {
		const bool undone =
			(!first || context->PatchBytes(g_first.rva, FirstPatched, sizeof(FirstPatched), FirstExpected, sizeof(FirstExpected))) &
			(!second || context->PatchBytes(g_second.rva, SecondPatched, sizeof(SecondPatched), SecondExpected, sizeof(SecondExpected)));
		std::snprintf(report, size, "FAILED: bytes differ at %s, %s",
		              !second ? "the damage sum" : !first ? "the first event" : "Energy Shield's event function",
		              undone ? "the shields absorb before resists" : "and a patch could not be undone: the shields absorb wrongly");
		return;
	}
	std::snprintf(report, size, "on: Energy Shield, Bone Armor and Cyclone Armor absorb after resists (0x%llx, 0x%llx)",
	              static_cast<unsigned long long>(g_first.rva), static_cast<unsigned long long>(g_second.rva));
}
