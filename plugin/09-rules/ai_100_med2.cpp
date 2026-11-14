// ai100med2: ClawViper, GreaterMummy, ThornHulk and PinHead play as in 1.09d (#257). Most of it is data (merge/ai-slot-map.tsv,
// patches/257-pinhead-smite.json); this part holds what data cannot reach. RVAs were read from the D2R build 93847 dump and
// 1.09d D2Game.dll. Think signature (game, unit, tick): tick +0x00 AI control (ints +0x44, +0x48 are 1.09d's +0x14, +0x18),
// +0x10 target, +0x20 distance, +0x24 in-melee flag, +0x28 monstats record, +0x38 difficulty byte; aip shorts aip1 +0x90 ..
// aip6 +0xae (each + 2 * difficulty), Skill1 +0x1c4, Sk1mode +0x1d4.
//
//  - ClawViper (D2R 0x5acdb0, 1.09d 0x941b0): the near branch is the same (rand < P1, then mode 4 if rand < P2 else 5, else
//    idle P5; the slot map moves P1, P2 to aip3, aip4). The far branch differs in order: 1.09d approaches when rand < P3, else
//    (distance < 8) rolls P4 for the Charge, else idles P5; D2R casts first (range aip2, chance aip1) and then approaches or
//    idles on a fixed 50%. The think is wrapped: a near unit runs D2R's think, a far one runs 1.09d's tree (slot map: aip1 =
//    P4, aip2 = P3, aip5 = P5).
//  - GreaterMummy (0x5b05a0, 1.09d 0x966c0): the same tree; only the tail differs. With a corpse or wounded ally in reach and
//    nothing to cast, 1.09d always circles (radius 3); D2R circles on rand < 50 and else idles 6: the jge at 0x5b0a33 is nopped.
//    The search radius is aip5 in D2R (0 in the merged data): the slot map sets 25 (Radament 35 by D2R's own +10).
//  - ThornHulk (0x5b5880, 1.09d 0x8ead0): D2R keeps a cooldown in ctrl+0x48 (3 after a burst, one less per normal attack) and
//    starts no burst while it is above 0; 1.09d has none: the jg at 0x5b599b is nopped. D2R also casts at once and then
//    aip6 times; 1.09d idles 1 frame and then casts 5 times: the first cast becomes AiIdle(1) (0x5b59d8), aip6 is 5.
//  - PinHead (0x5b2b10, 1.09d 0x943e0): the first near think after an approach attacks at once in D2R (state +0x44 is 0); 1.09d
//    rolls the P1 + 10 * difficulty gate on every near think: the je at 0x5b2b5e is nopped. Sk1mode comes from the patch file.
//
// Test word in 09-rules-off.txt: ai100med2trace logs the ClawViper far branch and wraps the other three thinks to log what the
// patched branches did.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace ai_100_med2 {

struct Patch {
	uint64_t rva;
	uint8_t expected[19];
	uint8_t patched[19];
	uint8_t size;
	const char* what;
};

extern const Patch Patches[];  // external linkage: the unit test reads the table
extern const size_t PatchCount;
const Patch Patches[] = {
	{0x5b0a33, {0x7d, 0x12}, {0x90, 0x90}, 2, "GreaterMummy"},                                            // jge idle 6 -> nop nop
	{0x5b599b, {0x0f, 0x8f, 0xa8, 0, 0, 0}, {0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, 6, "ThornHulk"},       // jg (cooldown) -> 6 nops
	// The burst's first cast (movsx r9d,[r15+0x1c4] .. call 0x4a7bc0, then the animation delay) becomes AiIdle(game, unit, 1) and
	// a jump to 0x5b5a38, which stores aip6 as the count: 1.09d idles one frame, then casts count times (aip6 = 5).
	{0x5b59d8,
	 {0x45, 0x0f, 0xbf, 0x8f, 0xc4, 0x01, 0x00, 0x00, 0x33, 0xc9, 0xc6, 0x44, 0x24, 0x38, 0x00, 0x41, 0xb0, 0x05, 0x89},
	 {0x41, 0xb8, 0x01, 0x00, 0x00, 0x00, 0x4c, 0x89, 0xf2, 0x48, 0x89, 0xe9, 0xe8, 0x27, 0x13, 0xef, 0xff, 0xeb, 0x4d},
	 19, "ThornHulk idle"},  // mov r8d,1 / mov rdx,r14 / mov rcx,rbp / call 0x4a6d10 / jmp 0x5b5a38
	{0x5b2b5e, {0x74, 0x4a}, {0x90, 0x90}, 2, "PinHead"},                                               // je (state 0) -> nop nop
};
const size_t PatchCount = sizeof(Patches) / sizeof(Patches[0]);

extern const int32_t ClawChargeRange;
const int32_t ClawChargeRange = 8;  // 1.09d 0x9429a: cast only when dist < 8

// The AI state ClawViper holds while charging: D2R clears it on every think after a cast (aip6 non-zero; 2 picks the other id);
// 1.09d clears the fixed 0x5a. 0 means nothing to clear.
auto ClawState(int32_t stateWord, int32_t aip6) noexcept -> int32_t {
	if (stateWord == 0 || aip6 == 0) {
		return 0;
	}
	return aip6 == 2 ? 0x5b : 0x5a;
}

enum class ClawStep { Approach, TryCast, Idle };

// 1.09d far branch, first test: rand(100) < P3 (aip2) approaches; else a unit nearer than 8 rolls the cast; else idles P5.
auto ClawFirst(int32_t approachRoll, int32_t aip2, int32_t dist) noexcept -> ClawStep {
	if (approachRoll < aip2) {
		return ClawStep::Approach;
	}
	return dist < ClawChargeRange ? ClawStep::TryCast : ClawStep::Idle;
}

// The cast roll rand(100) < P4 (aip1) and the skill can be cast.
auto ClawCasts(int32_t castRoll, int32_t aip1, bool castable) noexcept -> bool {
	return castRoll < aip1 && castable;
}

}  // namespace ai_100_med2

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t ClawThink = 0x5acdb0;
constexpr uint64_t MummyThink = 0x5b05a0;
constexpr uint64_t ThornThink = 0x5b5880;
constexpr uint64_t PinThink = 0x5b2b10;
constexpr uint64_t SetState = 0x3354c0;  // (unit, state id, 1 sets / 0 clears)
constexpr uint64_t Castable = 0x5a7510;  // (game, unit, skill, target, x, y)
// mov [rsp+8],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / sub rsp,0x50
constexpr uint8_t ClawEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54,
                                 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x50};
// mov [rsp+0x20],rbx / push rbp,rsi,rdi,r12,r13,r14,r15
constexpr uint8_t MummyEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57};
// mov [rsp+8],rbx / [rsp+0x10],rbp / [rsp+0x18],rsi / [rsp+0x20],rdi (ThornHulk and PinHead)
constexpr uint8_t SaveEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10,
                                 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7c, 0x24, 0x20};

constexpr int State44 = 0x44, State48 = 0x48;
constexpr int Aip1 = 0x90, Aip2 = 0x96, Aip5 = 0xa8, Aip6 = 0xae, Skill1 = 0x1c4, Sk1Mode = 0x1d4;
constexpr int32_t ApproachRange = 7;
constexpr uint32_t LogMax = 12;

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;
using CastFn = uint64_t (*)(Game* game, Unit* unit, uint8_t mode, int32_t skill, uint64_t target, int32_t x, int32_t y,
                            uint8_t flag) noexcept;
using DelayFn = void (*)(Game* game, Unit* unit, int32_t frames) noexcept;
using ApproachFn = void (*)(Game* game, Unit* unit, Unit* target, int32_t range) noexcept;
using CastableFn = int32_t (*)(Game* game, Unit* unit, int32_t skill, Unit* target, int32_t x, int32_t y) noexcept;
using StateFn = void (*)(Unit* unit, int32_t state, int32_t on) noexcept;

ThinkFn g_claw = nullptr;
ThinkFn g_mummy = nullptr;
ThinkFn g_thorn = nullptr;
ThinkFn g_pin = nullptr;
bool g_trace = false;
std::atomic<uint32_t> g_calls[4];

auto Record(const uint8_t* tick) noexcept -> const uint8_t* {
	return At<const uint8_t*>(tick, d2r::rva::AiTickMonStats);
}
auto Param(const uint8_t* tick, int base) noexcept -> int32_t {
	return At<int16_t>(Record(tick), base + 2 * At<uint8_t>(tick, d2r::rva::AiTickDifficulty));
}
auto Roll(Unit* unit) noexcept -> int32_t {
	return static_cast<int32_t>(d2r::RandomBelow(d2r::api.unitSeed(unit), 100));
}
void Trace(int which, const char* what, Unit* unit, int32_t a, int32_t b) noexcept {
	static const char* const Names[] = {"ClawViper", "GreaterMummy", "ThornHulk", "PinHead"};
	if (g_trace || plog::Sample(g_calls[which])) {
		plog::Info("ai100med2: %s class %d: %s (%d, %d)", Names[which], At<int32_t>(unit, d2r::rva::UnitClassId), what, a, b);
	}
}

void HookedClaw(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_claw == nullptr) {
		return;
	}
	auto* target = At<Unit*>(tick, d2r::rva::AiTickTarget);
	if (At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0 || target == nullptr || d2r::api.unitSeed == nullptr) {
		g_claw(game, unit, tick);  // near: the same tree, the slot map moved its numbers
		return;
	}
	const auto* control = At<const uint8_t*>(tick, d2r::rva::AiTickControl);
	const int32_t aip6 = Param(tick, Aip6);
	if (const int32_t clear = ai_100_med2::ClawState(At<int32_t>(control, State44), aip6); clear != 0) {
		d2r::Engine<StateFn>(SetState)(unit, clear, 0);
	}
	const int32_t dist = At<int32_t>(tick, d2r::rva::AiTickDistance);
	const int32_t approachRoll = Roll(unit);
	const int32_t aip2 = Param(tick, Aip2);
	switch (ai_100_med2::ClawFirst(approachRoll, aip2, dist)) {
		case ai_100_med2::ClawStep::Approach:
			Trace(0, "far: approach (roll, aip2)", unit, approachRoll, aip2);
			d2r::Engine<ApproachFn>(d2r::rva::AiApproach)(game, unit, target, ApproachRange);
			return;
		case ai_100_med2::ClawStep::TryCast: {
			const int32_t castRoll = Roll(unit);
			const int32_t aip1 = Param(tick, Aip1);
			const int32_t skill = At<int16_t>(Record(tick), Skill1);
			int32_t x = 0, y = 0;
			const bool castable =
				skill >= 0 && d2r::UnitXY(target, &x, &y) && d2r::Engine<CastableFn>(Castable)(game, unit, skill, target, x, y) != 0;
			if (ai_100_med2::ClawCasts(castRoll, aip1, castable)) {
				Trace(0, "far: charge (roll, aip1)", unit, castRoll, aip1);
				const uint8_t mode = At<uint8_t>(Record(tick), Sk1Mode);
				d2r::Engine<CastFn>(d2r::rva::AiUseSkill)(game, unit, mode, skill, reinterpret_cast<uint64_t>(target), 0, 0, 0);
				if (const int32_t state = ai_100_med2::ClawState(1, aip6); state != 0) {
					d2r::Engine<StateFn>(SetState)(unit, state, 1);
				}
				*reinterpret_cast<int32_t*>(At<uint8_t*>(tick, d2r::rva::AiTickControl) + State44) = 1;
				return;
			}
			Trace(0, "far: no charge, idle (roll, aip1)", unit, castRoll, aip1);
			break;
		}
		case ai_100_med2::ClawStep::Idle:
			Trace(0, "far: out of charge range, idle (dist, aip5)", unit, dist, Param(tick, Aip5));
			break;
	}
	d2r::Engine<DelayFn>(d2r::rva::AiIdle)(game, unit, Param(tick, Aip5));
}

void HookedMummy(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_mummy == nullptr) {
		return;
	}
	const int32_t before = At<int32_t>(unit, d2r::rva::UnitMode);
	g_mummy(game, unit, tick);
	Trace(1, "think: mode before, after", unit, before, At<int32_t>(unit, d2r::rva::UnitMode));
}

void HookedThorn(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_thorn == nullptr) {
		return;
	}
	const auto* control = At<const uint8_t*>(tick, d2r::rva::AiTickControl);
	const int32_t count = At<int32_t>(control, State44), cooldown = At<int32_t>(control, State48);
	g_thorn(game, unit, tick);
	const int32_t after = At<int32_t>(control, State44);
	if (count == 0 && cooldown > 0 && after > 0) {
		Trace(2, "burst started while the cooldown was running (cooldown, count)", unit, cooldown, after);
	} else {
		Trace(2, "think: count before, after", unit, count, after);
	}
}

void HookedPin(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_pin == nullptr) {
		return;
	}
	const auto* control = At<const uint8_t*>(tick, d2r::rva::AiTickControl);
	const int32_t state = At<int32_t>(control, State44);
	const bool near = At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0;
	g_pin(game, unit, tick);
	const int32_t mode = At<int32_t>(unit, d2r::rva::UnitMode);
	if (near && state == 0 && At<int32_t>(control, State44) == 0) {  // D2R writes 1 there on every near think (0x5b2baa)
		Trace(3, "first near think idled on the gate (state stayed 0; D2R always writes 1)", unit, state, mode);
	} else {
		Trace(3, "think: near, mode", unit, near ? 1 : 0, mode);
	}
}

const D2RL::PluginContext* g_context = nullptr;

void Revert(size_t done) noexcept {
	for (size_t i = 0; i < done; ++i) {
		const auto& p = ai_100_med2::Patches[i];
		(void)g_context->PatchBytes(p.rva, p.patched, p.size, p.expected, p.size);
	}
}

}  // namespace

void InstallAi100Med2(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_context = context;
	g_trace = off_switch::Off("ai100med2trace");
	size_t done = 0;
	for (; done < ai_100_med2::PatchCount; ++done) {
		const auto& p = ai_100_med2::Patches[done];
		if (!context->PatchBytes(p.rva, p.expected, p.size, p.patched, p.size)) {
			Revert(done);
			std::snprintf(report, size, "FAILED: %s bytes differ at 0x%llx, nothing changed", p.what, static_cast<unsigned long long>(p.rva));
			return;
		}
	}
	if (!context->InstallInlineHook(ClawThink, ClawEntry, sizeof(ClawEntry), HookedClaw, &g_claw)) {
		g_claw = nullptr;
		Revert(done);
		std::snprintf(report, size, "FAILED: ClawViper bytes differ at 0x%llx, nothing changed", static_cast<unsigned long long>(ClawThink));
		return;
	}
	bool traced = false;
	if (g_trace) {  // the trace wrappers only log; a failed one costs the log, not the port
		traced = context->InstallInlineHook(MummyThink, MummyEntry, sizeof(MummyEntry), HookedMummy, &g_mummy) &
		         context->InstallInlineHook(ThornThink, SaveEntry, sizeof(SaveEntry), HookedThorn, &g_thorn) &
		         context->InstallInlineHook(PinThink, SaveEntry, sizeof(SaveEntry), HookedPin, &g_pin);
	}
	std::snprintf(report, size,
	              "on: GreaterMummy 0x5b0a33, ThornHulk 0x5b599b + 0x5b59d8 (idle), PinHead 0x5b2b5e patched; ClawViper 0x5acdb0 runs 1.09d's far branch%s",
	              g_trace ? (traced ? ", tracing" : ", tracing PARTLY") : "");
}
