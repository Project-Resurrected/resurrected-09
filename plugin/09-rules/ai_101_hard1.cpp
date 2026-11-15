// ai_101_hard1: monster AI part ai101hard1 (#263): ZakarumPriest (cantor1..6) and HighPriest (councilmember1..3, baalhighpriest)
// play as 1.09d. One hook each (replaces D2R's think; a unit with no target runs D2R's own), each can fail alone.
//
// Each hook is a D2R AI think function (game, unit, ctx). D2R ctx: +0x00 state block, +0x10 target, +0x24 int flag (melee
// contact), +0x28 monstats record, +0x38 byte difficulty. aipN of the record is 1.09d's PN (#93). The 1.09d state fields
// (+0x14/+0x18/+0x1c) live at D2R's +0x44/+0x48 (D2R's own timers there are not used by this port). 1.09d D2Game rvas and the
// per-row status: docs/differences.md "Monster AI: ai101hard1".
//
// Every engine function is a signature entry (own_sigs.h; AGENTS.md "Engine addresses"): the D2R rva in a comment is the
// build 93847 image, the 1.09d one the D2Game function it matches.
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

namespace ai101hard1 {

// Pure decisions (tests/ai_101_hard1_test.cpp).

// ZakarumPriest (1.09d 0x92070). Teleport away: busy or in melee contact, below 33% life, and the timer ran out.
constexpr int32_t TeleportLife = 33;
constexpr int32_t TimerBase = 25, TimerSpan = 25;  // timer = 25 + rand(25)
auto PriestTeleports(bool busyOrMelee, int32_t lifePct, int32_t timer) noexcept -> bool {
	return busyOrMelee && lifePct < TeleportLife && timer <= 0;
}
// P1 grows by (100 - life) / 8 while the priest is hurt (0 < life < 100)
auto PriestP1(int32_t p1, int32_t lifePct) noexcept -> int32_t {
	return lifePct > 0 && lifePct < 100 ? p1 + ((100 - lifePct) >> 3) : p1;
}
// The teleport target: the target's tile, then the same distance again past it (four times when in melee contact)
auto PastTarget(int32_t own, int32_t target, bool melee) noexcept -> int32_t { return target + (target - own) * (melee ? 4 : 1); }
// Ally to heal: a Zealot or Cantor (classes 235..241, the 1.09d ids), alive, hurt to 60% or less, not at full life, within 36.
// The metric is unsigned in 1.09d.
auto PriestCandidate(bool isSelf, int32_t type, bool ally, int32_t alignment, int32_t cls, int32_t mode, int32_t lifePct, bool full,
                     int32_t dist) noexcept -> bool {
	return !isSelf && type == 1 && ally && alignment != 2 && cls >= 235 && cls <= 241 && mode != 0 && mode != 12 && lifePct <= 60 &&
	       !full && static_cast<uint32_t>(dist) < 36;
}

// HighPriest (1.09d 0x92430). Heal candidate: hurt to 75% or less, within 30, and hurt worse than the best so far.
constexpr int32_t HydraBelow = 40, HealBelow = 80;  // state 2 roll: hydra under 40, heal under 80, else idle
constexpr int32_t RegroupCap = 5;
auto HighCandidate(int32_t type, bool ally, int32_t alignment, int32_t mode, int32_t lifePct, bool full, int32_t dist,
                   int32_t best) noexcept -> bool {
	return type == 1 && ally && alignment != 2 && mode != 0 && mode != 12 && lifePct <= 75 && !full &&
	       static_cast<uint32_t>(dist) < 30 && best > lifePct;
}
auto HighSteps(int32_t roll, int32_t p2, int32_t lifePct) noexcept -> bool { return roll < p2 && lifePct < 99; }
auto HighRegroups(int32_t lifePct, int32_t p4, int32_t count) noexcept -> bool { return lifePct < p4 && count < RegroupCap; }

}  // namespace ai101hard1

namespace {

using Unit = void;
using Game = void;
using AiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

// 09's own entries: the pattern is the function's first bytes (rip-relative displacements wild), found exactly once on 93847
// (tools/address_scan.py); the cache rows give the RVA on each known build. The 1.09d D2Game rva is the function it matches.
sigscan::Entry g_zakThink {"Ai101ZakarumPriest", "ai101hard1", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 20 55 56 57 41 54 41 55 41 56 41 57 48 81 ec d0 00 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4 48 89 "
                           "84 24 c0 00 00 00 41 8b 40 24"};
sigscan::Entry g_highThink {"Ai101HighPriest", "ai101hard1", sigscan::Kind::Code, 0, 0,
                            "48 89 5c 24 20 55 56 57 41 54 41 55 41 56 41 57 48 81 ec 00 01 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4 48 89 "
                            "84 24 f0 00 00 00"};
// (game, unit, target, mode, 0): 1.09d 0x8dbb0 (the strike that closes in on the target)
sigscan::Entry g_strike {"Ai101Strike", "ai101hard1", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 48 89 6c 24 18 56 57 41 56 48 83 ec 40 4c 8b f1"};
// (game, unit, target, 6, 1): 1.09d 0x8d750
sigscan::Entry g_approachRun {"Ai101ApproachRun", "ai101hard1", sigscan::Kind::Code, 0, 0, "48 89 5c 24 20 57 41 56 41 57 48 83 ec 40 45 0f b6 f1"};
// (game, unit, frames): 1.09d 0x8d8d0
sigscan::Entry g_wander {"Ai101Wander", "ai101hard1", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 41 56 41 57 48 83 ec 40 41 0f b6 e8"};
// (game, unit, out, callback, 1): 1.09d 0xa4c50, runs the callback (game, self, candidate, out) on each unit near
sigscan::Entry g_search {"Ai101Search", "ai101hard1", sigscan::Kind::Code, 0, 0, "40 55 53 56 57 41 54 41 56 41 57 48 8d 6c 24 e1 48 81 ec 90 00 00 00 49 8b d9"};
// (unit) -> 1 when it is in a mode that cannot act (1.09d 0xa59b0); (unit, target) -> 1 when it has a clear line (1.09d 0xa59a0)
sigscan::Entry g_busy {"Ai101Busy", "ai101hard1", sigscan::Kind::Code, 0, 0, "48 83 ec 28 e8 ?? ?? ?? ?? 83 c0 fd"};
sigscan::Entry g_clear {"Ai101Clear", "ai101hard1", sigscan::Kind::Code, 0, 0, "48 83 ec 28 41 b8 04 00 00 00"};
// (game, unit, skill, target, x, y) -> 1 when the skill can be used there (1.09d 0x8f510)
sigscan::Entry g_castable {"Ai101Castable", "ai101hard1", sigscan::Kind::Code, 0, 0, "48 89 5c 24 10 48 89 6c 24 20 56 57 41 54 41 56 41 57 48 83 ec 50 4c 8b f9"};
// (self, candidate) -> 1 when allied (D2Common 10563)
sigscan::Entry g_ally {"Ai101Ally", "ai101hard1", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 57 48 83 ec 20 48 8b fa 48 85 c9"};
// (self, candidate) -> 1.09d's distance metric: max + min/2 less the size of self (1.09d 0xa4150)
sigscan::Entry g_dist {"Ai101Dist", "ai101hard1", sigscan::Kind::Code, 0, 0, "48 89 5c 24 10 48 89 6c 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 83 ec 20 48 8b da"};
// (unit, skill, level, flag, file, line): D2R's set-skill-base-level (1.09d D2Common 10953); 1.09d sets MissileSkill1 to 170
sigscan::Entry g_setSkillLevel {"Ai101SetSkillLevel", "ai101hard1", sigscan::Kind::Code, 0, 0,
                                "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 48 83 ec 30 41 8b e8"};
sigscan::Entry* const g_ownEntries[] = {&g_setSkillLevel, &g_zakThink, &g_highThink, &g_strike, &g_approachRun, &g_wander, &g_search,
                                        &g_busy,     &g_clear,     &g_castable, &g_ally,       &g_dist};
constexpr sigscan::CacheRow Cache93847[] = {{&g_setSkillLevel, 0x33efb0}, {&g_zakThink, 0x5b9cc0}, {&g_highThink, 0x5be300}, {&g_strike, 0x4a7f70},
                                            {&g_approachRun, 0x4a7df0}, {&g_wander, 0x4a8320}, {&g_search, 0x596340},
                                            {&g_busy, 0x597450},     {&g_clear, 0x597470},     {&g_castable, 0x5a7510},
                                            {&g_ally, 0x2f32d0},     {&g_dist, 0x596720}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 12}};
sigscan::Entry* const g_uses[] = {&g_setSkillLevel, &g_zakThink,  &g_highThink,        &g_strike,          &g_approachRun,       &g_wander,
                                  &g_search,    &g_busy,             &g_clear,           &g_castable,          &g_ally,
                                  &g_dist,      &d2r::sig::AiIdle,   &d2r::sig::AiSetDelay, &d2r::sig::AiAttack, &d2r::sig::AiApproach,
                                  &d2r::sig::AiUseSkill, &d2r::sig::UnitSeed, &d2r::sig::UnitStat, &d2r::sig::UnitMaxLife,
                                  &d2r::sig::UnitClassOf, &d2r::sig::UnitModeOf, &d2r::sig::UnitCoords, &d2r::sig::UnitAlignment,
                                  &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"ai101hard1", g_uses, g_ownEntries, Caches};

template <typename T>
auto Fld(const uint8_t* p, int off) noexcept -> T {
	return d2r::At<T>(p, off);
}

struct Ctx {
	uint8_t* c;
	auto State() const noexcept -> uint8_t* { return Fld<uint8_t*>(c, 0); }
	auto Target() const noexcept -> Unit* { return Fld<Unit*>(c, 0x10); }
	auto Melee() const noexcept -> bool { return Fld<int32_t>(c, 0x24) != 0; }
	auto Rec() const noexcept -> const uint8_t* { return Fld<const uint8_t*>(c, 0x28); }
	auto Diff() const noexcept -> int32_t { return Fld<uint8_t>(c, 0x38); }
	// aipN (1..8) of the record for this difficulty, 1.09d's PN.
	auto P(int n) const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x90 + (n - 1) * 6 + Diff() * 2); }
	auto Skill(int n) const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x1c4 + (n - 1) * 2); }
};

// 1.09d's state +0x14 / +0x18 / +0x1c
auto S1(uint8_t* st) noexcept -> int32_t& { return *reinterpret_cast<int32_t*>(st + 0x44); }
auto S2(uint8_t* st) noexcept -> int32_t& { return *reinterpret_cast<int32_t*>(st + 0x48); }

auto Roll(Unit* unit, uint32_t n) noexcept -> int32_t {
	auto* seed = d2r::Engine<Fn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(unit);
	return static_cast<int32_t>(d2r::RandomBelow(seed, n));
}
void Idle(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, n); }
void SetDelay(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiSetDelay)(g, u, n); }
void Attack(Game* g, Unit* u, int mode, Unit* t) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int, Unit*>>(d2r::sig::AiAttack)(g, u, mode, t); }
void Approach(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(d2r::sig::AiApproach)(g, u, t, mode); }
void ApproachRun(Game* g, Unit* u, Unit* t) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(g_approachRun)(g, u, t, 6, 1); }
void Strike(Game* g, Unit* u, Unit* t) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(g_strike)(g, u, t, 4, 0); }
void Wander(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(g_wander)(g, u, n); }
// Mode 8 (S1) for every cast, as 1.09d: the cantor rows carry no Sk*mode
void Cast(Game* g, Unit* u, int skill, Unit* t, int x, int y) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, uint8_t, int, Unit*, int, int, int>>(d2r::sig::AiUseSkill)(g, u, 8, skill, t, x, y, 0);
}
auto Castable(Game* g, Unit* u, int skill, int x, int y) noexcept -> bool {
	return d2r::Engine<Fn<int32_t, Game*, Unit*, int, Unit*, int, int>>(g_castable)(g, u, skill, nullptr, x, y) != 0;
}
auto Busy(Unit* u) noexcept -> bool { return d2r::Engine<Fn<int32_t, Unit*>>(g_busy)(u) != 0; }
auto Clear(Unit* u, Unit* t) noexcept -> bool { return d2r::Engine<Fn<int32_t, Unit*, Unit*>>(g_clear)(u, t) != 0; }
auto Ally(Unit* self, Unit* cand) noexcept -> bool { return d2r::Engine<Fn<int32_t, Unit*, Unit*>>(g_ally)(self, cand) != 0; }
auto Metric(Unit* self, Unit* cand) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*, Unit*>>(g_dist)(self, cand); }
auto Full(Unit* u) noexcept -> bool {
	return d2r::Engine<Fn<int32_t, Unit*, int, int>>(d2r::sig::UnitStat)(u, 6, 0) == d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitMaxLife)(u);
}
auto LifePct(Unit* u) noexcept -> int32_t {
	const int32_t hp = d2r::Engine<Fn<int32_t, Unit*, int, int>>(d2r::sig::UnitStat)(u, 6, 0) >> 8;
	const int32_t max = d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitMaxLife)(u) >> 8;
	return max != 0 ? hp * 100 / max : 0;
}
auto UnitType(Unit* u) noexcept -> int32_t { return d2r::At<int32_t>(u, d2r::rva::UnitType); }
auto Mode(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitModeOf)(u); }
auto Alignment(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitAlignment)(u); }
void Coords(Unit* u, int32_t* xy) noexcept { d2r::Engine<Fn<void, Unit*, int32_t*>>(d2r::sig::UnitCoords)(u, xy); }

// The search out block: the found unit at +0, the best life percent so far at +8 (HighPriest). Zeroed by the caller.
constexpr size_t OutSize = 0x40;
auto Found(const uint8_t* out) noexcept -> Unit* { return *reinterpret_cast<Unit* const*>(out); }
void Search(Game* g, Unit* u, uint8_t* out, void* callback) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, void*, void*, int>>(g_search)(g, u, out, callback, 1);
}

// Search callbacks (game, self, candidate, out). ZakarumPriest 1.09d 0x923a0 keeps the last candidate that passes.
auto PriestCb(Game*, Unit* self, Unit* cand, uint8_t* out) noexcept -> int {
	if (cand != self && UnitType(cand) == 1 && Ally(self, cand) && Alignment(cand) != 2) {
		const int32_t life = LifePct(cand);
		if (ai101hard1::PriestCandidate(false, 1, true, Alignment(cand), d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitClassOf)(cand),
		                                Mode(cand), life, Full(cand), Metric(self, cand))) {
			*reinterpret_cast<Unit**>(out) = cand;
		}
	}
	return 0;
}
// HighPriest 1.09d 0x926a0 keeps the most hurt (life percent, strictly lower), starting from 100.
auto HighCb(Game*, Unit* self, Unit* cand, uint8_t* out) noexcept -> int {
	if (UnitType(cand) == 1 && Ally(self, cand)) {
		auto& best = *reinterpret_cast<int32_t*>(out + 8);
		if (best <= 0) {
			best = 100;
		}
		const int32_t life = LifePct(cand);
		if (ai101hard1::HighCandidate(1, true, Alignment(cand), Mode(cand), life, Full(cand), Metric(self, cand), best)) {
			best = life;
			*reinterpret_cast<Unit**>(out) = cand;
		}
	}
	return 0;
}

// One log line the first time (and at 100, 10,000...) a branch is taken: the game-check proof.
// The test word ai101trace in 09-rules-off.txt logs every hit.
std::atomic<uint32_t> g_hits[16];
bool g_trace = false;
void Hit(int slot, const char* what) noexcept {
	if (g_trace || plog::Sample(g_hits[slot])) {
		plog::Info("ai101hard1: %s (%u so far)", what, g_hits[slot].load());
	}
}

AiFn g_zakOrig = nullptr;
AiFn g_highOrig = nullptr;

// ZakarumPriest (D2R 0x5b9cc0, 1.09d 0x92070). Skills: 1 heal, 2 missile, 3 teleport, 4 blizzard.
void Zak(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	Unit* const t = x.Target();
	if (t == nullptr) {
		g_zakOrig(g, u, raw);
		S1(x.State()) = S2(x.State()) = 0;  // D2R's own frame timers live here; the port reads them as its state
		return;
	}
	auto* st = x.State();
	auto& timer = S1(st);
	auto& flag = S2(st);
	const bool melee = x.Melee();
	const int32_t life = LifePct(u);
	if (x.Skill(3) >= 0 && ai101hard1::PriestTeleports(Busy(u) || melee, life, timer)) {
		timer = ai101hard1::TimerBase + Roll(u, ai101hard1::TimerSpan);
		int32_t own[2], at[2];
		Coords(u, own);
		Coords(t, at);
		const int32_t tx = ai101hard1::PastTarget(own[0], at[0], melee), ty = ai101hard1::PastTarget(own[1], at[1], melee);
		if (Castable(g, u, x.Skill(3), tx, ty)) {
			Hit(0, "ZakarumPriest teleports away (1.09d: hurt under 33%, 25 + rand(25) frames)");
			Cast(g, u, x.Skill(3), nullptr, tx, ty);
			return;
		}
	}
	if (timer > 0) {
		timer -= 1;
	}
	const int32_t p1 = ai101hard1::PriestP1(x.P(1), life);
	if (melee) {
		if (Roll(u, 100) < p1) {
			Hit(1, "ZakarumPriest melee, P1 + (100 - life) / 8 attack");
			Attack(g, u, 4, t);
		} else {
			Strike(g, u, t);
		}
		return;
	}
	uint8_t out[OutSize] = {};
	Search(g, u, out, reinterpret_cast<void*>(PriestCb));
	if (Found(out) != nullptr && Roll(u, 100) < 25) {
		Hit(2, "ZakarumPriest heals a hurt Zealot or Cantor (25%)");
		Cast(g, u, x.Skill(1), Found(out), 0, 0);
		return;
	}
	if (Clear(u, t)) {
		if (Roll(u, 100) < p1) {
			if (flag == 0 && Roll(u, 100) < x.P(2)) {
				Hit(3, "ZakarumPriest blizzard, once until the next P3 roll");
				Cast(g, u, x.Skill(4), t, 0, 0);
				flag = 1;
				return;
			}
			flag = 0;
			if (Roll(u, 100) < x.P(3)) {
				Hit(4, "ZakarumPriest missile on P3, skill raised to level 170 first");
				d2r::Engine<Fn<void, Unit*, int, int, int, const char*, int>>(g_setSkillLevel)(u, x.Skill(2), 170, 0, __FILE__, __LINE__);
				Cast(g, u, x.Skill(2), t, 0, 0);
				return;
			}
			Idle(g, u, 0xc);
			return;
		}
	} else if (Roll(u, 100) < p1 && Roll(u, 100) < x.P(2)) {
		Hit(5, "ZakarumPriest blizzard without a clear line");
		Cast(g, u, x.Skill(4), t, 0, 0);
		return;
	}
	if (Roll(u, 100) < 30) {
		Strike(g, u, t);
	} else {
		Idle(g, u, 0x14);
	}
}

// HighPriest (D2R 0x5be300, 1.09d 0x92430). Skills: 1 hydra, 2 heal. State: 0 calm, 1 closing in, 2 casting.
void High(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	Unit* const t = x.Target();
	if (t == nullptr) {
		g_highOrig(g, u, raw);
		S1(x.State()) = S2(x.State()) = 0;
		return;
	}
	auto* st = x.State();
	auto& s = S1(st);
	auto& count = S2(st);
	const bool melee = x.Melee();
	const int32_t life = LifePct(u);
	if (s == 2) {
		if (melee) {
			Hit(6, "HighPriest in contact while casting: runs in");
			ApproachRun(g, u, t);
			return;
		}
		const int32_t r = Roll(u, 100);
		if (r < ai101hard1::HydraBelow) {
			Hit(7, "HighPriest hydra 5 tiles short of the target (40%)");
			int32_t at[2];
			Coords(t, at);
			Cast(g, u, x.Skill(1), t, at[0] - 5, at[1] - 5);
		} else if (r < ai101hard1::HealBelow) {
			uint8_t out[OutSize] = {};
			Search(g, u, out, reinterpret_cast<void*>(HighCb));
			if (Found(out) != nullptr) {
				Hit(8, "HighPriest heals the most hurt ally (40%)");
				Cast(g, u, x.Skill(2), Found(out), 0, 0);
			} else {
				Idle(g, u, 0xc);
			}
		} else {
			Idle(g, u, 0xc);
		}
		s = 0;
		return;
	}
	if (melee) {
		if (s == 0 && Roll(u, 100) < x.P(1)) {
			Hit(9, "HighPriest melee, mode 4 on P1");
			Attack(g, u, 4, t);
			return;
		}
		if (s == 1 || Roll(u, 100) < x.P(3)) {
			Hit(10, "HighPriest melee, mode 8 attack");
			Attack(g, u, 8, t);
			s = 0;
			return;
		}
	}
	if (ai101hard1::HighSteps(Roll(u, 100), x.P(2), life)) {
		Hit(11, "HighPriest starts casting on P2");
		s = 2;
		Idle(g, u, 8);
		return;
	}
	if (ai101hard1::HighRegroups(life, x.P(4), count)) {
		Hit(12, "HighPriest runs in while hurt (P4, at most 5 times)");
		s = 1;
		ApproachRun(g, u, t);
		SetDelay(g, u, 0x20);
		count += 1;
		return;
	}
	if (melee) {
		s = 1;
		Idle(g, u, 0xc);
		return;
	}
	if (s == 0) {
		Approach(g, u, t, 7);
		return;
	}
	s = 0;
	Wander(g, u, 0xc);
}

// First 8 bytes of both D2R think functions (whole instructions, none position dependent):
// mov [rsp+0x20],rbx / push rbp / push rsi / push rdi
constexpr uint8_t ThinkEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57};

struct Hook {
	const char* name;
	sigscan::Entry* entry;
	AiFn hook;
	AiFn* original;
};
Hook Hooks[] = {{"ZakarumPriest", &g_zakThink, Zak, &g_zakOrig}, {"HighPriest", &g_highThink, High, &g_highOrig}};

}  // namespace

void InstallAi101Hard1(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	char on[128] = "";
	char bad[128] = "";
	auto add = [](char* list, size_t cap, const char* name) noexcept {
		const size_t n = std::strlen(list);
		std::snprintf(list + n, cap - n, "%s%s", n ? ", " : "", name);
	};
	g_trace = off_switch::Off("ai101trace");
	for (const auto& h : Hooks) {
		// the part runs only when its `uses` all resolved
		if (context->InstallInlineHook(h.entry->rva, ThinkEntry, sizeof(ThinkEntry), reinterpret_cast<void*>(h.hook),
		                               reinterpret_cast<void**>(h.original))) {
			add(on, sizeof(on), h.name);
		} else {
			add(bad, sizeof(bad), h.name);
		}
	}
	std::snprintf(report, size, "%s: %s%s%s", bad[0] ? "partly on" : "on", on, bad[0] ? "; bytes differ, left as D2R: " : "", bad);
}
