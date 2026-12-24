// ai_101_hard2: monster AI part ai101hard2 (#264): Summoner and AbyssKnight play as in 1.09d.
//
// Think signature (game, unit, ctx): ctx +0x00 state block (+0x44 is 1.09d's +0x14), +0x10 target, +0x20 int dist,
// +0x24 int melee-contact flag, +0x28 monstats record, +0x38 byte difficulty. The record's aipN (+0x90 + 6 * (N - 1) +
// 2 * difficulty) holds 1.09d's PN (plain copy, #93). Every engine address is a signature entry (own_sigs.h).
//
//  - Summoner (D2R 0x5b4d50, 1.09d 0x94950): the whole think is 1.09d's tree. D2R picks among five skills with cooldowns
//    and distance ranges; 1.09d: (first think: D2R's init, as D2R) near (dist < 5) and rand < P5 steps away 6; then
//    fire = the target's fire resistance >= its cold resistance (no target: yes); roll P1 (cold; one more 33% when fire),
//    else roll P2 (fire; one more 33% when not fire), else roll P3 for Weaken, else wander 4. Cold and fire are each
//    one global toggle (the same variable, shared by every Summoner, as 1.09d's _DAT_6fd2c6e8): cold casts Frost Nova
//    (dist < 4) or Glacial Spike, fire casts Fire Ball or Fire Wall, all in mode 7. Without a target D2R's own think runs.
//  - AbyssKnight (D2R 0x5b6df0, 1.09d 0x8e460): D2R's think is the same machine once its numbers are 1.09d's:
//    merge/ai-slot-map.tsv (aip1 40, aip2 80, aip3 90, aip4 10, aip5 6, aip6 1, aip7 70, aip8 32767) and
//    patches/264-abyss-knight.json (Sk1mode, Sk2mode S1). The think is wrapped to raise MissileSkill1 to 323 + the
//    knight's 0-3 roll first, as 1.09d does before the cast: missiles undeadmissile1-4 (part missileskill).
//
// Test word in 09-rules-off.txt: ai101hard2trace logs every Summoner branch and every AbyssKnight think (state before and
// after: 0 -> 1 is the cast, 1 -> 0 the move).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace ai101hard2 {

// Pure decisions (tests/ai_101_hard2_test.cpp).

constexpr int32_t NearDist = 5;          // the step-away test: dist < 5
constexpr int32_t FleeSteps = 6;
constexpr int32_t FrostNovaDist = 4;     // cold casts Frost Nova below this distance
constexpr int32_t WanderRange = 4;
constexpr int32_t BackupRoll = 33;       // the extra roll (fire: cold; not fire: fire) is < 33
constexpr int32_t SkillFrostNova = 44, SkillFireBall = 47, SkillFireWall = 51, SkillGlacialSpike = 55, SkillWeaken = 72;
constexpr int32_t CastMode = 7;          // SC
constexpr int32_t SkillMissile = 183, FirstSkullMissile = 323;

// The skill level 1.09d gives an AbyssKnight from its spawn roll (0-3); 0 for any other value.
auto AbyssMissileLevel(int32_t roll) noexcept -> int32_t { return roll >= 0 && roll < 4 ? FirstSkullMissile + roll : 0; }

enum class Pick { Cold, Fire, Weaken, Wander };

auto SummonerSteps(int32_t dist, int32_t roll, int32_t p5) noexcept -> bool { return dist < NearDist && roll < p5; }
// The target's fire resistance against its cold resistance; with no target the flag stays set.
auto SummonerFireFlag(bool haveTarget, int32_t fireRes, int32_t coldRes) noexcept -> bool { return !haveTarget || fireRes >= coldRes; }

// The rolls are taken in 1.09d's order and only when it takes them; roll(arg) is a new rand(100).
auto SummonerPick(bool fire, int32_t p1, int32_t p2, int32_t p3, int32_t (*roll)(void*) noexcept, void* arg) noexcept -> Pick {
	if (roll(arg) < p1 || (fire && roll(arg) < BackupRoll)) {
		return Pick::Cold;
	}
	if (roll(arg) < p2 || (!fire && roll(arg) < BackupRoll)) {
		return Pick::Fire;
	}
	return roll(arg) < p3 ? Pick::Weaken : Pick::Wander;
}

// Cold and fire flip the one toggle first. Cold: on and close is Frost Nova, else Glacial Spike. Fire: on is Fire Ball,
// else Fire Wall.
auto SummonerColdSkill(bool& toggle, int32_t dist) noexcept -> int32_t {
	toggle = !toggle;
	return toggle && dist < FrostNovaDist ? SkillFrostNova : SkillGlacialSpike;
}
auto SummonerFireSkill(bool& toggle) noexcept -> int32_t {
	toggle = !toggle;
	return toggle ? SkillFireBall : SkillFireWall;
}

}  // namespace ai101hard2

namespace {

using Unit = d2r::Unit;
using Game = void;
using ThinkFn = void (*)(Game*, Unit*, uint8_t*) noexcept;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

// The part's own entries: a function's first bytes (Code), unique on 93847 (tools/address_scan.py rules); the cache gives
// the RVA on each known build.
sigscan::Entry g_summonerThink {"SummonerThink", "ai101hard2", sigscan::Kind::Code, 0, 0,
                                "48 89 5c 24 08 55 56 57 41 54 41 55 41 56 41 57 48 83 ec 50 41 8b 40 20 48 8b e9"};
sigscan::Entry g_abyssThink {"AbyssKnightThink", "ai101hard2", sigscan::Kind::Code, 0, 0,
                             "48 89 5c 24 08 55 56 57 41 54 41 55 41 56 41 57 48 83 ec 40 41 8b 40 20 48 8b e9 4d 8b 60 10"};
// (game, unit, target, steps, 0): walk away from the target
sigscan::Entry g_flee {"AiFlee", "ai101hard2", sigscan::Kind::Code, 0, 0, "48 89 5c 24 20 57 41 56 41 57 48 83 ec 40 45 0f b6 f1"};
// (game, unit, range): a random step within range
sigscan::Entry g_wander {"AiWander", "ai101hard2", sigscan::Kind::Code, 0, 0,
                         "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 41 56 41 57 48 83 ec 40 41 0f b6 e8"};
// (game, unit, target): the Summoner's first-think set-up
sigscan::Entry g_init {"SummonerInit", "ai101hard2", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 57 48 83 ec 30 ba 0c 00 00 00"};
sigscan::Entry* const g_ownEntries[] = {&g_summonerThink, &g_abyssThink, &g_flee, &g_wander, &g_init};
constexpr sigscan::CacheRow Cache93847[] = {{&g_summonerThink, 0x5b4d50}, {&g_abyssThink, 0x5b6df0}, {&g_flee, 0x4a7df0},
                                            {&g_wander, 0x4a8320}, {&g_init, 0x5a0b80}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 5}};
// Everything the part reads: its own entries, the shared ones, and the record offsets (UnitType, UnitPath, ...)
// Not g_abyssThink: a miss there must not switch Summoner off
sigscan::Entry* const g_uses[] = {&g_summonerThink,    &g_flee,           &g_wander,         &g_init,
                                  &own_sigs::SetSkillLevel, &d2r::sig::UnitSeed, &d2r::sig::AiUseSkill, &d2r::sig::UnitStat, &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"ai101hard2", g_uses, g_ownEntries, Caches};

// Entry bytes (whole instructions, none position dependent): mov [rsp+8],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / sub rsp,N
constexpr uint8_t SummonerEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54,
                                     0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x50};
constexpr uint8_t AbyssEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54,
                                  0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40};

constexpr int StatColdRes = 0x2b, StatFireRes = 0x27;

struct Ctx {
	uint8_t* c;
	auto State() const noexcept -> uint8_t* { return d2r::At<uint8_t*>(c, 0); }
	auto Target() const noexcept -> Unit* { return d2r::At<Unit*>(c, 0x10); }
	auto Dist() const noexcept -> int32_t { return d2r::At<int32_t>(c, 0x20); }
	auto Flag() const noexcept -> int32_t { return d2r::At<int32_t>(c, 0x24); }
	auto Rec() const noexcept -> const uint8_t* { return d2r::At<const uint8_t*>(c, 0x28); }
	auto Diff() const noexcept -> int32_t { return d2r::At<uint8_t>(c, 0x38); }
	// aipN (1..8) of the record for this difficulty, 1.09d's PN.
	auto P(int n) const noexcept -> int32_t { return d2r::At<int16_t>(Rec(), 0x90 + (n - 1) * 6 + Diff() * 2); }
};

ThinkFn g_summonerOrig = nullptr;
ThinkFn g_abyssOrig = nullptr;
bool g_trace = false;
std::atomic<bool> g_toggle {false};  // 1.09d's _DAT_6fd2c6e8: one flag for cold and fire, every Summoner, starts clear
std::atomic<uint32_t> g_hits[8];

void Hit(int slot, const char* what) noexcept {
	if (g_trace || plog::Sample(g_hits[slot])) {
		plog::Info("ai101hard2: %s (%u so far)", what, g_hits[slot].load());
	}
}

auto Roll(Unit* unit) noexcept -> int32_t {
	auto* seed = d2r::Engine<Fn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(unit);
	return static_cast<int32_t>(d2r::RandomBelow(seed, 100));
}

void Cast(Game* g, Unit* u, int32_t skill, Unit* target, int32_t x, int32_t y) noexcept {
	d2r::Engine<Fn<uint64_t, Game*, Unit*, uint8_t, int32_t, Unit*, int32_t, int32_t, uint8_t>>(d2r::sig::AiUseSkill)(
		g, u, ai101hard2::CastMode, skill, target, x, y, 0);
}

void Summoner(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x {raw};
	Unit* const t = x.Target();
	uint8_t* const st = x.State();
	if (t == nullptr || st == nullptr || x.Rec() == nullptr) {
		g_summonerOrig(g, u, raw);  // 1.09d's think needs a target too: D2R keeps what it does without one
		return;
	}
	auto& s44 = *reinterpret_cast<int32_t*>(st + 0x44);
	if (s44 == 0) {
		d2r::Engine<Fn<void, Game*, Unit*, Unit*>>(g_init)(g, u, t);
		s44 = 1;
	}
	const int32_t dist = x.Dist();
	if (ai101hard2::SummonerSteps(dist, Roll(u), x.P(5))) {
		Hit(0, "Summoner steps away (near, aip5)");
		d2r::Engine<Fn<void, Game*, Unit*, Unit*, int32_t, int32_t>>(g_flee)(g, u, t, ai101hard2::FleeSteps, 0);
	}
	auto stat = d2r::Engine<Fn<int32_t, Unit*, int32_t, int32_t>>(d2r::sig::UnitStat);
	const bool fire = ai101hard2::SummonerFireFlag(true, stat(t, StatFireRes, 0), stat(t, StatColdRes, 0));
	int32_t tx = 0, ty = 0;
	d2r::UnitXY(t, &tx, &ty);
	switch (ai101hard2::SummonerPick(fire, x.P(1), x.P(2), x.P(3), [](void* unit) noexcept { return Roll(static_cast<Unit*>(unit)); }, u)) {
	case ai101hard2::Pick::Cold:
		Hit(1, "Summoner casts cold (Frost Nova near, else Glacial Spike)");
		{
			bool on = g_toggle.load();
			const int32_t skill = ai101hard2::SummonerColdSkill(on, dist);
			g_toggle.store(on);
			Cast(g, u, skill, t, tx, ty);
		}
		break;
	case ai101hard2::Pick::Fire:
		Hit(2, "Summoner casts fire (Fire Ball, else Fire Wall)");
		{
			bool on = g_toggle.load();
			const int32_t skill = ai101hard2::SummonerFireSkill(on);
			g_toggle.store(on);
			Cast(g, u, skill, t, tx, ty);
		}
		break;
	case ai101hard2::Pick::Weaken:
		Hit(3, "Summoner casts Weaken");
		Cast(g, u, ai101hard2::SkillWeaken, t, tx, ty);
		break;
	case ai101hard2::Pick::Wander:
		Hit(4, "Summoner wanders 4");
		d2r::Engine<Fn<void, Game*, Unit*, int32_t>>(g_wander)(g, u, ai101hard2::WanderRange);
		break;
	}
}

// AbyssKnight is D2R's own think on 1.09d's numbers; the wrapper sets the missile's level and, traced, logs the state.
void Abyss(Game* g, Unit* u, uint8_t* raw) noexcept {
	const Ctx x {raw};
	// The spawn roll is in the monster data (unit +0x10) at +0x12 on D2R, unit +0x7e on 1.09d.
	const uint8_t* const data = u != nullptr ? d2r::At<const uint8_t*>(u, 0x10) : nullptr;
	const int32_t level = data != nullptr ? ai101hard2::AbyssMissileLevel(d2r::At<uint8_t>(data, 0x12)) : 0;
	if (level != 0) {
		d2r::Engine<Fn<void, Unit*, int, int, int, const char*, int>>(own_sigs::SetSkillLevel)(u, ai101hard2::SkillMissile, level, 0,
		                                                                                      __FILE__, __LINE__);
	}
	uint8_t* const st = x.State();
	const int32_t before = st != nullptr ? *reinterpret_cast<int32_t*>(st + 0x44) : -1;
	g_abyssOrig(g, u, raw);
	if (!g_trace) {
		return;
	}
	const int32_t after = st != nullptr ? *reinterpret_cast<int32_t*>(st + 0x44) : -1;
	plog::Info("ai101hard2: AbyssKnight dist %d melee %d state %d -> %d%s", x.Dist(), x.Flag(), before, after,
	           before == 0 && after == 1 ? " (cast)" : (before == 1 && after == 0 ? " (move)" : ""));
}

}  // namespace

void InstallAi101Hard2(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai101hard2trace");
	const bool abyss = g_abyssThink.rva != 0 &&
	                   context->InstallInlineHook(g_abyssThink.rva, AbyssEntry, sizeof(AbyssEntry), reinterpret_cast<void*>(Abyss),
	                                              reinterpret_cast<void**>(&g_abyssOrig));
	if (!context->InstallInlineHook(g_summonerThink.rva, SummonerEntry, sizeof(SummonerEntry), reinterpret_cast<void*>(Summoner),
	                                reinterpret_cast<void**>(&g_summonerOrig))) {
		g_summonerOrig = nullptr;
		std::snprintf(report, size, "FAILED: Summoner bytes differ at 0x%llx, left as D2R; AbyssKnight %s",
		              static_cast<unsigned long long>(g_summonerThink.rva), abyss ? "on" : "hook FAILED");
		return;
	}
	std::snprintf(report, size, "on: Summoner 0x%llx runs 1.09d's tree; AbyssKnight %s%s",
	              static_cast<unsigned long long>(g_summonerThink.rva), abyss ? "missile level on" : "hook FAILED",
	              g_trace ? ", tracing" : "");
}
