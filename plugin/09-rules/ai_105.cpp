// ai105: the trap and tower thinks play as 1.09d's (#105). Research: docs/research/monster-ai-functions.md. D2R RVAs from the
// D2R dump, 1.09d RVAs from D2Game.dll 1.09d. Think signature (game, unit, tick): tick +0x00 AI control (ints +0x44, +0x48,
// +0x4c are 1.09d's +0x14, +0x18, +0x1c), +0x10 target, +0x20 distance, +0x28 monstats record (aip shorts aip1 +0x90, aip2
// +0x96, aip3 +0x9c, aip4 +0xa2, aip5 +0xa8, aip6 +0xae, each + 2 * difficulty; Skill1 short +0x1c4, Sk1mode byte +0x1d4).
//
//  - Trap-RightArrow (D2R 0x5b5f60, 1.09d 0x9c7e0) and Trap-LeftArrow (0x5b5b40, 0x9c930): the pick logic is 1.09d's. D2R
//    stores the special cast's 200 frame cooldown in ctrl+0x4c, which nothing tests; 1.09d keeps it in the same field as the
//    30 frame gate. The store at 0x5b6057 / 0x5b5c37 is moved to ctrl+0x44 (the gate). The numbers (window 6..14, gate 30,
//    cooldown 200) and Sk1mode come from the slot map and patches/105-trap-modes.json.
//  - Trap-Poison and Trap-Nova (D2R shared 0x5b5e50, 1.09d 0x9c660 and 0x9c720): both dissolve when the target is gone or
//    too far; 1.09d then idles 40 frames, which puts the mode back to neutral so the trap stays. The hook runs D2R's think
//    and idles 40 after a "too far" dissolve. The numbers (aip1 19, aip2 1) come from the slot map.
//  - ArcaneTower (D2R 0x5bb240, 1.09d 0x97650): 1.09d's state machine is replaced whole: cast, attack, wait 150, repeat.
//  - DesertTurret (D2R 0x5bc550, 1.09d 0x97410 and the idle stub 0x9a0d0): rows without a skill idle 200 as 1.09d's stub; the
//    others get D2R's aim and cast with the data set to 1.09d's (no range gate, no burst limit, spread 16, wait aip6 = P5),
//    and the wait after the think is 1.09d's: SetDelay P5, or idle P5 after the first cast.
//
// Test words in 09-rules-off.txt: ai105trace logs every call; ai105pick1 makes every arrow trap take the special cast branch
// (the class's pick is a per-session random 0..2, 1.09d's too, so the game check forces it).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>

namespace ai105 {

// Poison/Nova: D2R dissolves when dist > aip1 and 1.09d then idles 40 (the trap stays).
auto IdleAfterTrapDeath(bool hasTarget, int32_t dist, int32_t aip1) noexcept -> bool {
	return hasTarget && dist > aip1;
}

// ArcaneTower, 1.09d 0x97650: (s14, s18) -> action; the next state follows from the action.
enum class TowerStep { CastSequence, Attack, Rest };
auto TowerAction(int32_t s14, int32_t s18) noexcept -> TowerStep {
	if (s14 != 0) {
		return TowerStep::Rest;
	}
	return s18 == 0 ? TowerStep::CastSequence : TowerStep::Attack;
}
auto TowerNext14(TowerStep step) noexcept -> int32_t {
	return step == TowerStep::Rest ? 0 : 1;
}
auto TowerNext18(TowerStep step, int32_t s18) noexcept -> int32_t {
	return step == TowerStep::CastSequence ? 1 : step == TowerStep::Attack ? 0 : s18;
}

// DesertTurret: 0 = idle 200 (no skill, the 1.09d stub), 1 = think then idle P5 (first cast), 2 = think then SetDelay P5
auto TurretPlan(int32_t skill1, int32_t timer) noexcept -> int32_t {
	return skill1 < 0 ? 0 : timer == 0 ? 1 : 2;
}

}  // namespace ai105

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t RightThinkStore = 0x5b6057;
constexpr uint64_t LeftThinkStore = 0x5b5c37;
constexpr uint64_t RightThink = 0x5b5f60;
constexpr uint64_t LeftThink = 0x5b5b40;
constexpr uint64_t PoisonThink = 0x5b5e50;
constexpr uint64_t TowerThink = 0x5bb240;
constexpr uint64_t TurretThink = 0x5bc550;
// mov [r14+0x4c],eax -> mov [r14+0x44],eax
constexpr uint8_t StoreOld[] = {0x41, 0x89, 0x46, 0x4c};
constexpr uint8_t StoreNew[] = {0x41, 0x89, 0x46, 0x44};
// mov [rsp+8],rbx / push rbp,rsi,rdi,r14,r15 / sub rsp,0x40 / mov rsi,[r8+0x28] (both arrow thinks)
constexpr uint8_t ArrowEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x56,
                                  0x41, 0x57, 0x48, 0x83, 0xec, 0x40, 0x49, 0x8b, 0x70, 0x28};
// mov [rsp+8],rbx / mov [rsp+0x10],rsi / push rdi / sub rsp,0x40
constexpr uint8_t PoisonEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x40};
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi / push rdi / sub rsp,0x40
constexpr uint8_t TowerEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10,
                                  0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xec, 0x40};
// push rbx,rbp,rsi,rdi,r13,r14 / sub rsp,0x58 / mov r13,[r8+0x28]
constexpr uint8_t TurretEntry[] = {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56,
                                   0x48, 0x83, 0xec, 0x58, 0x4d, 0x8b, 0x68, 0x28};

constexpr int State14 = 0x44, State18 = 0x48;
constexpr int Aip1 = 0x90, Aip5 = 0xa8, Aip6 = 0xae, Skill1 = 0x1c4, Sk1Mode = 0x1d4;
constexpr int TowerRest = 150, TrapRest = 40, StubRest = 200;
constexpr int32_t ModeA1 = 4;
constexpr int PickCache = 0x2d4;  // the record's per-class cached roll (0..2) the arrows' pick helper 0x5b03d0 returns; 1 is the special cast

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;
using CastFn = uint64_t (*)(Game* game, Unit* unit, uint8_t mode, int32_t skill, uint64_t target, int32_t x, int32_t y,
                            uint8_t flag) noexcept;
using DelayFn = void (*)(Game* game, Unit* unit, int32_t frames) noexcept;
using AttackFn = void (*)(Game* game, Unit* unit, int32_t mode, Unit* target) noexcept;

ThinkFn g_right = nullptr;
ThinkFn g_left = nullptr;
ThinkFn g_poison = nullptr;
ThinkFn g_tower = nullptr;
ThinkFn g_turret = nullptr;
bool g_trace = false;
bool g_forcePick = false;  // test word ai105pick1: every arrow trap takes the special cast branch
std::atomic<uint32_t> g_calls[4];

auto Record(const uint8_t* tick) noexcept -> const uint8_t* {
	return At<const uint8_t*>(tick, d2r::rva::AiTickMonStats);
}
auto Param(const uint8_t* tick, int base) noexcept -> int32_t {
	return At<int16_t>(Record(tick), base + 2 * At<uint8_t>(tick, d2r::rva::AiTickDifficulty));
}

void Trace(int which, const char* what, Unit* unit, int32_t a, int32_t b) noexcept {
	static const char* const Names[] = {"Trap-Poison/Nova", "ArcaneTower", "DesertTurret", "Trap-Arrow"};
	if (g_trace || plog::Sample(g_calls[which])) {
		plog::Info("ai105: %s class %d: %s (%d, %d)", Names[which], At<int32_t>(unit, d2r::rva::UnitClassId), what, a, b);
	}
}

void Idle(Game* game, Unit* unit, int32_t frames) noexcept {
	d2r::Engine<DelayFn>(d2r::rva::AiIdle)(game, unit, frames);
}
void SetDelay(Game* game, Unit* unit, int32_t frames) noexcept {
	d2r::Engine<DelayFn>(d2r::rva::AiSetDelay)(game, unit, frames);
}

// The arrow thinks are D2R's own (the store patch and the data do the port); this only logs what they see.
void LogArrow(ThinkFn orig, Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (orig == nullptr) {
		return;
	}
	if (g_forcePick) {
		*reinterpret_cast<int32_t*>(const_cast<uint8_t*>(Record(tick)) + PickCache) = 1;
	}
	if (g_trace) {
		const auto* control = At<const uint8_t*>(tick, d2r::rva::AiTickControl);
		Trace(3, "think: dist, gate", unit, At<int32_t>(tick, d2r::rva::AiTickDistance), At<int32_t>(control, State14) -
		      At<int32_t>(game, d2r::rva::GameFrame));
	}
	orig(game, unit, tick);
	if (g_trace) {
		Trace(3, "after: pick, gate", unit, At<int32_t>(Record(tick), PickCache),
		      At<int32_t>(At<const uint8_t*>(tick, d2r::rva::AiTickControl), State14) - At<int32_t>(game, d2r::rva::GameFrame));
	}
}
void HookedRight(Game* game, Unit* unit, uint8_t* tick) noexcept {
	LogArrow(g_right, game, unit, tick);
}
void HookedLeft(Game* game, Unit* unit, uint8_t* tick) noexcept {
	LogArrow(g_left, game, unit, tick);
}

void HookedPoison(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_poison == nullptr) {
		return;
	}
	const auto* target = At<Unit*>(tick, d2r::rva::AiTickTarget);
	const int32_t dist = At<int32_t>(tick, d2r::rva::AiTickDistance);
	const int32_t aip1 = Param(tick, Aip1);
	g_poison(game, unit, tick);
	if (ai105::IdleAfterTrapDeath(target != nullptr, dist, aip1)) {
		Trace(0, "target too far, dissolve then idle 40", unit, dist, aip1);
		Idle(game, unit, TrapRest);
	} else if (g_trace) {
		Trace(0, "D2R only", unit, dist, aip1);
	}
}

void HookedTower(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_tower == nullptr) {
		return;
	}
	const auto* record = Record(tick);
	const int32_t skill = At<int16_t>(record, Skill1);
	if (skill < 0) {
		g_tower(game, unit, tick);
		return;
	}
	auto* control = At<uint8_t*>(tick, d2r::rva::AiTickControl);
	auto* s14 = reinterpret_cast<int32_t*>(control + State14);
	auto* s18 = reinterpret_cast<int32_t*>(control + State18);
	auto* target = At<Unit*>(tick, d2r::rva::AiTickTarget);
	const auto step = ai105::TowerAction(*s14, *s18);
	switch (step) {
		case ai105::TowerStep::CastSequence: {
			const int32_t mode = At<uint8_t>(record, Sk1Mode);
			Trace(1, "cast", unit, skill, mode);
			d2r::Engine<CastFn>(d2r::rva::AiUseSkill)(game, unit, static_cast<uint8_t>(mode), skill,
			                                          reinterpret_cast<uint64_t>(target), 0, 0, 0);
			SetDelay(game, unit, Param(tick, Aip5));
			break;
		}
		case ai105::TowerStep::Attack:
			Trace(1, "attack", unit, 0, 0);
			d2r::Engine<AttackFn>(d2r::rva::AiAttack)(game, unit, ModeA1, target);
			break;
		case ai105::TowerStep::Rest:
			Trace(1, "rest 150", unit, 0, 0);
			Idle(game, unit, TowerRest);
			break;
	}
	*s18 = ai105::TowerNext18(step, *s18);
	*s14 = ai105::TowerNext14(step);
}

void HookedTurret(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_turret == nullptr) {
		return;
	}
	const auto* record = Record(tick);
	const auto* control = At<const uint8_t*>(tick, d2r::rva::AiTickControl);
	const int32_t plan = ai105::TurretPlan(At<int16_t>(record, Skill1), At<int32_t>(control, State14));
	if (plan == 0) {
		Trace(2, "no skill, idle 200", unit, 0, 0);
		Idle(game, unit, StubRest);
		return;
	}
	g_turret(game, unit, tick);
	const int32_t p5 = Param(tick, Aip6);  // P5 moved to aip6 by the slot map; aip5 is D2R's spread
	Trace(2, plan == 1 ? "first cast, idle P5" : "think, delay P5", unit, plan, p5);
	if (plan == 1) {
		Idle(game, unit, p5);
	} else {
		SetDelay(game, unit, p5);
	}
}

}  // namespace

void InstallAi105(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai105trace");
	g_forcePick = off_switch::Off("ai105pick1");
	const bool right = context->PatchBytes(RightThinkStore, StoreOld, sizeof(StoreOld), StoreNew, sizeof(StoreNew));
	const bool left = context->PatchBytes(LeftThinkStore, StoreOld, sizeof(StoreOld), StoreNew, sizeof(StoreNew));
	const bool rightLog = context->InstallInlineHook(RightThink, ArrowEntry, sizeof(ArrowEntry), HookedRight, &g_right);
	const bool leftLog = context->InstallInlineHook(LeftThink, ArrowEntry, sizeof(ArrowEntry), HookedLeft, &g_left);
	if (!rightLog) {
		g_right = nullptr;
	}
	if (!leftLog) {
		g_left = nullptr;
	}
	const bool poison = context->InstallInlineHook(PoisonThink, PoisonEntry, sizeof(PoisonEntry), HookedPoison, &g_poison);
	const bool tower = context->InstallInlineHook(TowerThink, TowerEntry, sizeof(TowerEntry), HookedTower, &g_tower);
	const bool turret = context->InstallInlineHook(TurretThink, TurretEntry, sizeof(TurretEntry), HookedTurret, &g_turret);
	if (!poison) {
		g_poison = nullptr;
	}
	if (!tower) {
		g_tower = nullptr;
	}
	if (!turret) {
		g_turret = nullptr;
	}
	std::snprintf(report, size, "%s: arrows %s/%s, poison/nova %s, ArcaneTower %s, DesertTurret %s%s",
	              right && left && poison && tower && turret ? "on" : "PARTLY", right ? "ok" : "FAILED", left ? "ok" : "FAILED",
	              poison ? "ok" : "FAILED", tower ? "ok" : "FAILED", turret ? "ok" : "FAILED", g_trace ? ", tracing" : "");
}
