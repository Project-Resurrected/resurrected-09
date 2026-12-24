// ai_100_hard: monster AI part ai100hard (#258): the Vampire family (GhoulLord, DarkLord, BloodLord, Banished), the bat
// demons (Fiend, BloodDiver, DarkFamiliar) and the Fetish family (Fetish, Flayer, RatMan) play as 1.09d. Each AI is one
// hook on D2R's think function, replaced whole (D2R's trees differ from 1.09d's in many small places, so a gate in front
// would leave a mix); each hook can fail alone.
//
// Think function (game, unit, ctx). D2R ctx: +0x00 state block (state +0x44, state2 +0x48, cooldown +0x4c), +0x10 target,
// +0x20 int dist, +0x24 int flag (melee contact), +0x28 monstats record, +0x38 byte difficulty. aipN of the record is
// 1.09d's PN (the three AIs use the plain copy of the slot map: P1..P5 = aip1..aip5). 1.09d's state fields +0x14 / +0x18 /
// +0x1c are D2R's +0x44 / +0x48 / +0x4c.
//
//   Vampire   D2R 0x5b7590  1.09d 0x91830   BatDemon  D2R 0x5ac1f0  1.09d 0x98520   Fetish  D2R 0x5aec30  1.09d 0x92740
//
// Every engine address is a signature entry (own_sigs.h): the three hooks, the helpers D2R's shared toolkit does not name
// (flee, velocity, strike, idle with event, wander, the target finder, the melee-state test, the life percent, the AI
// event queue, unit by id), each found exactly once on build 93847. A build where one is missing leaves the part off.
//
// Test word in 09-rules-off.txt: ai100trace logs every branch hit.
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

namespace ai100hard {

// Pure decisions (tests/ai_100_hard_test.cpp).

// --- Vampire (1.09d 0x91830) ---
// State at +0x44: bit 0 contact seen (1.09d +0x1c), bit 1 engaged, a low-life brawl (1.09d +0x14). D2R keeps one tri-state.
constexpr int32_t VampContact = 1;
constexpr int32_t VampEngaged = 2;
constexpr int32_t VampFleeLife = 0x21;    // life percent below it: engaged and flee (D2R the same)
constexpr int32_t VampRecoverLife = 0x4b;  // life percent above it: engaged ends (D2R 0x4a)
auto VampEngages(int32_t lifePct) noexcept -> bool { return lifePct < VampFleeLife; }
auto VampRecovers(int32_t lifePct) noexcept -> bool { return lifePct > VampRecoverLife; }
// The shortest distance seen in melee: only below 20 (1.09d), kept as the highest
auto VampMinDist(int32_t minDist, int32_t dist) noexcept -> int32_t { return dist < 0x14 && minDist < dist ? dist : minDist; }
// Engaged: run from a nearby target (closer than 14, or no farther than the shortest distance seen)
auto VampFleesNow(int32_t dist, int32_t minDist) noexcept -> bool { return dist < 0xe || dist <= minDist; }
// 1.09d flee speed: run over walk percent, less 100, 0 to 120 (D2R computes the same from the record's two velocities)
auto VampRunBonus(int32_t walk, int32_t run) noexcept -> int32_t {
	if (walk <= 0) {
		return 0;
	}
	const int32_t pct = run * 100 / walk - 100;
	return pct < 0 ? 0 : (pct > 0x78 ? 0x78 : pct);
}
// The skill rolls: the shot at the nearest (Sk1 under 50, else Sk4)
auto VampShotIsSk1(int32_t roll) noexcept -> bool { return roll < 0x32; }
// Weights of the not-in-contact pick: aip5 bit 0 is 50, bit 1 and bit 2 are 25 each
auto VampWeight(int32_t flags) noexcept -> int32_t { return ((flags & 1) ? 0x32 : 0) + ((flags & 2) ? 0x19 : 0) + ((flags & 4) ? 0x19 : 0); }
enum class Pick { ShootNearest, Sk2, Sk3, Approach };
// The pick after the aip2 roll passed. actOne: the unit is in Act I (1.09d takes no weighted roll there: roll 0).
auto VampPick(int32_t roll, bool actOne, int32_t nearestDist, int32_t flags) noexcept -> Pick {
	const int32_t r = actOne ? 0 : roll;
	if (r < 0x32 && nearestDist <= 0x14 && (flags & 1) != 0) {
		return Pick::ShootNearest;
	}
	if (r < 0x4b && (flags & 2) != 0) {
		return Pick::Sk2;
	}
	return (flags & 4) != 0 ? Pick::Sk3 : Pick::Approach;
}
// Act I is levels 1 to 39 (the act of the unit's level is 0)
auto ActOne(int32_t level) noexcept -> bool { return level >= 1 && level < 40; }

// --- BatDemon (1.09d 0x98520) ---
constexpr int32_t BatFleeCap = 0x14;
auto BatAttacks(bool melee, bool haveTarget, int32_t roll, int32_t dist, int32_t lifePct) noexcept -> bool {
	return melee || (haveTarget && roll >= 0x50 && (dist <= 5 || lifePct >= 0x37));
}
auto BatCanFlee(int32_t fled, int32_t lifePct) noexcept -> bool { return fled < BatFleeCap && lifePct < 0x1e; }
auto BatFleeRoll(int32_t roll) noexcept -> bool { return roll < 0x21; }
auto BatWanders(int32_t roll) noexcept -> bool { return roll < 0xf; }
auto BatAppro(int32_t dist) noexcept -> bool { return dist < 0xb; }

// --- Fetish (1.09d 0x92740) ---
auto FetishAttackContact(int32_t counter, int32_t targetLifePct) noexcept -> bool { return counter < 5 || targetLifePct < 0x22; }
auto FetishCalmsDown(int32_t counter, int32_t targetLifePct) noexcept -> bool { return counter > 4 && targetLifePct > 0x21; }
// The alarm event of the AI queue: unit type at +0x14, unit id at +0x18 (what the unit lookup takes, after the game)
struct UnitRef {
	int32_t type;
	int32_t id;
};
auto AlarmUnit(const uint8_t* ev) noexcept -> UnitRef {
	UnitRef r;
	std::memcpy(&r.type, ev + 0x14, 4);
	std::memcpy(&r.id, ev + 0x18, 4);
	return r;
}
auto FetishStrikes(int32_t roll) noexcept -> bool { return roll < 0x14; }

}  // namespace ai100hard

namespace {

using Unit = void;
constexpr int SkillVampireMissile = 333, StatLevel = 12;
using Game = void;
using AiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

// 09's own entries (the function's first bytes, `Code`, or a call to it, `Rip`); each matches once on 93847.
sigscan::Entry g_vampire {"Ai100Vampire", "ai100hard", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 08 55 56 57 41 54 41 55 41 56 41 57 48 83 ec 60 41 8b 40 24"};
sigscan::Entry g_bat {"Ai100BatDemon", "ai100hard", sigscan::Kind::Code, 0, 0,
                      "48 89 5c 24 08 55 56 57 41 54 41 55 41 56 41 57 48 83 ec 40 41 8b 40 24 48 8b e9 45 8b 60 20"};
sigscan::Entry g_fetish {"Ai100Fetish", "ai100hard", sigscan::Kind::Code, 0, 0,
                         "48 89 5c 24 08 55 56 57 41 54 41 55 41 56 41 57 48 83 ec 40 41 8b 40 20 48 8b e9 45 8b 68 24"};
sigscan::Entry g_flee {"AiFlee", "ai100hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 20 57 41 56 41 57 48 83 ec 40 45 0f b6 f1"};
sigscan::Entry g_velocity {"AiVelocity", "ai100hard", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 48 83 ec 20 83 fa 01"};
sigscan::Entry g_strike {"AiStrike", "ai100hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 48 89 6c 24 18 56 57 41 56 48 83 ec 40 4c 8b f1"};
sigscan::Entry g_idleEvent {"AiIdleEvent", "ai100hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 40 45 33 c9"};
sigscan::Entry g_wander {"AiWander", "ai100hard", sigscan::Kind::Code, 0, 0,
                         "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 41 56 41 57 48 83 ec 40 41 0f b6 e8"};
sigscan::Entry g_finder {"AiFinder", "ai100hard", sigscan::Kind::Code, 0, 0, "4c 8b dc 53 41 54 41 55 41 56 41 57 48 81 ec 50 01 00 00"};
sigscan::Entry g_melee {"AiMeleeState", "ai100hard", sigscan::Kind::Code, 0, 0, "48 83 ec 28 e8 ?? ?? ?? ?? 83 c0 fd"};
sigscan::Entry g_lifePct {"UnitLifePct", "ai100hard", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 57 48 83 ec 20 45 33 c0 48 8b d9"};
sigscan::Entry g_eventPeek {"AiEventPeek", "ai100hard", sigscan::Kind::Rip, 1, 5, "e8 ?? ?? ?? ?? 48 85 c0 0f 85 ?? ?? ?? ?? 85 ff"};
sigscan::Entry g_eventPop {"AiEventPop", "ai100hard", sigscan::Kind::Rip, 1, 5, "e8 ?? ?? ?? ?? eb 1c 49 8b d6"};
sigscan::Entry g_unitById {"UnitById", "ai100hard", sigscan::Kind::Rip, 1, 5, "e8 ?? ?? ?? ?? 48 8b f0 48 85 c0 74 5a 48 8b c8"};
sigscan::Entry* const g_ownEntries[] = {&g_vampire, &g_bat,       &g_fetish,    &g_flee,      &g_velocity,
                                        &g_strike,  &g_idleEvent, &g_wander,    &g_finder,    &g_melee,
                                        &g_lifePct, &g_eventPeek, &g_eventPop,  &g_unitById};
constexpr sigscan::CacheRow Cache93847[] = {
	{&g_vampire, 0x5b7590}, {&g_bat, 0x5ac1f0},        {&g_fetish, 0x5aec30},    {&g_flee, 0x4a7df0},     {&g_velocity, 0x4a7270},
	{&g_strike, 0x4a7f70},  {&g_idleEvent, 0x4a6e50},  {&g_wander, 0x4a8320},    {&g_finder, 0x595f80},   {&g_melee, 0x597450},
	{&g_lifePct, 0x34a220}, {&g_eventPeek, 0x4a4800},  {&g_eventPop, 0x4a4460},  {&g_unitById, 0x48fe80}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 14}};
// Everything the part reads: its own entries, the shared AI helpers, the unit's seed, room and level, the record offsets
sigscan::Entry* const g_uses[] = {&g_vampire, &g_bat,       &g_fetish,   &g_flee,     &g_velocity,           &g_strike,
                                  &g_idleEvent, &g_wander,  &g_finder,   &g_melee,    &g_lifePct,            &g_eventPeek,
                                  &g_eventPop, &g_unitById, &own_sigs::SetSkillLevel, &d2r::sig::UnitStat, &d2r::sig::AiIdle,        &d2r::sig::AiAttack,   &d2r::sig::AiApproach,
                                  &d2r::sig::AiUseSkill,    &d2r::sig::UnitSeed,      &d2r::sig::UnitRoom,   &d2r::sig::RoomLevelId,
                                  &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"ai100hard", g_uses, g_ownEntries, Caches};

template <typename T>
auto Fld(const uint8_t* p, int off) noexcept -> T {
	return d2r::At<T>(p, off);
}

struct Ctx {
	uint8_t* c;
	auto State() const noexcept -> uint8_t* { return Fld<uint8_t*>(c, 0); }
	auto Target() const noexcept -> Unit* { return Fld<Unit*>(c, 0x10); }
	auto Dist() const noexcept -> int32_t { return Fld<int32_t>(c, 0x20); }
	auto Flag() const noexcept -> int32_t { return Fld<int32_t>(c, 0x24); }
	auto Rec() const noexcept -> const uint8_t* { return Fld<const uint8_t*>(c, 0x28); }
	auto Diff() const noexcept -> int32_t { return Fld<uint8_t>(c, 0x38); }
	// aipN (1..5) of the record for this difficulty, 1.09d's PN
	auto P(int n) const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x90 + (n - 1) * 6 + Diff() * 2); }
	auto Skill(int n) const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x1c4 + (n - 1) * 2); }  // Sk1..Sk4
	auto Anim(int n) const noexcept -> uint8_t { return Fld<uint8_t>(Rec(), 0x1d4 + (n - 1)); }
	auto Walk() const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x68); }
	auto Run() const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x6a); }
};

int32_t& S44(uint8_t* st) noexcept { return *reinterpret_cast<int32_t*>(st + 0x44); }
int32_t& S48(uint8_t* st) noexcept { return *reinterpret_cast<int32_t*>(st + 0x48); }

auto Roll(Unit* unit, uint32_t n) noexcept -> int32_t {
	auto* seed = d2r::Engine<Fn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(unit);
	return static_cast<int32_t>(d2r::RandomBelow(seed, n));
}

void Idle(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, n); }
void IdleEvent(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(g_idleEvent)(g, u, n); }
void Mode(Game* g, Unit* u, int mode, Unit* t) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, int, Unit*>>(d2r::sig::AiAttack)(g, u, mode, t);
}
void Approach(Game* g, Unit* u, Unit* t, int mode) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(d2r::sig::AiApproach)(g, u, t, mode);
}
void Strike(Game* g, Unit* u, Unit* t, int mode) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(g_strike)(g, u, t, mode, 0);
}
void Velocity(Unit* u, int mode, int v) noexcept { d2r::Engine<Fn<void, Unit*, int, int, int>>(g_velocity)(u, mode, v, 0); }
auto Flee(Game* g, Unit* u, Unit* t, int mode, int flag) noexcept -> bool {
	return d2r::Engine<Fn<int32_t, Game*, Unit*, Unit*, int, int>>(g_flee)(g, u, t, mode, flag) != 0;
}
void Wander(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(g_wander)(g, u, n); }
auto Melee(Unit* u) noexcept -> bool { return d2r::Engine<Fn<int32_t, Unit*>>(g_melee)(u) != 0; }
auto LifePct(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(g_lifePct)(u); }
// The nearest other target and its distance (dist stays large when none)
auto Finder(Game* g, Unit* u, int32_t* dist) noexcept -> Unit* {
	return d2r::Engine<Fn<Unit*, Game*, Unit*, int32_t*, int32_t*>>(g_finder)(g, u, dist, nullptr);
}
// Skill n (1..4) of the record at the target, with the animation byte D2R's own data carries for it. 1.09d casts all
// with mode 7 (docs/differences.md). VampireMissile (Sk4, patches/337) is set to the monster's level first: its missile
// takes the skill's level, and 1.09d's has the monster's.
void Cast(Game* g, Unit* u, const Ctx& x, int n, Unit* t) noexcept {
	if (x.Skill(n) == SkillVampireMissile) {
		const int level = d2r::Engine<Fn<int32_t, Unit*, int32_t, int32_t>>(d2r::sig::UnitStat)(u, StatLevel, 0);
		d2r::Engine<Fn<void, Unit*, int, int, int, const char*, int>>(own_sigs::SetSkillLevel)(u, SkillVampireMissile, level, 0,
		                                                                                      __FILE__, __LINE__);
	}
	d2r::Engine<Fn<void, Game*, Unit*, uint8_t, int, Unit*, int, int, int>>(d2r::sig::AiUseSkill)(g, u, x.Anim(n), x.Skill(n), t, 0, 0, 0);
}

// One log line the first time (and at 100, 10,000...) a branch is taken: the game-check proof.
std::atomic<uint32_t> g_hits[24];
bool g_trace = false;
void Hit(int slot, const char* what) noexcept {
	if (g_trace || plog::Sample(g_hits[slot])) {
		plog::Info("ai100hard: %s (%u so far)", what, g_hits[slot].load());
	}
}

// Vampire family: the shot at the nearest (Sk1 half, Sk4 half), or the strike when nothing is near
void ShootNearest(Game* g, Unit* u, const Ctx& x, Unit* nearest) noexcept {
	Hit(0, "Vampire shoots at the nearest");
	Cast(g, u, x, ai100hard::VampShotIsSk1(Roll(u, 100)) ? 1 : 4, nearest);
}

void Vampire(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	auto* st = x.State();
	int32_t& s = S44(st);
	int32_t& minDist = S48(st);
	Unit* const t = x.Target();
	if (t == nullptr) {
		s &= ~ai100hard::VampContact;
		Idle(g, u, 10);
		return;
	}
	const int32_t dist = x.Dist();
	const int32_t flags = x.P(5);
	const bool b1 = (flags & 1) != 0, b2 = (flags & 2) != 0;
	int32_t nearestDist = 0x7fffffff;
	Unit* const nearest = Finder(g, u, &nearestDist);
	if (Melee(u)) {
		s |= ai100hard::VampContact;
		minDist = ai100hard::VampMinDist(minDist, dist);
		if (x.Flag() != 0) {
			if (Roll(u, 100) > 0x1e || !b1) {
				Hit(1, "Vampire melee, mode 4");
				Mode(g, u, 4, t);
				return;
			}
			Hit(2, "Vampire melee, shot at the target");
			Cast(g, u, x, ai100hard::VampShotIsSk1(Roll(u, 100)) ? 1 : 4, t);
			return;
		}
	}
	const int32_t life = LifePct(u);
	if ((s & ai100hard::VampEngaged) != 0) {
		if (ai100hard::VampRecovers(life)) {
			s &= ~ai100hard::VampEngaged;
			Approach(g, u, t, 7);
			return;
		}
		if (ai100hard::VampFleesNow(dist, minDist)) {
			Velocity(u, 0, ai100hard::VampRunBonus(x.Walk(), x.Run()));
			if (Flee(g, u, t, 8, 1)) {
				Hit(3, "Vampire runs from a low-life fight");
				return;
			}
		}
		if (dist >= x.P(3) || Roll(u, 100) >= x.P(2)) {
			Idle(g, u, 0xf);
			return;
		}
		if (Roll(u, 100) < 0x15 && b2) {
			Cast(g, u, x, 2, t);
			return;
		}
		if (nearestDist > 0x14 || !b1) {
			if (b2) {
				Cast(g, u, x, 2, t);
			} else {
				Idle(g, u, 0xf);
			}
			return;
		}
		if (nearest == nullptr) {
			Strike(g, u, t, 4);
			return;
		}
		ShootNearest(g, u, x, nearest);
		return;
	}
	if (ai100hard::VampEngages(life)) {
		s |= ai100hard::VampEngaged;
		if (Flee(g, u, t, 8, 0)) {
			Hit(4, "Vampire flees at low life");
			return;
		}
	}
	if (x.Flag() != 0) {
		s |= ai100hard::VampContact;
		if (Roll(u, 100) < x.P(1)) {
			if (Roll(u, 100) > 0x1e || !b1) {
				Mode(g, u, 4, t);
				return;
			}
			if (nearest != nullptr) {
				ShootNearest(g, u, x, nearest);
				return;
			}
		}
		if (Roll(u, 100) < 0x21) {
			Strike(g, u, t, 4);
		} else {
			Idle(g, u, 0xf);
		}
		return;
	}
	if (dist >= x.P(3)) {
		if ((s & ai100hard::VampContact) == 0) {
			Idle(g, u, 0xf);
		} else {
			Approach(g, u, t, 7);
		}
		return;
	}
	s |= ai100hard::VampContact;
	if (Roll(u, 100) >= x.P(2)) {
		if (dist > 10) {
			Approach(g, u, t, 7);
		} else if (Roll(u, 100) < 0x21) {
			Strike(g, u, t, 4);
		} else if (dist < 5 && Roll(u, 100) < 0x32) {
			Flee(g, u, t, 8, 0);
		} else {
			Idle(g, u, 10);
		}
		return;
	}
	const int32_t weight = ai100hard::VampWeight(flags);
	const int32_t roll = weight == 0 ? 0 : Roll(u, static_cast<uint32_t>(weight));
	void* const room = d2r::Engine<Fn<void*, Unit*>>(d2r::sig::UnitRoom)(u);
	const int32_t level = room != nullptr ? d2r::Engine<Fn<int32_t, void*>>(d2r::sig::RoomLevelId)(room) : -1;
	switch (ai100hard::VampPick(roll, ai100hard::ActOne(level), nearestDist, flags)) {
		case ai100hard::Pick::ShootNearest:
			if (nearest == nullptr) {
				Strike(g, u, t, 4);
			} else {
				ShootNearest(g, u, x, nearest);
			}
			return;
		case ai100hard::Pick::Sk2:
			Hit(5, "Vampire casts Sk2 (weighted pick)");
			Cast(g, u, x, 2, t);
			return;
		case ai100hard::Pick::Sk3:
			Hit(6, "Vampire casts Sk3 (weighted pick)");
			Cast(g, u, x, 3, t);
			return;
		case ai100hard::Pick::Approach:
			Approach(g, u, t, 7);
			return;
	}
}

// BatDemon: Fiend, BloodDiver, DarkFamiliar. States at +0x44: 0 and 4 start, 1 hover, 2 circle, 3 attack.
void BatDemon(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	auto* st = x.State();
	int32_t& s = S44(st);
	int32_t& fled = S48(st);
	Unit* const t = x.Target();
	const int32_t dist = x.Dist();
	if (s == 0 || s == 4) {
		Hit(7, "BatDemon starts, no speed boost");
		Mode(g, u, 10, nullptr);
		IdleEvent(g, u, 8);
		s = 1;
		return;
	}
	const int32_t life = LifePct(u);
	if (s == 1) {
		const bool melee = Melee(u);
		if (ai100hard::BatAttacks(melee, t != nullptr, !melee && t != nullptr ? Roll(u, 100) : 0, dist, life)) {
			Mode(g, u, 9, nullptr);
			s = 2;
			return;
		}
		Mode(g, u, 0xb, nullptr);
		IdleEvent(g, u, 8);
		return;
	}
	if (s == 2) {
		if (ai100hard::BatCanFlee(fled, life) && ai100hard::BatFleeRoll(Roll(u, 100))) {
			Hit(8, "BatDemon flees (cap 20)");
			Flee(g, u, t, 0xc, 0);
			s = 4;
			fled += 1;
			return;
		}
		if (ai100hard::BatWanders(Roll(u, 100))) {
			Wander(g, u, 6);
			return;
		}
		if (ai100hard::BatAppro(dist)) {
			Approach(g, u, t, 0);
			s = 3;
			return;
		}
		Idle(g, u, 0x1e);
		return;
	}
	if (s == 3) {
		if (x.Flag() == 0) {
			Approach(g, u, t, 0);
			return;
		}
		if (Roll(u, 100) < 0x32) {
			Hit(9, "BatDemon attack 2");
			Mode(g, u, 5, t);
			return;
		}
		if (life < 0x1e && Roll(u, 100) < 0x21) {
			Flee(g, u, t, 0xc, 0);
			s = 2;
			return;
		}
		if (Roll(u, 100) < 0x42) {
			Mode(g, u, 4, t);
			return;
		}
		Idle(g, u, 0x1e);
		return;
	}
	// A state no code sets: 1.09d approaches when close and says nothing else
	if (dist < 0xf) {
		Approach(g, u, t, 0);
		s = 3;
		return;
	}
	Idle(g, u, 0x1e);
}

// Fetish: Fetish, Flayer, RatMan. States at +0x44: 0 chase, 1 skirmish, 2 retreat; counter at +0x48.
void Fetish(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	auto* st = x.State();
	int32_t& s = S44(st);
	int32_t& n = S48(st);
	Unit* const t = x.Target();
	if (t == nullptr) {
		s = 0;
		Idle(g, u, 10);
		return;
	}
	const int32_t life = LifePct(t);
	// A pack mate's alarm (event 1 or 10, D2R's own numbers): run to it
	if (auto* ev = d2r::Engine<Fn<uint8_t*, Unit*>>(g_eventPeek)(u); ev != nullptr) {
		const int32_t type = Fld<int32_t>(ev, 0x10);
		const auto ref = ai100hard::AlarmUnit(ev);
		Unit* const mate = (type == 1 || type == 10) ? d2r::Engine<Fn<Unit*, Game*, int32_t, int32_t>>(g_unitById)(g, ref.type, ref.id) : nullptr;
		if (mate != nullptr) {
			Hit(10, "Fetish runs to a pack mate's alarm");
			s = 0;
			n = 0;
			Velocity(u, 0xd, 0x32);
			Approach(g, u, mate, 0);
			d2r::Engine<Fn<void, Game*, Unit*>>(g_eventPop)(g, u);
			return;
		}
		d2r::Engine<Fn<void, Game*, Unit*>>(g_eventPop)(g, u);
	}
	if (x.Flag() != 0 && s != 2) {
		if (s == 0) {
			s = 1;
			n = 0;
		}
		n += 1;
		if (ai100hard::FetishAttackContact(n, life)) {
			Hit(11, "Fetish melee, mode 4");
			Mode(g, u, 4, t);
			return;
		}
		s = 2;
	}
	if (s == 0) {
		Velocity(u, 0xd, 0x32);
		Approach(g, u, t, 7);
		return;
	}
	if (s == 1) {
		n += 1;
		if (ai100hard::FetishCalmsDown(n, life)) {
			s = 2;
		}
	} else if (s == 2) {
		if (x.Dist() < 0xd) {
			Velocity(u, 2, 0x32);
			if (Flee(g, u, t, 0xe, 1)) {
				Hit(12, "Fetish retreats");
				return;
			}
		} else if (ai100hard::FetishStrikes(Roll(u, 100))) {
			Strike(g, u, t, 4);
			return;
		}
		s = 0;
	}
	Idle(g, u, 10);
}

struct Hook {
	const char* name;
	sigscan::Entry* entry;
	uint8_t bytes[20];  // the first whole instructions of each think function, checked against the image
	AiFn hook;
};

const Hook Hooks[] = {
	{"Vampire", &g_vampire, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x60}, Vampire},
	{"BatDemon", &g_bat, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40}, BatDemon},
	{"Fetish", &g_fetish, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40}, Fetish},
};

}  // namespace

void InstallAi100Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	char on[128] = "";
	char bad[128] = "";
	auto add = [](char* list, size_t cap, const char* name) noexcept {
		const size_t n = std::strlen(list);
		std::snprintf(list + n, cap - n, "%s%s", n ? ", " : "", name);
	};
	g_trace = off_switch::Off("ai100trace");
	for (const auto& h : Hooks) {
		void* original = nullptr;  // each AI is replaced whole: the original is not called
		if (context->InstallInlineHook(h.entry->rva, h.bytes, sizeof(h.bytes), reinterpret_cast<void*>(h.hook), &original)) {
			add(on, sizeof(on), h.name);
		} else {
			add(bad, sizeof(bad), h.name);
		}
	}
	std::snprintf(report, size, "%s: %s%s%s", bad[0] ? "partly on" : "on", on, bad[0] ? "; bytes differ, left as D2R: " : "", bad);
}
