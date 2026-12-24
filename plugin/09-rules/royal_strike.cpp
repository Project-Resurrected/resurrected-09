// royalstrike: each of Royal Strike's 4 two-charge lightning bolts jumps to up to 6 more targets, as in 1.09d (#354).
//
// 1.09d's release (0x6fcd8af0) sets the count of every bolt (missile 0x238) to the skill's Param2 + 1 = 7. The hit function it
// shares with Chain Lightning (0x6fc541e0) jumps while the count is above 1, to the next unit id within Param1 (8), and gives the
// new missile the count less 1. D2R's pSrvHitFunc 12 (0x45d5e0) does the same with the skill's aurarangecalc (Param1);
// patches/354-royal-strike.json puts it on the bolt. But D2R's release (srvprgfunc 143, 0x56e240 -> 0x5731b0) sets no count, so
// a new bolt has the 0 of its zeroed missile data (0x3bac44) and would not jump. A jump's missile has at least 1, so 0 marks a
// bolt from the release: the part gives it 1.09d's count when it hits.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace royal_strike {

// The count a bolt hits with: its own, or 1.09d's Param2 + 1 for one the release just made
auto Count(int32_t count, int32_t param2) noexcept -> int32_t {
	return count == 0 ? param2 + 1 : count;
}

}  // namespace royal_strike

namespace {

using d2r::Game;
using d2r::Unit;

constexpr int32_t SkillRoyalStrike = 280, MissileBolt = 568;  // 1.09d's ids 0x118 and 0x238, D2R's too

sigscan::Entry g_hit {"ChainLightningHit", "royalstrike", sigscan::Kind::Code, 0, 0,
                      "40 55 56 57 41 55 48 8d 6c 24 c8 48 81 ec 38 01 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4 48 89 45 10 "
                      "48 8b fa 4c 89 44 24 60 49 8b f0"};
sigscan::Entry* const g_ownEntries[] = {&g_hit};
constexpr sigscan::CacheRow Cache93847[] = {{&g_hit, 0x45d5e0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 1}};
sigscan::Entry* const g_uses[] = {&g_hit, &d2r::sig::GetSkillRecord, &d2r::sig::MissileBounces, &d2r::sig::SetMissileBounces,
                                  &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"royalstrike", g_uses, g_ownEntries, Caches};

// push rbp / rsi / rdi / r13 / lea rbp, [rsp-0x38] / sub rsp, 0x138
constexpr uint8_t HitEntry[] = {0x40, 0x55, 0x56, 0x57, 0x41, 0x55, 0x48, 0x8d, 0x6c, 0x24, 0xc8, 0x48, 0x81, 0xec, 0x38, 0x01, 0x00, 0x00};

using HitFn = int32_t (*)(Game* game, Unit* missile, Unit* target) noexcept;
using BouncesFn = int32_t (*)(Unit* missile) noexcept;
using SetBouncesFn = void (*)(Unit* missile, int32_t count) noexcept;
using SkillRecordFn = const uint8_t* (*)(uint32_t dataFlag, int32_t skillId) noexcept;

HitFn g_hitOrig = nullptr;

auto Hit(Game* game, Unit* missile, Unit* target) noexcept -> int32_t {
	if (game != nullptr && missile != nullptr && d2r::At<int32_t>(missile, d2r::rva::UnitClassId) == MissileBolt) {
		const uint8_t* skill = d2r::Engine<SkillRecordFn>(d2r::sig::GetSkillRecord)(d2r::DataFlag(game), SkillRoyalStrike);
		if (skill != nullptr) {
			const int32_t count = d2r::Engine<BouncesFn>(d2r::sig::MissileBounces)(missile);
			d2r::Engine<SetBouncesFn>(d2r::sig::SetMissileBounces)(
			    missile, royal_strike::Count(count, d2r::At<int32_t>(skill, d2r::rva::SkParam2)));
		}
	}
	return g_hitOrig(game, missile, target);
}

}  // namespace

void InstallRoyalStrike(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const bool on = context->InstallInlineHook(g_hit.rva, HitEntry, sizeof(HitEntry), reinterpret_cast<void*>(Hit),
	                                           reinterpret_cast<void**>(&g_hitOrig));
	std::snprintf(report, size, on ? "on: Royal Strike's lightning jumps as 1.09d (0x%llx)" : "FAILED: bytes differ at 0x%llx, no jumps",
	              static_cast<unsigned long long>(g_hit.rva));
}
