// ai106med: the medium AI group of #269 (parent #106). Research: docs/research/monster-ai-functions.md, re-read in Ghidra and
// capstone for this part.
//
// Nothing here changes a decision. D2R plays these as 1.09d (GoodNpcRanged's gate only applies to hirelings, which use another
// AI; AssassinSentry and DeathSentry keep D2R's owner-gone removal, owner decision #253), except the BladeCreeper, whose data
// fix is patches/269-blade-creeper.json (monstats Skill1 = Blade Sentinel, level 1: the merge blanked the cells and D2R's think,
// 0x5c7900, removes a creeper with no Skill1 at once). Raven is not ported (see docs/differences.md).
//
// Test word in 09-rules-off.txt: ai106trace logs every BladeCreeper think (Skill1 id, spawn flag) so a game check can see the
// creeper live and spawn its missile once, as 1.09d's think (0x9d620) does.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <cstdint>
#include <cstdio>

namespace ai106med {

// 1.09d: the creeper spawns its missile once (a flag at aidata+0x1c). D2R's flag is aidata+0x4c, the same rule.
auto CreeperSpawns(bool spawned) noexcept -> bool {
	return !spawned;
}

}  // namespace ai106med

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t CreeperThink = 0x5c7900;
// push rbx (REX 0x40) / push rbp / push rdi / push r13 / push r14 / push r15 / sub rsp,0x48
constexpr uint8_t CreeperEntry[] = {0x40, 0x53, 0x55, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x48};
constexpr int CreeperSpawned = 0x4c;  // aidata: set to 1 after the spawn
constexpr int MonStatsSkill1 = 0x1c4;

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;

ThinkFn g_creeper = nullptr;
bool g_trace = false;

void HookedCreeper(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_trace) {
		const bool spawned = At<int32_t>(At<uint8_t*>(tick, 0), CreeperSpawned) != 0;
		const auto* record = At<const uint8_t*>(tick, d2r::rva::AiTickMonStats);
		plog::Info("ai106med: BladeCreeper class %d: Skill1 id %d, spawned %d, 1.09d spawns %d", At<int32_t>(unit, d2r::rva::UnitClassId),
		           At<int16_t>(record, MonStatsSkill1), spawned ? 1 : 0, ai106med::CreeperSpawns(spawned) ? 1 : 0);
	}
	g_creeper(game, unit, tick);
}

}  // namespace

void InstallAi106Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai106trace");
	if (!g_trace) {  // the hook is only a trace
		std::snprintf(report, size, "on: BladeCreeper, GoodNpcRanged, AssassinSentry, DeathSentry play as D2R (data fix for the creeper), Raven not ported");
		return;
	}
	const bool hook = context->InstallInlineHook(CreeperThink, CreeperEntry, sizeof(CreeperEntry), HookedCreeper, &g_creeper);
	if (!hook) {
		g_creeper = nullptr;
	}
	std::snprintf(report, size, "%s: BladeCreeper trace; GoodNpcRanged, AssassinSentry, DeathSentry play as D2R, Raven not ported, tracing",
	              hook ? "on" : "PARTLY (no trace)");
}
