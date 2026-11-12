// hit_recovery: a player in get-hit (4) or block (9) takes no new action until the mode-end event has moved him out, as in
// 1.09d (#38). Research: docs/research/hit-recovery-38.md.
//
// 1.09d D2Game 0x6fc74c90 (the request gate): for a current mode of 4 or 9 every requested mode but 0, 1, 5 and 0x11 is
// refused. There is no frames-left test; the request is accepted only after the mode-end event (type 1) has run.
//
// D2R 0x42d700 (the hit-recovery gate: game, unit, requested mode, flag) accepts such a request when the unit's mode-end
// timer is 1 frame away or less (`cmp eax,1` at 0x42d7d2 and 0x42d808). This part hooks the entry. The hook calls D2R's
// gate; when D2R accepts (0) and the unit is a player in mode 4 or 9, the request is not one of 0, 1, 5 or 0x11 and a
// mode-end timer is pending (0x48b230(game, unit, 1, 0) != 0), it answers what D2R answers outside its window: 4 (buffered)
// for a walk, run or town walk (2, 3, 6), else 1 (refused). Everything else, D2R's own refusals and buffering included, is
// D2R's answer unchanged.
//
// Why a hook and not the two-byte patch: the two immediates are also the window of the takeover gate 0x42d840 for flagged
// skills in attack and cast modes, which 1.09d decides by animation frames; the byte patch would move that window too.
//
// Composition with #37 (knockback_gate.cpp): its two jump-table slots send a current mode of 0x13 past this function, so
// this hook never sees mode 0x13 in play, and it does not act on it. The takeover gate 0x42d840 (interrupt_gate.cpp) and
// the start wrappers' other sites are different addresses.
//
// OPT-IN until runtime step 5 of the research (#38): the D2R client probably sends a click made in get-hit once, 1 frame
// before the mode end, so refusing it may lose the click where 1.09d may run it late. By default the hook answers D2R's own
// result. The rule applies only when the word `hitrecon` is in 09-rules-off.txt.
//
// Words in 09-rules-off.txt: `hitrecon` applies the rule; `hitrectrace` logs every call that has a player in mode 4 or 9 (the
// game check reads the lines); `hitrecpass` forces the pass-through even with `hitrecon` (the control run).
//
// Out of scope: 1.09d's first test in the request gate (a cursor item refuses every request but 0 and 0x11) and kick mode 12
// (refuses like get-hit; #37's `intgate` handles kick on the takeover gate).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace hit_recovery {

constexpr int32_t ModeGetHit = 4;
constexpr int32_t ModeBlock = 9;

constexpr auto AlwaysPasses(int32_t requested) noexcept -> bool {
	return requested == 0 || requested == 1 || requested == 5 || requested == 0x11;
}

constexpr auto IsWalk(int32_t requested) noexcept -> bool {
	return requested == 2 || requested == 3 || requested == 6;
}

// original: D2R's answer (0 allow, 1 refuse, 4 buffer). Returns the answer the hook gives.
auto Answer(int32_t original, int32_t currentMode, int32_t requested, bool timerPending) noexcept -> int32_t {
	if (original != 0 || (currentMode != ModeGetHit && currentMode != ModeBlock) || AlwaysPasses(requested) || !timerPending) {
		return original;
	}
	return IsWalk(requested) ? 4 : 1;
}

}  // namespace hit_recovery

namespace {

constexpr uint64_t Gate = 0x42d700;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x20],rsi
constexpr uint8_t GateEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x20};

using GateFn = int32_t (*)(void* game, uint8_t* unit, int32_t requested, uint64_t flag) noexcept;
using EventFrameFn = int32_t (*)(void* game, uint8_t* unit, int64_t type, int64_t zero) noexcept;

GateFn g_original = nullptr;
bool g_trace = false;
bool g_pass = true;  // default: D2R's answer; hitrecon turns the rule on

auto Hooked(void* game, uint8_t* unit, int32_t requested, uint64_t flag) noexcept -> int32_t {
	const int32_t original = g_original(game, unit, requested, flag);
	if (game == nullptr || unit == nullptr || d2r::At<int32_t>(unit, d2r::rva::UnitType) != 0) {
		return original;
	}
	const int32_t mode = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
	if (mode != hit_recovery::ModeGetHit && mode != hit_recovery::ModeBlock) {
		return original;
	}
	const int32_t end = d2r::Engine<EventFrameFn>(d2r::rva::UnitEventFrame)(game, unit, 1, 0);
	const int32_t frame = d2r::At<int32_t>(game, d2r::rva::GameFrame);
	const int32_t answer = g_pass ? original : hit_recovery::Answer(original, mode, requested, end != 0);
	if (g_trace) {
		plog::Info("hitrec: mode 0x%x requested 0x%x flag %u end %d frame %d left %d D2R %d -> %d", mode, requested,
		           static_cast<unsigned>(flag & 0xff), end, frame, end - frame, original, answer);
	}
	return answer;
}

}  // namespace

void InstallHitRecovery(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("hitrectrace");
	g_pass = !off_switch::Off("hitrecon") || off_switch::Off("hitrecpass");
	const bool ok = context->InstallInlineHook(Gate, GateEntry, sizeof(GateEntry), Hooked, &g_original);
	const unsigned long long rva = static_cast<unsigned long long>(Gate);
	if (!ok) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, the hit-recovery gate stays D2R's", rva);
		return;
	}
	std::snprintf(report, size, "%s (0x%llx)%s",
	              g_pass ? "built, opt-in: answering D2R's result (hitrecon turns the rule on, #38 step 5)"
	                     : "on (hitrecon): a player in get-hit or block takes no new action until the mode-end event",
	              rva, g_trace ? ", tracing calls" : "");
}
