// ai_100_med1: monster AI part ai100med1 (#256): SandRaider, FallenShaman and PantherWoman play as 1.09d (one hook each, each can
// fail alone). Baboon stays D2R (its three differences are a few frames; docs/differences.md, needs an owner decision).
//
// Each hook is a D2R AI think function (game, unit, ctx). D2R ctx: +0x00 state block (state +0x44, state2 +0x48, regroup count
// +0x4c), +0x10 target, +0x20 int dist, +0x24 int flag (melee contact), +0x28 monstats record, +0x38 byte difficulty. aipN of the
// record is 1.09d's PN (#93; SandRaider's P4 is aip8, merge/ai-slot-map.tsv). Each AI's rva pairs with 1.09d's D2Game rva in
// docs/differences.md.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai100med1 {

// Pure decisions (tests/ai_100_med1_test.cpp).

// SandRaider 0x5b3530 (1.09d 0x969f0). s14 counts ticks, s18 is the enraged flag, s1c the regroup tries.
constexpr int32_t SandRegroupCap = 10;  // 1.09d 10 (D2R 7)
auto SandOverlayNow(int32_t s14, int32_t p5) noexcept -> bool { return s14 == p5; }
auto SandEnraged(int32_t s14, int32_t p5) noexcept -> bool { return s14 > p5; }
auto SandRegroups(int32_t s1c, int32_t lifePct, int32_t p1) noexcept -> bool { return s1c < SandRegroupCap && lifePct < p1; }
// Circle walk: dist > 3, roll below P2, less 35 when enraged. Signed: the rows 600+ have P2 = 10, where 1.09d's unsigned compare
// would wrap and always pass (D2R never circled while enraged).
auto SandCircles(int32_t roll, int32_t p2, int32_t s18, int32_t dist) noexcept -> bool { return dist > 3 && roll < p2 - 35 * s18; }
auto SandResets(int32_t s14, int32_t p5) noexcept -> bool { return s14 > p5 + 6; }
// The idle frames: P4 (aip8). The D2R-only rows 600+ have no P4: they keep D2R's aidel + 1.
auto SandIdleFrames(int32_t p4, int32_t aidel) noexcept -> int32_t { return p4 > 0 ? p4 : aidel + 1; }
// Regroup search filter (1.09d 0x96c40; D2R's own 0x2f4190 filter kept): a living monster other than self, dist >= 3, nearer than best.
auto SandCandidate(bool isSelf, int32_t type, bool skip, bool dead, int32_t dist, int32_t best) noexcept -> bool {
	return !isSelf && type == 1 && !skip && !dead && dist >= 3 && dist < best;
}

// PantherWoman 0x5b2900 (1.09d 0x939c0), no melee contact: run in on P1, wander on P5, else walk to the nearest of its own kind
// when it is farther than P3.
auto PantherRunsIn(int32_t roll, int32_t p1) noexcept -> bool { return roll < p1; }
auto PantherWanders(int32_t roll, int32_t p5) noexcept -> bool { return roll < p5; }
auto PantherFollows(bool found, int32_t dist, int32_t p3) noexcept -> bool { return found && dist > p3; }
auto PantherCandidate(bool isSelf, int32_t type, bool sameClass, bool dead, int32_t dist, int32_t best) noexcept -> bool {
	return !isSelf && type == 1 && sameClass && !dead && dist < best;
}

// FallenShaman 0x5b3fd0 (1.09d 0x97010): one P1 roll for the corpse, the fireball under 15, near is always mode 4.
constexpr int32_t ShamanFireDist = 15;
auto ShamanHasCorpse(bool found, int32_t count) noexcept -> bool { return found && count != 0; }
auto ShamanFires(bool haveTarget, int32_t dist) noexcept -> bool { return haveTarget && dist < ShamanFireDist; }
auto ShamanFiresOther(bool found, int32_t dist) noexcept -> bool { return found && dist < ShamanFireDist; }

}  // namespace ai100med1

namespace {

using Unit = void;
using Game = void;
using AiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

constexpr uint64_t RvaSeed = 0x34a1e0, RvaFinder = 0x595f80, RvaSearch = 0x596340, RvaSearchCorpse = 0x5ac920;
constexpr uint64_t RvaIdle = 0x4a6d10, RvaMode = 0x4a78e0, RvaApproach = 0x4a8740, RvaRunApproach = 0x4a8770;
constexpr uint64_t RvaCast = 0x4a7bc0, RvaVelocity = 0x4a7270, RvaStrike = 0x4a7f70;
constexpr uint64_t RvaUnitType = 0x34b9d0, RvaClassId = 0x1a2d90, RvaDead = 0x3af150, RvaSkip = 0x2f4190, RvaDist = 0x596720;
constexpr uint64_t RvaLifePct = 0x34a220, RvaSetState = 0x3354c0, RvaOverlay = 0x349020;
constexpr uint64_t RvaCorpseMode = 0x34c260, RvaHasFlag = 0x38e870, RvaCorpseCb = 0x5bace0;
constexpr uint64_t RvaPrep = 0x4a48a0, RvaCanUse = 0x5a7510, RvaCastAt = 0x4a7cf0;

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
void Mode(Game* g, Unit* u, int mode, Unit* t) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int, Unit*>>(RvaMode)(g, u, mode, t); }
void Approach(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(RvaApproach)(g, u, t, mode); }
void RunApproach(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int>>(RvaRunApproach)(g, u, t, mode); }
void Strike(Game* g, Unit* u, Unit* t, int mode) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(RvaStrike)(g, u, t, mode, 0); }
void Velocity(Unit* u, int mode, int v) noexcept { d2r::Engine<Fn<void, Unit*, int, int, int>>(RvaVelocity)(u, mode, v, 0); }
void Cast(Game* g, Unit* u, uint8_t anim, int skill, Unit* t) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, uint8_t, int, Unit*, int, int, int>>(RvaCast)(g, u, anim, skill, t, 0, 0, 0);
}
auto Finder(Game* g, Unit* u, int32_t* dist) noexcept -> Unit* {
	return d2r::Engine<Fn<Unit*, Game*, Unit*, int32_t*, int32_t*>>(RvaFinder)(g, u, dist, nullptr);
}
auto LifePct(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(RvaLifePct)(u); }
void SetState(Unit* u, int state, int on) noexcept { d2r::Engine<Fn<void, Unit*, int, int>>(RvaSetState)(u, state, on); }
auto UnitType(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(RvaUnitType)(u); }
auto Dead(Unit* u) noexcept -> bool { return d2r::Engine<Fn<int32_t, Unit*>>(RvaDead)(u) != 0; }
// 1.09d's distance metric (max + min/2 less the size of self), the same as D2R's 0x596720.
auto Metric(Unit* self, Unit* cand) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*, Unit*>>(RvaDist)(self, cand); }

// The search out block: found unit at +0, its distance at +0x18 (the callback keeps the nearest).
constexpr size_t OutSize = 0x40;
void StartOut(uint8_t* out) noexcept {
	std::memset(out, 0, OutSize);
	*reinterpret_cast<int32_t*>(out + 0x18) = 0x7fffffff;
}
auto Found(const uint8_t* out) noexcept -> Unit* { return *reinterpret_cast<Unit* const*>(out); }
auto FoundDist(const uint8_t* out) noexcept -> int32_t { return *reinterpret_cast<const int32_t*>(out + 0x18); }
void Keep(uint8_t* out, Unit* cand, int32_t dist) noexcept {
	*reinterpret_cast<Unit**>(out) = cand;
	*reinterpret_cast<int32_t*>(out + 0x18) = dist;
}
void Search(Game* g, Unit* u, uint8_t* out, void* callback) noexcept {
	d2r::Engine<Fn<void, Game*, Unit*, void*, void*, int>>(RvaSearch)(g, u, out, callback, 1);
}

// Search callbacks (game, self, candidate, out), D2R keeps the 1.09d filters here (their metric is 1.09d's, D2R's own are squared).
auto SandCb(Game*, Unit* self, Unit* cand, uint8_t* out) noexcept -> int {
	if (cand != self && UnitType(cand) == 1 && !Dead(cand)) {
		const bool skip = d2r::Engine<Fn<int32_t, Unit*>>(RvaSkip)(cand) != 0;
		const int32_t dist = Metric(self, cand);
		if (ai100med1::SandCandidate(false, 1, skip, false, dist, FoundDist(out))) {
			Keep(out, cand, dist);
		}
	}
	return 0;
}
auto PantherCb(Game*, Unit* self, Unit* cand, uint8_t* out) noexcept -> int {
	if (UnitType(cand) == 1 && cand != self) {
		const bool same = d2r::Engine<Fn<int32_t, Unit*>>(RvaClassId)(self) == d2r::Engine<Fn<int32_t, Unit*>>(RvaClassId)(cand);
		if (same && !Dead(cand)) {
			const int32_t dist = Metric(self, cand);
			if (ai100med1::PantherCandidate(false, 1, true, false, dist, FoundDist(out))) {
				Keep(out, cand, dist);
			}
		}
	}
	return 0;
}

// One log line the first time (and at 100, 10,000...) a branch is taken: the game-check proof.
// The test word ai100trace in 09-rules-off.txt logs every hit.
std::atomic<uint32_t> g_hits[16];
bool g_trace = false;
void Hit(int slot, const char* what) noexcept {
	if (g_trace || plog::Sample(g_hits[slot])) {
		plog::Info("ai100med1: %s (%u so far)", what, g_hits[slot].load());
	}
}

// SandRaider 0x5b3530 (1.09d 0x969f0).
void Sand(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	auto* st = x.State();
	auto& s14 = *reinterpret_cast<int32_t*>(st + 0x44);
	auto& s18 = *reinterpret_cast<int32_t*>(st + 0x48);
	auto& s1c = *reinterpret_cast<int32_t*>(st + 0x4c);
	Unit* const t = x.Target();
	const int32_t p5 = x.P(5);
	const bool special = x.P(6) == 1;  // 1.09d: classes 0x1e and 0x20 (the data marks them aip6 = 1)
	if (s14 == 0) {
		SetState(u, 0x5a, 0);
		SetState(u, 0x5b, 0);
		s18 = 0;
	}
	s14 += 1;
	if (ai100med1::SandOverlayNow(s14, p5)) {
		Hit(0, "SandRaider overlay, no idle");
		d2r::Engine<Fn<void, Unit*, int, int>>(RvaOverlay)(u, special ? 0x96 : 0x2e, 0);
	} else if (ai100med1::SandEnraged(s14, p5)) {
		SetState(u, special ? 0x5a : 0x5b, 1);
		s18 = 1;
	}
	if (ai100med1::SandRegroups(s1c, LifePct(u), x.P(1))) {
		uint8_t out[OutSize];
		StartOut(out);
		Search(g, u, out, reinterpret_cast<void*>(SandCb));
		if (Found(out) != nullptr) {
			Hit(1, "SandRaider regroups to a nearer monster (cap 10)");
			Approach(g, u, Found(out), 0);
			return;
		}
		s1c += 1;
	}
	if (t != nullptr && ai100med1::SandCircles(Roll(u, 100), x.P(2), s18, x.Dist())) {
		Hit(2, "SandRaider circle walk (1.09d chance, enraged -35)");
		Strike(g, u, t, 0);
		return;
	}
	if (t != nullptr) {
		if (x.Flag() == 0) {
			if (Roll(u, 100) < x.P(2)) {
				Approach(g, u, t, 0);
				return;
			}
		} else if (s18 == 1) {
			if (x.Skill1() >= 0) {
				Cast(g, u, x.Anim1(), x.Skill1(), t);
			}
			s14 = 0;
			s18 = 0;
			return;
		} else if (Roll(u, 100) < x.P(3)) {
			Hit(3, "SandRaider melee, always mode 4");
			Mode(g, u, 4, t);
			return;
		}
	}
	if (ai100med1::SandResets(s14, p5)) {
		s14 = 0;
		s18 = 0;
	}
	Idle(g, u, ai100med1::SandIdleFrames(x.P(8), Fld<uint8_t>(x.Rec(), 0x8a + x.Diff())));
}

// PantherWoman 0x5b2900 (1.09d 0x939c0): the melee-contact half is D2R's own and matches, so it runs D2R's original.
AiFn g_panther = nullptr;
void Panther(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	Unit* const t = x.Target();
	if (x.Flag() != 0 || t == nullptr) {
		g_panther(g, u, raw);
		return;
	}
	if (ai100med1::PantherRunsIn(Roll(u, 100), x.P(1))) {
		Hit(4, "PantherWoman runs in");
		Velocity(u, 0, 0x4b);
		RunApproach(g, u, t, 7);
		return;
	}
	if (ai100med1::PantherWanders(Roll(u, 100), x.P(5))) {
		Hit(5, "PantherWoman wanders on aip5");
		Strike(g, u, t, 3);
		return;
	}
	uint8_t out[OutSize];
	StartOut(out);
	Search(g, u, out, reinterpret_cast<void*>(PantherCb));
	if (ai100med1::PantherFollows(Found(out) != nullptr, FoundDist(out), x.P(3))) {
		Hit(6, "PantherWoman walks to the pack (1.09d metric)");
		Velocity(u, 0, 0x4b);
		Approach(g, u, Found(out), 7);
		return;
	}
	Idle(g, u, x.P(4));
}

// FallenShaman 0x5b3fd0 (1.09d 0x97010).
void PrepCast(Game* g, Unit* u) noexcept {
	uint8_t buf[0x30] = {};
	*reinterpret_cast<int32_t*>(buf + 0x10) = 1;
	d2r::Engine<Fn<void, Game*, Unit*, void*>>(RvaPrep)(g, u, buf);
}
void Shaman(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	Unit* const t = x.Target();
	if (x.Flag() != 0) {
		Hit(7, "FallenShaman melee, always mode 4");
		Mode(g, u, 4, t);
		return;
	}
	// The corpse search is D2R's (radius aip4 squared, 0x5bace0); the out block keeps the count at +0x34 and the radius at +0x20.
	uint8_t out[0x80] = {};
	*reinterpret_cast<int32_t*>(out + 0x20) = x.P(4) * x.P(4);
	if (d2r::Engine<Fn<uint8_t, Unit*>>(RvaCorpseMode)(u) != 0) {
		d2r::Engine<Fn<void, Game*, Unit*, uint8_t*, uint8_t*, void*, int>>(RvaSearchCorpse)(g, u, raw, out, d2r::Engine<void*>(RvaCorpseCb), 1);
	} else if (d2r::Engine<Fn<uint8_t, Unit*, int>>(RvaHasFlag)(u, 8) != 0 && d2r::Engine<Fn<uint8_t, Unit*, int>>(RvaHasFlag)(u, 4) == 0) {
		Search(g, u, out, d2r::Engine<void*>(RvaCorpseCb));
	} else {
		d2r::Engine<Fn<void, Game*, Unit*, void*, void*, int>>(RvaSearch)(g, u, out, nullptr, 8);
	}
	Unit* const corpse = Found(out);
	const int32_t count = *reinterpret_cast<int32_t*>(out + 0x34);
	if (ai100med1::ShamanHasCorpse(corpse != nullptr, count) && Roll(u, 100) < x.P(1)) {
		PrepCast(g, u);
		auto* usable = d2r::Engine<Fn<int32_t, Game*, Unit*, int, Unit*, int, int>>(RvaCanUse);
		if (usable(g, u, x.Skill1(), corpse, 0, 0) != 0) {
			Hit(8, "FallenShaman resurrects on one aip1 roll");
			d2r::Engine<Fn<void, Game*, Unit*, int, Unit*, int, int>>(RvaCastAt)(g, u, x.Skill1(), corpse, 0, 0);
			return;
		}
		if (ai100med1::ShamanFires(t != nullptr, x.Dist())) {
			Hit(9, "FallenShaman fireball when the resurrect fails, no aip2 roll");
			Cast(g, u, x.Anim2(), x.Skill2(), t);
			return;
		}
	}
	int32_t dist = x.Dist();
	Unit* const other = Finder(g, u, &dist);
	if (ai100med1::ShamanFiresOther(other != nullptr, dist) && Roll(u, 100) < x.P(2)) {
		Hit(10, "FallenShaman fireball at the nearest, range 15");
		PrepCast(g, u);
		Cast(g, u, x.Anim2(), x.Skill2(), other);
		return;
	}
	if (t != nullptr && Roll(u, 100) < x.P(3)) {
		Strike(g, u, t, 3);
		return;
	}
	Idle(g, u, 10);
}

struct Entry {
	const char* name;
	uint64_t rva;
	uint8_t bytes[18];
	uint32_t len;
	AiFn hook;
	AiFn* original;
};

// Entry bytes checked against the build 93847 image (whole instructions, no rip-relative operand).
const Entry Hooks[] = {
	{"SandRaider", 0x5b3530, {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56}, 14, Sand, nullptr},
	{"FallenShaman", 0x5b3fd0, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xf0, 0x00, 0x00, 0x00}, 18, Shaman, nullptr},
	{"PantherWoman", 0x5b2900, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xb0, 0x00, 0x00, 0x00}, 18, Panther, &g_panther},
};

}  // namespace

void InstallAi100Med1(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	char on[256] = "";
	char bad[256] = "";
	auto add = [](char* list, size_t cap, const char* name) noexcept {
		const size_t n = std::strlen(list);
		std::snprintf(list + n, cap - n, "%s%s", n ? ", " : "", name);
	};
	g_trace = off_switch::Off("ai100trace");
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
