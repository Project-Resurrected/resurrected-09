// nexthit: a monster just hit by a NextHit missile is safe from every NextHit missile until its delay ends, as in 1.09d (#354).
//
// 1.09d (D2Game 0x6fc59230): a missile with missiles.NextHit passes through a target that has the state justhit (86). When it meets
// one without it, hit or miss, it gives it that state for NextDelay frames. One state per target: it does not ask which skill or who
// cast it. A missile without NextHit neither reads nor sets it.
//
// D2R keeps a list of (cast id, target, end frame) in the game (+0x1aa80) instead, so every cast has its own delay and two casts of
// Twister hit twice as often. It asks for the missile's cast id (0x34b6c0) before the lookup (0x4639a0) and before the insert (0x4646f0),
// both only for a NextHit missile. The part answers 0 at those two calls: no cast has id 0 (the counter starts over at 1), so the
// missiles of all casts share one entry per target, and the list's other users keep their own ids: the melee and skill hits of
// Skills.cpp (0x439c10, 0x43a740), server hit function 34 (0x460180) and a Warlock skill (0x5210f0). The target search (0x467aa0) looks a cast id up that is no
// longer there, so it skips nobody: 1.09d's search does not ask either. Tornado's own damage around it every 15 frames, from the cast
// on, is no missile hit and ignores the delay in both games (1.09d 0x6fc58110, D2R 0x466ea0).
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace next_hit {

constexpr size_t CallSize = 5;
extern const uint8_t SharedId[CallSize];
const uint8_t SharedId[CallSize] = {0x31, 0xc0, 0x0f, 0x1f, 0x00};  // xor eax,eax / nop

}  // namespace next_hit

namespace {

// Each from `mov rcx,r14 / mov ebx,eax`: the missile, the target's id
sigscan::Entry g_lookup {"NextHitLookupCastId", "nexthit", sigscan::Kind::Code, 5, 0,
                         "49 8b ce 8b d8 e8 ?? ?? ?? ?? 49 8d 8c 24 80 aa 01 00 89 74 24 20 44 8b cf 44 8b c3 8b d0 e8"};
sigscan::Entry g_insert {"NextHitInsertCastId", "nexthit", sigscan::Kind::Code, 5, 0,
                         "49 8b ce 8b d8 e8 ?? ?? ?? ?? 8b 94 24 90 00 00 00 49 8d 8f 80 aa 01 00 89 54 24 40"};
// (unit) -> its cast id, -1 without a unit
sigscan::Entry g_castId {"UnitCastId", "nexthit", sigscan::Kind::Code, 0, 0, "b8 ff ff ff ff 48 85 c9 74 06 8b 81 2c 01 00 00 c3"};
sigscan::Entry* const g_own[] = {&g_lookup, &g_insert, &g_castId};
constexpr sigscan::CacheRow Cache93847[] = {{&g_lookup, 0x463a7d}, {&g_insert, 0x464809}, {&g_castId, 0x34b6c0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 3}};
const own_sigs::Register g_register {"nexthit", g_own, g_own, Caches};

}  // namespace

void InstallNextHit(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	for (const sigscan::Entry* site : {&g_lookup, &g_insert}) {
		uint8_t call[next_hit::CallSize] = {0xe8};
		const auto toCastId = static_cast<int32_t>(g_castId.rva - (site->rva + sizeof(call)));
		std::memcpy(call + 1, &toCastId, sizeof(toCastId));
		if (!context->PatchBytes(site->rva, call, sizeof(call), next_hit::SharedId, sizeof(call))) {
			std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, the next-hit delay is not shared by all casts",
			              static_cast<unsigned long long>(site->rva));
			return;
		}
	}
	std::snprintf(report, size, "on: one next-hit delay per target for all casts, as 1.09d (0x%llx, 0x%llx)",
	              static_cast<unsigned long long>(g_lookup.rva), static_cast<unsigned long long>(g_insert.rva));
}
