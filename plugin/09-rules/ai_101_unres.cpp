// ai_101_unres: monster AI part ai101unres (#260). Two fixes, each can fail alone:
//   Fix B: D2R's scripted action 0x5c56b0 (Npc, Towner) plays as 1.09d's 0x99170: a failed scripted walk no longer idles 0x19
//          (one byte at 0x5c57fc), and class 178 (0xb2) rolls rand(100) < 0x42 to re-arm action 8 after acting (a wrapper).
//   Fix C: FetishShaman's think (D2R 0x5aefb0, 1.09d 0x92c80) keeps D2R's summon branch and plays the rest as 1.09d.
// NpcOutOfTown, JarJar, NpcStationary and Npc's busy test stay D2R (owner decision, docs/differences.md); OblivionKnight is not
// ported (owner question, #260). Per-row status: docs/differences.md "Monster AI: ai101unres".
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

namespace ai101unres {

// Pure decisions (tests/ai_101_unres_test.cpp).

// Fix B. 1.09d 0x99170 rolls after the slot-7 (D2R slot 5) action paths only: the slot-4 block and the scripted walk return first.
// The walk is the one path that takes one off the record's count (+0x20); no other path touches it.
constexpr int32_t RearmClass = 178, RearmBelow = 0x42, RearmAction = 8;
auto RearmRolls(int32_t cls, bool acted, bool slot4, int32_t countBefore, int32_t countAfter) noexcept -> bool {
	return cls == RearmClass && acted && !slot4 && countAfter != countBefore - 1;
}
auto Rearms(int32_t roll) noexcept -> bool { return roll < RearmBelow; }

// Fix C, FetishShaman. The summon branch (skill 1 while minions < its level, not in state 0xc) stays D2R's.
constexpr int32_t CorpseLimit = 100, ApproachFrom = 15, PerCorpse = 8, StrikeBelow = 0x42;
auto Summons(bool hasSkill1, int32_t minions, int32_t limit, bool inState) noexcept -> bool {
	return hasSkill1 && minions < limit && !inState;
}
// A corpse the search counts: a monster in mode 12 led by the shaman, flagged, not one the shaman cannot raise, within 100.
auto CorpseMatch(int32_t type, int32_t mode, bool ledBySelf, bool flagged, bool noRaise, int32_t metric) noexcept -> bool {
	return type == 1 && mode == 12 && ledBySelf && flagged && !noRaise && metric <= CorpseLimit;
}
auto CastBelow(int32_t p1, int32_t corpses) noexcept -> int32_t { return p1 + PerCorpse * corpses; }
auto ClosesIn(int32_t metric) noexcept -> bool { return metric > ApproachFrom; }
auto Strikes(int32_t roll) noexcept -> bool { return roll < StrikeBelow; }

}  // namespace ai101unres

namespace {

using Unit = void;
using Game = void;
using AiFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
using ScriptFn = bool (*)(Game*, Unit*) noexcept;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

// 09's own entries: the pattern is the function's first bytes (rip-relative displacements wild), found exactly once on 93847
// (checked on the loader's memory dump); the cache rows give the RVA on each known build.
// (game, unit): D2R's scripted action, 1.09d 0x99170
sigscan::Entry g_scripted {"Ai101ScriptedAction", "ai101unres", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 10 48 89 74 24 18 57 48 83 ec 20 48 8b da 45 33 c0 48 8b f1 48 8b cb 41 8d 50 04 e8 ?? ?? ?? ?? 48 8b f8 48 85 c0 0f 84"};
// The `jne` after the scripted walk's result (0x5c57fc, 75 0f): 1.09d ignores that result (0x8d6d0)
sigscan::Entry g_walkTest {"Ai101ScriptedWalkTest", "ai101unres", sigscan::Kind::Code, 21, 0,
                           "44 8b 4f 1c 48 8b d3 44 8b 47 18 48 8b ce e8 ?? ?? ?? ?? 85 c0 75 0f 44 8d 40 19"};
// (unit, slot, 0) -> the unit's AI slot record or null (1.09d 0x6fcbc570)
sigscan::Entry g_slotRec {"Ai101SlotRecord", "ai101unres", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 10 48 89 74 24 18 57 48 83 ec 20 41 8b f0 8b fa 48 8b d9 48 85 c9 74 0a e8 ?? ?? ?? ?? 83 f8 01 74 1d"};
// FetishShaman think (game, unit, ctx): 1.09d 0x92c80
sigscan::Entry g_fetishThink {"Ai101FetishShaman", "ai101unres", sigscan::Kind::Code, 0, 0,
                              "48 89 5c 24 20 55 56 57 41 54 41 55 41 56 41 57 48 81 ec f0 00 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4 48 89 84 24 e0 00 00 00 "
                              "41 8b 78 20 48 8b f1 4d 8b 68 10"};
// (unit) -> the unit that leads it (1.09d 0x8c860)
sigscan::Entry g_leader {"Ai101Leader", "ai101unres", sigscan::Kind::Code, 0, 0,
                         "40 53 48 83 ec 20 48 8b d9 e8 ?? ?? ?? ?? 83 f8 01 0f 85 9e 00 00 00 48 85 db 74 0d"};
// (unit) -> bit 1 of the unit flags (+0x124): 1.09d tests +0xe8 & 2
sigscan::Entry g_flagged {"Ai101UnitFlag2", "ai101unres", sigscan::Kind::Code, 0, 0,
                          "48 83 ec 28 48 85 c9 75 1a 88 4c 24 30 48 8d 4c 24 30 e8 ?? ?? ?? ?? 84 c0 74 01 cc 33 c0 48 83 c4 28 c3 8b 81 24 01 00 00 d1 e8 83 e0 01"};
// (unit) -> non-zero for a monster the shaman cannot raise (1.09d D2Common 10560)
sigscan::Entry g_noRaise {"Ai101NoRaise", "ai101unres", sigscan::Kind::Code, 0, 0,
                          "40 53 48 83 ec 20 48 8b d9 e8 ?? ?? ?? ?? 0f b6 c8 e8 ?? ?? ?? ?? 48 8b cb 48 8b 90 d8 03 00 00 48 83 c4 20 5b e9"};
// (unit, skill id, -1) -> the unit's skill or null (1.09d D2Common 10953's lookup)
sigscan::Entry g_skillById {"Ai101SkillById", "ai101unres", sigscan::Kind::Code, 0, 0,
                            "48 89 5c 24 08 57 48 83 ec 20 41 8b d8 8b fa e8 ?? ?? ?? ?? 48 85 c0 75 20"};
// (game, unit, target, 4, 0): 1.09d 0x8dbb0, the strike that closes in on the target
sigscan::Entry g_strike {"Ai101UnresStrike", "ai101unres", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 48 89 6c 24 18 56 57 41 56 48 83 ec 40 4c 8b f1"};
// (game, unit, out, callback, 1): 1.09d 0xa4c50, runs the callback (game, self, candidate, out) on each unit near
sigscan::Entry g_search {"Ai101UnresSearch", "ai101unres", sigscan::Kind::Code, 0, 0, "40 55 53 56 57 41 54 41 56 41 57 48 8d 6c 24 e1 48 81 ec 90 00 00 00 49 8b d9"};
// (game, unit, skill, target, x, y) -> 1 when the skill can be used there (1.09d 0x8f510)
sigscan::Entry g_castable {"Ai101UnresCastable", "ai101unres", sigscan::Kind::Code, 0, 0, "48 89 5c 24 10 48 89 6c 24 20 56 57 41 54 41 56 41 57 48 83 ec 50 4c 8b f9"};
// (self, candidate) -> 1.09d's distance metric: max + min/2 less the size of self (1.09d 0xa4150)
sigscan::Entry g_dist {"Ai101UnresDist", "ai101unres", sigscan::Kind::Code, 0, 0, "48 89 5c 24 10 48 89 6c 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 83 ec 20 48 8b da"};
// (game, unit, target, distance, 0): walk at the target to that distance (1.09d 0x8da30)
sigscan::Entry g_approachTo {"Ai101ApproachTo", "ai101unres", sigscan::Kind::Code, 0, 0,
                             "48 89 5c 24 10 48 89 6c 24 18 48 89 74 24 20 41 56 48 83 ec 40 45 0f b6 f1 49 8b d8 48 8b f2 48 8b e9 4d 85 c0 75 0d"};
// (game, unit, &cmd): tells the unit's leader what it is about to do (1.09d 0x8c5c0)
sigscan::Entry g_tellLeader {"Ai101TellLeader", "ai101unres", sigscan::Kind::Code, 0, 0,
                             "40 53 41 56 41 57 48 83 ec 20 4c 8b f9 4d 8b f0 48 8b ca e8 ?? ?? ?? ?? 48 8b d8 48 85 c0 0f 84 a8 01 00 00 48 8b c8 e8 ?? ?? ?? ?? "
                             "83 f8 01 0f 85 97 01 00 00"};
// (game, unit, skill, target, 0, 0): casts in mode 14 (the sequence mode), 1.09d 0x8d170
sigscan::Entry g_castSeq {"Ai101CastSequence", "ai101unres", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 08 48 89 6c 24 10 56 57 41 56 48 83 ec 50 4d 8b f1 41 8b f8 48 8b ea 48 8b f1 45 85 c0 0f 88 b6 00 00 00 0f b6 89 06 01 00 00"};
sigscan::Entry* const g_ownEntries[] = {&g_scripted, &g_walkTest, &g_slotRec, &g_fetishThink, &g_leader, &g_flagged,   &g_noRaise,
                                        &g_skillById, &g_strike,   &g_search,  &g_castable,    &g_dist,   &g_approachTo, &g_tellLeader, &g_castSeq};
constexpr sigscan::CacheRow Cache93847[] = {{&g_scripted, 0x5c56b0}, {&g_walkTest, 0x5c57fc}, {&g_slotRec, 0x4a4710}, {&g_fetishThink, 0x5aefb0},
                                            {&g_leader, 0x4a53c0},   {&g_flagged, 0x3500e0},  {&g_noRaise, 0x336300}, {&g_skillById, 0x33dcd0},
                                            {&g_strike, 0x4a7f70},   {&g_search, 0x596340},   {&g_castable, 0x5a7510}, {&g_dist, 0x596720},
                                            {&g_approachTo, 0x4a8090}, {&g_tellLeader, 0x4a48a0}, {&g_castSeq, 0x4a7cf0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 15}};
sigscan::Entry* const g_uses[] = {&g_scripted, &g_walkTest, &g_slotRec,  &g_fetishThink, &g_leader,  &g_flagged,       &g_noRaise,
                                  &g_skillById, &g_strike,   &g_search,   &g_castable,    &g_dist,    &g_approachTo,    &g_tellLeader,
                                  &g_castSeq,   &d2r::sig::AiIdle, &d2r::sig::UnitSeed, &d2r::sig::UnitClassOf, &d2r::sig::UnitModeOf,
                                  &d2r::sig::UnitId, &d2r::sig::UnitHasState, &d2r::sig::SetStateBit, &d2r::sig::UnitSkillLevel,
                                  &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"ai101unres", g_uses, g_ownEntries, Caches};

template <typename T>
auto Fld(const uint8_t* p, int off) noexcept -> T {
	return d2r::At<T>(p, off);
}

// D2R's think context: +0x10 target, +0x20 int (minions for the shaman), +0x28 monstats record, +0x38 byte difficulty
struct Ctx {
	uint8_t* c;
	auto Target() const noexcept -> Unit* { return Fld<Unit*>(c, 0x10); }
	auto Count() const noexcept -> int32_t { return Fld<int32_t>(c, 0x20); }
	auto Rec() const noexcept -> const uint8_t* { return Fld<const uint8_t*>(c, 0x28); }
	auto Diff() const noexcept -> int32_t { return Fld<uint8_t>(c, 0x38); }
	// aipN (1..8) of the record for this difficulty, 1.09d's PN (#93)
	auto P(int n) const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x90 + (n - 1) * 6 + Diff() * 2); }
	auto Skill(int n) const noexcept -> int32_t { return Fld<int16_t>(Rec(), 0x1c4 + (n - 1) * 2); }
};

auto Roll(Unit* unit, uint32_t n) noexcept -> int32_t {
	auto* seed = d2r::Engine<Fn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(unit);
	return static_cast<int32_t>(d2r::RandomBelow(seed, n));
}
void Idle(Game* g, Unit* u, int n) noexcept { d2r::Engine<Fn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, n); }
void Strike(Game* g, Unit* u, Unit* t) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(g_strike)(g, u, t, 4, 0); }
void ApproachTo(Game* g, Unit* u, Unit* t, int dist) noexcept { d2r::Engine<Fn<void, Game*, Unit*, Unit*, int, int>>(g_approachTo)(g, u, t, dist, 0); }
auto Castable(Game* g, Unit* u, int skill, Unit* t) noexcept -> bool {
	return d2r::Engine<Fn<int32_t, Game*, Unit*, int, Unit*, int, int>>(g_castable)(g, u, skill, t, 0, 0) != 0;
}
auto Metric(Unit* self, Unit* cand) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*, Unit*>>(g_dist)(self, cand); }
auto UnitType(Unit* u) noexcept -> int32_t { return d2r::At<int32_t>(u, d2r::rva::UnitType); }
auto Mode(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitModeOf)(u); }
auto ClassOf(Unit* u) noexcept -> int32_t { return d2r::Engine<Fn<int32_t, Unit*>>(d2r::sig::UnitClassOf)(u); }
auto HasState(Unit* u, int state) noexcept -> bool { return d2r::Engine<Fn<int32_t, Unit*, int>>(d2r::sig::UnitHasState)(u, state) != 0; }
auto SlotRec(Unit* u, int slot) noexcept -> uint8_t* { return d2r::Engine<Fn<uint8_t*, Unit*, int, int>>(g_slotRec)(u, slot, 0); }

// One log line the first time (and at 100, 10,000...) a branch is taken: the game-check proof.
// The test word ai101trace in 09-rules-off.txt logs every hit.
std::atomic<uint32_t> g_hits[8];
bool g_trace = false;
void Hit(int slot, const char* what) noexcept {
	if (g_trace || plog::Sample(g_hits[slot])) {
		plog::Info("ai101unres: %s (%u so far)", what, g_hits[slot].load());
	}
}

ScriptFn g_scriptedOrig = nullptr;
AiFn g_fetishOrig = nullptr;

// Fix B (D2R 0x5c56b0, 1.09d 0x99170). The original runs whole; afterwards, for class 178, a slot-5 action tick that was not
// the slot-4 block or the scripted walk rolls rand(100) < 0x42 and re-arms action 8, as 1.09d does at 0x99450.
auto Scripted(Game* g, Unit* u) noexcept -> bool {
	const uint8_t* r4 = SlotRec(u, 4);
	const bool slot4 = r4 != nullptr && Fld<int32_t>(r4, 0x1c) > 0;
	uint8_t* r5 = SlotRec(u, 5);
	const int32_t before = r5 != nullptr ? Fld<int32_t>(r5, 0x20) : 0;
	const bool acted = g_scriptedOrig(g, u);
	if (r5 != nullptr && ai101unres::RearmRolls(ClassOf(u), acted, slot4, before, Fld<int32_t>(r5, 0x20)) && ai101unres::Rearms(Roll(u, 100))) {
		Hit(0, "class 178 re-arms action 8 after acting (rand(100) < 66)");
		*reinterpret_cast<int32_t*>(r5 + 0x14) = ai101unres::RearmAction;
	}
	return acted;
}

// The search callback (game, self, candidate, out): out +0 the corpse found (the last that passes), +8 how many, +0xc its metric.
// 1.09d 0xa4a20.
auto CorpseCb(Game*, Unit* self, Unit* cand, uint8_t* out) noexcept -> int {
	if (UnitType(cand) == 1 && Mode(cand) == 12) {
		const int32_t metric = Metric(self, cand);
		const bool ledBySelf = d2r::Engine<Fn<Unit*, Unit*>>(g_leader)(cand) == self;
		const bool flagged = d2r::Engine<Fn<int32_t, Unit*>>(g_flagged)(cand) != 0;
		const bool noRaise = d2r::Engine<Fn<int32_t, Unit*>>(g_noRaise)(cand) != 0;
		if (ai101unres::CorpseMatch(1, 12, ledBySelf, flagged, noRaise, metric)) {
			*reinterpret_cast<Unit**>(out) = cand;
			*reinterpret_cast<int32_t*>(out + 8) += 1;
			*reinterpret_cast<int32_t*>(out + 0xc) = metric;
		}
	}
	return 0;
}

// Fix C: FetishShaman (D2R 0x5aefb0, 1.09d 0x92c80). Skills: 1 summon, 3 resurrect. A think with no target runs D2R's own.
void Fetish(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x{raw};
	Unit* const t = x.Target();
	if (t == nullptr) {
		g_fetishOrig(g, u, raw);
		return;
	}
	// The summon branch: D2R's own code does it (it is 1.09d's), so run the original when its test passes.
	int32_t limit = 1;
	if (x.Skill(1) >= 0) {
		void* const sk = d2r::Engine<Fn<void*, Unit*, int, int>>(g_skillById)(u, x.Skill(1), -1);
		if (sk != nullptr) {
			limit = d2r::Engine<Fn<int32_t, Unit*, void*, int, int>>(d2r::sig::UnitSkillLevel)(u, sk, 1, 0);
			limit = limit > 0 ? limit : 1;
		}
	}
	if (ai101unres::Summons(x.Skill(1) >= 0, x.Count(), limit, HasState(u, 0xc))) {
		g_fetishOrig(g, u, raw);
		return;
	}
	if (HasState(u, 0xc)) {
		d2r::Engine<Fn<void, Unit*, int, int>>(d2r::sig::SetStateBit)(u, 0xc, 0);
	}
	uint8_t out[0x20] = {};
	d2r::Engine<Fn<void, Game*, Unit*, void*, void*, int>>(g_search)(g, u, out, reinterpret_cast<void*>(CorpseCb), 1);
	Unit* const corpse = *reinterpret_cast<Unit**>(out);
	if (corpse != nullptr) {
		const int32_t corpses = *reinterpret_cast<int32_t*>(out + 8);
		const int32_t metric = *reinterpret_cast<int32_t*>(out + 0xc);
		if (Roll(u, 100) < ai101unres::CastBelow(x.P(1), corpses) && Castable(g, u, x.Skill(3), corpse)) {
			if (ai101unres::ClosesIn(metric)) {
				Hit(1, "FetishShaman walks to a corpse more than 15 away");
				ApproachTo(g, u, corpse, 10);
				return;
			}
			Hit(2, "FetishShaman resurrects (P1 + 8 per corpse found)");
			// D2R's own corpse cast (0x5af20f): tell the leader (code 0xa, target type 1, id), then cast in the sequence mode
			uint8_t cmd[0x20] = {};
			*reinterpret_cast<int32_t*>(cmd + 0x10) = 0xa;
			*reinterpret_cast<int32_t*>(cmd + 0x14) = 1;
			*reinterpret_cast<uint32_t*>(cmd + 0x18) = d2r::Engine<Fn<uint32_t, Unit*>>(d2r::sig::UnitId)(corpse);
			d2r::Engine<Fn<void, Game*, Unit*, void*>>(g_tellLeader)(g, u, cmd);
			d2r::Engine<Fn<void, Game*, Unit*, int, Unit*, int, int>>(g_castSeq)(g, u, x.Skill(3), corpse, 0, 0);
			return;
		}
	}
	if (ai101unres::Strikes(Roll(u, 100))) {
		Hit(3, "FetishShaman strikes (rand(100) < 66)");
		Strike(g, u, t);
	} else {
		Idle(g, u, 10);
	}
}

// The expected bytes of each place (whole instructions, none position dependent)
// scripted action: mov [rsp+0x10],rbx / mov [rsp+0x18],rsi / push rdi / sub rsp,0x20
constexpr uint8_t ScriptedEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xec, 0x20};
// FetishShaman think: mov [rsp+0x20],rbx / push rbp / push rsi / push rdi
constexpr uint8_t ThinkEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57};
// jne +0xf (skip the idle 0x19), its opcode becomes jmp
constexpr uint8_t WalkTest[] = {0x75};  // PatchWriteU8 writes one byte: expected is that byte (the 0x0f is in the pattern)
constexpr uint8_t Jmp = 0xeb;

}  // namespace

void InstallAi101Unres(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	char on[160] = "";
	char bad[160] = "";
	auto add = [](char* list, size_t cap, const char* name) noexcept {
		const size_t n = std::strlen(list);
		std::snprintf(list + n, cap - n, "%s%s", n ? ", " : "", name);
	};
	g_trace = off_switch::Off("ai101trace");
	// the part runs only when its `uses` all resolved
	if (context->PatchWriteU8(g_walkTest.rva, WalkTest, sizeof(WalkTest), Jmp)) {
		add(on, sizeof(on), "scripted walk");
	} else {
		add(bad, sizeof(bad), "scripted walk");
	}
	if (context->InstallInlineHook(g_scripted.rva, ScriptedEntry, sizeof(ScriptedEntry), reinterpret_cast<void*>(Scripted),
	                               reinterpret_cast<void**>(&g_scriptedOrig))) {
		add(on, sizeof(on), "scripted action");
	} else {
		add(bad, sizeof(bad), "scripted action");
	}
	if (context->InstallInlineHook(g_fetishThink.rva, ThinkEntry, sizeof(ThinkEntry), reinterpret_cast<void*>(Fetish),
	                               reinterpret_cast<void**>(&g_fetishOrig))) {
		add(on, sizeof(on), "FetishShaman");
	} else {
		add(bad, sizeof(bad), "FetishShaman");
	}
	std::snprintf(report, size, "%s: %s%s%s", bad[0] ? "partly on" : "on", on, bad[0] ? "; bytes differ, left as D2R: " : "", bad);
}
