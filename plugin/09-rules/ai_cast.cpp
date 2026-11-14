// ai_cast: monster AI part aicast (#254): the shared cast helper and SandMaggot's idle after a failed cast, as 1.09d.
//
// 1.09d (D2Game): the helper 0x8d170 sets mode 0xe and starts the skill with no failure path. SandMaggot's think 0x93d70
// follows each of its three casts with the conditional idle 0x8d360 (30, 25 or 20 frames by branch) and its callback 0x93cf0
// with 0x8d360(30); 0x8d360 sets the think event only when none is pending or the pending one is later. So after a failed
// cast it thinks again after 30, 25 or 20 frames (the research's 30/25/20).
// D2R 3.3 (build 93847): the helper 0x4a7bc0 (game, unit, mode, skill, target, ...) idles 10 frames itself when the skill
// start fails (0x4a6d10(game, unit, 10): back to mode 1, think event at now+10, replacing any pending one). The later
// 0x4a6690 of SandMaggot's think 0x5b12f0 and callback 0x5b1850 (the same idles, 30/25/20 and 30) does not override an
// earlier pending event, so SandMaggot thinks again after 10 whatever the branch.
//
// Choice (the issue's second option): the helper keeps D2R's 10-frame idle for every other caller. A failed cast made
// inside SandMaggot's think or callback has the helper's event removed (0x48b890(game, unit, 2), the step 0x4a6d10 itself
// starts with; the mode stays reset to 1, as D2R has it), so the caller's own 0x4a6690(30/25/20) then sets 1.09d's idle.
// Scarab (0x5b3af0) and BloodRaven (think 0x5bb360) call the helper with no idle after it in 1.09d, so a failed cast schedules
// nothing there; what 1.09d does with no event pending is not established, and without the 10 a D2R monster could stay
// idle for good, so they keep D2R's 10. Mephisto's jump table (#267) is 1.09d-side only.
//
// Test word in 09-rules-off.txt: aictrace logs every cast through the helper (mode, result, the caller's context).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <cstdint>
#include <cstdio>

namespace ai_cast {

constexpr int32_t ThinkEvent = 2;  // the event type 0x4a6d10 / 0x4a6690 set (and clear first)

using RemoveFn = void (*)(void* game, void* unit, int32_t type, int32_t filter) noexcept;

// D2R's own 10-frame idle after a failed start is taken back (the caller's idle then applies, as in 1.09d): only for the
// SandMaggot unit whose think or callback is running (`current`, null outside), and only when the cast did not start.
// The engine's own calls pass filter 0 (any event of the type). Returns whether it removed.
auto DropHelperIdle(const void* current, void* unit, bool started, void* game, RemoveFn remove) noexcept -> bool {
	if (current == nullptr || current != unit || started) {
		return false;
	}
	remove(game, unit, ThinkEvent, 0);
	return true;
}

}  // namespace ai_cast

namespace {

using d2r::Unit;

constexpr uint64_t CastHelper = 0x4a7bc0;
// mov [rsp+10h],rbp / mov [rsp+20h],rsi / push rdi / sub rsp,50h
constexpr uint8_t CastHelperEntry[] = {0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xec, 0x50};
constexpr uint64_t SandMaggotThink = 0x5b12f0;  // (game, unit, ai data)
// mov [rsp+8],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / sub rsp,40h
constexpr uint8_t SandMaggotThinkEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54,
                                            0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40};
constexpr uint64_t SandMaggotCallback = 0x5b1850;  // (game, unit, ai data)
// mov [rsp+8],rbx / mov [rsp+10h],rbp / mov [rsp+18h],rsi / mov [rsp+20h],rdi
constexpr uint8_t SandMaggotCallbackEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10,
                                               0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7c, 0x24, 0x20};
constexpr uint64_t RemoveEvent = 0x48b890;  // (game, unit, type, filter): the engine passes (2, 0), see 0x4a6d10

using CastFn = uint64_t (*)(void* game, Unit* unit, uint8_t mode, int32_t skill, uint64_t target, int32_t a6, int32_t a7,
                            uint8_t a8) noexcept;
using ThinkFn = void (*)(void* game, Unit* unit, void* ai) noexcept;
using RemoveEventFn = void (*)(void* game, void* unit, int32_t type, int32_t filter) noexcept;

CastFn g_cast = nullptr;
ThinkFn g_think = nullptr;
ThinkFn g_callback = nullptr;
bool g_trace = false;
thread_local Unit* t_sandMaggot = nullptr;  // the unit whose think or callback is running

auto HookedCast(void* game, Unit* unit, uint8_t mode, int32_t skill, uint64_t target, int32_t a6, int32_t a7,
                uint8_t a8) noexcept -> uint64_t {
	if (g_cast == nullptr) {
		return 0;
	}
	const uint64_t r = g_cast(game, unit, mode, skill, target, a6, a7, a8);
	const bool started = (r & 0xff) != 0;
	const bool drop = ai_cast::DropHelperIdle(t_sandMaggot, unit, started, game, d2r::Engine<RemoveEventFn>(RemoveEvent));
	if (g_trace) {
		plog::Info("aicast: cast class %d mode %u skill %d started %d sandmaggot %d helper idle %s",
		           d2r::At<int32_t>(unit, d2r::rva::UnitClassId), static_cast<unsigned>(mode), skill, started ? 1 : 0,
		           t_sandMaggot != nullptr ? 1 : 0, drop ? "dropped (caller's 30/25/20 applies)" : "kept (10 if failed)");
	}
	return r;
}

void HookedThink(void* game, Unit* unit, void* ai) noexcept {
	if (g_think == nullptr) {
		return;
	}
	Unit* const saved = t_sandMaggot;
	t_sandMaggot = unit;
	g_think(game, unit, ai);
	t_sandMaggot = saved;
}

void HookedCallback(void* game, Unit* unit, void* ai) noexcept {
	if (g_callback == nullptr) {
		return;
	}
	Unit* const saved = t_sandMaggot;
	t_sandMaggot = unit;
	g_callback(game, unit, ai);
	t_sandMaggot = saved;
}

}  // namespace

void InstallAiCast(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("aictrace");
	const bool cast = context->InstallInlineHook(CastHelper, CastHelperEntry, sizeof(CastHelperEntry), HookedCast, &g_cast);
	if (!cast) {
		g_cast = nullptr;
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, a failed cast idles 10 frames (D2R)",
		              static_cast<unsigned long long>(CastHelper));
		return;
	}
	const bool think = context->InstallInlineHook(SandMaggotThink, SandMaggotThinkEntry, sizeof(SandMaggotThinkEntry),
	                                              HookedThink, &g_think);
	const bool callback = context->InstallInlineHook(SandMaggotCallback, SandMaggotCallbackEntry,
	                                                 sizeof(SandMaggotCallbackEntry), HookedCallback, &g_callback);
	if (!think) {
		g_think = nullptr;
	}
	if (!callback) {
		g_callback = nullptr;
	}
	std::snprintf(report, size, "%s: cast helper 0x%llx hooked, SandMaggot think 0x%llx %s, callback 0x%llx %s%s",
	              think && callback ? "on" : "PARTLY", static_cast<unsigned long long>(CastHelper),
	              static_cast<unsigned long long>(SandMaggotThink),
	              think ? "idles 30/25/20 after a failed cast" : "FAILED (idles 10, D2R)",
	              static_cast<unsigned long long>(SandMaggotCallback), callback ? "idles 30" : "FAILED (idles 10, D2R)",
	              g_trace ? ", tracing" : "");
}
