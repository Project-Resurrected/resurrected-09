// ai_cast: monster AI part aicast (#254): the shared cast helper and SandMaggot's idle after a failed cast, as 1.09d.
//
// 1.09d (D2Game): the helper 0x8d170 sets mode 0xe and starts the skill with no failure path; SandMaggot's think 0x93cf0
// follows it with the conditional idle 0x8d360(0x1e), so after a failed cast it thinks again after 30 frames (0x8d360 sets
// the think event only when none is pending or the pending one is later).
// D2R 3.3 (build 93847): the helper 0x4a7bc0 (game, unit, mode, skill, target, ...) idles 10 frames itself when the skill
// start fails (0x4a6d10(game, unit, 10): back to mode 1, think event at now+10, replacing any pending one), so the later
// 0x4a6690(30) of SandMaggot's think 0x5b1850 does not override it and SandMaggot thinks again after 10, not 30.
// (The 30/25/20 of the research is not in either decompile: both hard-code 0x1e there.)
//
// Choice (the issue's second option): the helper keeps D2R's 10-frame idle for every other caller, and only a failed cast
// made inside SandMaggot's think gets 1.09d's 30 (the helper's own idle is redone with 30; 0x4a6d10 also resets the mode
// to 1, as D2R does). Scarab (0x5b3af0) and BloodRaven (0x5bbb30) call the helper with no idle after it in 1.09d, so a
// failed cast schedules nothing there; what 1.09d does with no event pending is not established, and without the 10 a
// D2R monster could stay idle for good, so they keep D2R's 10. Mephisto's jump table (#267) is 1.09d-side only.
//
// Test word in 09-rules-off.txt: aictrace logs every cast through the helper (mode, result, the caller's context).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <cstdint>
#include <cstdio>

namespace ai_cast {

constexpr int32_t SandMaggotIdle = 30;  // 1.09d 0x8d360(0x1e)

// The idle to put back after a cast that did not start: SandMaggot's 30, else 0 = leave D2R's 10.
auto FailedCastIdle(bool inSandMaggot, bool started) noexcept -> int32_t {
	return inSandMaggot && !started ? SandMaggotIdle : 0;
}

}  // namespace ai_cast

namespace {

using d2r::Unit;

constexpr uint64_t CastHelper = 0x4a7bc0;
// mov [rsp+10h],rbp / mov [rsp+20h],rsi / push rdi / sub rsp,50h
constexpr uint8_t CastHelperEntry[] = {0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xec, 0x50};
constexpr uint64_t SandMaggotThink = 0x5b1850;  // (game, unit, ai data)
// mov [rsp+8],rbx / mov [rsp+10h],rbp / mov [rsp+18h],rsi / mov [rsp+20h],rdi
constexpr uint8_t SandMaggotEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10,
                                       0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7c, 0x24, 0x20};
constexpr uint64_t IdleStep = 0x4a6d10;  // (game, unit, frames)

using CastFn = uint64_t (*)(void* game, Unit* unit, uint8_t mode, int32_t skill, uint64_t target, int32_t a6, int32_t a7,
                            uint8_t a8) noexcept;
using ThinkFn = void (*)(void* game, Unit* unit, void* ai) noexcept;
using IdleFn = void (*)(void* game, Unit* unit, int32_t frames) noexcept;

CastFn g_cast = nullptr;
ThinkFn g_think = nullptr;
bool g_trace = false;
thread_local bool t_inSandMaggot = false;

auto HookedCast(void* game, Unit* unit, uint8_t mode, int32_t skill, uint64_t target, int32_t a6, int32_t a7,
                uint8_t a8) noexcept -> uint64_t {
	if (g_cast == nullptr) {
		return 0;
	}
	const uint64_t r = g_cast(game, unit, mode, skill, target, a6, a7, a8);
	const bool started = (r & 0xff) != 0;
	const int32_t idle = ai_cast::FailedCastIdle(t_inSandMaggot, started);
	if (idle != 0) {
		d2r::Engine<IdleFn>(IdleStep)(game, unit, idle);
	}
	if (g_trace) {
		plog::Info("aicast: cast class %d mode %u skill %d started %d sandmaggot %d idle %d",
		           d2r::At<int32_t>(unit, d2r::rva::UnitClassId), static_cast<unsigned>(mode), skill, started ? 1 : 0,
		           t_inSandMaggot ? 1 : 0, idle != 0 ? idle : 10);
	}
	return r;
}

void HookedThink(void* game, Unit* unit, void* ai) noexcept {
	if (g_think == nullptr) {
		return;
	}
	const bool saved = t_inSandMaggot;
	t_inSandMaggot = true;
	g_think(game, unit, ai);
	t_inSandMaggot = saved;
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
	const bool think = context->InstallInlineHook(SandMaggotThink, SandMaggotEntry, sizeof(SandMaggotEntry), HookedThink, &g_think);
	if (!think) {
		g_think = nullptr;
	}
	std::snprintf(report, size, "%s: cast helper 0x%llx hooked, SandMaggot %s (0x%llx)%s", think ? "on" : "PARTLY",
	              static_cast<unsigned long long>(CastHelper), think ? "idles 30 after a failed cast" : "FAILED (idles 10, D2R)",
	              static_cast<unsigned long long>(SandMaggotThink), g_trace ? ", tracing" : "");
}
