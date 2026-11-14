// ai107med: ReanimatedHorde, SiegeBeast and SiegeTower think as 1.09d (#272, parent #107). Research:
// docs/research/monster-ai-functions.md rows 113-115, re-read in Ghidra for this part (1.09d D2Game 0xa0b90, 0xa1490 and 0xa0900,
// D2R 0x5c34c0, 0x5c2f50 and 0x5c31a0). Overseer (#300), Succubus and SuccubusWitch (#301) are not ported.
//
// The thinks take (game, unit, tick) and read their numbers from the tick block (+0x10 target, +0x20 distance, +0x24 target in
// melee range, +0x28 the monster's AI record) and from the record's aip shorts (aip1 +0x90 ... each + 2 * difficulty). Most of
// the port is data (merge/ai-slot-map.tsv, patches/272-siege-beast-modes.json); three byte patches are the parts data cannot say.
//
//  - ReanimatedHorde (0x5c2f50): 1.09d casts Charge when 2 < dist < 10 (and roll < P4); D2R when 5 < dist < aip3 (aip3 = 10 by
//    data). The lower bound is the immediate of `cmp r13d, 5` at 0x5c3052: 5 becomes 2.
//  - SiegeBeast (0x5c31a0): 1.09d, after a missed melee attack roll, takes the out-of-melee steps: the stomp when
//    rand < P3 and the target is in the skill's range, else (sight clear and rand < P2) speed 100, then the step towards the
//    target. D2R idles aip4 after the miss. The idle (`movsx r8d, aip4 / call idle`, 14 bytes at 0x5c3348) becomes
//    `movsx eax, [rsi+0x1c4]` (the Skill1 id) / `jmp 0x5c335b` (`xor ebx, ebx`, which then tests that id and runs the
//    out-of-melee stomp block) and nops. D2R's own in-melee stomp roll (aip3, before the attack roll, no range check) is
//    turned off by data (aip3 = 0), as 1.09d has none before the attack roll.
//  - SiegeTower (0x5c34c0): 1.09d takes partners within 25 (0x19); D2R's search radius is the squared immediate 0x190 (20) at
//    0x5c3517, which becomes 0x271 (625 = 25 squared). 1.09d's gate (no search while the tick distance to the target is 0x14
//    or more) is not patched.
//
// The hooks run D2R's think and log it. After it returns they log a cast: the unit's mode changed to an attack or skill mode,
// with the current skill id. Test word in 09-rules-off.txt: ai107trace logs every think.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai107med {

// ReanimatedHorde: is the target in the Charge window? 1.09d: 2 < dist < 10. D2R: lower < dist < aip3.
auto ChargeWindow(int32_t dist, int32_t lower, int32_t upper) noexcept -> bool {
	return dist > lower && dist < upper;
}
constexpr int32_t ChargeLower109d = 2, ChargeLowerD2r = 5, ChargeUpper109d = 10;

// The byte patches: 0 ReanimatedHorde's Charge lower bound, 1 SiegeBeast's missed melee roll, 2 SiegeTower's search radius.
constexpr int PatchCount = 3;
namespace {
constexpr uint64_t PatchRvas[PatchCount] = {0x5c3055, 0x5c3348, 0x5c351b};
constexpr size_t PatchSizes[PatchCount] = {1, 14, 4};
// the 5 of `cmp r13d, 5`
constexpr uint8_t HordeD2r[] = {0x05}, HordePatched[] = {0x02};
// movsx r8d,[rsi+r13*2+0xa2] / call idle  ->  movsx eax,[rsi+0x1c4] / jmp 0x5c335b / 5 nops
constexpr uint8_t BeastD2r[] = {0x46, 0x0f, 0xbf, 0x84, 0x6e, 0xa2, 0x00, 0x00, 0x00, 0xe8, 0xba, 0x39, 0xee, 0xff};
constexpr uint8_t BeastPatched[] = {0x0f, 0xbf, 0x86, 0xc4, 0x01, 0x00, 0x00, 0xeb, 0x0a, 0x90, 0x90, 0x90, 0x90, 0x90};
// the imm32 of `mov dword [rsp+0x50], 0x190`  ->  0x271
constexpr uint8_t TowerD2r[] = {0x90, 0x01, 0x00, 0x00}, TowerPatched[] = {0x71, 0x02, 0x00, 0x00};
constexpr const uint8_t* PatchOriginal[PatchCount] = {HordeD2r, BeastD2r, TowerD2r};
constexpr const uint8_t* PatchNew[PatchCount] = {HordePatched, BeastPatched, TowerPatched};
}  // namespace

auto PatchRva(int which) noexcept -> uint64_t { return PatchRvas[which]; }
auto PatchSize(int which) noexcept -> size_t { return PatchSizes[which]; }
auto PatchOriginalBytes(int which) noexcept -> const uint8_t* { return PatchOriginal[which]; }
auto PatchNewBytes(int which) noexcept -> const uint8_t* { return PatchNew[which]; }

// Is `mode` an attack or skill mode (A1 4, A2 5, SC 7, S1-S4 8-11, SQ 14), as opposed to idle, movement, hit, block, dead?
auto IsActionMode(int32_t mode) noexcept -> bool {
	return (mode >= 4 && mode <= 5) || (mode >= 7 && mode <= 11) || mode == 14;
}

}  // namespace ai107med

namespace {

using d2r::At;
using d2r::Unit;
using d2r::Game;

constexpr uint64_t HordeThink = 0x5c2f50;
constexpr uint64_t BeastThink = 0x5c31a0;
constexpr uint64_t TowerThink = 0x5c34c0;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi / push rdi,r12,r13,r14,r15 / sub rsp,0x40
constexpr uint8_t HordeEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24,
                                  0x18, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40};
// mov [rsp+0x20],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / sub rsp,0xd0
constexpr uint8_t BeastEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
                                  0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xd0, 0x00, 0x00, 0x00};
// push rbx,rbp,rsi,rdi,r14 / sub rsp,0xb0
constexpr uint8_t TowerEntry[] = {0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x48, 0x81, 0xec, 0xb0, 0x00, 0x00, 0x00};

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;

ThinkFn g_horde = nullptr;
ThinkFn g_beast = nullptr;
ThinkFn g_tower = nullptr;
bool g_trace = false;
std::atomic<uint32_t> g_calls[3];

// The unit's current skill id, as D2R reads it (0x34ba40 -> 0x33e080): (int16)[[[unit+0x100]+0x18]]; -1 when a link is null.
auto CurrentSkillId(const Unit* unit) noexcept -> int32_t {
	const uint8_t* list = nullptr;
	const uint8_t* skill = nullptr;
	const uint8_t* data = nullptr;
	std::memcpy(&list, reinterpret_cast<const uint8_t*>(unit) + 0x100, sizeof(list));
	if (list == nullptr) {
		return -1;
	}
	std::memcpy(&skill, list + 0x18, sizeof(skill));
	if (skill == nullptr) {
		return -1;
	}
	std::memcpy(&data, skill, sizeof(data));
	if (data == nullptr) {
		return -1;
	}
	int16_t id = 0;
	std::memcpy(&id, data, sizeof(id));
	return id;
}

void Run(int which, ThinkFn think, Game* game, Unit* unit, uint8_t* tick) noexcept {
	static const char* const Names[] = {"ReanimatedHorde", "SiegeBeast", "SiegeTower"};
	const bool log = g_trace || plog::Sample(g_calls[which]);
	const int32_t dist = At<int32_t>(tick, d2r::rva::AiTickDistance);
	const int32_t classId = At<int32_t>(unit, d2r::rva::UnitClassId);
	const int32_t before = At<int32_t>(unit, d2r::rva::UnitMode);
	if (log) {
		plog::Info("ai107med: %s class %d: %s, dist %d%s", Names[which], classId,
		           At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0 ? "in melee range" : "not in melee range", dist,
		           which == 0 && ai107med::ChargeWindow(dist, ai107med::ChargeLower109d, ai107med::ChargeUpper109d)
		               ? " (charge window)" : "");
	}
	think(game, unit, tick);
	const int32_t after = At<int32_t>(unit, d2r::rva::UnitMode);
	if (which != 2 && after != before && ai107med::IsActionMode(after)) {
		plog::Info("ai107med: %s class %d cast skill %d mode %d dist %d", Names[which], classId, CurrentSkillId(unit), after, dist);
	}
}

void HookedHorde(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_horde != nullptr) {
		Run(0, g_horde, game, unit, tick);
	}
}

void HookedBeast(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_beast != nullptr) {
		Run(1, g_beast, game, unit, tick);
	}
}

void HookedTower(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_tower != nullptr) {
		Run(2, g_tower, game, unit, tick);
	}
}

}  // namespace

void InstallAi107Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai107trace");
	bool patched[ai107med::PatchCount];
	for (int i = 0; i < ai107med::PatchCount; ++i) {
		patched[i] = context->PatchBytes(ai107med::PatchRva(i), ai107med::PatchOriginalBytes(i), ai107med::PatchSize(i),
		                                 ai107med::PatchNewBytes(i), ai107med::PatchSize(i));
	}
	const bool horde = context->InstallInlineHook(HordeThink, HordeEntry, sizeof(HordeEntry), HookedHorde, &g_horde);
	const bool beast = context->InstallInlineHook(BeastThink, BeastEntry, sizeof(BeastEntry), HookedBeast, &g_beast);
	const bool tower = context->InstallInlineHook(TowerThink, TowerEntry, sizeof(TowerEntry), HookedTower, &g_tower);
	if (!horde) {
		g_horde = nullptr;
	}
	if (!beast) {
		g_beast = nullptr;
	}
	if (!tower) {
		g_tower = nullptr;
	}
	std::snprintf(report, size,
	              "%s: ReanimatedHorde charge window %s, SiegeBeast missed melee roll %s, SiegeTower partner radius %s, trace hooks "
	              "%s/%s/%s; Overseer, Succubus, SuccubusWitch not ported%s",
	              patched[0] && patched[1] && patched[2] ? "on" : "PARTLY", patched[0] ? "2 < dist" : "FAILED (D2R's 5)",
	              patched[1] ? "takes the out-of-melee stomp roll" : "FAILED (D2R idles)", patched[2] ? "25" : "FAILED (D2R's 20)",
	              horde ? "on" : "FAILED", beast ? "on" : "FAILED", tower ? "on" : "FAILED", g_trace ? ", tracing" : "");
}
