// ai_101_small: monster AI part ai101small (#261): the casters and archers PantherJavelin, FetishBlowgun, ZakarumZealot,
// Tentacle, TentacleHead, SkeletonMage and FingerMage play as 1.09d, one hook or patch each (each can fail alone).
//
// Every function below is a D2R AI think function (game, unit, ctx) and is referenced only from its AI table row. D2R ctx:
// +0x00 state block (state +0x44, counter +0x48; Tentacle state +0x4c, timer +0x48), +0x10 target, +0x20 int dist, +0x24 int
// flag (melee contact), +0x28 monstats record, +0x38 byte difficulty. aipN of the record is 1.09d's PN (#93).
// Each AI's rva pairs with 1.09d's D2Game rva in docs/differences.md.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai101small {

// Pure decisions (tests/ai_101_small_test.cpp).

// PantherJavelin 0x93b70: the flee test counts the melee-contact flag, and the thresholds are 8, 12 and 30 (D2R: aip6-6/aip6).
auto PantherNear(int32_t flag, int32_t dist) noexcept -> bool { return flag != 0 || dist < 8; }
auto PantherCloseIn(int32_t dist) noexcept -> bool { return dist > 12; }
auto PantherSearch(bool haveTarget, int32_t dist) noexcept -> bool { return !haveTarget || dist >= 30; }

// Tentacle 0x92e40, state 1: skill 2 when near (contact or dist < aip6=12): always, but while the owner (the head) is in mode 0xe
// only on a 5% roll. Far, nothing (D2R also rolled 5% there).
auto LimbNear(int32_t flag, int32_t dist, int32_t aip6) noexcept -> bool { return flag != 0 || dist < aip6; }
auto LimbClassRolls(int32_t ownerMode) noexcept -> bool { return ownerMode == 0xe; }
constexpr int32_t LimbClassPct = 5;

// TentacleHead 0x930c0, state 1: skill 2 on contact, else (with a target) on a 75% roll. D2R: on contact or dist < aip6.
auto HeadContact(int32_t flag) noexcept -> bool { return flag != 0; }
auto HeadNeedsRoll(int32_t flag, bool haveTarget) noexcept -> bool { return flag == 0 && haveTarget; }
constexpr int32_t HeadRollPct = 75;

// SkeletonMage 0x98740: the retreat roll by difficulty (a table, not linear, so no slot row), the distances 9/6/25.
auto MageRetreatPct(int32_t difficulty) noexcept -> int32_t {
	static constexpr int32_t table[3] = {0, 30, 50};
	return table[difficulty < 0 ? 0 : (difficulty > 2 ? 2 : difficulty)];
}
constexpr int32_t MageFarDist = 9, MageFarPct = 30, MageNearDist = 6, MageMidDist = 25, MageFallbackPct = 20;

// FetishBlowgun 0x92970: no target at all: reset the state and idle 10, before anything else.
auto FetishNoTarget(const void* target) noexcept -> bool { return target == nullptr; }

// FingerMage 0x9a730. Walking speed from the record's life bar ratio (pair at +0x68/+0x6a), 0..0x78.
auto FingerSpeed(int32_t a, int32_t b) noexcept -> int32_t {
	if (a <= 0) {
		return 0;
	}
	int32_t v = b * 100 / a - 100;
	v = v < 0 ? 0 : v;
	return v > 0x78 ? 0x78 : v;
}
// State 1 goes on fleeing: life <= aip3, a roll of 25 or more, and fewer than 5 flees so far (the count is for the whole life).
constexpr int32_t FingerFleeCap = 5, FingerFleeRollMin = 25, FingerNearDist = 6, FingerFleeDist = 0xe;
auto FingerKeepsFleeing(int32_t life, int32_t aip3, int32_t roll, int32_t flees) noexcept -> bool {
	return life <= aip3 && roll >= FingerFleeRollMin && flees < FingerFleeCap;
}

}  // namespace ai101small

namespace {

using Unit = void;
using Game = void;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

constexpr uint64_t RvaSeed = 0x34a1e0, RvaFinder = 0x595f80, RvaSearch = 0x596340, RvaSearchCb = 0x4a31a0;
constexpr uint64_t RvaIdle = 0x4a6d10, RvaIdleAfter = 0x4a6e50, RvaMode = 0x4a78e0, RvaApproach = 0x4a8740;
constexpr uint64_t RvaCast = 0x4a7bc0, RvaVelocity = 0x4a7270, RvaFlee = 0x4a7df0, RvaChase = 0x4a8090, RvaBack = 0x4a8700;
constexpr uint64_t RvaStrike = 0x4a7f70, RvaOwner = 0x4a53c0, RvaOwnerMode = 0x34ab60, RvaOwnerGo = 0x44db20, RvaOwnerPos = 0x48fe20;
constexpr uint64_t RvaLife = 0x34a220, RvaMonsterState = 0x597450, RvaHasState = 0x3351b0;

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
	// aipN (1..8) of the record for this difficulty, 1.09d's PN.
	auto P(int n) const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x90 + (n - 1) * 6 + Diff() * 2); }
	auto Skill1() const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x1c4); }
	auto Skill2() const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x1c6); }
	auto Anim1() const noexcept -> uint8_t { return Fld<uint8_t>(Rec(), 0x1d4); }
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
// 5th arg: a word D2R passes as 0 (0x5c291c); the callee reads it at 0x4a812b.
void Chase(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(RvaChase)(g, u, t, mode, 0); }
void Back(Game* g, Unit* u, Unit* t, int dist) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(RvaBack)(g, u, t, dist); }
void Strike(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(RvaStrike)(g, u, t, mode, 0); }
void Velocity(Unit* u, int mode, int v) noexcept { d2r::Engine<Fn<void, Unit*, int, int, int>>(RvaVelocity)(u, mode, v, 0); }
auto Flee(Game* g, Unit* u, Unit* t, int dist, int flag) noexcept -> int {
	return d2r::Engine<Fn<int, Game*, Unit*, Unit*, int, int>>(RvaFlee)(g, u, t, dist, flag);
}
void Cast(Game* g, Unit* u, uint8_t anim, int skill, Unit* t) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, uint8_t, int, Unit*, int, int, int>>(RvaCast)(g, u, anim, skill, t, 0, 0, 0);
}
// The nearest target; it also refreshes dist (and flag when given).
auto Finder(Game* g, Unit* u, int32_t* dist, int32_t* flag) noexcept -> Unit* {
	return d2r::Engine<Fn<Unit*, Game*, Unit*, int32_t*, int32_t*>>(RvaFinder)(g, u, dist, flag);
}

// One log line the first time (and at 100, 10,000...) a branch is taken: the game-check proof.
std::atomic<uint32_t> g_hits[24];
void Hit(int slot, const char* what) noexcept {
	if (plog::Sample(g_hits[slot])) {
		plog::Info("ai101small: %s (%u so far)", what, g_hits[slot].load());
	}
}

// PantherJavelin 0x5c2800 (1.09d 0x93b70).
void Panther(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	int32_t dist = x.Dist();
	Unit* const target = x.Target();
	Unit* const found = Finder(g, u, &dist, nullptr);
	if (ai101small::PantherNear(x.Flag(), dist) && Roll(u, 100) < x.P(4)) {
		Hit(0, "PantherJavelin flee, then idle aip5");
		Flee(g, u, target, 0x10, 1);
		IdleAfter(g, u, x.P(5));
		return;
	}
	if (ai101small::PantherCloseIn(dist) && Roll(u, 100) < x.P(1)) {
		Hit(1, "PantherJavelin close in");
		Chase(g, u, target, 4);
		return;
	}
	if (ai101small::PantherSearch(found != nullptr, dist)) {
		uint8_t out[0x20] = {};
		*reinterpret_cast<int32_t*>(out + 0x18) = 0x7fffffff;
		// 5th arg 1: D2R (0x5c29b4) and 1.09d pass it; the callee asserts 1..10 (0x596380).
		d2r::Engine<Fn<void, Game*, Unit*, void*, void*, int>>(RvaSearch)(g, u, out, d2r::Engine<void*>(RvaSearchCb), 1);
		Unit* const other = Fld<Unit*>(out, 0);
		if (other != nullptr && x.P(3) < Fld<int32_t>(out, 0x18)) {
			Hit(2, "PantherJavelin search and approach");
			Approach(g, u, other, 7);
			return;
		}
	} else if (Roll(u, 100) < x.P(2)) {
		Hit(3, "PantherJavelin step toward");
		Mode(g, u, 4, found);
		return;
	}
	Idle(g, u, x.P(5));
}

// FetishBlowgun 0x5bd510 (1.09d 0x92970): D2R's own function runs when there is a target.
using AiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
AiFn g_fetish = nullptr;
void Fetish(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	if (ai101small::FetishNoTarget(x.Target())) {
		Hit(4, "FetishBlowgun no target: state reset, idle 10");
		*reinterpret_cast<int32_t*>(x.State() + 0x44) = 0;
		Idle(g, u, 10);
		return;
	}
	g_fetish(g, u, raw);
}

// Tentacle 0x5b51c0 (1.09d 0x92e40): D2R's tree with the state 1 skill 2 block of 1.09d.
void Limb(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	uint8_t* const st = x.State();
	auto& state = *reinterpret_cast<int32_t*>(st + 0x4c);
	auto& timer = *reinterpret_cast<int32_t*>(st + 0x48);
	const int32_t tick = d2r::At<int32_t>(g, 0x170);
	const int32_t dist = x.Dist(), flag = x.Flag();
	Unit* const owner = d2r::Engine<Fn<Unit*, Unit*>>(RvaOwner)(u);
	if (owner == nullptr) {
		d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(RvaOwnerGo)(g, u, nullptr, 1);
		return;
	}
	const int32_t ownerMode = d2r::Engine<Fn<int32_t, Unit*>>(RvaOwnerMode)(owner);
	if (ownerMode == 0xc && Roll(u, 100) < 0x28) {
		auto* pos = d2r::Engine<Fn<Unit*, Game*, Unit*>>(RvaOwnerPos)(g, owner);
		d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(RvaOwnerGo)(g, u, pos, 1);
		return;
	}
	auto castOne = [&]() noexcept {
		Cast(g, u, x.Anim1(), x.Skill1(), x.Target());
		IdleAfter(g, u, 8);
		timer = x.P(3) * 0x19 + tick;
		state = 1;
	};
	if (x.Skill1() >= 0) {
		if (state == 0) {
			castOne();
			return;
		}
		if (state == 2 && timer < tick) {
			if (x.P(6) < dist || (flag == 0 && Roll(u, 100) < x.P(2)) || (ownerMode == 0xe && Roll(u, 100) < 0x32)) {
				castOne();
				return;
			}
		}
	}
	bool toMove = false;
	if (x.Skill2() >= 0) {
		if (state != 1) {
			toMove = true;
		} else if (timer < tick && ai101small::LimbNear(flag, dist, x.P(6)) &&
		           (!ai101small::LimbClassRolls(ownerMode) || Roll(u, 100) < ai101small::LimbClassPct)) {
			Hit(5, "Tentacle skill 2 (1.09d rule)");
			Cast(g, u, x.Anim2(), x.Skill2(), u);
			timer = x.P(4) * 0x19 + tick;
			state = 2;
			return;
		}
	}
	if (!toMove && state == 1) {
		IdleAfter(g, u, x.P(5));
		return;
	}
	if (flag != 0 && Roll(u, 100) < x.P(1)) {
		Mode(g, u, 4, x.Target());
		return;
	}
	Idle(g, u, x.P(5));
}

// TentacleHead 0x5b55b0 (1.09d 0x930c0): D2R's tree, the finder first as in 1.09d, and the state 1 skill 2 rule of 1.09d.
void Head(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	uint8_t* const st = x.State();
	auto& state = *reinterpret_cast<int32_t*>(st + 0x4c);
	auto& timer = *reinterpret_cast<int32_t*>(st + 0x48);
	const int32_t tick = d2r::At<int32_t>(g, 0x170);
	int32_t dist = x.Dist(), flag = x.Flag();
	Unit* const found = Finder(g, u, &dist, &flag);  // as 1.09d (0x930e5): the finder refreshes the contact flag too
	auto cast1 = [&](int idle) noexcept {
		Cast(g, u, x.Anim1(), x.Skill1(), x.Target());
		IdleAfter(g, u, idle);
		timer = x.P(3) * 0x19 + tick;
		state = 1;
	};
	if (x.Skill1() >= 0) {
		if (state == 0) {
			cast1(8);
			return;
		}
		if (state == 2 && timer < tick && (x.P(6) < dist || (flag == 0 && Roll(u, 100) < x.P(2)))) {
			cast1(0x14);
			return;
		}
	}
	if (x.Skill2() >= 0 && state == 1) {
		const bool go = timer < tick &&
		                (ai101small::HeadContact(flag) ||
		                 (ai101small::HeadNeedsRoll(flag, x.Target() != nullptr) && Roll(u, 100) < ai101small::HeadRollPct));
		if (go) {
			Hit(6, "TentacleHead skill 2 (1.09d rule)");
			Cast(g, u, x.Anim2(), x.Skill2(), u);
			timer = x.P(4) * 0x19 + tick;
			state = 2;
			return;
		}
	}
	if (state == 1) {
		IdleAfter(g, u, x.P(5));
		return;
	}
	if (Roll(u, 100) < x.P(1)) {
		Mode(g, u, 4, found);
	} else {
		Idle(g, u, x.P(5));
	}
}

// SkeletonMage 0x5b46b0 (1.09d 0x98740): the constants of 1.09d, only aip1 from the record.
void Mage(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	int32_t dist = x.Dist();
	Unit* const ctxTarget = x.Target();
	Unit* const t = Finder(g, u, &dist, nullptr);
	if (t != nullptr) {
		if (dist > ai101small::MageFarDist && Roll(u, 100) < ai101small::MageFarPct) {
			Hit(7, "SkeletonMage back off from range");
			Velocity(u, 0, 10);
			Back(g, u, t, 10);
			return;
		}
		if (dist < ai101small::MageNearDist && Roll(u, 100) < ai101small::MageRetreatPct(x.Diff())) {
			Hit(8, "SkeletonMage retreat");
			Velocity(u, 0, 0x19);
			if (Flee(g, u, t, 5, 1) == 0) {
				Mode(g, u, 4, ctxTarget);
			}
			return;
		}
		if (dist < ai101small::MageMidDist && Roll(u, 100) < x.P(1)) {
			Hit(9, "SkeletonMage approach");
			Mode(g, u, 4, t);
			return;
		}
	}
	if (Roll(u, 100) < ai101small::MageFallbackPct) {
		Strike(g, u, ctxTarget, 4);
		return;
	}
	Idle(g, u, 5);
}

// FingerMage 0x5af7e0 (1.09d 0x9a730).
void Finger(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	uint8_t* const st = x.State();
	auto& state = *reinterpret_cast<int32_t*>(st + 0x44);
	auto& flees = *reinterpret_cast<int32_t*>(st + 0x48);
	const int32_t dist = x.Dist(), flag = x.Flag();
	Unit* const t = x.Target();
	const int32_t life = d2r::Engine<Fn<int32_t, Unit*>>(RvaLife)(u);
	const auto* rec = x.Rec();
	const int32_t speed = ai101small::FingerSpeed(Fld<int16_t>(rec, 0x68), Fld<int16_t>(rec, 0x6a));
	auto cast = [&]() noexcept { Cast(g, u, x.Anim1(), x.Skill1(), t); };
	if (d2r::Engine<Fn<int32_t, Unit*>>(RvaMonsterState)(u) != 0) {
		state = 0;
		if (flag != 0) {
			Mode(g, u, 4, t);
			return;
		}
		if (x.Skill1() >= 0 && dist < ai101small::FingerNearDist) {
			cast();
			return;
		}
	}
	if (state != 1) {
		if (d2r::Engine<Fn<Unit*, Unit*>>(RvaOwner)(u) == nullptr && life < x.P(4)) {
			Hit(10, "FingerMage starts to flee");
			state = 1;
			Flee(g, u, t, 9, 0);
			return;
		}
		if (flag != 0) {
			if (Roll(u, 100) < x.P(1)) {
				Mode(g, u, 4, t);
			} else {
				Hit(11, "FingerMage melee contact: strike, no skill 1");
				Strike(g, u, t, 5);
			}
			return;
		}
		if (dist >= ai101small::FingerNearDist) {
			Hit(12, "FingerMage approach at range");
			Approach(g, u, t, 7);  // mode 7 (1.09d 0x9a981, D2R 0x5afb5b); only the state 0x54 approach is mode 0
			return;
		}
		if (x.Skill1() >= 0 && Roll(u, 100) < x.P(2)) {
			cast();
			return;
		}
		if (d2r::Engine<Fn<int32_t, Unit*, int>>(RvaHasState)(t, 0x54) != 0) {
			Approach(g, u, t, 0);
			return;
		}
		Idle(g, u, 0xc);
		return;
	}
	if (life <= x.P(3) && ai101small::FingerKeepsFleeing(life, x.P(3), Roll(u, 100), flees)) {
		if (dist < ai101small::FingerFleeDist) {
			Hit(13, "FingerMage flee step (count over the whole life)");
			Velocity(u, 0, speed);
			Flee(g, u, t, ai101small::FingerFleeDist, 0);
			flees += 1;
			return;
		}
	} else {
		state = 0;
	}
	Idle(g, u, 0xf);
}

struct Entry {
	const char* name;
	uint64_t rva;
	uint8_t bytes[10];
	uint32_t len;
	AiFn hook;
	AiFn* original;
};

// Entry bytes checked against the build 93847 image: mov [rsp+..],rbx first, then pushes or more movs.
const Entry Hooks[] = {
	{"PantherJavelin", 0x5c2800, {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57}, 8, Panther, nullptr},
	{"FetishBlowgun", 0x5bd510, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, Fetish, &g_fetish},
	{"Tentacle", 0x5b51c0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, Limb, nullptr},
	{"TentacleHead", 0x5b55b0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, Head, nullptr},
	{"SkeletonMage", 0x5b46b0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10}, 10, Mage, nullptr},
	{"FingerMage", 0x5af7e0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, Finger, nullptr},
};

// ZakarumZealot 0x5ba2f0 (1.09d 0x91d80): two gates D2R added on the player-state branch, jne rel32 and jne rel8 to nops.
// (The charge roll P4 + 10 * difficulty is data: merge/ai-slot-map.tsv.)
struct Gate {
	uint64_t rva;
	uint8_t expected[6];
	uint32_t len;
};
const Gate Gates[] = {
	{0x5ba391, {0x0f, 0x85, 0xe5, 0x00, 0x00, 0x00}, 6},  // test al,al / jne 0x5ba47c after call 0x3af200
	{0x5ba40a, {0x75, 0x68}, 2},                           // cmp al,2 / jne 0x5ba474 after call 0x3e2b5c8
};

auto InstallZealot(const D2RL::PluginContext* context) noexcept -> bool {
	static const uint8_t nops[6] = {0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
	for (size_t i = 0; i < 2; ++i) {
		if (!context->PatchBytes(Gates[i].rva, Gates[i].expected, Gates[i].len, nops, Gates[i].len)) {
			if (i == 1) {
				(void)context->PatchBytes(Gates[0].rva, nops, Gates[0].len, Gates[0].expected, Gates[0].len);
			}
			return false;
		}
	}
	return true;
}

}  // namespace

void InstallAi101Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	char on[256] = "";
	char bad[256] = "";
	auto add = [](char* list, size_t cap, const char* name) noexcept {
		const size_t n = std::strlen(list);
		std::snprintf(list + n, cap - n, "%s%s", n ? ", " : "", name);
	};
	if (InstallZealot(context)) {
		add(on, sizeof(on), "ZakarumZealot");
	} else {
		add(bad, sizeof(bad), "ZakarumZealot");
	}
	for (const auto& h : Hooks) {
		void** original = h.original ? reinterpret_cast<void**>(h.original) : nullptr;
		if (context->InstallInlineHook(h.rva, h.bytes, h.len, reinterpret_cast<void*>(h.hook), original)) {
			add(on, sizeof(on), h.name);
		} else {
			add(bad, sizeof(bad), h.name);
		}
	}
	std::snprintf(report, size, "%s: %s%s%s", bad[0] ? "partly on" : "on", on, bad[0] ? "; bytes differ, left as D2R: " : "", bad);
}
