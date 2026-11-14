// ai107med: ReanimatedHorde and SiegeBeast think as 1.09d (#272, parent #107). Research: docs/research/monster-ai-functions.md rows
// 114 and 115, re-read in Ghidra for this part (1.09d D2Game 0xa1490 and 0xa0900, D2R 0x5c2f50 and 0x5c31a0). SiegeTower, Overseer,
// Succubus and SuccubusWitch are not ported (docs/differences.md, block ai107med).
//
// Both thinks take (game, unit, tick) and read their numbers from the tick block (+0x10 target, +0x20 distance, +0x24 target in
// melee range, +0x28 the monster's AI record) and from the record's aip shorts (aip1 +0x90 ... each + 2 * difficulty). Most of
// the port is data (merge/ai-slot-map.tsv, patches/272-siege-beast-modes.json); the two byte patches are the parts data cannot say.
//
//  - ReanimatedHorde (0x5c2f50): 1.09d casts Charge when 2 < dist < 10 (and roll < P4); D2R when 5 < dist < aip3 (aip3 = 10 by
//    data). The lower bound is the immediate of `cmp r13d, 5` at 0x5c3052: 5 becomes 2.
//  - SiegeBeast (0x5c31a0): in melee range after a missed attack roll 1.09d goes on to the stomp roll, the sight check and the
//    step towards the target; D2R idles aip4. The idle (`movsx r8d, aip4 / call idle`, 14 bytes at 0x5c3348) becomes
//    `xor ebx, ebx / jmp 0x5c33f8` (the not-in-melee tail, which expects ebx = 0) and nops.
//
// The hooks only log (test word ai107trace in 09-rules-off.txt logs every call) and run D2R's think.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>

namespace ai107med {

// ReanimatedHorde: is the target in the Charge window? 1.09d: 2 < dist < 10. D2R: lower < dist < aip3.
auto ChargeWindow(int32_t dist, int32_t lower, int32_t upper) noexcept -> bool {
	return dist > lower && dist < upper;
}
constexpr int32_t ChargeLower109d = 2, ChargeLowerD2r = 5, ChargeUpper109d = 10;

// SiegeBeast: what follows a missed melee attack roll. 1.09d goes on (stomp, sight, step); D2R idles aip4.
enum class MeleeMiss { Idle, GoOn };
auto BeastMeleeMiss(bool patched) noexcept -> MeleeMiss {
	return patched ? MeleeMiss::GoOn : MeleeMiss::Idle;
}

}  // namespace ai107med

namespace {

using d2r::At;
using d2r::Unit;
using d2r::Game;

constexpr uint64_t HordeThink = 0x5c2f50;
constexpr uint64_t BeastThink = 0x5c31a0;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi / push rdi,r12,r13,r14,r15 / sub rsp,0x40
constexpr uint8_t HordeEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24,
                                  0x18, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40};
// mov [rsp+0x20],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / sub rsp,0xd0
constexpr uint8_t BeastEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
                                  0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xd0, 0x00, 0x00, 0x00};

constexpr uint64_t HordeLower = 0x5c3055;  // the 5 of `cmp r13d, 5`
constexpr uint8_t HordeLowerD2r[] = {0x05};
constexpr uint8_t HordeLower109d[] = {0x02};

constexpr uint64_t BeastMiss = 0x5c3348;
constexpr uint8_t BeastMissD2r[] = {0x46, 0x0f, 0xbf, 0x84, 0x6e, 0xa2, 0x00, 0x00, 0x00, 0xe8, 0xba, 0x39, 0xee, 0xff};
constexpr uint8_t BeastMissGoOn[] = {0x31, 0xdb, 0xe9, 0xa9, 0x00, 0x00, 0x00, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;

ThinkFn g_horde = nullptr;
ThinkFn g_beast = nullptr;
bool g_trace = false;
std::atomic<uint32_t> g_calls[2];

void Trace(int which, Unit* unit, const uint8_t* tick) noexcept {
	static const char* const Names[] = {"ReanimatedHorde", "SiegeBeast"};
	if (g_trace || plog::Sample(g_calls[which])) {
		const int32_t dist = At<int32_t>(tick, d2r::rva::AiTickDistance);
		const bool melee = At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0;
		plog::Info("ai107med: %s class %d: %s, dist %d%s", Names[which], At<int32_t>(unit, d2r::rva::UnitClassId),
		           melee ? "in melee range" : "not in melee range", dist,
		           which == 0 && ai107med::ChargeWindow(dist, ai107med::ChargeLower109d, ai107med::ChargeUpper109d)
		               ? " (charge window)" : "");
	}
}

void HookedHorde(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_horde != nullptr) {
		Trace(0, unit, tick);
		g_horde(game, unit, tick);
	}
}

void HookedBeast(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_beast != nullptr) {
		Trace(1, unit, tick);
		g_beast(game, unit, tick);
	}
}

}  // namespace

void InstallAi107Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai107trace");
	const bool lower = context->PatchBytes(HordeLower, HordeLowerD2r, sizeof(HordeLowerD2r), HordeLower109d, sizeof(HordeLower109d));
	const bool miss = context->PatchBytes(BeastMiss, BeastMissD2r, sizeof(BeastMissD2r), BeastMissGoOn, sizeof(BeastMissGoOn));
	const bool horde = context->InstallInlineHook(HordeThink, HordeEntry, sizeof(HordeEntry), HookedHorde, &g_horde);
	const bool beast = context->InstallInlineHook(BeastThink, BeastEntry, sizeof(BeastEntry), HookedBeast, &g_beast);
	if (!horde) {
		g_horde = nullptr;
	}
	if (!beast) {
		g_beast = nullptr;
	}
	std::snprintf(report, size,
	              "%s: ReanimatedHorde charge window %s, SiegeBeast melee miss %s, trace hooks %s/%s; SiegeTower, Overseer, Succubus, "
	              "SuccubusWitch not ported (0x%llx, 0x%llx)%s",
	              lower && miss ? "on" : "PARTLY", lower ? "2 < dist" : "FAILED (D2R's 5)", miss ? "goes on to the stomp roll" : "FAILED (D2R idles)",
	              horde ? "on" : "FAILED", beast ? "on" : "FAILED", static_cast<unsigned long long>(HordeLower),
	              static_cast<unsigned long long>(BeastMiss), g_trace ? ", tracing" : "");
}
