// ai_102_hard: monster AI part ai102hard (#267): Mephisto and Izual play as 1.09d (a whole think each). Diablo stays D2R
// (close to 1.09d: docs/differences.md says what differs, edge cases only).
//
// D2R thinks (game, unit, ctx). ctx: +0x00 AI control (counter +0x44, toggle +0x48, state +0x4c), +0x10 target, +0x20 int dist,
// +0x24 int melee contact, +0x28 monstats record, +0x38 byte difficulty. The record's aipN is 1.09d's PN (aip1 0x90, six bytes per
// slot, two per difficulty). The research is docs/research/monster-ai-functions.md (rows Mephisto, Diablo, Izual); each decision
// below says which 1.09d branch it is (1.09d D2Game 0x9adf0 Mephisto, 0x9cc40 Izual).
//
// Every engine address is a signature entry (AGENTS.md "Engine addresses"): D2R's own AI helpers are the toolkit's shared entries,
// the rest are this part's own (own_sigs.h, first bytes of the function, unique on build 93847). The two thinks are hooked with the
// expected-bytes check; a pointer that is not there (no target, no record) gives the think back to D2R's own.
//
// Mephisto: D2R's state machine is 1.09d's (research: same states, same counters). Differences ported: the melee test is the constant
// 10 (D2R aip1, which the merged rows have as 0); state 2 casts a third each of PrimeBolt 186, PrimeLightning 185 and the Mephisto
// missile at the current target, mode 5, with no retarget (D2R retargets and rolls over its skill list, and on Hell adds Blizzard and
// Frost Nova); state 3's poison nova is cast in mode 5 (D2R reads Sk3mode, blank in the merged rows, which is mode 0). The missile is
// skill 334, D2R's own MephistoMissile (srvmissile `mephisto`, missile 276), where 1.09d sets MissileSkill1 183's level to 276 first:
// patches/267-mephisto-missile.json gives the unit that skill in Skill4.
//
// Izual: 1.09d approaches on aip2 before it casts, casts Frost Nova (44, mode 7) at aip3 within 10, never casts in melee, thinks again
// 48 frames after a cast, and idles 16 for both fallbacks. D2R's cast counter and post-cast idle are not kept.
//
// Test word in 09-rules-off.txt: ai102trace logs every branch taken (without it, the first and then every 100th/10,000th).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai102hard {

// Pure decisions (tests/ai_102_hard_test.cpp). Rolls are rand100 unless said.

// --- Mephisto (D2R 0x5b1ca0, 1.09d 0x9adf0) ---
constexpr int32_t MephMeleeRoll = 10;  // 1.09d constant; D2R reads aip1 (15/20/25 in its own data)
constexpr int32_t SkillPrimeBolt = 186, SkillPrimeLightning = 185, SkillMephistoMissile = 334, SkillPoisonNova = 192;
constexpr int32_t SkillFrostNova = 44;
constexpr uint8_t CastMode = 5;  // A2, the mode 1.09d casts Mephisto's three bolts and the nova in
// The (100 - life%) / 5 bonus, 0 above full life
auto MephBonus(int32_t lifePct) noexcept -> int32_t {
	const int32_t b = (100 - lifePct) / 5;
	return b > 0 ? b : 0;
}
// In melee: state 2 (ranged volley next) on roll <= 10, else state 3
auto MephMeleeToState2(int32_t roll) noexcept -> bool { return roll <= MephMeleeRoll; }
// Not in melee, state 0: low life and close starts state 1 (the roll is only taken when both hold)
auto MephNeedsRollForState1(int32_t lifePct, int32_t dist) noexcept -> bool { return lifePct <= 20 && dist < 5; }
auto MephState1(int32_t roll) noexcept -> bool { return roll < 40; }
auto MephState2(int32_t roll, int32_t bonus) noexcept -> bool { return roll < bonus + 50; }
enum class Far { Idle, Strike, Approach };
// Not in melee, no state: roll1 >= 65 idles 10, else (roll2 >= 65 and dist <= 5) walks in, else a strike mode 4
auto MephFar(int32_t roll1, int32_t roll2, int32_t dist) noexcept -> Far {
	if (roll1 >= 65) {
		return Far::Idle;
	}
	return roll2 >= 65 && dist <= 5 ? Far::Approach : Far::Strike;
}
// State 2's cast: a third each, at the current target
auto MephCastSkill(int32_t roll) noexcept -> int32_t {
	return roll < 33 ? SkillPrimeBolt : (roll < 66 ? SkillPrimeLightning : SkillMephistoMissile);
}
// After the cast, the toggle is cleared on roll < 50 - bonus
auto MephClearsToggle(int32_t roll, int32_t bonus) noexcept -> bool { return roll < 50 - bonus; }
enum class Three { Melee, Nova, Walk };
// State 3: roll1 >= bonus + 80 walks and strikes; else roll2 < 80 - bonus attacks in mode 4, else casts the nova
auto MephState3(int32_t roll1, int32_t roll2, int32_t bonus) noexcept -> Three {
	if (roll1 >= bonus + 80) {
		return Three::Walk;
	}
	return roll2 < 80 - bonus ? Three::Melee : Three::Nova;
}
// State 2 keeps itself while its counter is not used up
auto MephNextState(int32_t incoming, int32_t counterAfter) noexcept -> int32_t { return counterAfter != 0 ? incoming : 0; }

// --- Izual (D2R 0x5b0cb0, 1.09d 0x9cc40) ---
constexpr int32_t IzualCastDist = 10, IzualIdle = 16, IzualDelay = 48;
constexpr uint8_t IzualCastMode = 7;
enum class Izual { Attack, Idle, Approach, Cast, Follow };
// aip1 / aip2 / aip3 are 1.09d's P1..P3; rolls are taken in this order (a later roll only when the earlier ones fell through)
auto IzualMelee(int32_t roll, int32_t p1) noexcept -> Izual { return roll < p1 ? Izual::Attack : Izual::Idle; }
auto IzualApproaches(int32_t roll, int32_t p2) noexcept -> bool { return roll < p2; }
auto IzualCasts(int32_t roll, int32_t p3, int32_t dist) noexcept -> bool { return roll < p3 && dist < IzualCastDist; }
auto IzualFollows(int32_t dist) noexcept -> bool { return dist > 10; }

}  // namespace ai102hard

namespace {

using d2r::Game;
using d2r::Unit;
using AiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

// The part's own entries: the first bytes of each function on build 93847 (the only image checked), `Code`, matching once
// (tools/make_signatures.py on the dump of the loader image, stamp 0x6ab3782c); the cache gives the RVA on that build.
sigscan::Entry g_lifePct {"Ai102LifePct", "ai102hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 57 48 83 ec 20 45 33 c0 48 8b d9"};
sigscan::Entry g_velocity {"Ai102Velocity", "ai102hard", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 48 83 ec 20 83 fa 01"};
sigscan::Entry g_strike {"Ai102Strike", "ai102hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 48 89 6c 24 18 56 57 41 56 48 83 ec 40 4c 8b f1"};
sigscan::Entry g_strikeAt {"Ai102StrikeAt", "ai102hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 20 57 41 56 41 57 48 83 ec 40 45 0f b6 f1"};
sigscan::Entry g_chase {"Ai102Chase", "ai102hard", sigscan::Kind::Code, 0, 0,
                        "48 89 5c 24 10 48 89 6c 24 18 48 89 74 24 20 41 56 48 83 ec 40 45 0f b6 f1"};
sigscan::Entry g_wander {"Ai102Wander", "ai102hard", sigscan::Kind::Code, 0, 0,
                         "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 41 56 41 57 48 83 ec 40 41 0f b6 e8"};
sigscan::Entry g_follow {"Ai102Follow", "ai102hard", sigscan::Kind::Code, 0, 0, "48 83 ec 38 8b 44 24 60 89 44 24 28 44 89 4c 24 20 41 b9 02 00 00 00"};
sigscan::Entry g_izual {"Ai102IzualThink", "ai102hard", sigscan::Kind::Code, 0, 0, "40 53 55 56 57 41 54 41 56 41 57 48 83 ec 50 41 8b 40 20 48 8b e9"};
sigscan::Entry g_questHook {"Ai102IzualQuest", "ai102hard", sigscan::Kind::Code, 0, 0, "48 83 ec 38 ba 16 00 00 00"};
sigscan::Entry* const g_ownEntries[] = {&g_lifePct, &g_velocity, &g_strike, &g_strikeAt, &g_chase, &g_wander, &g_follow, &g_izual, &g_questHook};
constexpr sigscan::CacheRow Cache93847[] = {{&g_lifePct, 0x34a220}, {&g_velocity, 0x4a7270}, {&g_strike, 0x4a7f70},
                                            {&g_strikeAt, 0x4a7df0}, {&g_chase, 0x4a8090},   {&g_wander, 0x4a8320},
                                            {&g_follow, 0x4a86a0},   {&g_izual, 0x5b0cb0},   {&g_questHook, 0x5e4fe0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 9}};
// Everything the part reads; RecordOffsets because the monstats record fields are read at fixed offsets
sigscan::Entry* const g_uses[] = {&g_lifePct,       &g_velocity,           &g_strike,        &g_strikeAt,          &g_chase,
                                  &g_wander,        &g_follow,             &g_izual,         &g_questHook,         &d2r::sig::AiMephisto,
                                  &d2r::sig::UnitSeed, &d2r::sig::RemoveUnitEvent, &d2r::sig::AiIdle, &d2r::sig::AiAttack,
                                  &d2r::sig::AiApproach, &d2r::sig::AiUseSkill, &d2r::sig::AiSetDelay, &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"ai102hard", g_uses, g_ownEntries, Caches};

// The hooks' expected bytes (whole instructions, none position dependent), checked against the dump
constexpr uint8_t MephistoEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54,
                                     0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x60};
constexpr uint8_t IzualEntry[] = {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x50};

AiFn g_mephisto = nullptr;
AiFn g_izualOrig = nullptr;

// ctx and record fields
constexpr int CtxControl = 0x00, CtxTarget = 0x10, CtxDist = 0x20, CtxMelee = 0x24, CtxRecord = 0x28, CtxDifficulty = 0x38;
constexpr int CtlInit = 0x44, CtlCounter = 0x44, CtlToggle = 0x48, CtlState = 0x4c;  // Izual's init flag and Mephisto's counter share +0x44
constexpr int RecAip1 = 0x90;

auto P(const uint8_t* ctx, int n) noexcept -> int32_t {
	const auto* rec = d2r::At<const uint8_t*>(ctx, CtxRecord);
	return d2r::At<int16_t>(rec, RecAip1 + (n - 1) * 6 + d2r::At<uint8_t>(ctx, CtxDifficulty) * 2);
}

auto I32(uint8_t* base, int off) noexcept -> int32_t& { return *reinterpret_cast<int32_t*>(base + off); }

// One log line the first time (and at 100, 10,000...) a branch is taken; every time with the test word ai102trace
std::atomic<uint32_t> g_hits[16];
bool g_trace = false;
void Hit(int slot, const char* what) noexcept {
	if (g_trace || plog::Sample(g_hits[slot])) {
		plog::Info("ai102hard: %s (%u so far)", what, g_hits[slot].load());
	}
}

// Engine helpers, every one through its signature entry
void Idle(Game* g, Unit* u, int frames) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, frames); }
void SetDelay(Game* g, Unit* u, int frames) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiSetDelay)(g, u, frames); }
void Attack(Game* g, Unit* u, int mode, Unit* t) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int, Unit*>>(d2r::sig::AiAttack)(g, u, mode, t); }
void Approach(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(d2r::sig::AiApproach)(g, u, t, mode); }
// (unit, a, b, c): D2R's own calls pass (0, 50, 0) for a walk home and (0, 0, 4) for a walk in
void Velocity(Unit* u, int a, int b, int c) noexcept { d2r::Engine<Fn<void, Unit*, int, int, int>>(g_velocity)(u, a, b, c); }
auto Strike(Game* g, Unit* u, Unit* t, int mode, int flag) noexcept -> int {
	return d2r::Engine<Fn<int, Game*, Unit*, Unit*, int, int>>(g_strike)(g, u, t, mode, flag);
}
auto StrikeAt(Game* g, Unit* u, Unit* t, int mode, int flag) noexcept -> int {
	return d2r::Engine<Fn<int, Game*, Unit*, Unit*, int, int>>(g_strikeAt)(g, u, t, mode, flag);
}
auto Chase(Game* g, Unit* u, Unit* t, int mode) noexcept -> int {
	return d2r::Engine<Fn<int, Game*, Unit*, Unit*, int, int>>(g_chase)(g, u, t, mode, 0);
}
void Wander(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(g_wander)(g, u, n); }
auto Follow(Game* g, Unit* u, Unit* t, int a, int b) noexcept -> int {
	return d2r::Engine<Fn<int, Game*, Unit*, Unit*, int, int>>(g_follow)(g, u, t, a, b);
}
auto LifePct(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(g_lifePct)(u); }
void DropThinkEvent(Game* g, Unit* u) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int, int>>(d2r::sig::RemoveUnitEvent)(g, u, 2, 0); }
// 1 when the skill started (a failed start idles 10 frames inside the helper)
auto Cast(Game* g, Unit* u, uint8_t mode, int skill, Unit* t, int x, int y) noexcept -> bool {
	using CastFn = uint64_t (*)(void*, Unit*, uint8_t, int32_t, uint64_t, int32_t, int32_t, uint8_t) noexcept;
	return (d2r::Engine<CastFn>(d2r::sig::AiUseSkill)(g, u, mode, skill, reinterpret_cast<uint64_t>(t), x, y, 0) & 0xff) != 0;
}
auto Roll(uint32_t* seed, uint32_t n) noexcept -> int32_t { return static_cast<int32_t>(d2r::RandomBelow(seed, n)); }

// --- Mephisto ---------------------------------------------------------------------------------------------------------
struct Meph {
	Game* g;
	Unit* u;
	uint8_t* ctl;
	Unit* t;
	int32_t dist;
	int32_t bonus;
	uint32_t* seed;
	int32_t Roll100() const noexcept { return Roll(seed, 100); }
};

// State 2: the counter counts down (spent: back to state 0); the toggle alternates a strike and the ranged volley. Returns the state
// to store. `incoming` is 2, or 0 when state 1 failed and fell into this body.
auto MephState2Body(const Meph& m, int32_t incoming) noexcept -> int32_t {
	int32_t& counter = I32(m.ctl, CtlCounter);
	counter -= 1;
	const int32_t next = ai102hard::MephNextState(incoming, counter);
	int32_t& toggle = I32(m.ctl, CtlToggle);
	if (toggle == 0) {
		toggle = 2;
		if (Strike(m.g, m.u, m.t, 3, 1) == 0) {
			Wander(m.g, m.u, 12);
		}
		return next;
	}
	toggle += 1;
	const int32_t skill = ai102hard::MephCastSkill(m.Roll100());
	Hit(skill == ai102hard::SkillPrimeBolt ? 1 : (skill == ai102hard::SkillPrimeLightning ? 2 : 3),
	    skill == ai102hard::SkillPrimeBolt ? "Mephisto state 2 casts PrimeBolt 186 (a third each, no retarget)"
	    : skill == ai102hard::SkillPrimeLightning ? "Mephisto state 2 casts PrimeLightning 185 (a third each, no retarget)"
	                                              : "Mephisto state 2 casts the Mephisto missile 334 (a third each, no retarget)");
	Cast(m.g, m.u, ai102hard::CastMode, skill, m.t, 0, 0);
	if (ai102hard::MephClearsToggle(m.Roll100(), m.bonus)) {
		toggle = 0;
	}
	return next;
}

auto MephState1Body(const Meph& m) noexcept -> int32_t {
	Velocity(m.u, 0, 50, 0);
	if (StrikeAt(m.g, m.u, m.t, 8, 1) != 0) {
		return 0;
	}
	return MephState2Body(m, 0);  // 1.09d: on failure state 2's body (its in-melee cast of 192 there never runs)
}

auto MephState3Body(const Meph& m) noexcept -> int32_t {
	const int32_t roll1 = m.Roll100();
	const bool first = roll1 < m.bonus + 80;
	const auto act = ai102hard::MephState3(roll1, first ? m.Roll100() : 0, m.bonus);
	if (act == ai102hard::Three::Melee) {
		Attack(m.g, m.u, 4, m.t);
	} else if (act == ai102hard::Three::Nova) {
		Hit(4, "Mephisto state 3 casts the poison nova 192 in mode 5 (D2R's Sk3mode is blank)");
		Cast(m.g, m.u, ai102hard::CastMode, ai102hard::SkillPoisonNova, m.t, 0, 0);
	} else {
		Velocity(m.u, 0, 50, 0);
		if (Strike(m.g, m.u, m.t, 3, 1) == 0) {
			Wander(m.g, m.u, 12);
		}
	}
	return 0;
}

auto MephState4Body(const Meph& m) noexcept -> int32_t {
	Velocity(m.u, 0, 50, 0);
	if (Chase(m.g, m.u, m.t, 6) != 0) {
		return 0;
	}
	DropThinkEvent(m.g, m.u);
	if (Follow(m.g, m.u, m.t, 0xc, 6) == 0) {
		Wander(m.g, m.u, 12);
	}
	return 0;
}

auto MephFarBody(const Meph& m) noexcept -> int32_t {
	const int32_t roll1 = m.Roll100();
	const int32_t roll2 = roll1 < 65 ? m.Roll100() : 0;
	switch (ai102hard::MephFar(roll1, roll2, m.dist)) {
	case ai102hard::Far::Idle:
		Idle(m.g, m.u, 10);
		break;
	case ai102hard::Far::Approach:
		Velocity(m.u, 0, 0, 4);
		Approach(m.g, m.u, m.t, 7);
		break;
	case ai102hard::Far::Strike:
		Strike(m.g, m.u, m.t, 4, 0);
		break;
	}
	return 0;
}

void Mephisto(Game* g, Unit* u, uint8_t* raw) noexcept {
	if (raw == nullptr || u == nullptr || g == nullptr) {
		return;
	}
	auto* ctl = d2r::At<uint8_t*>(raw, CtxControl);
	auto* t = d2r::At<Unit*>(raw, CtxTarget);
	if (ctl == nullptr || t == nullptr || d2r::At<const void*>(raw, CtxRecord) == nullptr) {
		g_mephisto(g, u, raw);  // nothing to port without a target or a record: D2R's own think
		return;
	}
	auto* seed = d2r::Engine<Fn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(u);
	if (seed == nullptr) {
		g_mephisto(g, u, raw);
		return;
	}
	const int32_t life = LifePct(u);
	const Meph m {g, u, ctl, t, d2r::At<int32_t>(raw, CtxDist), ai102hard::MephBonus(life), seed};
	const bool melee = d2r::At<int32_t>(raw, CtxMelee) != 0;
	const int32_t state = I32(ctl, CtlState);
	int32_t next = 0;
	auto startState2 = [&]() noexcept {
		I32(ctl, CtlCounter) = Roll(seed, 3) + 3;
		return MephState2Body(m, 2);
	};
	if (melee) {
		if (ai102hard::MephMeleeToState2(m.Roll100())) {
			Hit(0, "Mephisto in melee: roll <= 10 starts state 2 (1.09d constant, D2R aip1)");
			next = startState2();
		} else {
			next = MephState3Body(m);
		}
	} else if (m.dist > 20) {
		next = MephState4Body(m);
	} else if (state == 1) {
		next = MephState1Body(m);
	} else if (state == 2) {
		next = MephState2Body(m, 2);
	} else if (state == 3) {
		next = MephState3Body(m);
	} else if (state == 4) {
		next = MephState4Body(m);
	} else if (state == 0 && ai102hard::MephNeedsRollForState1(life, m.dist) && ai102hard::MephState1(m.Roll100())) {
		next = MephState1Body(m);
	} else if (state == 0 && ai102hard::MephState2(m.Roll100(), m.bonus)) {
		next = startState2();
	} else {
		next = MephFarBody(m);
	}
	I32(ctl, CtlState) = next;
}

// --- Izual ------------------------------------------------------------------------------------------------------------
void IzualThink(Game* g, Unit* u, uint8_t* raw) noexcept {
	if (raw == nullptr || u == nullptr || g == nullptr) {
		return;
	}
	auto* ctl = d2r::At<uint8_t*>(raw, CtxControl);
	auto* t = d2r::At<Unit*>(raw, CtxTarget);
	if (ctl == nullptr || t == nullptr || d2r::At<const void*>(raw, CtxRecord) == nullptr) {
		g_izualOrig(g, u, raw);
		return;
	}
	auto* seed = d2r::Engine<Fn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(u);
	if (seed == nullptr) {
		g_izualOrig(g, u, raw);
		return;
	}
	if (I32(ctl, CtlInit) == 0) {  // the first think: D2R and 1.09d both set the flag and run the quest hook
		I32(ctl, CtlInit) = 1;
		d2r::Engine<Fn<void, Game*>>(g_questHook)(g);
	}
	const int32_t dist = d2r::At<int32_t>(raw, CtxDist);
	if (d2r::At<int32_t>(raw, CtxMelee) != 0) {
		if (ai102hard::IzualMelee(Roll(seed, 100), P(raw, 1)) == ai102hard::Izual::Attack) {
			Hit(5, "Izual in melee: attack on aip1, never casts (1.09d)");
			Attack(g, u, 4, t);
		} else {
			Hit(6, "Izual in melee: idle 16");
			Idle(g, u, ai102hard::IzualIdle);
		}
		return;
	}
	if (ai102hard::IzualApproaches(Roll(seed, 100), P(raw, 2))) {
		Hit(7, "Izual approaches on aip2 before it casts (1.09d)");
		Approach(g, u, t, 7);
		return;
	}
	if (ai102hard::IzualCasts(Roll(seed, 100), P(raw, 3), dist)) {
		int32_t x = 0, y = 0;
		d2r::UnitXY(t, &x, &y);
		Hit(8, "Izual casts Frost Nova 44 in mode 7, next think in 48 frames (1.09d)");
		Cast(g, u, ai102hard::IzualCastMode, ai102hard::SkillFrostNova, t, x, y);
		SetDelay(g, u, ai102hard::IzualDelay);  // whatever the cast returned, as 1.09d (0x9cd43)
		return;
	}
	if (ai102hard::IzualFollows(dist)) {
		Hit(9, "Izual walks in (4a86a0 mode 6, 9)");
		Follow(g, u, t, 6, 9);
		return;
	}
	Hit(10, "Izual idle 16 (1.09d, D2R's aidel dropped)");
	Idle(g, u, ai102hard::IzualIdle);
}

}  // namespace

void InstallAi102Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai102trace");
	char on[128] = "";
	char bad[128] = "";
	auto add = [](char* list, size_t cap, const char* name) noexcept {
		const size_t n = std::strlen(list);
		std::snprintf(list + n, cap - n, "%s%s", n ? ", " : "", name);
	};
	// the part runs only when its `uses` all resolved, so these RVAs are the entries' own
	if (context->InstallInlineHook(d2r::sig::AiMephisto.rva, MephistoEntry, sizeof(MephistoEntry), reinterpret_cast<void*>(Mephisto),
	                               reinterpret_cast<void**>(&g_mephisto))) {
		add(on, sizeof(on), "Mephisto");
	} else {
		g_mephisto = nullptr;
		add(bad, sizeof(bad), "Mephisto");
	}
	if (context->InstallInlineHook(g_izual.rva, IzualEntry, sizeof(IzualEntry), reinterpret_cast<void*>(IzualThink),
	                               reinterpret_cast<void**>(&g_izualOrig))) {
		add(on, sizeof(on), "Izual");
	} else {
		g_izualOrig = nullptr;
		add(bad, sizeof(bad), "Izual");
	}
	std::snprintf(report, size, "%s: %s as 1.09d%s%s; Diablo stays D2R (close to 1.09d)%s", bad[0] ? "partly on" : "on",
	              on[0] ? on : "none", bad[0] ? "; bytes differ, left as D2R: " : "", bad, g_trace ? ", tracing" : "");
}
