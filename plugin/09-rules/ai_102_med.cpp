// ai102med: Ancient (Madawc) thinks as 1.09d (#266, parent #107). Each row re-read in Ghidra (1.09d D2Game against D2R build
// 93847); see docs/differences.md, block "Monster AI: ai102med".
//
//  - Ancient / Madawc (0x5c64a1): before the second shout skill D2R tests the target's state (call 0x3351b0, `jnz` out);
//    1.09d has no such test. The `jnz` becomes two NOPs.
//  - PutridDefiler, BaalThrone, Nihlathak: kept as D2R on purpose, no code here. Duriel: data only (merge/ai-slot-map.tsv for
//    the attack odds, patches/266-duriel-aura.json for the aura).
//
// Test word in 09-rules-off.txt: ai102trace logs (sampled) the Ancient think (0x5c5f60), which the patch sits in: a line shows
// the function ran for that monster, not that the patched branch was taken.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t AncientGate = 0x5c64a1;  // jnz +0x7c after call 0x3351b0 (target state)
constexpr uint8_t AncientGateBytes[] = {0x75, 0x7c};
constexpr uint8_t Nops[] = {0x90, 0x90};

// Trace-only hook. mov [rsp+8],rbx / mov [rsp+0x10],rsi / push rdi / sub rsp,0x20
constexpr uint64_t AncientThink = 0x5c5f60;
constexpr uint8_t AncientEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20};

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;

ThinkFn g_ancient = nullptr;
std::atomic<uint32_t> g_calls;

void HookedAncient(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_ancient == nullptr) {
		return;
	}
	if (plog::Sample(g_calls)) {
		plog::Info("ai102med: Ancient think, class %d", At<int32_t>(unit, d2r::rva::UnitClassId));
	}
	g_ancient(game, unit, tick);
}

}  // namespace

void InstallAi102Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const bool trace = off_switch::Off("ai102trace");
	const bool ancient = context->PatchBytes(AncientGate, AncientGateBytes, sizeof(AncientGateBytes), Nops, sizeof(Nops));
	if (trace && !context->InstallInlineHook(AncientThink, AncientEntry, sizeof(AncientEntry), HookedAncient, &g_ancient)) {
		g_ancient = nullptr;
	}
	std::snprintf(report, size, "%s: Ancient %s (0x%llx); PutridDefiler, BaalThrone, Nihlathak kept as D2R, Duriel by data%s",
	              ancient ? "on" : "FAILED", ancient ? "no target-state test" : "(D2R)",
	              static_cast<unsigned long long>(AncientGate), trace ? ", tracing" : "");
}
