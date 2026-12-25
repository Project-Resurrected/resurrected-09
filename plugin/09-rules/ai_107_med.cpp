// ai107med: ReanimatedHorde, SiegeBeast and SiegeTower think as 1.09d (#272, parent #107). Research:
// docs/research/monster-ai-functions.md rows 113-115, re-read in Ghidra for this part (1.09d D2Game 0xa0b90, 0xa1490 and 0xa0900,
// D2R 0x5c34c0, 0x5c2f50 and 0x5c31a0). Overseer (#300) and Succubus and SuccubusWitch (#301) have their own blocks below.
//
// The thinks take (game, unit, tick) and read their numbers from the tick block (+0x10 target, +0x20 distance, +0x24 target in
// melee range, +0x28 the monster's AI record) and from the record's aip shorts (aip1 +0x90 ... each + 2 * difficulty). Most of
// the port is data (109d-ai-slot-map.tsv, patches/272-siege-beast-modes.json); three byte patches are the parts data cannot say.
//
//  - ReanimatedHorde (0x5c2f50): 1.09d casts Charge when 2 < dist < 10 (and roll < P4); D2R when 5 < dist < aip3 (aip3 = 10 by
//    data). The lower bound is the immediate of `cmp r13d, 5` at 0x5c3052: 5 becomes 2.
//  - SiegeBeast (0x5c31a0): 1.09d, after a missed melee attack roll, takes the out-of-melee steps: the stomp when
//    rand < P3 and the target is in the skill's range, else (sight clear and rand < P2) speed 100, then the step towards the
//    target. D2R idles aip4 after the miss. The idle (`movsx r8d, aip4 / call idle`, 14 bytes at 0x5c3348) becomes
//    `movsx eax, [rsi+0x1c4]` (the Skill1 id) / `jmp 0x5c335b` (`xor ebx, ebx`, which then tests that id and runs the
//    out-of-melee stomp block) and nops. D2R's own in-melee stomp roll (aip3, before the attack roll, no range check) is
//    turned off by data (aip3 = 0), as 1.09d has none before the attack roll.
//  - SiegeTower (0x5c34c0): 1.09d takes partners within 25 (0x19); D2R's search radius is the squared immediate 0x190 (20) at
//    0x5c3517, which becomes 0x271 (625 = 25 squared). 1.09d's gate (no search while the tick distance to the target is 0x14
//    or more) is not patched.
//
// SiegeTower has no hook: its 13-byte entry is too short for one, and the next instruction is RIP-relative.
// The ReanimatedHorde and SiegeBeast hooks run D2R's think and log a sample of them. After a logged think they log a cast: the unit's mode changed to an attack or skill mode,
// with the current skill id. Test word in 09-rules-off.txt: ai107trace logs every think.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai107med {

// ReanimatedHorde: is the target in the Charge window? 1.09d: 2 < dist < 10. D2R: lower < dist < aip3.
auto ChargeWindow(int32_t dist, int32_t lower, int32_t upper) noexcept -> bool {
	return dist > lower && dist < upper;
}
constexpr int32_t ChargeLower109d = 2, ChargeLowerD2r = 5, ChargeUpper109d = 10;

// The byte patches: 0 ReanimatedHorde's Charge lower bound, 1 SiegeBeast's missed melee roll, 2 SiegeTower's search radius.
constexpr int PatchCount = 3;
namespace {
constexpr uint64_t PatchRvas[PatchCount] = {0x5c3055, 0x5c3348, 0x5c351b};
constexpr size_t PatchSizes[PatchCount] = {1, 14, 4};
// the 5 of `cmp r13d, 5`
constexpr uint8_t HordeD2r[] = {0x05}, HordePatched[] = {0x02};
// movsx r8d,[rsi+r13*2+0xa2] / call idle  ->  movsx eax,[rsi+0x1c4] / jmp 0x5c335b / 5 nops
constexpr uint8_t BeastD2r[] = {0x46, 0x0f, 0xbf, 0x84, 0x6e, 0xa2, 0x00, 0x00, 0x00, 0xe8, 0xba, 0x39, 0xee, 0xff};
constexpr uint8_t BeastPatched[] = {0x0f, 0xbf, 0x86, 0xc4, 0x01, 0x00, 0x00, 0xeb, 0x0a, 0x90, 0x90, 0x90, 0x90, 0x90};
// the imm32 of `mov dword [rsp+0x50], 0x190`  ->  0x271
constexpr uint8_t TowerD2r[] = {0x90, 0x01, 0x00, 0x00}, TowerPatched[] = {0x71, 0x02, 0x00, 0x00};
constexpr const uint8_t* PatchOriginal[PatchCount] = {HordeD2r, BeastD2r, TowerD2r};
constexpr const uint8_t* PatchNew[PatchCount] = {HordePatched, BeastPatched, TowerPatched};
}  // namespace

auto PatchRva(int which) noexcept -> uint64_t { return PatchRvas[which]; }
auto PatchSize(int which) noexcept -> size_t { return PatchSizes[which]; }
auto PatchOriginalBytes(int which) noexcept -> const uint8_t* { return PatchOriginal[which]; }
auto PatchNewBytes(int which) noexcept -> const uint8_t* { return PatchNew[which]; }

// Is `mode` an attack or skill mode (A1 4, A2 5, SC 7, S1-S4 8-11, SQ 14), as opposed to idle, movement, hit, block, dead?
auto IsActionMode(int32_t mode) noexcept -> bool {
	return (mode >= 4 && mode <= 5) || (mode >= 7 && mode <= 11) || mode == 14;
}

}  // namespace ai107med

namespace {

using d2r::At;
using d2r::Unit;
using d2r::Game;

constexpr uint64_t HordeThink = 0x5c2f50;
constexpr uint64_t BeastThink = 0x5c31a0;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi / push rdi,r12,r13,r14,r15 / sub rsp,0x40
constexpr uint8_t HordeEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24,
                                  0x18, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40};
// mov [rsp+0x20],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / sub rsp,0xd0
constexpr uint8_t BeastEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
                                  0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xd0, 0x00, 0x00, 0x00};

using ThinkFn = void (*)(Game* game, Unit* unit, uint8_t* tick) noexcept;

ThinkFn g_horde = nullptr;
ThinkFn g_beast = nullptr;
bool g_trace = false;
std::atomic<uint32_t> g_calls[2];

// The unit's current skill id, as D2R reads it (0x34ba40 -> 0x33e080): (int16)[[[unit+0x100]+0x18]]; -1 when a link is null.
auto CurrentSkillId(const Unit* unit) noexcept -> int32_t {
	const uint8_t* list = nullptr;
	const uint8_t* skill = nullptr;
	const uint8_t* data = nullptr;
	std::memcpy(&list, reinterpret_cast<const uint8_t*>(unit) + 0x100, sizeof(list));
	if (list == nullptr) {
		return -1;
	}
	std::memcpy(&skill, list + 0x18, sizeof(skill));
	if (skill == nullptr) {
		return -1;
	}
	std::memcpy(&data, skill, sizeof(data));
	if (data == nullptr) {
		return -1;
	}
	int16_t id = 0;
	std::memcpy(&id, data, sizeof(id));
	return id;
}

void Run(int which, ThinkFn think, Game* game, Unit* unit, uint8_t* tick) noexcept {
	static const char* const Names[] = {"ReanimatedHorde", "SiegeBeast"};
	const bool log = g_trace || plog::Sample(g_calls[which]);
	const int32_t dist = At<int32_t>(tick, d2r::rva::AiTickDistance);
	const int32_t classId = At<int32_t>(unit, d2r::rva::UnitClassId);
	const int32_t before = At<int32_t>(unit, d2r::rva::UnitMode);
	if (log) {
		plog::Info("ai107med: %s class %d: %s, dist %d%s", Names[which], classId,
		           At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0 ? "in melee range" : "not in melee range", dist,
		           which == 0 && ai107med::ChargeWindow(dist, ai107med::ChargeLower109d, ai107med::ChargeUpper109d)
		               ? " (charge window)" : "");
	}
	think(game, unit, tick);
	const int32_t after = At<int32_t>(unit, d2r::rva::UnitMode);
	if (log && after != before && ai107med::IsActionMode(after)) {
		plog::Info("ai107med: %s class %d cast skill %d mode %d dist %d", Names[which], classId, CurrentSkillId(unit), after, dist);
	}
}

void HookedHorde(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_horde != nullptr) {
		Run(0, g_horde, game, unit, tick);
	}
}

void HookedBeast(Game* game, Unit* unit, uint8_t* tick) noexcept {
	if (g_beast != nullptr) {
		Run(1, g_beast, game, unit, tick);
	}
}

}  // namespace

// ---- Overseer (#300) ----
// Overseer (BloodBoss, HellWhip, Lasher, OverLord, OverSeer): D2R's think 0x5c2290 is replaced whole by 1.09d's 0xa17c0 with
// its scan callbacks 0xa1a80 (heal) and 0xa1af0 (whip), run by 0xa4c50. PN is aipN (plain copy of the slot map). Order: Cry
// Help, melee, the P5 move, the P2 heal, the whip, a step to the target. D2R casts first and moves on every think.
// 1.09d's unit alignment (D2Common 10562) is 2 for a common monster and 0 for a player's side; D2R's is 0 and 2. So 1.09d's
// "not 0" in front of the whip is D2R's "not 2". No skill level is set before a cast.
namespace ai107med {

// Skills and the modes 1.09d casts them in (S1, S2, A2; patches/300-overseer-modes.json has the same for D2R's own think)
constexpr int32_t OvCryHelp = 0x122, OvHeal = 0x123, OvWhip = 0x127;
constexpr uint8_t OvCryHelpMode = 8, OvHealMode = 9, OvWhipMode = 5;
constexpr int32_t OvHealRange = 0x18;

enum class OvStep { Flee, Approach, Strike };
// The P5 move keeps the Overseer about P4 from its target
auto OvMove(int32_t dist, int32_t p4) noexcept -> OvStep {
	return dist < p4 - 10 ? OvStep::Flee : dist > p4 + 10 ? OvStep::Approach : OvStep::Strike;
}
auto OvMeleeMode(int32_t roll) noexcept -> int { return roll < 0x32 ? 4 : 5; }
auto OvWhipRoll(int32_t roll, int32_t p3) noexcept -> bool { return roll > p3; }
auto OvStepRoll(int32_t roll) noexcept -> bool { return roll > 0x14; }
// Base class minion1 (0x1c5): minion1-8, and D2R's own minion9-11
auto OvIsMinion(int32_t cls) noexcept -> bool { return (cls >= 453 && cls <= 460) || (cls >= 682 && cls <= 684); }
// 0xa1a80: a minion within 24 with any damage
auto OvHeals(int32_t cls, int32_t mode, int32_t dist, bool full) noexcept -> bool {
	return OvIsMinion(cls) && mode != 0 && mode != 12 && dist <= OvHealRange && !full;
}
// 0xa1af0: an allied minion at any distance, not under Bloodlust (state 0x8d) and not a unique
auto OvWhips(int32_t cls, int32_t mode, bool ally, bool bloodlust, bool unique) noexcept -> bool {
	return OvIsMinion(cls) && mode != 0 && mode != 12 && ally && !bloodlust && !unique;
}

}  // namespace ai107med

namespace {

template <typename R, typename... A>
using OvFn = R (*)(A...) noexcept;

sigscan::Entry g_ovThink {"Ai107Overseer", "ai107ov", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 20 55 56 57 41 54 41 55 41 56 41 57 48 81 ec d0 00 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4 48 89 "
                          "84 24 c0 00 00 00 41 8b 40 20 48 8b e9 4d 8b 78 10 48 8b ca 89 44 24 48"};
// (game, unit) -> the live unit it is set on, or null (1.09d 0x8e0f0)
sigscan::Entry g_ovVictim {"Ai107Victim", "ai107ov", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 48 8b fa 48 8b f1 e8 ?? ?? ?? ?? 48 8b d8 48 85 c0 74 58"};
// (game, unit): Shenk's quest talk (1.09d 0x72d80)
sigscan::Entry g_ovShenk {"Ai107Shenk", "ai107ov", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 08 57 48 83 ec 30 48 8b fa ba 1f 00 00 00 e8 ?? ?? ?? ?? 48 8b d8 48 85 c0 74 39 80 78 11 00"};
// (unit) -> AI state 3 or 0x13 (1.09d 0xa59b0)
sigscan::Entry g_ovState {"Ai107State", "ai107ov", sigscan::Kind::Code, 0, 0, "48 83 ec 28 e8 ?? ?? ?? ?? 83 c0 fd"};
// (game, unit, target, squares, 0): 1.09d 0x8d750
sigscan::Entry g_ovFlee {"Ai107Flee", "ai107ov", sigscan::Kind::Code, 0, 0, "48 89 5c 24 20 57 41 56 41 57 48 83 ec 40 45 0f b6 f1"};
// (game, unit, target, 5, 0): 1.09d 0x8dbb0
sigscan::Entry g_ovStrike {"Ai107Strike", "ai107ov", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 48 89 6c 24 18 56 57 41 56 48 83 ec 40 4c 8b f1"};
// (game, unit, out, callback, 1) -> the first unit near for which the callback (game, self, candidate, out) is not null
sigscan::Entry g_ovSearch {"Ai107Search", "ai107ov", sigscan::Kind::Code, 0, 0, "40 55 53 56 57 41 54 41 56 41 57 48 8d 6c 24 e1 48 81 ec 90 00 00 00 49 8b d9"};
// (self, candidate): 1.09d 0xa4150 and D2Common 10563
sigscan::Entry g_ovDist {"Ai107Dist", "ai107ov", sigscan::Kind::Code, 0, 0, "48 89 5c 24 10 48 89 6c 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 83 ec 20 48 8b da"};
sigscan::Entry g_ovAlly {"Ai107Ally", "ai107ov", sigscan::Kind::Code, 0, 0, "48 89 5c 24 08 57 48 83 ec 20 48 8b fa 48 85 c9"};
sigscan::Entry* const g_ovOwn[] = {&g_ovThink, &g_ovVictim, &g_ovShenk, &g_ovState, &g_ovFlee, &g_ovStrike, &g_ovSearch, &g_ovDist, &g_ovAlly};
constexpr sigscan::CacheRow OvCache[] = {{&g_ovThink, 0x5c2290}, {&g_ovVictim, 0x4a6dc0}, {&g_ovShenk, 0x549760},
                                         {&g_ovState, 0x597450}, {&g_ovFlee, 0x4a7df0},   {&g_ovStrike, 0x4a7f70},
                                         {&g_ovSearch, 0x596340}, {&g_ovDist, 0x596720},  {&g_ovAlly, 0x2f32d0}};
constexpr sigscan::Cache OvCaches[] = {{0x6ab3782c, OvCache, sizeof(OvCache) / sizeof(OvCache[0])}};
// Its own word ai107ov: a missing Overseer entry leaves the file's other AIs on.
sigscan::Entry* const g_ovUses[] = {&g_ovThink, &g_ovVictim, &g_ovShenk, &g_ovState, &g_ovFlee, &g_ovStrike, &g_ovSearch, &g_ovDist, &g_ovAlly,
                                    &d2r::sig::AiIdle, &d2r::sig::AiAttack, &d2r::sig::AiApproach, &d2r::sig::AiUseSkill, &d2r::sig::UnitSeed,
                                    &d2r::sig::UnitStat, &d2r::sig::UnitMaxLife, &d2r::sig::UnitHasState, &d2r::sig::UnitAlignment,
                                    &d2r::sig::RecordOffsets};
const own_sigs::Register g_ovRegister {"ai107ov", g_ovUses, g_ovOwn, OvCaches};

std::atomic<uint32_t> g_ovHits[8];
void OvHit(int slot, const char* what, int32_t dist) noexcept {
	if (plog::Sample(g_ovHits[slot]) || g_trace) {
		plog::Info("ai107ov: Overseer %s, dist %d (%u so far)", what, dist, g_ovHits[slot].load());
	}
}

auto OvRoll(Unit* u) noexcept -> int32_t {
	return static_cast<int32_t>(d2r::RandomBelow(d2r::Engine<OvFn<uint32_t*, Unit*>>(d2r::sig::UnitSeed)(u), 100));
}
// 1.09d 0xa59d0: the monster's record lists the skill (D2R's record has eight, Sk1 at +0x1c4)
auto OvHas(const uint8_t* rec, int32_t skill) noexcept -> bool {
	for (int i = 0; i < 8; ++i) {
		if (At<int16_t>(rec, 0x1c4 + i * 2) == skill) {
			return true;
		}
	}
	return false;
}
// Casts, then logs what the unit is really doing: REFUSED when the engine did not put it in the cast's mode
void OvCast(Game* g, Unit* u, uint8_t mode, int32_t skill, Unit* t, int slot, const char* what, int32_t dist) noexcept {
	d2r::Engine<OvFn<void, Game*, Unit*, uint8_t, int, Unit*, int, int, int>>(d2r::sig::AiUseSkill)(g, u, mode, skill, t, 0, 0, 0);
	OvHit(At<int32_t>(u, d2r::rva::UnitMode) == mode ? slot : 7, At<int32_t>(u, d2r::rva::UnitMode) == mode ? what : "cast REFUSED", dist);
}
void OvApproach(Game* g, Unit* u, Unit* t) noexcept {
	d2r::Engine<OvFn<void, Game*, Unit*, Unit*, int>>(d2r::sig::AiApproach)(g, u, t, 0);
}
using OvPick = Unit* (*)(Game*, Unit*, Unit*, uint8_t*) noexcept;
auto OvSearch(Game* g, Unit* u, OvPick pick) noexcept -> Unit* {
	uint8_t out[0x40] = {};  // the search passes it to the callback; ours do not use it
	return d2r::Engine<OvFn<Unit*, Game*, Unit*, void*, OvPick, int>>(g_ovSearch)(g, u, out, pick, 1);
}
auto OvHealPick(Game*, Unit* self, Unit* cand, uint8_t*) noexcept -> Unit* {
	if (At<int32_t>(cand, d2r::rva::UnitType) != 1) {
		return nullptr;
	}
	const bool full = d2r::Engine<OvFn<int32_t, Unit*, int, int>>(d2r::sig::UnitStat)(cand, 6, 0) ==
	                  d2r::Engine<OvFn<int32_t, Unit*>>(d2r::sig::UnitMaxLife)(cand);
	const int32_t dist = d2r::Engine<OvFn<int32_t, Unit*, Unit*>>(g_ovDist)(self, cand);
	return ai107med::OvHeals(At<int32_t>(cand, d2r::rva::UnitClassId), At<int32_t>(cand, d2r::rva::UnitMode), dist, full) ? cand : nullptr;
}
auto OvWhipPick(Game*, Unit* self, Unit* cand, uint8_t*) noexcept -> Unit* {
	if (cand == self || At<int32_t>(cand, d2r::rva::UnitType) != 1) {
		return nullptr;
	}
	const uint8_t* const data = At<const uint8_t*>(cand, 0x10);  // monster data: type flags +0x1a, 8 is a unique
	const bool ally = d2r::Engine<OvFn<int32_t, Unit*, Unit*>>(g_ovAlly)(self, cand) != 0;
	const bool bloodlust = d2r::Engine<OvFn<int32_t, Unit*, int>>(d2r::sig::UnitHasState)(cand, 0x8d) != 0;
	const bool unique = data != nullptr && (At<uint16_t>(data, 0x1a) & 8) != 0;
	return ai107med::OvWhips(At<int32_t>(cand, d2r::rva::UnitClassId), At<int32_t>(cand, d2r::rva::UnitMode), ally, bloodlust, unique) ? cand : nullptr;
}

void OvThink(Game* g, Unit* u, uint8_t* tick) noexcept {
	using namespace ai107med;
	const uint8_t* const rec = At<const uint8_t*>(tick, 0x28);
	const int32_t diff = At<uint8_t>(tick, 0x38);
	const auto p = [rec, diff](int n) noexcept -> int32_t { return At<int16_t>(rec, 0x90 + (n - 1) * 6 + diff * 2); };
	auto& nextCry = *reinterpret_cast<int32_t*>(At<uint8_t*>(tick, 0) + 0x44);  // 1.09d's state +0x14
	const int32_t frame = At<int32_t>(g, d2r::rva::GameFrame);
	const int32_t dist = At<int32_t>(tick, d2r::rva::AiTickDistance);
	Unit* const t = At<Unit*>(tick, 0x10);

	Unit* const victim = d2r::Engine<OvFn<Unit*, Game*, Unit*>>(g_ovVictim)(g, u);
	if (d2r::Engine<OvFn<int32_t, Unit*>>(g_ovState)(u) != 0 && frame > nextCry && victim != nullptr && OvHas(rec, OvCryHelp)) {
		OvCast(g, u, OvCryHelpMode, OvCryHelp, victim, 0, "casts Cry Help, mode 8", dist);
		nextCry = frame + p(1);
		return;
	}
	if (At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0) {
		const int mode = OvMeleeMode(OvRoll(u));
		OvHit(mode == 4 ? 1 : 2, mode == 4 ? "melee, mode 4 (half)" : "melee, mode 5 (half)", dist);
		d2r::Engine<OvFn<void, Game*, Unit*, int, Unit*>>(d2r::sig::AiAttack)(g, u, mode, t);
		return;
	}
	d2r::Engine<OvFn<void, Game*, Unit*>>(g_ovShenk)(g, u);
	// 1.09d takes the move with no target too and walks nowhere; here it goes on to the casts
	if (OvRoll(u) < p(5) && t != nullptr) {
		OvHit(3, "moves before any cast (P5)", dist);
		switch (OvMove(dist, p(4))) {
			case OvStep::Flee:
				d2r::Engine<OvFn<int32_t, Game*, Unit*, Unit*, int, int>>(g_ovFlee)(g, u, t, static_cast<uint8_t>(p(4) - dist), 0);
				return;
			case OvStep::Approach:
				OvApproach(g, u, t);
				return;
			case OvStep::Strike:
				d2r::Engine<OvFn<void, Game*, Unit*, Unit*, int, int>>(g_ovStrike)(g, u, t, 5, 0);
				return;
		}
	}
	if (OvRoll(u) < p(2) && OvHas(rec, OvHeal)) {
		if (Unit* const hurt = OvSearch(g, u, OvHealPick); hurt != nullptr) {
			const int32_t life = d2r::Engine<OvFn<int32_t, Unit*, int, int>>(d2r::sig::UnitStat)(hurt, 6, 0) >> 8;
			const int32_t max = d2r::Engine<OvFn<int32_t, Unit*>>(d2r::sig::UnitMaxLife)(hurt) >> 8;
			OvCast(g, u, OvHealMode, OvHeal, hurt, 4,
			       max > 0 && life * 100 / max >= 50 ? "heals a minion at 50% life or more, mode 9" : "heals a minion under 50% life, mode 9", dist);
			return;
		}
	}
	if (OvWhipRoll(OvRoll(u), p(3)) && d2r::Engine<OvFn<int32_t, Unit*>>(d2r::sig::UnitAlignment)(u) != 2 && OvHas(rec, OvWhip)) {
		if (Unit* const minion = OvSearch(g, u, OvWhipPick); minion != nullptr) {
			OvCast(g, u, OvWhipMode, OvWhip, minion, 5, "whips a minion, mode 5", dist);
			return;
		}
		if (t != nullptr && OvStepRoll(OvRoll(u))) {
			OvHit(6, "has no minion to whip: walks to the target", dist);
			OvApproach(g, u, t);
			return;
		}
	}
	d2r::Engine<OvFn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, 10);
}

// mov [rsp+0x20],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 / sub rsp,0xd0
constexpr uint8_t OvEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
                               0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xd0, 0x00, 0x00, 0x00};
auto OvInstall(const D2RL::PluginContext* context) noexcept -> bool {
	void* original = nullptr;  // replaced whole: the original is not called
	return context->InstallInlineHook(g_ovThink.rva, OvEntry, sizeof(OvEntry), reinterpret_cast<void*>(OvThink), &original);
}

}  // namespace
// ---- end Overseer ----

// ---- Succubus, SuccubusWitch (#301) ----
// Both thinks (D2R 0x5c3c60 and 0x5c36d0) are replaced whole by 1.09d's 0xa1d20 and 0xa1e40. Both curse through 0x8dc20
// (game, unit, mode 9, target, level 3, curse index; research and issue name it by address, 0x6fcbdc20): it casts MonCurseCast
// (212) with the index in the skill level's high half, and the skill's function 0xb87b0 applies entry `index` of the table at
// 0xee930: 0 Amplify Damage, 1 Weaken, 6 Defense Curse, 7 Blood Mana. D2R caps skill levels at 99, so the port casts
// the picked curse itself, at level 3 (patches/301-succubus-curses.json gives the rows all of them, in mode S2).
namespace ai107med {

constexpr int32_t SuAmplify = 66, SuWeaken = 72, SuDefenseCurse = 309, SuBloodMana = 310;
constexpr uint8_t SuCurseMode = 9;
constexpr int SuCurseLevel = 3;
// Life is in percent; the maxima (1/256) are the target's
auto SuCurse(bool witch, int32_t targetLife, int32_t ownLife, int32_t maxLife, int32_t maxMana) noexcept -> int32_t {
	if (witch && targetLife > 0x50) {
		return SuAmplify;
	}
	if (witch && ownLife < 0x42) {
		return SuWeaken;
	}
	return maxLife <= maxMana ? SuBloodMana : SuDefenseCurse;
}

}  // namespace ai107med

namespace {

sigscan::Entry g_suThink {"Ai107Succubus", "ai107su", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 83 ec 40 41 8b 40 20 4c 8b f1"};
sigscan::Entry g_suWitch {"Ai107SuccubusWitch", "ai107su", sigscan::Kind::Code, 0, 0,
                          "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 83 ec 40 41 8b 40 20 48 8b e9 45 "
                          "8b 68 24"};
// (game, unit, squares): 1.09d 0x8d8d0
sigscan::Entry g_suWander {"Ai107Wander", "ai107su", sigscan::Kind::Code, 0, 0,
                           "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 41 56 41 57 48 83 ec 40 41 0f b6 e8"};
// (unit, skill, level, flag, file, line): 1.09d D2Common 10953
sigscan::Entry g_suSkillLevel {"Ai107SetSkillLevel", "ai107su", sigscan::Kind::Code, 0, 0,
                               "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 48 83 ec 30 41 8b e8"};
// (unit) -> max mana, 1/256 (1.09d D2Common 10565): the call in D2R's own Succubus think, compared with max life
sigscan::Entry g_suMaxMana {"Ai107MaxMana", "ai107su", sigscan::Kind::Rip, 6, 10, "48 8b cd 8b d8 e8 ?? ?? ?? ?? 3b d8 7f"};
sigscan::Entry* const g_suOwn[] = {&g_suThink, &g_suWitch, &g_suWander, &g_suSkillLevel, &g_suMaxMana};
constexpr sigscan::CacheRow SuCache[] = {{&g_suThink, 0x5c3c60}, {&g_suWitch, 0x5c36d0}, {&g_suWander, 0x4a8320},
                                         {&g_suSkillLevel, 0x33efb0}, {&g_suMaxMana, 0x2f4e20}};
constexpr sigscan::Cache SuCaches[] = {{0x6ab3782c, SuCache, sizeof(SuCache) / sizeof(SuCache[0])}};
sigscan::Entry* const g_suUses[] = {&g_suThink, &g_suWitch, &g_suWander, &g_suSkillLevel, &g_suMaxMana,
                                    &d2r::sig::AiIdle, &d2r::sig::AiAttack, &d2r::sig::AiApproach, &d2r::sig::AiUseSkill, &d2r::sig::UnitSeed,
                                    &d2r::sig::UnitStat, &d2r::sig::UnitMaxLife, &d2r::sig::UnitHasState, &d2r::sig::RecordOffsets};
const own_sigs::Register g_suRegister {"ai107su", g_suUses, g_suOwn, SuCaches};

enum SuSlot { SuCastAmplify, SuCastWeaken, SuCastDefense, SuCastMana, SuMelee, SuRanged, SuWalk, SuRoam, SuRefused, SuSlots };
constexpr const char* SuNames[SuSlots] = {"curses: Amplify Damage", "curses: Weaken", "curses: Defense Curse", "curses: Blood Mana",
                                          "attacks in melee range", "shoots at range", "walks to the target", "wanders", "action REFUSED"};
std::atomic<uint32_t> g_suHits[2][SuSlots];
// Called after the engine call: the mode is the unit's real one. `want` is the mode asked for, -1 for a move
void SuHit(bool witch, SuSlot slot, int want, const Unit* u, int32_t dist) noexcept {
	const int32_t mode = At<int32_t>(u, d2r::rva::UnitMode);
	if (want >= 0 && mode != want) {
		slot = SuRefused;
	}
	if (plog::Sample(g_suHits[witch][slot]) || g_trace) {
		plog::Info("ai107su: %s %s, mode %d, dist %d (%u so far)", witch ? "SuccubusWitch" : "Succubus", SuNames[slot], mode, dist,
		           g_suHits[witch][slot].load());
	}
}

// 1.09d D2Common 10368
auto SuLife(Unit* u) noexcept -> int32_t {
	const int32_t max = d2r::Engine<OvFn<int32_t, Unit*>>(d2r::sig::UnitMaxLife)(u) >> 8;
	return max == 0 ? 0 : (d2r::Engine<OvFn<int32_t, Unit*, int, int>>(d2r::sig::UnitStat)(u, 6, 0) >> 8) * 100 / max;
}

void SuCast(Game* g, Unit* u, Unit* t, bool witch, int32_t dist) noexcept {
	using namespace ai107med;
	const int32_t skill = SuCurse(witch, SuLife(t), SuLife(u), d2r::Engine<OvFn<int32_t, Unit*>>(d2r::sig::UnitMaxLife)(t),
	                              d2r::Engine<OvFn<int32_t, Unit*>>(g_suMaxMana)(t));
	d2r::Engine<OvFn<void, Unit*, int, int, int, const char*, int>>(g_suSkillLevel)(u, skill, SuCurseLevel, 0, __FILE__, __LINE__);
	d2r::Engine<OvFn<void, Game*, Unit*, uint8_t, int, Unit*, int, int, int>>(d2r::sig::AiUseSkill)(g, u, SuCurseMode, skill, t, 0, 0, 0);
	SuHit(witch, skill == SuAmplify ? SuCastAmplify : skill == SuWeaken ? SuCastWeaken : skill == SuDefenseCurse ? SuCastDefense : SuCastMana,
	      SuCurseMode, u, dist);
}

void SuThink(Game* g, Unit* u, uint8_t* tick, bool witch) noexcept {
	const uint8_t* const rec = At<const uint8_t*>(tick, 0x28);
	const int32_t diff = At<uint8_t>(tick, 0x38);
	const auto p = [rec, diff](int n) noexcept -> int32_t { return At<int16_t>(rec, 0x90 + (n - 1) * 6 + diff * 2); };
	const int32_t dist = At<int32_t>(tick, d2r::rva::AiTickDistance);
	Unit* const t = At<Unit*>(tick, 0x10);
	const auto attack = [&](int mode, SuSlot slot) noexcept {
		d2r::Engine<OvFn<void, Game*, Unit*, int, Unit*>>(d2r::sig::AiAttack)(g, u, mode, t);
		SuHit(witch, slot, mode, u, dist);
	};
	if (t != nullptr) {
		if (d2r::Engine<OvFn<int32_t, Unit*, int>>(d2r::sig::UnitHasState)(t, 0x20) == 0 && OvRoll(u) < p(3) && dist < p(4)) {
			SuCast(g, u, t, witch, dist);
			return;
		}
		if (At<int32_t>(tick, d2r::rva::AiTickInMelee) != 0) {
			if (OvRoll(u) < p(1)) {
				attack(4, SuMelee);
				return;
			}
		} else if (witch && OvRoll(u) < p(1)) {
			attack(9, SuRanged);  // MissS2
			return;
		} else if (OvRoll(u) < p(2)) {
			OvApproach(g, u, t);
			SuHit(witch, SuWalk, -1, u, dist);
			return;
		} else if (witch && OvRoll(u) < p(2)) {
			d2r::Engine<OvFn<void, Game*, Unit*, int>>(g_suWander)(g, u, 12);
			SuHit(witch, SuRoam, -1, u, dist);
			return;
		}
	}
	d2r::Engine<OvFn<void, Game*, Unit*, int>>(d2r::sig::AiIdle)(g, u, 15);
}
void SuThinkMelee(Game* g, Unit* u, uint8_t* tick) noexcept { SuThink(g, u, tick, false); }
void SuThinkWitch(Game* g, Unit* u, uint8_t* tick) noexcept { SuThink(g, u, tick, true); }

// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x20],rsi / push rdi,r12,r13,r14,r15 / sub rsp,0x40
constexpr uint8_t SuEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24,
                               0x20, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40};
auto SuInstall(const D2RL::PluginContext* context, const sigscan::Entry& think, ThinkFn hook) noexcept -> bool {
	void* original = nullptr;  // replaced whole: the original is not called
	return context->InstallInlineHook(think.rva, SuEntry, sizeof(SuEntry), reinterpret_cast<void*>(hook), &original);
}

}  // namespace
// ---- end Succubus ----

void InstallAi107Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai107trace");
	bool patched[ai107med::PatchCount];
	for (int i = 0; i < ai107med::PatchCount; ++i) {
		patched[i] = context->PatchBytes(ai107med::PatchRva(i), ai107med::PatchOriginalBytes(i), ai107med::PatchSize(i),
		                                 ai107med::PatchNewBytes(i), ai107med::PatchSize(i));
	}
	const bool horde = context->InstallInlineHook(HordeThink, HordeEntry, sizeof(HordeEntry), HookedHorde, &g_horde);
	const bool beast = context->InstallInlineHook(BeastThink, BeastEntry, sizeof(BeastEntry), HookedBeast, &g_beast);
	if (!horde) {
		g_horde = nullptr;
	}
	if (!beast) {
		g_beast = nullptr;
	}
	std::snprintf(report, size,
	              "%s: ReanimatedHorde charge window %s, SiegeBeast missed melee roll %s, SiegeTower partner radius %s, trace hooks "
	              "%s/%s%s",
	              patched[0] && patched[1] && patched[2] ? "on" : "PARTLY", patched[0] ? "2 < dist" : "FAILED (D2R's 5)",
	              patched[1] ? "takes the out-of-melee stomp roll" : "FAILED (D2R idles)", patched[2] ? "25" : "FAILED (D2R's 20)",
	              horde ? "on" : "FAILED", beast ? "on" : "FAILED", g_trace ? ", tracing" : "");
}

void InstallAi107Ov(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai107trace");
	std::snprintf(report, size, "%s", OvInstall(context) ? "on: Overseer plays 1.09d's think" : "FAILED: Overseer keeps D2R's think");
}

void InstallAi107Su(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("ai107trace");
	const bool melee = SuInstall(context, g_suThink, SuThinkMelee);
	const bool witch = SuInstall(context, g_suWitch, SuThinkWitch);
	std::snprintf(report, size, "%s: 1.09d's think: Succubus %s, SuccubusWitch %s", melee && witch ? "on" : "PARTLY",
	              melee ? "on" : "FAILED (D2R's)", witch ? "on" : "FAILED (D2R's)");
}
