// ai102med: Ancient, PutridDefiler, BaalThrone and Duriel think as 1.09d (#266, parent #107). Each row re-read in Ghidra
// (1.09d D2Game against D2R build 93847); see docs/differences.md, block "Monster AI: ai102med".
//
//  - PutridDefiler (0x5cc96b): D2R only looks for a target while a player-state test (call 0x34c260) passes; 1.09d always
//    looks. The `jnz` over the search becomes two NOPs.
//  - Ancient / Madawc (0x5c64a1): before the second shout skill D2R tests the target's state (call 0x3351b0, `jnz` out);
//    1.09d has no such test. The `jnz` becomes two NOPs.
//  - BaalThrone (0x5c7070): 1.09d, when its step counter goes from 4 to 5, also sends the 0x22f notification (call 0x539330,
//    (unit, id)); D2R's step 4 omits it, so the throne wave never ends. A hook on the think compares the counter
//    (AI control +0x44) before and after and sends it.
//  - Duriel: data only (merge/ai-slot-map.tsv for the attack odds, patches/266-duriel-aura.json for the aura), no code here.
//
// Test word in 09-rules-off.txt: ai102trace logs every BaalThrone call that sends the notification, and (sampled) the thinks
// of PutridDefiler (0x5cc900) and Ancient (0x5c5f60), whose patches above sit inside those functions: a line is the proof the
// patched function ran for that monster.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>

namespace ai102med {

constexpr int32_t ThroneStepBeforeNotify = 4;
constexpr int32_t ThroneStepAfterNotify = 5;
constexpr uint32_t ThroneNotify = 0x22f;

// BaalThrone: 1.09d sends the notification on the step 4 -> 5 transition (step 4 is the only one that increments to 5).
auto ThroneNotifies(int32_t before, int32_t after) noexcept -> bool {
	return before == ThroneStepBeforeNotify && after == ThroneStepAfterNotify;
}

}  // namespace ai102med

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t PutridGate = 0x5cc96b;  // jnz +0x7b over the target search
constexpr uint8_t PutridGateBytes[] = {0x75, 0x7b};
constexpr uint64_t AncientGate = 0x5c64a1;  // jnz +0x7c after call 0x3351b0 (target state)
constexpr uint8_t AncientGateBytes[] = {0x75, 0x7c};
constexpr uint8_t Nops[] = {0x90, 0x90};

constexpr uint64_t ThroneThink = 0x5c7070;
// mov [rsp+0x20],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / sub rsp,0xd0
constexpr uint8_t ThroneEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
                                   0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xd0, 0x00, 0x00, 0x00};
constexpr uint64_t NotifyUnit = 0x539330;
// Trace-only hooks: the thinks the two patches sit in. push rbx,rbp,rdi,r12,r14,r15 / sub rsp,0xc8
constexpr uint64_t PutridThink = 0x5cc900;
constexpr uint8_t PutridEntry[] = {0x40, 0x53, 0x55, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xc8, 0x00, 0x00, 0x00};
// mov [rsp+8],rbx / mov [rsp+0x10],rsi / push rdi / sub rsp,0x20
constexpr uint64_t AncientThink = 0x5c5f60;
constexpr uint8_t AncientEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20};
constexpr int ControlStep = 0x44;  // inside the AI control the tick points at

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;
using NotifyFn = void (*)(Unit* unit, uint32_t id) noexcept;

ThinkFn g_throne = nullptr;
ThinkFn g_putrid = nullptr;
ThinkFn g_ancient = nullptr;
bool g_trace = false;
std::atomic<uint32_t> g_calls[2];

void Seen(int which, const char* name, Unit* unit) noexcept {
	if (g_trace && plog::Sample(g_calls[which])) {
		plog::Info("ai102med: %s think, class %d", name, At<int32_t>(unit, d2r::rva::UnitClassId));
	}
}

void HookedPutrid(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_putrid == nullptr) {
		return;
	}
	Seen(0, "PutridDefiler", unit);
	g_putrid(game, unit, tick);
}

void HookedAncient(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_ancient == nullptr) {
		return;
	}
	Seen(1, "Ancient", unit);
	g_ancient(game, unit, tick);
}

auto Step(const uint8_t* tick) noexcept -> int32_t {
	return At<int32_t>(At<const uint8_t*>(tick, d2r::rva::AiTickControl), ControlStep);
}

void HookedThrone(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_throne == nullptr) {
		return;
	}
	const int32_t before = Step(tick);
	g_throne(game, unit, tick);
	const int32_t after = Step(tick);
	if (ai102med::ThroneNotifies(before, after)) {
		if (g_trace) {
			plog::Info("ai102med: BaalThrone class %d: step %d -> %d, sending 0x22f", At<int32_t>(unit, d2r::rva::UnitClassId),
			           before, after);
		}
		d2r::Engine<NotifyFn>(NotifyUnit)(unit, ai102med::ThroneNotify);
	}
}

}  // namespace

void InstallAi102Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai102trace");
	const bool putrid = context->PatchBytes(PutridGate, PutridGateBytes, sizeof(PutridGateBytes), Nops, sizeof(Nops));
	const bool ancient = context->PatchBytes(AncientGate, AncientGateBytes, sizeof(AncientGateBytes), Nops, sizeof(Nops));
	const bool throne = context->InstallInlineHook(ThroneThink, ThroneEntry, sizeof(ThroneEntry), HookedThrone, &g_throne);
	if (!throne) {
		g_throne = nullptr;
	}
	if (g_trace) {
		if (!context->InstallInlineHook(PutridThink, PutridEntry, sizeof(PutridEntry), HookedPutrid, &g_putrid)) {
			g_putrid = nullptr;
		}
		if (!context->InstallInlineHook(AncientThink, AncientEntry, sizeof(AncientEntry), HookedAncient, &g_ancient)) {
			g_ancient = nullptr;
		}
	}
	std::snprintf(report, size, "%s: PutridDefiler %s, Ancient %s, BaalThrone %s; Duriel by data (0x%llx, 0x%llx, 0x%llx)%s",
	              putrid && ancient && throne ? "on" : "PARTLY", putrid ? "always searches" : "FAILED (D2R)",
	              ancient ? "no target-state test" : "FAILED (D2R)", throne ? "sends 0x22f at step 5" : "FAILED (D2R)",
	              static_cast<unsigned long long>(PutridGate), static_cast<unsigned long long>(AncientGate),
	              static_cast<unsigned long long>(ThroneThink), g_trace ? ", tracing" : "");
}
