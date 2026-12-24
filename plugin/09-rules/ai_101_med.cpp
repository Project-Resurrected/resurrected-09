// ai_101_med: monster AI part ai101med (#262): CorruptArcher, CorruptLancer, Megademon, FrogDemon and Regurgitator play as 1.09d,
// one hook each (each can fail alone). ElementalBeast (unused in 1.09d's data) and VileMother (data rows in merge/ai-slot-map.tsv)
// have no hook; see docs/differences.md, block "Monster AI: ai101med".
//
// Every function below is a D2R AI think function (game, unit, ctx). D2R ctx: +0x00 state block (state +0x44, counter +0x48 or
// FrogDemon state +0x4c), +0x10 target, +0x20 int dist, +0x24 int flag (melee contact), +0x28 monstats record, +0x30 pointer to
// the class's second record (byte +0xe is the run animation), +0x38 byte difficulty. aipN of the record is 1.09d's PN (#93).
//
// Class gate: 1.09d has monster classes 0..575. D2R's own monsters (class >= 576) that use these AIs keep D2R's think (the
// original function is called), because 1.09d never had them.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai101med {

// Pure decisions (tests/ai_101_med_test.cpp).

constexpr int32_t LastClassOf109d = 575;
auto IsClassOf109d(int32_t classId) noexcept -> bool { return classId >= 0 && classId <= LastClassOf109d; }

// CorruptArcher 0x95a90. Retreat roll P4 + 10 * difficulty (D2R: P4), run-in distance 20 - 3 * difficulty (D2R: aip5 = 0, any
// distance), back-off past 10 (D2R: aip8 = 12), shot at range under 6, no skill casts.
constexpr int32_t ArcherNearDist = 6, ArcherBackDist = 10, ArcherNoTargetStrikePct = 50;
auto ArcherRetreatPct(int32_t p4, int32_t difficulty) noexcept -> int32_t { return p4 + 10 * difficulty; }
auto ArcherRunDist(int32_t difficulty) noexcept -> int32_t { return 20 - 3 * difficulty; }

// CorruptLancer 0x96150. Charge past 15 (D2R: aip5 = 0, any distance); out of contact, after the aip1 roll, a charge on
// 15 * difficulty percent, else a step back of 3.
constexpr int32_t LancerChargeDist = 15, LancerBackDist = 3;
auto LancerChargePct(int32_t difficulty) noexcept -> int32_t { return 15 * difficulty; }

// Megademon 0x94330. Out of contact: approach on 80%, else idle 10. In contact: melee on aip1, else the skill (0xb2, mode 8).
constexpr int32_t MegaApproachPct = 80, MegaIdleFrames = 10, MegaSkill = 0xb2, MegaSkillMode = 8;

// FrogDemon 0x91550, state 2 (surfaced). One roll: in contact the cumulative aip1, +20, +25, +30 pick melee 4, melee 5, strike 3,
// approach, else idle 0x19; out of contact (dist < 12 and roll < aip2: melee 5), roll < 66 step back 4, else strike 4.
enum class FrogContact { Melee4, Melee5, Strike3, Approach, Idle };
auto FrogContactStep(int32_t roll, int32_t p1) noexcept -> FrogContact {
	if (roll < p1) {
		return FrogContact::Melee4;
	}
	if (roll < p1 + 20) {
		return FrogContact::Melee5;
	}
	if (roll < p1 + 25) {
		return FrogContact::Strike3;
	}
	return roll < p1 + 30 ? FrogContact::Approach : FrogContact::Idle;
}
enum class FrogFar { Melee5, Back4, Strike4 };
constexpr int32_t FrogMeleeDist = 12, FrogBackPct = 66, FrogNoTargetIdle = 0x20, FrogContactIdle = 0x19;
auto FrogFarStep(int32_t dist, int32_t roll, int32_t p2) noexcept -> FrogFar {
	if (dist < FrogMeleeDist && roll < p2) {
		return FrogFar::Melee5;
	}
	return roll < FrogBackPct ? FrogFar::Back4 : FrogFar::Strike4;
}
// State 0 (submerged): past 0x20 it dives (D2R: past 0xc); closer it surfaces when it can (D2R then also checked the spot).
constexpr int32_t FrogDiveDist = 0x20, FrogWaitIdle = 8;
auto FrogDives(int32_t dist) noexcept -> bool { return dist > FrogDiveDist; }

// Regurgitator 0x9a9a0. State machine over the whole life; the corpse id and the retry count share one field (1.09d's quirk:
// +0x18 holds both, and each retry adds 1 to the id).
constexpr int32_t RegNearRollPct = 20, RegNearRadius = 2, RegFarRadius = 24, RegArrived = 2, RegMaxRetries = 6, RegIdle = 8;
auto RegArrivedAtCorpse(int32_t dist) noexcept -> bool { return dist <= RegArrived; }
auto RegRetries(int32_t field) noexcept -> bool { return field < RegMaxRetries; }
// What the shared field becomes after a retry step: the old id plus 1.
auto RegFieldAfterRetry(int32_t field) noexcept -> int32_t { return field + 1; }
// The state after the P5 roll (states 0 and 1 only) finds a corpse (2), or none (0).
auto RegSearchState(bool found) noexcept -> int32_t { return found ? 2 : 0; }
auto RegSearchStarts(int32_t state) noexcept -> bool { return state == 0 || state == 1; }

}  // namespace ai101med

namespace {

using Unit = void;
using Game = void;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

constexpr uint64_t RvaSeed = 0x34a1e0, RvaFinder = 0x595f80, RvaSearch = 0x596340, RvaSearchCb = 0x5baad0;
constexpr uint64_t RvaIdle = 0x4a6d10, RvaIdleAfter = 0x4a6e50, RvaMode = 0x4a78e0, RvaApproach = 0x4a8740;
constexpr uint64_t RvaCast = 0x4a7bc0, RvaVelocity = 0x4a7270, RvaFlee = 0x4a7df0, RvaBack = 0x4a8700, RvaStrike = 0x4a7f70;
constexpr uint64_t RvaRunApproach = 0x4a74d0, RvaRanged = 0x4a7320, RvaWander = 0x4a8320;
constexpr uint64_t RvaMonsterState = 0x597450, RvaHasState = 0x3351b0, RvaRemoveState = 0x3354c0;
constexpr uint64_t RvaRunObj = 0x34ae80, RvaRunSet = 0x342890, RvaEmergeOk = 0x5bafb0;
constexpr uint64_t RvaUnitMode = 0x34ab60, RvaUnitId = 0x34a330, RvaFindById = 0x48fe80, RvaUnitDist = 0x5ab610;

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
	auto Rec2() const noexcept -> const uint8_t* { return Fld<const uint8_t*>(c, 0x30); }
	auto Diff() const noexcept -> int32_t { return Fld<uint8_t>(c, 0x38); }
	auto P(int n) const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x90 + (n - 1) * 6 + Diff() * 2); }
	auto Skill2() const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x1c6); }
	auto Anim2() const noexcept -> uint8_t { return Fld<uint8_t>(Rec(), 0x1d5); }
};

auto Roll(Unit* unit, uint32_t n) noexcept -> int32_t {
	auto* seed = d2r::Engine<Fn<uint32_t*, Unit*>>(RvaSeed)(unit);
	return static_cast<int32_t>(d2r::RandomBelow(seed, n));
}

void Idle(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(RvaIdle)(g, u, n); }
void IdleAfter(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(RvaIdleAfter)(g, u, n); }
void Mode(Game* g, Unit* u, int mode, Unit* t) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int, Unit*>>(RvaMode)(g, u, mode, t); }
void Approach(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(RvaApproach)(g, u, t, mode); }
void Back(Game* g, Unit* u, Unit* t, int dist) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(RvaBack)(g, u, t, dist); }
void Strike(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(RvaStrike)(g, u, t, mode, 0); }
void Velocity(Unit* u, int mode, int v) noexcept { d2r::Engine<Fn<void, Unit*, int, int, int>>(RvaVelocity)(u, mode, v, 0); }
void RunApproach(Game* g, Unit* u, Unit* t, int arg) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(RvaRunApproach)(g, u, t, arg); }
void Wander(Game* g, Unit* u, int r) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(RvaWander)(g, u, r); }
auto Flee(Game* g, Unit* u, Unit* t, int dist, int flag) noexcept -> int {
	return d2r::Engine<Fn<int, Game*, Unit*, Unit*, int, int>>(RvaFlee)(g, u, t, dist, flag);
}
void Cast(Game* g, Unit* u, uint8_t anim, int skill, Unit* t) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, uint8_t, int, Unit*, int, int, int>>(RvaCast)(g, u, anim, skill, t, 0, 0, 0);
}
// The nearest target; it also refreshes dist.
auto Finder(Game* g, Unit* u, int32_t* dist) noexcept -> Unit* {
	return d2r::Engine<Fn<Unit*, Game*, Unit*, int32_t*, int32_t*>>(RvaFinder)(g, u, dist, nullptr);
}
auto MonsterState(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(RvaMonsterState)(u); }

// The run animation prepared before a run-in (D2R 0x5ad600 and 0x5ad9e0 do the same call pair).
void PrepareRun(const Ctx& x, Unit* u, uint8_t* arg) noexcept {
	*arg = Fld<uint8_t>(x.Rec2(), 0xe);
	auto* obj = d2r::Engine<Fn<void*, Unit*>>(RvaRunObj)(u);
	d2r::Engine<Fn<void, void*, uint8_t>>(RvaRunSet)(obj, *arg);
}

// The test word ai101trace in 09-rules-off.txt logs every hit.
bool g_trace = false;
std::atomic<uint32_t> g_hits[16];
void Hit(int slot, const char* what) noexcept {
	if (plog::Sample(g_hits[slot]) || g_trace) {
		plog::Info("ai101med: %s (%u so far)", what, g_hits[slot].load());
	}
}

// Entry trace, before the class gate: proves the hook is reached and for which class.
void ThinkTrace(int slot, const char* ai, Unit* u) noexcept {
	if (plog::Sample(g_hits[slot]) || g_trace) {
		plog::Info("ai101med: %s think class=%d (%u so far)", ai, d2r::At<int32_t>(u, d2r::rva::UnitClassId), g_hits[slot].load());
	}
}

using AiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
AiFn g_archer = nullptr, g_lancer = nullptr, g_mega = nullptr, g_frog = nullptr, g_regur = nullptr;

auto Old(Unit* u) noexcept -> bool { return ai101med::IsClassOf109d(d2r::At<int32_t>(u, d2r::rva::UnitClassId)); }

// CorruptArcher 0x5ad600 (1.09d 0x95a90).
void Archer(Game* g, Unit* u, uint8_t* raw) noexcept {
	if (!Old(u)) {
		g_archer(g, u, raw);
		return;
	}
	const Ctx x{raw};
	int32_t dist = x.Dist();
	Unit* const ctxTarget = x.Target();
	Unit* const t = Finder(g, u, &dist);
	if (t == nullptr) {
		if (Roll(u, 100) < ai101med::ArcherNoTargetStrikePct) {
			Strike(g, u, ctxTarget, 3);
			return;
		}
		Idle(g, u, x.P(3));
		return;
	}
	if (x.Flag() == 0 && MonsterState(u) != 0) {
		Mode(g, u, 4, t);
		return;
	}
	const int32_t diff = x.Diff();
	if (dist < ai101med::ArcherNearDist && Roll(u, 100) < ai101med::ArcherRetreatPct(x.P(4), diff)) {
		Velocity(u, 0, 100);
		if (d2r::Engine<Fn<int, Game*, Unit*, Unit*, int, int>>(RvaRanged)(g, u, t, 0xc, 1) != 0) {
			Hit(0, "CorruptArcher shot from range");
			return;
		}
	}
	if (dist > ai101med::ArcherBackDist && Roll(u, 100) < x.P(1)) {
		Hit(1, "CorruptArcher back off");
		Velocity(u, 0, 10);
		Back(g, u, t, 9);
		return;
	}
	if (dist > ai101med::ArcherRunDist(diff)) {
		Hit(2, "CorruptArcher run in");
		Velocity(u, 0, 100);
		RunApproach(g, u, t, 9);
		return;
	}
	if (Roll(u, 100) < x.P(2)) {
		Mode(g, u, 4, t);
		return;
	}
	Idle(g, u, x.P(3));
}

// CorruptLancer 0x5ad9e0 (1.09d 0x96150).
void Lancer(Game* g, Unit* u, uint8_t* raw) noexcept {
	ThinkTrace(12, "CorruptLancer", u);
	if (!Old(u)) {
		g_lancer(g, u, raw);
		return;
	}
	const Ctx x{raw};
	Unit* const t = x.Target();
	uint8_t run = 0;
	if (x.Dist() > ai101med::LancerChargeDist) {
		Hit(3, "CorruptLancer charge past 15");
		PrepareRun(x, u, &run);
		Velocity(u, 0xd, 100);
		RunApproach(g, u, t, run);
		return;
	}
	if (x.Flag() != 0) {
		if (Roll(u, 100) < x.P(2)) {
			Mode(g, u, 4, t);
		} else {
			Idle(g, u, x.P(3));
		}
		return;
	}
	if (Roll(u, 100) >= x.P(1)) {
		Idle(g, u, x.P(3));
		return;
	}
	PrepareRun(x, u, &run);
	if (Roll(u, 100) < ai101med::LancerChargePct(x.Diff())) {
		Hit(4, "CorruptLancer charge (15 per difficulty)");
		Velocity(u, 0xd, 100);
		RunApproach(g, u, t, run);
		return;
	}
	Back(g, u, t, ai101med::LancerBackDist);
}

// Megademon 0x5c04f0 (1.09d 0x94330).
void Mega(Game* g, Unit* u, uint8_t* raw) noexcept {
	if (!Old(u)) {
		g_mega(g, u, raw);
		return;
	}
	const Ctx x{raw};
	Unit* const t = x.Target();
	if (d2r::Engine<Fn<int32_t, Unit*, int>>(RvaHasState)(u, 0xc) != 0) {
		d2r::Engine<Fn<void, Unit*, int, int>>(RvaRemoveState)(u, 0xc, 0);
	}
	if (x.Flag() != 0) {
		if (Roll(u, 100) < x.P(1)) {
			Mode(g, u, 4, t);
		} else {
			Hit(5, "Megademon skill 0xb2 in contact");
			Cast(g, u, ai101med::MegaSkillMode, ai101med::MegaSkill, t);
		}
		return;
	}
	if (Roll(u, 100) < ai101med::MegaApproachPct) {
		Approach(g, u, t, 7);
		return;
	}
	Idle(g, u, ai101med::MegaIdleFrames);
}

// FrogDemon 0x5afb80 (1.09d 0x91550). States 0 (submerged) and 2 (surfaced) as 1.09d; state 1 (diving) and a dive from far away
// stay D2R's own function.
void Frog(Game* g, Unit* u, uint8_t* raw) noexcept {
	ThinkTrace(13, "FrogDemon", u);
	if (!Old(u)) {
		g_frog(g, u, raw);
		return;
	}
	const Ctx x{raw};
	auto& state = *reinterpret_cast<int32_t*>(x.State() + 0x4c);
	Unit* const t = x.Target();
	const int32_t dist = x.Dist();
	if (state == 0) {
		if (ai101med::FrogDives(dist)) {
			g_frog(g, u, raw);
			return;
		}
		if (d2r::Engine<Fn<int32_t, Game*, Unit*>>(RvaEmergeOk)(g, u) != 0) {
			Hit(6, "FrogDemon surfaces (within 0x20)");
			Cast(g, u, 8, 0xb4, u);
			state = 2;
			return;
		}
		Idle(g, u, ai101med::FrogWaitIdle);
		return;
	}
	if (state == 1) {
		g_frog(g, u, raw);
		return;
	}
	if (t == nullptr) {
		IdleAfter(g, u, ai101med::FrogNoTargetIdle);
		return;
	}
	const int32_t roll = Roll(u, 100);
	if (x.Flag() != 0) {
		Hit(7, "FrogDemon contact roll (1.09d cumulative)");
		switch (ai101med::FrogContactStep(roll, x.P(1))) {
			case ai101med::FrogContact::Melee4: Mode(g, u, 4, t); return;
			case ai101med::FrogContact::Melee5: Mode(g, u, 5, t); return;
			case ai101med::FrogContact::Strike3: Strike(g, u, t, 3); return;
			case ai101med::FrogContact::Approach: Approach(g, u, t, 0); return;
			case ai101med::FrogContact::Idle: IdleAfter(g, u, ai101med::FrogContactIdle); return;
		}
		return;
	}
	Hit(8, "FrogDemon roll out of contact");
	switch (ai101med::FrogFarStep(dist, roll, x.P(2))) {
		case ai101med::FrogFar::Melee5: Mode(g, u, 5, t); return;
		case ai101med::FrogFar::Back4: Back(g, u, t, 4); return;
		case ai101med::FrogFar::Strike4: Strike(g, u, t, 4); return;
	}
}

// The corpse search of 1.09d (a random pick in a square box) is D2R's own: the nearest corpse in D2R's filter (0x5baad0).
auto FindCorpse(Game* g, Unit* u, const Ctx& x, int radius) noexcept -> Unit* {
	alignas(8) uint8_t block[0x40] = {};
	uint8_t* const out = block + 0x10;
	*reinterpret_cast<int32_t*>(block) = x.Flag();
	*reinterpret_cast<uint64_t*>(block + 8) = static_cast<uint64_t>(x.Diff());
	*reinterpret_cast<int32_t*>(out + 0x18) = radius * radius;
	d2r::Engine<Fn<void, Game*, Unit*, void*, void*, int>>(RvaSearch)(g, u, out, d2r::Engine<void*>(RvaSearchCb), 1);
	return Fld<Unit*>(out, 0);
}
auto UnitId(Unit* u) noexcept -> int32_t {
	return static_cast<int32_t>(d2r::Engine<Fn<uint32_t, Unit*, const char*, int>>(RvaUnitId)(u, "ai_101_med.cpp", 0));
}

// Regurgitator 0x5b3040 (1.09d 0x9a9a0). State at +0x44, the shared corpse id / retry count at +0x48.
void Regur(Game* g, Unit* u, uint8_t* raw) noexcept {
	ThinkTrace(14, "Regurgitator", u);
	if (!Old(u)) {
		g_regur(g, u, raw);
		return;
	}
	const Ctx x{raw};
	uint8_t* const st = x.State();
	auto& state = *reinterpret_cast<int32_t*>(st + 0x44);
	auto& field = *reinterpret_cast<int32_t*>(st + 0x48);
	Unit* const t = x.Target();
	const int32_t flag = x.Flag();
	auto go = [&](Unit* corpse) noexcept {
		Back(g, u, corpse, 1);
		state = 2;
		field = UnitId(corpse);
	};
	if (state == 0) {
		Unit* const c = FindCorpse(g, u, x, ai101med::RegNearRadius);
		if (c != nullptr && Roll(u, 100) < ai101med::RegNearRollPct) {
			Hit(9, "Regurgitator goes for a corpse close by");
			go(c);
			return;
		}
	}
	if (Roll(u, 100) < x.P(5) && ai101med::RegSearchStarts(state)) {
		state = 1;
		Unit* const c = FindCorpse(g, u, x, ai101med::RegFarRadius);
		if (c != nullptr) {
			Hit(10, "Regurgitator goes for a corpse (aip5 roll)");
			go(c);
			return;
		}
		state = ai101med::RegSearchState(false);
		Wander(g, u, ai101med::RegIdle);
		return;
	}
	auto corpseOfField = [&]() noexcept -> Unit* { return d2r::Engine<Fn<Unit*, Game*, int, int32_t>>(RvaFindById)(g, 1, field); };
	if (state == 2) {
		Unit* const c = corpseOfField();
		if (c == nullptr) {
			state = 0;
			Wander(g, u, ai101med::RegIdle);
			return;
		}
		if (!ai101med::RegArrivedAtCorpse(d2r::Engine<Fn<int32_t, Unit*, Unit*>>(RvaUnitDist)(u, c))) {
			if (ai101med::RegRetries(field)) {
				Back(g, u, c, 1);
				field = ai101med::RegFieldAfterRetry(field);
				return;
			}
			field = 0;
			state = 0;
			Wander(g, u, ai101med::RegIdle);
			return;
		}
		state = 3;
		Idle(g, u, ai101med::RegIdle);
		return;
	}
	if (state == 3) {
		Unit* const c = corpseOfField();
		if (c != nullptr && d2r::Engine<Fn<int32_t, Unit*>>(RvaUnitMode)(c) == 0xc) {
			Hit(11, "Regurgitator eats the corpse");
			Cast(g, u, 8, 0xd6, c);
			state = 4;
			return;
		}
		state = 0;
		Wander(g, u, ai101med::RegIdle);
		return;
	}
	if (state == 0 && flag != 0 && Roll(u, 100) < x.P(1)) {
		Mode(g, u, 4, t);
		return;
	}
	if (state == 4) {
		if (flag == 0) {
			Mode(g, u, 5, t);
			state = 5;
		} else {
			Flee(g, u, t, 8, 1);
		}
		return;
	}
	if (state == 5) {
		Flee(g, u, t, 0x10, 1);
		state = 0;
		return;
	}
	if (flag == 0 && Roll(u, 100) < x.P(3)) {
		Approach(g, u, t, 0);
		return;
	}
	state = 0;
	Idle(g, u, ai101med::RegIdle);
}

struct Entry {
	const char* name;
	uint64_t rva;
	uint8_t bytes[10];
	uint32_t len;
	AiFn hook;
	AiFn* original;
};

// Entry bytes checked against the build 93847 image: mov [rsp+..],rbx first, then pushes or a second mov.
const Entry Hooks[] = {
	{"CorruptArcher", 0x5ad600, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10}, 10, Archer, &g_archer},
	{"CorruptLancer", 0x5ad9e0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, Lancer, &g_lancer},
	{"Megademon", 0x5c04f0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, Mega, &g_mega},
	{"FrogDemon", 0x5afb80, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10}, 10, Frog, &g_frog},
	{"Regurgitator", 0x5b3040, {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57}, 8, Regur, &g_regur},
};

}  // namespace

void InstallAi101Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	char on[160] = "";
	char bad[160] = "";
	g_trace = off_switch::Off("ai101trace");
	auto add = [](char* list, size_t cap, const char* name) noexcept {
		const size_t n = std::strlen(list);
		std::snprintf(list + n, cap - n, "%s%s", n ? ", " : "", name);
	};
	for (const auto& h : Hooks) {
		if (context->InstallInlineHook(h.rva, h.bytes, h.len, reinterpret_cast<void*>(h.hook), reinterpret_cast<void**>(h.original))) {
			add(on, sizeof(on), h.name);
		} else {
			add(bad, sizeof(bad), h.name);
		}
	}
	std::snprintf(report, size, "%s: %s%s%s; VileMother by data, ElementalBeast kept as D2R", bad[0] ? "partly on" : "on", on,
	              bad[0] ? "; bytes differ, left as D2R: " : "", bad);
}
