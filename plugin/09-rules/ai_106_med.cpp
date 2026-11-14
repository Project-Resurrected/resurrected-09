// ai106med: GoodNpcRanged think as 1.09d (#269, parent #106). Research: docs/research/monster-ai-functions.md row 60, re-read in
// Ghidra for this part (1.09d D2Game 0x99d40, D2R 0x5be000).
//
// GoodNpcRanged (the Rogue Scout hireling, class 270): with a target in reach 1.09d's roll below 30 is a plain attack (mode 4
// at the target) and nothing else; its class 0x10f special case is dead (the Scout is 0x10e). D2R puts a gate in front of the
// plain attack: when the bit 9 of the unit's flags (+0x124, read by 0x34fba0) is set it casts the monstats skill (aip2) or
// attacks in mode aip3 instead, and the Scout's aip2 and aip3 are 0, which makes that an attack in mode 0. The `je` at
// 0x5be0e8 (after `call 0x34fba0 / test eax,eax`) becomes `jmp`: the plain mode 4 attack always, as 1.09d.
//
// BladeCreeper (Blade Sentinel's creeper): 1.09d's think spawns the blade creeper missile (392) once. D2R's think (0x5c7900)
// does that through the record's Skill1 (blank in the merged row, so D2R removes the creeper at once: patches/269-blade-creeper.json
// sets it to Blade Sentinel) and only while skill +0x68 is below a global count (0x300a90()+0x1128); the `jge` at 0x5c7a01 that
// skips the spawn becomes a nop, so the one spawn happens as in 1.09d.
//
// Not ported here (see docs/differences.md): AssassinSentry and DeathSentry keep D2R's state 0xc clearing and owner-gone
// removal (owner decision, #253); Raven is not ported, its row names the blocker.
//
// Test word in 09-rules-off.txt: ai106trace logs every GoodNpcRanged think (gate bit, aip2, aip3, the mode 1.09d takes) and
// every BladeCreeper think (Skill1 id, spawn flag).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>

namespace ai106med {

constexpr int32_t PlainAttackMode = 4;

// The attack mode of the plain-attack roll in D2R, from the gate bit and the record's aip2 and aip3.
auto RangedModeD2r(bool gate, int32_t aip2, int32_t aip3) noexcept -> int32_t {
	return gate && aip2 <= 0 ? aip3 : PlainAttackMode;  // gate with aip2 > 0 casts the skill instead (no mode)
}
// 1.09d: always the plain attack.
auto RangedMode109d() noexcept -> int32_t {
	return PlainAttackMode;
}
// Does D2R's gate leave the plain attack? (what the patch removes)
auto GateDiverts(bool gate) noexcept -> bool {
	return gate;
}

// BladeCreeper: the creeper spawns its missile once (1.09d 0x9d620: a flag at aidata+0x1c, set after the one spawn), whatever
// the number of other creepers. D2R (0x5c7900) also needs `0 <= skill +0x68 < the global count at 0x300a90()+0x1128`.
auto CreeperSpawns109d(bool spawned) noexcept -> bool {
	return !spawned;
}
auto CreeperSpawnsD2r(bool spawned, int32_t skill68, int32_t global) noexcept -> bool {
	return !spawned && skill68 >= 0 && skill68 < global;
}

}  // namespace ai106med

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t RangedThink = 0x5be000;
// push rbx (REX 0x40) / push rbp / push rsi / push rdi / sub rsp,0x48
constexpr uint8_t RangedEntry[] = {0x40, 0x53, 0x55, 0x56, 0x57, 0x48, 0x83, 0xec, 0x48};
constexpr uint64_t GateJump = 0x5be0e8;  // je 0x5be14d (plain attack) after call 0x34fba0 / test eax,eax
constexpr uint8_t GateJumpBytes[] = {0x74, 0x63};
constexpr uint8_t GateJumpAlways[] = {0xeb, 0x63};

constexpr uint64_t CreeperThink = 0x5c7900;
// push rbx (REX 0x40) / push rbp / push rdi / push r13 / push r14 / push r15 / sub rsp,0x48
constexpr uint8_t CreeperEntry[] = {0x40, 0x53, 0x55, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x48};
constexpr uint64_t CreeperGate = 0x5c7a01;  // jge 0x5c7b54 after cmp eax,esi (skill +0x68 against the global count)
constexpr uint8_t CreeperGateBytes[] = {0x0f, 0x8d, 0x4d, 0x01, 0x00, 0x00};
constexpr uint8_t CreeperGateNop[] = {0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00};
constexpr int CreeperSpawned = 0x4c;  // aidata: set to 1 after the spawn
constexpr int MonStatsSkill1 = 0x1c4;

constexpr int UnitFlags = 0x124;
constexpr int Aip2 = 0x96, Aip3 = 0x9c;

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;

ThinkFn g_ranged = nullptr;
bool g_trace = false;
std::atomic<uint32_t> g_calls;

auto Param(const uint8_t* tick, int base) noexcept -> int32_t {
	const auto* record = At<const uint8_t*>(tick, d2r::rva::AiTickMonStats);
	return At<int16_t>(record, base + 2 * At<uint8_t>(tick, d2r::rva::AiTickDifficulty));
}

void HookedRanged(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_trace || plog::Sample(g_calls)) {
		const bool gate = (At<uint32_t>(unit, UnitFlags) >> 9 & 1) != 0;
		const int32_t aip2 = Param(tick, Aip2);
		const int32_t aip3 = Param(tick, Aip3);
		plog::Info("ai106med: GoodNpcRanged class %d: gate bit %d aip2 %d aip3 %d, D2R mode %d, 1.09d mode %d%s",
		           At<int32_t>(unit, d2r::rva::UnitClassId), gate ? 1 : 0, aip2, aip3, ai106med::RangedModeD2r(gate, aip2, aip3),
		           ai106med::RangedMode109d(), ai106med::GateDiverts(gate) ? " (gate removed)" : "");
	}
	g_ranged(game, unit, tick);
}

ThinkFn g_creeper = nullptr;
std::atomic<uint32_t> g_creeperCalls;

void HookedCreeper(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_trace || plog::Sample(g_creeperCalls)) {
		const bool spawned = At<int32_t>(At<uint8_t*>(tick, 0), CreeperSpawned) != 0;
		const auto* record = At<const uint8_t*>(tick, d2r::rva::AiTickMonStats);
		plog::Info("ai106med: BladeCreeper class %d: Skill1 id %d, spawned %d, 1.09d spawns %d", At<int32_t>(unit, d2r::rva::UnitClassId),
		           At<int16_t>(record, MonStatsSkill1), spawned ? 1 : 0, ai106med::CreeperSpawns109d(spawned) ? 1 : 0);
	}
	g_creeper(game, unit, tick);
}

}  // namespace

void InstallAi106Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai106trace");
	const bool gate = context->PatchBytes(GateJump, GateJumpBytes, sizeof(GateJumpBytes), GateJumpAlways, sizeof(GateJumpAlways));
	const bool hook = context->InstallInlineHook(RangedThink, RangedEntry, sizeof(RangedEntry), HookedRanged, &g_ranged);
	if (!hook) {
		g_ranged = nullptr;
	}
	const bool creeperGate = context->PatchBytes(CreeperGate, CreeperGateBytes, sizeof(CreeperGateBytes), CreeperGateNop, sizeof(CreeperGateNop));
	const bool creeperHook = context->InstallInlineHook(CreeperThink, CreeperEntry, sizeof(CreeperEntry), HookedCreeper, &g_creeper);
	if (!creeperHook) {
		g_creeper = nullptr;
	}
	std::snprintf(report, size,
	              "%s: GoodNpcRanged %s%s; BladeCreeper %s%s; AssassinSentry and DeathSentry D2R (#253), Raven not ported (0x%llx)%s",
	              gate && creeperGate ? "on" : "PARTLY", gate ? "plain attack as 1.09d" : "FAILED (D2R's gate)",
	              hook ? "" : " (no trace)", creeperGate ? "spawns once, no count gate" : "FAILED (D2R's count gate)",
	              creeperHook ? "" : " (no trace)", static_cast<unsigned long long>(GateJump), g_trace ? ", tracing" : "");
}
