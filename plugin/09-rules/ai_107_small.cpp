// ai107small: Minion, SuicideMinion, FrozenHorror (#271) and Imp (#285) think as 1.09d (parent #107). Research:
// docs/research/monster-ai-functions.md rows 116, 117, 122 and 124, re-read in Ghidra for this part (1.09d D2Game 0xa15a0,
// 0xa1710, 0xa2050 and 0xa1180, D2R 0x5c0820, 0x5c4000, 0x5bd9d0 and 0x5bf950).
//
// All four D2R thinks take (game, unit, tick) and read their numbers from the tick block (+0x00 AI control whose int +0x44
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
//  - Imp (0x5bf950): the whole think is 1.09d's tree (0xa1180). Its numbers are the P1..P4 of four monstats rows, not of the
//    Imp's own (both builds): 0x1ec (Imp1) hurt %, blink radius, blink %, wander %; 0x1ed (Imp2) tower reach; 0x1ee (Imp3)
//    near distance, step-away %, fire range, fire %; 0x1ef (Imp4) long range, long range %. The helpers are D2R's own
//    counterparts: blink 0x4a7990 (1.09d 0x8e150), step away 0x4a7df0 (0x8d750), wander 0x4a8320
//    (0x8d8d0). 1.09d's circle and wander 12 are left out: they need a target past the fire range (22) and inside the long
//    range (13). A siege tower's think (0x5c34c0) writes its unit id into the AI control (+0x44, -1 is none); the
//    Imp walks there and boards with Skill1, and D2R's own rider think (0x5c4120) runs while it is aboard. Boarding is D2R's
//    skill 330 Imp Teleport, not 292 (patches/285-imp-teleport.json).
//
// Test word in 09-rules-off.txt: ai107trace logs every call of the hooked thinks (Imp: after the engine call,
// from the unit's real mode and skill), and hooks the rider think to log each Imp that is aboard.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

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

// Imp: 1.09d's tree once no tower holds it. a is row 0x1ec's P1..P4, c is 0x1ee's, d is 0x1ef's; roll(arg) is a new rand(100),
// taken only where 1.09d takes it.
enum class ImpAct { Idle, Blink, StepAway, Fire, Wander };
auto ImpPick(bool haveTarget, bool inMelee, int32_t dist, int32_t lifePct, const int32_t (&a)[4], const int32_t (&c)[4],
             const int32_t (&d)[4], int32_t (*roll)(void*) noexcept, void* arg) noexcept -> ImpAct {
	if (!haveTarget) {
		return ImpAct::Idle;
	}
	const bool hurt = lifePct < a[0];
	if (inMelee ? hurt : !hurt && roll(arg) < a[2]) {
		return ImpAct::Blink;
	}
	if (dist < c[0] && roll(arg) < c[1]) {
		return ImpAct::StepAway;
	}
	if ((dist < c[2] && roll(arg) < c[3]) || (dist < d[2] && roll(arg) < d[3])) {
		return ImpAct::Fire;
	}
	return roll(arg) < a[3] ? ImpAct::Wander : ImpAct::Idle;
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

// Imp's own entries (the function's first bytes); each matches once on 93847
sigscan::Entry g_impThink {"ImpThink", "ai107small", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8b ec 48 81 ec 80 00 00 00 41 8b 40 20 48 8b f1"};
// (unit, radius, skill, mode): cast at a random spot within radius
sigscan::Entry g_blink {"AiBlink", "ai107small", sigscan::Kind::Code, 0, 0,
                        "48 89 5c 24 08 48 89 6c 24 18 56 57 41 54 41 56 41 57 48 83 ec 50 45 8b f9 45 8b e0"};
// (game, unit, target, steps, 0): walk away from the target
sigscan::Entry g_stepAway {"AiFlee", "ai107small", sigscan::Kind::Code, 0, 0, "48 89 5c 24 20 57 41 56 41 57 48 83 ec 40 45 0f b6 f1"};
// (game, unit, range): a random step within range
sigscan::Entry g_wander {"AiWander", "ai107small", sigscan::Kind::Code, 0, 0,
                         "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 41 56 41 57 48 83 ec 40 41 0f b6 e8"};
sigscan::Entry g_lifePct {"UnitLifePct", "ai107small", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 57 48 83 ec 20 45 33 c0 48 8b d9"};
// The think of an Imp aboard a siege tower (special AI state 0x10); read by the trace only
sigscan::Entry g_rider {"ImpRiderThink", "ai107small", sigscan::Kind::Code, 0, 0,
                        "40 53 55 56 41 54 41 55 41 56 41 57 48 83 ec 50 41 8b 40 20 48 8b e9 49 8b 70 10"};
sigscan::Entry* const g_ownEntries[] = {&g_impThink, &g_blink, &g_stepAway, &g_wander, &g_lifePct, &g_rider};
constexpr sigscan::CacheRow Cache93847[] = {{&g_impThink, 0x5bf950}, {&g_blink, 0x4a7990},  {&g_stepAway, 0x4a7df0},
                                            {&g_wander, 0x4a8320},   {&g_lifePct, 0x34a220}, {&g_rider, 0x5c4120}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 6}};
// The shared entries every hook of the part reads, and Imp's. Imp's own ones are not here: a miss there must leave only Imp
// off (InstallAi107Small checks them).
sigscan::Entry* const g_uses[] = {&d2r::sig::AiAttack,     &d2r::sig::AiApproach,    &d2r::sig::AiIdle,   &d2r::sig::AiUseSkill,
                                  &d2r::sig::UnitSeed,     &d2r::sig::UnitAlignment, &d2r::sig::UnitDead, &d2r::sig::FindUnit,
                                  &d2r::sig::MissileOwner, &d2r::sig::MonStatsRecord, &d2r::sig::UnitHasState, &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"ai107small", g_uses, g_ownEntries, Caches};

// mov [rsp+0x10],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / mov rbp,rsp
constexpr uint8_t ImpEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54,
                                0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8b, 0xec};

// push rbx,rbp,rsi,r12,r13,r14,r15 / sub rsp,0x50
constexpr uint8_t RiderEntry[] = {0x40, 0x53, 0x55, 0x56, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x50};

constexpr int Skill1 = 0x1c4, Skill4 = 0x1ca;  // int16 skill ids in the monstats record: Imp Teleport, Imp Fire Missile
constexpr int GameDataFlag = 0x106;            // uint8: which table set the game reads
constexpr int32_t ImpRows = 0x1ec;             // Imp1, the first of the four rows the think reads
constexpr int32_t NoTower = -1;
constexpr int32_t ModeNeutral = 1, ModeWalk = 2;
constexpr int32_t ModeS1 = 8;                  // the teleport's mode, 1.09d's constant
constexpr int32_t StateAttached = 0x8f;        // set on an Imp aboard a tower, with the tower as its owner (0x586900)
constexpr int32_t ImpAwaySteps = 5, ImpWander = 8, ImpIdle = 10;

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;
using AttackFn = void (*)(Game* game, Unit* unit, int32_t mode, Unit* target) noexcept;
using ApproachFn = void (*)(Game* game, Unit* unit, Unit* target, int32_t arg) noexcept;

ThinkFn g_suicide = nullptr;
ThinkFn g_horror = nullptr;
ThinkFn g_imp = nullptr;
ThinkFn g_riderThink = nullptr;
bool g_trace = false;
std::atomic<uint32_t> g_calls[4];

auto Param(const uint8_t* tick, int base) noexcept -> int32_t {
	const auto* record = At<const uint8_t*>(tick, d2r::rva::AiTickMonStats);
	return At<int16_t>(record, base + 2 * At<uint8_t>(tick, d2r::rva::AiTickDifficulty));
}

auto Roll100(Unit* unit) noexcept -> uint32_t {
	return d2r::RandomBelow(d2r::api.unitSeed(unit), 100);
}

void Trace(int which, const char* what, Unit* unit, int32_t a, int32_t b) noexcept {
	static const char* const Names[] = {"Minion", "SuicideMinion", "FrozenHorror", "Imp"};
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
			d2r::Engine<ApproachFn>(d2r::sig::AiApproach)(game, unit, At<Unit*>(tick, d2r::rva::AiTickTarget), 0);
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
		d2r::Engine<AttackFn>(d2r::sig::AiAttack)(game, unit, ai107small::ModeA1, At<Unit*>(tick, d2r::rva::AiTickTarget));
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

template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

// The unit's current skill id: (int16)[[[unit+0x100]+0x18]], as ai_107_med.cpp's CurrentSkillId; -1 when a link is null
auto SkillOf(const Unit* unit) noexcept -> int32_t {
	const auto* list = At<const uint8_t*>(unit, 0x100);
	const auto* skill = list != nullptr ? At<const uint8_t*>(list, 0x18) : nullptr;
	const auto* row = skill != nullptr ? At<const uint8_t*>(skill, 0) : nullptr;
	return row != nullptr ? At<int16_t>(row, 0) : -1;
}

// After the engine call: what the Imp is really doing. REFUSED when it is not in the action's mode (and skill, for a cast).
void ImpDid(Unit* unit, const char* what, int32_t mode, int32_t skill, int32_t dist, int32_t life) noexcept {
	if (!g_trace && !plog::Sample(g_calls[3])) {
		return;
	}
	const int32_t realMode = At<int32_t>(unit, d2r::rva::UnitMode);
	const int32_t realSkill = SkillOf(unit);
	const bool done = realMode == mode && (skill < 0 || realSkill == skill);
	plog::Info("ai107small: Imp class %d: %s%s, mode %d skill %d (dist %d, life %d)", At<int32_t>(unit, d2r::rva::UnitClassId), what,
	           done ? "" : " REFUSED", realMode, realSkill, dist, life);
}

void Cast(Game* game, Unit* unit, int32_t mode, int32_t skill, Unit* target) noexcept {
	d2r::Engine<Fn<int32_t, Game*, Unit*, uint8_t, int32_t, Unit*, int32_t, int32_t, uint8_t>>(d2r::sig::AiUseSkill)(
		game, unit, static_cast<uint8_t>(mode), skill, target, 0, 0, 0);
}

// The tower that called this Imp: walk to it, board it in reach. False when there is none (a tower that is dead, manned or
// converted is dropped), and the Imp fights on.
auto ImpGoesToTower(Game* game, Unit* unit, int32_t& tower, int32_t reach, int32_t teleport) noexcept -> bool {
	const auto alignment = d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitAlignment);
	if (tower == NoTower || alignment(unit) != 0) {
		return false;
	}
	Unit* const t = d2r::Engine<Fn<Unit*, Game*, int32_t, int32_t>>(d2r::sig::FindUnit)(game, 1, tower);
	if (t == nullptr) {
		return false;
	}
	if (d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitDead)(t) != 0 ||
	    d2r::Engine<Fn<Unit*, Game*, Unit*>>(d2r::sig::MissileOwner)(game, t) != nullptr || alignment(t) != 0) {
		tower = NoTower;
		return false;
	}
	int32_t x = 0, y = 0, tx = 0, ty = 0;
	d2r::UnitXY(unit, &x, &y);
	d2r::UnitXY(t, &tx, &ty);
	const int32_t dist2 = (x - tx) * (x - tx) + (y - ty) * (y - ty);  // D2R's measure for this step
	if (dist2 > reach * reach) {
		d2r::Engine<ApproachFn>(d2r::sig::AiApproach)(game, unit, t, 0);
		ImpDid(unit, "walks to its tower", ModeWalk, -1, dist2, 0);
	} else {
		Cast(game, unit, ModeS1, teleport, t);
		ImpDid(unit, "teleports to its tower", ModeS1, teleport, dist2, 0);  // aboard only once 0x8f is set: RiderTrace
	}
	return true;
}

void HookedImp(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_imp == nullptr) {
		return;
	}
	auto* control = At<uint8_t*>(tick, d2r::rva::AiTickControl);
	const auto* own = At<const uint8_t*>(tick, d2r::rva::AiTickMonStats);
	int32_t p[4][4];
	bool ok = control != nullptr && own != nullptr && At<int16_t>(own, Skill1) >= 0 && At<int16_t>(own, Skill4) >= 0;
	const auto record = d2r::Engine<Fn<const uint8_t*, uint8_t, int32_t>>(d2r::sig::MonStatsRecord);
	for (int i = 0; ok && i < 4; ++i) {
		const uint8_t* row = record(At<uint8_t>(game, GameDataFlag), ImpRows + i);
		ok = row != nullptr;
		for (int n = 0; ok && n < 4; ++n) {
			p[i][n] = At<int16_t>(row, Aip1 + 6 * n + 2 * At<uint8_t>(tick, d2r::rva::AiTickDifficulty));
		}
	}
	if (!ok) {
		Trace(3, "D2R only", unit, 0, 0);
		g_imp(game, unit, tick);
		return;
	}
	const int32_t teleport = At<int16_t>(own, Skill1);
	if (ImpGoesToTower(game, unit, *reinterpret_cast<int32_t*>(control + TickState), p[1][0], teleport)) {
		return;
	}
	Unit* const target = At<Unit*>(tick, d2r::rva::AiTickTarget);
	const int32_t dist = At<int32_t>(tick, d2r::rva::AiTickDistance);
	const int32_t life = d2r::Engine<Fn<int32_t, Unit*>>(g_lifePct)(unit);
	using ai107small::ImpAct;
	switch (ai107small::ImpPick(target != nullptr, At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0, dist, life, p[0], p[2], p[3],
	                            [](void* u) noexcept { return static_cast<int32_t>(Roll100(static_cast<Unit*>(u))); }, unit)) {
	case ImpAct::Blink:
		d2r::Engine<Fn<void, Unit*, int32_t, int32_t, int32_t>>(g_blink)(unit, p[0][1], teleport, ModeS1);
		ImpDid(unit, "blinks", ModeS1, teleport, dist, life);
		break;
	case ImpAct::StepAway:
		d2r::Engine<Fn<int32_t, Game*, Unit*, Unit*, uint8_t, int32_t>>(g_stepAway)(game, unit, target, ImpAwaySteps, 0);
		ImpDid(unit, "steps away", ModeWalk, -1, dist, life);
		break;
	case ImpAct::Fire:
		Cast(game, unit, ai107small::ModeA1, At<int16_t>(own, Skill4), target);
		ImpDid(unit, "fires", ai107small::ModeA1, At<int16_t>(own, Skill4), dist, life);
		break;
	case ImpAct::Wander:
		d2r::Engine<Fn<void, Game*, Unit*, uint8_t>>(g_wander)(game, unit, ImpWander);
		ImpDid(unit, "wanders 8", ModeWalk, -1, dist, life);
		break;
	case ImpAct::Idle:
		d2r::Engine<Fn<void, Game*, Unit*, int32_t>>(d2r::sig::AiIdle)(game, unit, ImpIdle);
		ImpDid(unit, "idles", ModeNeutral, -1, dist, life);
		break;
	}
}

// Trace only: an Imp is aboard when it has state 0x8f and an owner (only Imp Teleport's function sets them); then D2R's think
void RiderTrace(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_riderThink == nullptr) {
		return;
	}
	Unit* const tower = d2r::Engine<Fn<Unit*, Game*, Unit*>>(d2r::sig::MissileOwner)(game, unit);
	const bool attached = d2r::Engine<Fn<int32_t, Unit*, int32_t>>(d2r::sig::UnitHasState)(unit, StateAttached) != 0;
	const int32_t towerClass = tower != nullptr ? At<int32_t>(tower, d2r::rva::UnitClassId) : -1;
	const int32_t impClass = At<int32_t>(unit, d2r::rva::UnitClassId);
	g_riderThink(game, unit, tick);
	plog::Info("ai107small: Imp class %d: %s (state 0x8f %d, owner class %d), then mode %d skill %d", impClass,
	           attached && tower != nullptr ? "aboard its tower" : "NOT aboard", attached ? 1 : 0, towerClass,
	           At<int32_t>(unit, d2r::rva::UnitMode), SkillOf(unit));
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
	bool imp = true;
	for (const sigscan::Entry* e : g_ownEntries) {
		imp = imp && (e == &g_rider || e->rva != 0);
	}
	imp = imp && context->InstallInlineHook(g_impThink.rva, ImpEntry, sizeof(ImpEntry), HookedImp, &g_imp);
	if (!imp) {
		g_imp = nullptr;
	}
	bool rider = false;
	if (g_trace && g_rider.rva != 0) {
		rider = context->InstallInlineHook(g_rider.rva, RiderEntry, sizeof(RiderEntry), RiderTrace, &g_riderThink);
	}
	std::snprintf(report, size,
	              "%s: Minion %s, SuicideMinion %s, FrozenHorror %s, Imp %s (0x%llx, 0x%llx, 0x%llx, 0x%llx)%s",
	              minion && suicide && horror && imp ? "on" : "PARTLY", minion ? "mode 4 only" : "FAILED (D2R's mode 5 roll)",
	              suicide ? "approach roll while the timer runs" : "FAILED (D2R)", horror ? "attack, then approach" : "FAILED (D2R)",
	              imp ? "1.09d's tree" : "FAILED (D2R)",
	              static_cast<unsigned long long>(MinionJump), static_cast<unsigned long long>(SuicideThink),
	              static_cast<unsigned long long>(HorrorThink), static_cast<unsigned long long>(g_impThink.rva), g_trace ? (rider ? ", tracing" : ", tracing, rider trace FAILED") : "");
}
