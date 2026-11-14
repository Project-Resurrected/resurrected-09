// interrupt_gate: a hit does not interrupt a kick, a sequence skill or an Amazon's Dodge animation, as in 1.09d (#37, D12 and D2).
//
// 1.09d D2Game 0x6fc74c90 (the request gate, one table for every start): requested modes 0, 1, 5 and 0x11 always pass. For
// any other requested mode it decides by the current mode: 0xc (kick) refuses; 0x12 (sequence) allows only when the current
// skill is 0x29, 0xe6 or 0x10a; 0xd (the Dodge, Avoid, Evade animation) refuses for classId 0 (an Amazon).
//
// D2R 0x42bfb0 and 0x42ced0 (the start wrappers) send the current modes 7, 8, 10, 0xb to 0x10 and 0x12 to 0x42d840 (the
// takeover gate), which goes by the current skill's `interrupt` column, and by `Param8` / the passive bit for Dodge and
// Avoid. Current mode 0xc has no case of its own. This part hooks 0x42d840: for a player in one of the three modes above it
// answers 1 (refuse) as 1.09d does, and calls D2R's gate for everything else, so D2R's own decisions (state 0x36, the current
// skill's interrupt flag, concentration) apply to the requests 1.09d lets through.
//
// Requested modes 0, 1, 5 and 0x11 are left to D2R's gate (1.09d passes them at once). D2R holds modes 1 and 5 inside its
// windowed branch for a Dodge in progress; who requests them there was not traced (docs/differences.md).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace interrupt_gate {

enum class Verdict { Original, Refuse };

constexpr int32_t ModeKick = 0xc;
constexpr int32_t ModeAnim = 0xd;
constexpr int32_t ModeSequence = 0x12;
constexpr int32_t ClassAmazon = 0;

constexpr auto SequenceSkillAllowed(int32_t skill) noexcept -> bool {
	return skill == 0x29 || skill == 0xe6 || skill == 0x10a;
}

// 1.09d's request-gate table: these requested modes pass whatever the current mode is.
constexpr auto AlwaysPasses(int32_t requested) noexcept -> bool {
	return requested == 0 || requested == 1 || requested == 5 || requested == 0x11;
}

// skill: the current skill's id (-1 when there is none); read only for the sequence mode.
auto Decide(int32_t currentMode, int32_t classId, int32_t requested, int32_t skill) noexcept -> Verdict {
	if (AlwaysPasses(requested)) {
		return Verdict::Original;
	}
	switch (currentMode) {
	case ModeKick:
		return Verdict::Refuse;
	case ModeSequence:
		return SequenceSkillAllowed(skill) ? Verdict::Original : Verdict::Refuse;
	case ModeAnim:
		return classId == ClassAmazon ? Verdict::Refuse : Verdict::Original;
	default:
		return Verdict::Original;
	}
}

}  // namespace interrupt_gate

namespace {

constexpr uint64_t Takeover = 0x42d840;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi
constexpr uint8_t TakeoverEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
constexpr int UnitClassOffset = 4;

using TakeoverFn = int32_t (*)(void* game, uint8_t* unit, int32_t requested, void* skill, int32_t forced) noexcept;
using CurrentSkillFn = uint8_t* (*)(const void* unit) noexcept;
using SkillIdFn = int32_t (*)(const void* unitSkill, const char* file, int line) noexcept;

TakeoverFn g_original = nullptr;
bool g_trace = false;  // "inttrace" in 09-rules-off.txt: log every request a player makes to the gate
std::atomic<uint32_t> g_entered{0};  // calls into the hook, any unit (counted only while tracing)
constexpr uint32_t EnteredLogged = 30;  // "entered" lines for the first calls (any unit type), then players only

auto CurrentSkillId(uint8_t* unit) noexcept -> int32_t {
	const uint8_t* skill = d2r::Engine<CurrentSkillFn>(d2r::rva::CurrentSkill)(unit);
	return skill == nullptr ? -1 : d2r::Engine<SkillIdFn>(d2r::rva::UnitSkillId)(skill, "interrupt_gate.cpp", 0);
}

auto Gate(void* game, uint8_t* unit, int32_t requested, void* skill, int32_t forced) noexcept -> int32_t {
	using interrupt_gate::Verdict;
	if (g_trace) {  // on entry, before any filter: proves the hook runs and shows which units reach the gate
		const uint32_t n = g_entered.fetch_add(1, std::memory_order_relaxed) + 1;
		const int32_t type = unit == nullptr ? -1 : d2r::At<int32_t>(unit, d2r::rva::UnitType);
		if (n <= EnteredLogged || type == 0) {
			plog::Info("interrupt: entered #%u unit type %d mode %d requested 0x%x forced %d", n, type,
			           unit == nullptr ? -1 : d2r::At<int32_t>(unit, d2r::rva::UnitMode), requested, forced);
		}
	}
	if (unit == nullptr || d2r::At<int32_t>(unit, d2r::rva::UnitType) != 0) {
		return g_original(game, unit, requested, skill, forced);
	}
	const int32_t mode = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
	const int32_t classId = d2r::At<int32_t>(unit, UnitClassOffset);
	const int32_t current = mode == interrupt_gate::ModeSequence ? CurrentSkillId(unit) : -1;
	const Verdict verdict = interrupt_gate::Decide(mode, classId, requested, current);
	if (g_trace) {
		plog::Info("interrupt: mode 0x%x class %d requested 0x%x skill %d forced %d -> %s", mode, classId, requested, current,
		           forced, verdict == Verdict::Refuse ? "refuse" : "D2R");
	}
	if (verdict == Verdict::Refuse) {
		return 1;
	}
	return g_original(game, unit, requested, skill, forced);
}

// Trace only (the word "wraptrace", part `intwrap`): every request a player makes to the start wrapper 0x42bfb0, with D2R's
// answer. It is its own part, so it also runs with `intgate` in the off-file (the control run). It changes nothing: it calls
// D2R's wrapper with the same arguments. Per request: the current mode before, the class, the requested mode, the current skill
// (read for mode 0x12 only), forced, the return value (1 = refused, 0 = accepted) and the mode after.
TakeoverFn g_wrapperOriginal = nullptr;
constexpr uint64_t StartWrapper = 0x42bfb0;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi
constexpr uint8_t StartWrapperEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};

bool g_probe = false;  // "intprobe" in the off-file (with wraptrace): ask the gate about modes the harness cannot hold
std::atomic<uint32_t> g_probeSeen{0};
std::atomic<uint32_t> g_probeDone{0};
constexpr uint32_t ProbeEvery = 4;  // every 4th player request is followed by one round of queries
constexpr uint32_t ProbeMax = 40;   // rounds in a session

// Test only: the start wrapper's answer for a request made as if the unit were in `mode`. The unit's mode field is set for the
// one call and put back; nothing is started (the wrapper is a gate). It is not free of effects: D2R's 0x42d840 (reached for
// mode 0xd when intgate is off) rolls the unit's seed in its bear (state 0x8c) and concentration (0x2a) branches, so a unit
// with either state would have its seed advanced. Runs on the game thread, from inside the hook of a real request. False when
// the call faulted. The current skill is not set, so D2R's Dodge / Param8 branch is not what the mode-0xd answers test.
auto QueryAsMode(void* game, uint8_t* unit, int32_t mode, int32_t requested, int32_t* answer) noexcept -> bool {
	auto* field = reinterpret_cast<volatile int32_t*>(unit + d2r::rva::UnitMode);
	const int32_t saved = *field;
	bool ok = true;
	*field = mode;
	__try {
		*answer = g_wrapperOriginal(game, unit, requested, nullptr, 0);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		ok = false;
	}
	*field = saved;
	return ok;
}

// Mode 0x13 (knockback) for any class and mode 0xd (the Dodge animation) for an Amazon, with a walk, run, attack, cast, get-hit
// and block request. The mode-0xd answers go through the hooked takeover gate when intgate is on.
void ProbeModes(void* game, uint8_t* unit, int32_t classId) noexcept {
	static constexpr int32_t KnockbackRequests[] = {4, 9, 2};
	static constexpr int32_t AnimRequests[] = {2, 3, 7, 10};
	for (const int32_t requested : KnockbackRequests) {
		int32_t answer = -1;
		const bool ok = QueryAsMode(game, unit, 0x13, requested, &answer);
		plog::Info("interrupt: probe mode 0x13 class %d requested 0x%x -> ret %d%s", classId, requested, answer, ok ? "" : " (faulted)");
	}
	if (classId != interrupt_gate::ClassAmazon) {
		return;
	}
	for (const int32_t requested : AnimRequests) {
		int32_t answer = -1;
		const bool ok = QueryAsMode(game, unit, interrupt_gate::ModeAnim, requested, &answer);
		plog::Info("interrupt: probe mode 0xd class %d requested 0x%x -> ret %d%s", classId, requested, answer, ok ? "" : " (faulted)");
	}
}

// The second start wrapper 0x42ced0 (the request path without a skill): it sends the same current modes, 0x13 among them, to the
// gates. Seven parameters in D2R; all are passed on. Traced the same way (wraptrace); the carried values are not read.
using MoveFn = uint64_t (*)(void* game, uint8_t* unit, int32_t requested, void* p4, uint32_t p5, uint16_t p6, uint16_t p7) noexcept;
MoveFn g_moveOriginal = nullptr;
constexpr uint64_t MoveWrapper = 0x42ced0;

auto MoveHook(void* game, uint8_t* unit, int32_t requested, void* p4, uint32_t p5, uint16_t p6, uint16_t p7) noexcept -> uint64_t {
	if (unit == nullptr || d2r::At<int32_t>(unit, d2r::rva::UnitType) != 0) {
		return g_moveOriginal(game, unit, requested, p4, p5, p6, p7);
	}
	const int32_t before = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
	const int32_t classId = d2r::At<int32_t>(unit, UnitClassOffset);
	const int32_t current = (before == interrupt_gate::ModeSequence || before == interrupt_gate::ModeAnim) ? CurrentSkillId(unit) : -1;
	const uint64_t result = g_moveOriginal(game, unit, requested, p4, p5, p6, p7);
	plog::Info("interrupt: move wrapper mode 0x%x class %d requested 0x%x skill %d -> ret %d mode after 0x%x", before, classId, requested,
	           current, static_cast<int>(result), d2r::At<int32_t>(unit, d2r::rva::UnitMode));
	return result;
}

auto Wrapper(void* game, uint8_t* unit, int32_t requested, void* skill, int32_t forced) noexcept -> int32_t {
	if (unit == nullptr || d2r::At<int32_t>(unit, d2r::rva::UnitType) != 0) {
		return g_wrapperOriginal(game, unit, requested, skill, forced);
	}
	const int32_t before = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
	const int32_t classId = d2r::At<int32_t>(unit, UnitClassOffset);
	const bool wantSkill = before == interrupt_gate::ModeSequence || before == interrupt_gate::ModeAnim;
	const int32_t current = wantSkill ? CurrentSkillId(unit) : -1;
	// The skill the request carries (Dodge, Avoid, Evade start with their own): read before the call, which may move on.
	const int32_t carried = skill == nullptr ? -1 : d2r::Engine<SkillIdFn>(d2r::rva::UnitSkillId)(skill, "interrupt_gate.cpp", 0);
	const int32_t result = g_wrapperOriginal(game, unit, requested, skill, forced);
	plog::Info("interrupt: wrapper mode 0x%x class %d requested 0x%x skill %d forced %d reqskill %d -> ret %d mode after 0x%x", before,
	           classId, requested, current, forced, carried, result, d2r::At<int32_t>(unit, d2r::rva::UnitMode));
	if (g_probe && g_probeSeen.fetch_add(1, std::memory_order_relaxed) % ProbeEvery == 0 &&
	    g_probeDone.fetch_add(1, std::memory_order_relaxed) < ProbeMax) {
		ProbeModes(game, unit, classId);
	}
	return result;
}

}  // namespace

void InstallInterruptGate(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("inttrace");
	const bool ok = context->InstallInlineHook(Takeover, TakeoverEntry, sizeof(TakeoverEntry), Gate, &g_original);
	std::snprintf(report, size,
	              ok ? "on: a hit does not interrupt a kick, a sequence skill or an Amazon's Dodge animation (0x%llx)%s"
	                 : "FAILED: bytes differ at 0x%llx, the takeover gate stays D2R's%s",
	              static_cast<unsigned long long>(Takeover), g_trace ? ", tracing requests" : "");
}

// The trace of the start wrapper's answers: idle unless the word wraptrace is in the off-file; independent of `intgate`.
void InstallInterruptWrapperTrace(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	if (!off_switch::Off("wraptrace")) {
		std::snprintf(report, size, "idle: the word wraptrace in the off-file turns the trace of the start wrapper's answers on");
		return;
	}
	g_probe = off_switch::Off("intprobe");
	const bool ok = context->InstallInlineHook(StartWrapper, StartWrapperEntry, sizeof(StartWrapperEntry), Wrapper, &g_wrapperOriginal);
	// 0x42ced0 starts with the same 15 bytes as 0x42bfb0 (D2R dump 0x6ab3782c).
	const bool ok2 = ok && context->InstallInlineHook(MoveWrapper, StartWrapperEntry, sizeof(StartWrapperEntry), MoveHook, &g_moveOriginal);
	std::snprintf(report, size, ok2 ? "on: tracing the start wrappers' answers (0x%llx and 0x42ced0)%s" : "FAILED: bytes differ at 0x%llx or 0x42ced0, partial trace%s",
	              static_cast<unsigned long long>(StartWrapper), g_probe ? ", probing modes 0xd and 0x13" : "");
}
