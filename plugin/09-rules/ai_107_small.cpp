// ai107small: Minion, SuicideMinion and FrozenHorror think as 1.09d (#271, parent #107). Research: docs/research/monster-ai-functions.md
// rows 116, 117 and 124, re-read in Ghidra for this part (1.09d D2Game 0xa15a0, 0xa1710 and 0xa2050, D2R 0x5c0820, 0x5c4000
// and 0x5bd9d0). Imp (row 122) is not ported: its trees differ well beyond the tail (see docs/differences.md).
//
// All three D2R thinks take (game, unit, tick) and read their numbers from the tick block (+0x00 AI control whose int +0x44
// is the state/timer, +0x10 target, +0x24 target in melee range, +0x28 the monster's AI record, +0x38 difficulty) and from
// the record's per-difficulty aip shorts (aip1 +0x90, aip2 +0x96, aip3 +0x9c, aip4 +0xa2, aip5 +0xa8, each + 2 * difficulty),
// which are 1.09d's P1..P5 bytes at +0x1e4..+0x1e8.
//
//  - Minion (0x5c0820): in melee range, 1.09d always attacks in mode 4 (its mode 5 roll is rand(1), always 0). D2R takes mode 5
//    when rand(100) < aip2, and aip2 is also the idle length (1.09d's P2), so the data cannot be zeroed. The `jge` at 0x5c09bd
//    (after `cmp r8d, ecx`, which picks mode 4 when the roll is not below aip2) becomes `jmp`: mode 4 always, the roll is still
//    drawn.
//  - SuicideMinion (0x5c4000): with the timer running and nobody in melee range 1.09d (0xa1710) may still walk at the target
//    (rand(100) < P3), D2R only idles. A hook rolls it first and falls through to D2R's think otherwise (which idles aip2, as
//    1.09d does). The owner keeps D2R's `timer < frame` explosion test (1.09d fires at `<=`), so the roll runs for
//    timer >= frame.
//  - FrozenHorror (0x5bd9d0): in melee range 1.09d (0xa2050) rolls the attack (rand(100) < P1, mode 4) before anything else,
//    and its approach roll (rand(100) < P2) runs whether or not a target is in range; D2R has no approach in range. A hook
//    does the attack roll, then runs D2R's think with "in range" cleared, which is exactly 1.09d's remaining tree (the skill
//    0xe6 cast, clearing state 0xc, the approach roll, the idle).
//
// Test word in 09-rules-off.txt: ai107trace logs every call of the three thinks.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>

namespace ai107small {

// The patch's roll: D2R's mode for a Minion in melee range, and 1.09d's.
constexpr int32_t ModeA1 = 4;
constexpr int32_t ModeA2 = 5;

auto MinionModeD2r(uint32_t roll, int32_t aip2) noexcept -> int32_t {
	return static_cast<int32_t>(roll) < aip2 ? ModeA2 : ModeA1;
}
auto MinionMode109d() noexcept -> int32_t {
	return ModeA1;
}

// SuicideMinion: does 1.09d roll its approach? timer != 0 and not past D2R's `timer < frame` test, nobody in melee range.
auto SuicideRollsApproach(int32_t timer, int32_t frame, bool inMelee) noexcept -> bool {
	return timer != 0 && timer >= frame && !inMelee;
}
auto Approaches(uint32_t roll, int32_t p3) noexcept -> bool {
	return static_cast<int32_t>(roll) < p3;
}

// FrozenHorror: 1.09d's first step in melee range
auto HorrorAttacks(bool inMelee, uint32_t roll, int32_t p1) noexcept -> bool {
	return inMelee && static_cast<int32_t>(roll) < p1;
}

}  // namespace ai107small

namespace {

using d2r::At;
using d2r::Unit;
using d2r::Game;

constexpr uint64_t MinionThink = 0x5c0820;
constexpr uint64_t SuicideThink = 0x5c4000;
constexpr uint64_t HorrorThink = 0x5bd9d0;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi / mov [rsp+0x20],rdi / push r14 / sub rsp,0x20
constexpr uint8_t SuicideEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18,
                                    0x48, 0x89, 0x7c, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xec, 0x20};
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x20],rsi / push rdi,r12,r13,r14,r15 / sub rsp,0x40
constexpr uint8_t HorrorEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x20,
                                   0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40};
constexpr uint64_t MinionJump = 0x5c09bd;  // jge 0x5c09cc (mode 4) after cmp r8d,ecx
constexpr uint8_t MinionJumpBytes[] = {0x7d, 0x0d};
constexpr uint8_t MinionJumpAlways[] = {0xeb, 0x0d};

constexpr int TickState = 0x44;   // inside the AI control the tick points at
constexpr int Aip1 = 0x90, Aip3 = 0x9c;

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;
using AttackFn = void (*)(Game* game, Unit* unit, int32_t mode, Unit* target) noexcept;
using ApproachFn = void (*)(Game* game, Unit* unit, Unit* target, int32_t arg) noexcept;

ThinkFn g_suicide = nullptr;
ThinkFn g_horror = nullptr;
bool g_trace = false;
std::atomic<uint32_t> g_calls[3];

auto Param(const uint8_t* tick, int base) noexcept -> int32_t {
	const auto* record = At<const uint8_t*>(tick, d2r::rva::AiTickMonStats);
	return At<int16_t>(record, base + 2 * At<uint8_t>(tick, d2r::rva::AiTickDifficulty));
}

auto Roll100(Unit* unit) noexcept -> uint32_t {
	return d2r::RandomBelow(d2r::api.unitSeed(unit), 100);
}

void Trace(int which, const char* what, Unit* unit, int32_t a, int32_t b) noexcept {
	static const char* const Names[] = {"Minion", "SuicideMinion", "FrozenHorror"};
	if (g_trace || plog::Sample(g_calls[which])) {
		plog::Info("ai107small: %s class %d: %s (%d, %d)", Names[which], At<int32_t>(unit, d2r::rva::UnitClassId), what, a, b);
	}
}

void HookedSuicide(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_suicide == nullptr) {
		return;
	}
	const auto* control = At<const uint8_t*>(tick, d2r::rva::AiTickControl);
	const int32_t timer = At<int32_t>(control, TickState);
	const int32_t frame = At<int32_t>(game, d2r::rva::GameFrame);
	if (ai107small::SuicideRollsApproach(timer, frame, At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0)) {
		const uint32_t roll = Roll100(unit);
		const int32_t p3 = Param(tick, Aip3);
		if (ai107small::Approaches(roll, p3)) {
			Trace(1, "timer running, approach roll hit", unit, static_cast<int32_t>(roll), p3);
			d2r::Engine<ApproachFn>(d2r::rva::AiApproach)(game, unit, At<Unit*>(tick, d2r::rva::AiTickTarget), 0);
			return;
		}
		Trace(1, "timer running, approach roll missed", unit, static_cast<int32_t>(roll), p3);
	} else if (g_trace) {
		Trace(1, "D2R only", unit, timer, frame);
	}
	g_suicide(game, unit, tick);
}

void HookedHorror(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_horror == nullptr) {
		return;
	}
	const bool inMelee = At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0;
	if (!inMelee) {
		Trace(2, "not in melee range", unit, 0, 0);
		g_horror(game, unit, tick);
		return;
	}
	const uint32_t roll = Roll100(unit);
	const int32_t p1 = Param(tick, Aip1);
	if (ai107small::HorrorAttacks(inMelee, roll, p1)) {
		Trace(2, "attack roll hit", unit, static_cast<int32_t>(roll), p1);
		d2r::Engine<AttackFn>(d2r::rva::AiAttack)(game, unit, ai107small::ModeA1, At<Unit*>(tick, d2r::rva::AiTickTarget));
		return;
	}
	Trace(2, "attack roll missed, 1.09d tail", unit, static_cast<int32_t>(roll), p1);
	// D2R's tree for "no target in range" is 1.09d's tree after a missed attack roll; the flag is put back for the caller
	auto* flag = reinterpret_cast<int32_t*>(tick + d2r::rva::AiTickInMelee);
	const int32_t saved = *flag;
	*flag = 0;
	g_horror(game, unit, tick);
	*flag = saved;
}

}  // namespace

void InstallAi107Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai107trace");
	const bool minion = context->PatchBytes(MinionJump, MinionJumpBytes, sizeof(MinionJumpBytes), MinionJumpAlways,
	                                        sizeof(MinionJumpAlways));
	const bool suicide = context->InstallInlineHook(SuicideThink, SuicideEntry, sizeof(SuicideEntry), HookedSuicide, &g_suicide);
	const bool horror = context->InstallInlineHook(HorrorThink, HorrorEntry, sizeof(HorrorEntry), HookedHorror, &g_horror);
	if (!suicide) {
		g_suicide = nullptr;
	}
	if (!horror) {
		g_horror = nullptr;
	}
	std::snprintf(report, size,
	              "%s: Minion %s, SuicideMinion %s, FrozenHorror %s; Imp not ported (0x%llx, 0x%llx, 0x%llx)%s",
	              minion && suicide && horror ? "on" : "PARTLY", minion ? "mode 4 only" : "FAILED (D2R's mode 5 roll)",
	              suicide ? "approach roll while the timer runs" : "FAILED (D2R)", horror ? "attack, then approach" : "FAILED (D2R)",
	              static_cast<unsigned long long>(MinionJump), static_cast<unsigned long long>(SuicideThink),
	              static_cast<unsigned long long>(HorrorThink), g_trace ? ", tracing" : "");
}
