// monster_level: monster level and absolute stats in Nightmare and Hell as 1.09d has them (#59).
//
// 1.09d D2Game 0x6fc59710 (Monster.cpp, the monster init): the level stat (12) is the byte monstats Level / Level(N) /
// Level(H) (record +0x1c4 + difficulty; difficulty 0 for a hireling); the life, defense and experience come straight
// from that difficulty's MinHP/MaxHP, AC and Exp columns. Nothing adds a bonus for a champion or a unique:
// MonsterUnique.cpp writes no level (the only other writers of stat 12 are 0x337f0, the Act V summoned minions, which
// take the area level, and the unit init above). Read in Ghidra, not taken from the research summary.
//
// D2R 3.3 (build 93847) init: 0x543120 (Monster.cpp, called by 0x5426c0 for every new monster) fills the stats from
// the init struct 0x543b50 builds, written by 0x543e90. Two paths, chosen by the monstats flag byte (record +0x3c):
//  - flag noRatio (bit 4, column "noRatio", loader 0x39db30): the level is Level(N)/Level(H) as 1.09d (the short at
//    record +0xfc + 2 * difficulty, difficulty 0 for a pet, truncated to a byte) and the life, defense, experience,
//    damage and to-hit are read as absolute values (0x3a26c0 returns the record's own numbers);
//  - otherwise, outside Normal: the level is the area level (levels.txt MonLvl, 0x32c700 through 0x508f80) and the
//    stats are monlvl.txt values times the monstats percents. merge/ keeps 1.09d's absolute values in those columns,
//    so without noRatio they would read as percents.
// 0x49a7e0 (the end of 0x543120) then adds up to +3 to a monster whose monstats boss flag is set and that has no
// unique, champion or super unique type, capped at the area level + 3.
//
// The champion and unique level bonus is a second writer, and it runs after the init: 0x49e780 (every monster) and
// 0x49e860 (the unique's modifiers) call the modifier handlers by id, and handler 4 (0x495390) adds 2 to the level stat
// of a champion (type flag 4) and 3 to the one of a unique, and multiplies the experience stat by 3 and by 5. The game
// check measured it: a champion fetish at Level(H) 72 read 74 right after its spawn. The level is put back; the experience
// is left alone (not part of #59).
//
// The hook wraps 0x543120. Before the call it sets noRatio on the monster's record (idempotent: a table that already
// has the flag changes nothing). After the call the level stat is set back to the monstats Level when anything moved
// it (the boss bonus above, or a bonus from a path not read). The Act V minions (0x49dd70) and objects are not touched.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>

namespace monster_level {

constexpr int RecordFlags = 0x3c;     // uint8 monstats flag byte
constexpr uint8_t NoRatioBit = 0x04;  // bit 2: noRatio
constexpr int RecordLevel = 0xfc;     // int16 Level, Level(N) +2, Level(H) +4

// The flag byte with noRatio set.
auto WithNoRatio(uint8_t flags) noexcept -> uint8_t {
	return static_cast<uint8_t>(flags | NoRatioBit);
}

// 1.09d's level: the byte of the monstats Level column of the difficulty; a pet (hireling) reads the Normal one;
// a difficulty above 2 reads Hell's. levels = Level, Level(N), Level(H).
auto ClassicLevel(const int16_t (&levels)[3], int difficulty, bool pet) noexcept -> int {
	const int index = pet || difficulty < 0 ? 0 : (difficulty > 2 ? 2 : difficulty);
	return static_cast<uint8_t>(levels[index]);
}

}  // namespace monster_level

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t MonsterInit = 0x543120;
// mov r11,rsp / push rbp / push rbx / push r12 / push r13 / push r14 / push r15 / lea rbp,[r11-0x78] / sub rsp,0x148
constexpr uint8_t MonsterInitEntry[] = {0x4c, 0x8b, 0xdc, 0x55, 0x53, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
                                        0x49, 0x8d, 0x6b, 0x88, 0x48, 0x81, 0xec, 0x48, 0x01, 0x00, 0x00};
constexpr uint64_t ModifierLevel = 0x495390;  // modifier handler 4: level +2 (champion) / +3 (unique), experience x3 / x5
// push rbx (40 53) / sub rsp,0x20 / mov rbx,rcx
constexpr uint8_t ModifierLevelEntry[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9};
constexpr uint64_t MonsterRecord = 0x976e0;  // (dataFlag, class) -> monstats record or null
constexpr uint64_t DifficultyOf = 0x48ff40;  // (out, game, unit) -> {difficulty u8, ...}: the monster's own difficulty
constexpr uint64_t IsPet = 0x3af240;         // (unit) -> non-zero for a pet or hireling
constexpr uint64_t SetStat = 0x2f7d10;       // (unit, stat, value, layer)
constexpr int UnitClass = 0x04;
constexpr int UnitData = 0x10;  // monster data; the type flags are the u16 at +0x1a
constexpr int GameDifficulty = 0x104;
constexpr int StatLevel = 12;

using ModifierFn = void (*)(Unit* monster, uint64_t modifier, int32_t enable) noexcept;
using InitFn = void (*)(Game* game, uint64_t room, Unit* monster, uint32_t classId, uint16_t* flags) noexcept;
using RecordFn = uint8_t* (*)(uint32_t dataFlag, int32_t classId) noexcept;
using DifficultyFn = const uint8_t* (*)(void* out, Game* game, Unit* unit) noexcept;
using IsPetFn = int32_t (*)(Unit* unit) noexcept;
using SetStatFn = void (*)(Unit* unit, int32_t stat, int32_t value, int32_t layer) noexcept;

InitFn g_original = nullptr;
ModifierFn g_modifierOriginal = nullptr;
bool g_trace = false;  // "mltrace" in 09-rules-off.txt: log every monster init (the game check turns it on)
std::atomic<uint32_t> g_inits {0};
std::atomic<uint32_t> g_moved {0};
Unit* g_last = nullptr;  // trace only: the monster of the previous init, logged again at the next one

auto Record(Game* game, Unit* monster) noexcept -> uint8_t* {
	if (monster == nullptr || At<int32_t>(monster, d2r::rva::UnitType) != 1) {
		return nullptr;
	}
	return d2r::Engine<RecordFn>(MonsterRecord)(d2r::DataFlag(game), At<int32_t>(monster, UnitClass));
}

void Hooked(Game* game, uint64_t room, Unit* monster, uint32_t classId, uint16_t* flags) noexcept {
	if (g_original == nullptr) {
		return;
	}
	if (g_trace && g_last != nullptr) {
		// The type flags (champion, unique) are written after the init returns: log them, and the level, a moment later
		const auto* data = At<const uint8_t*>(g_last, UnitData);
		if (At<int32_t>(g_last, d2r::rva::UnitType) == 1 && data != nullptr) {
			plog::Info("monlevel: late class %u type flags 0x%x level %d", At<uint32_t>(g_last, UnitClass),
			           At<uint16_t>(data, 0x1a), d2r::api.unitStat(g_last, StatLevel, 0));
		}
		g_last = nullptr;
	}
	uint8_t* record = game != nullptr ? Record(game, monster) : nullptr;
	if (record != nullptr) {
		record[monster_level::RecordFlags] = monster_level::WithNoRatio(record[monster_level::RecordFlags]);
	}
	g_original(game, room, monster, classId, flags);
	if (record == nullptr) {
		return;
	}
	alignas(8) uint8_t own[64] = {};
	const uint8_t* diffInfo = d2r::Engine<DifficultyFn>(DifficultyOf)(own, game, monster);
	const int difficulty = diffInfo != nullptr ? diffInfo[0] : At<uint8_t>(game, GameDifficulty);
	const bool pet = d2r::Engine<IsPetFn>(IsPet)(monster) != 0;
	int16_t levels[3];
	for (int i = 0; i < 3; ++i) {
		levels[i] = At<int16_t>(record, monster_level::RecordLevel + 2 * i);
	}
	const int want = monster_level::ClassicLevel(levels, difficulty, pet);
	const int have = d2r::api.unitStat(monster, StatLevel, 0);
	if (have != want) {
		d2r::Engine<SetStatFn>(SetStat)(monster, StatLevel, want, 0);
		++g_moved;
	}
	if (g_trace) {
		const uint32_t n = ++g_inits;
		const auto* data = At<const uint8_t*>(monster, UnitData);
		plog::Info("monlevel: class %u difficulty %d pet %d type flags 0x%x levels %d/%d/%d d2r %d -> %d now %d (init %u, "
		           "moved %u)",
		           At<uint32_t>(monster, UnitClass), difficulty, pet ? 1 : 0,
		           data != nullptr ? At<uint16_t>(data, 0x1a) : 0u, levels[0], levels[1], levels[2], have, want,
		           d2r::api.unitStat(monster, StatLevel, 0), n, g_moved.load());
		g_last = monster;
	}
}

// Handler 4: let it run (it also scales the experience), then put the level stat back where the init left it.
void HookedModifier(Unit* monster, uint64_t modifier, int32_t enable) noexcept {
	if (g_modifierOriginal == nullptr) {
		return;
	}
	const bool unit = monster != nullptr && At<int32_t>(monster, d2r::rva::UnitType) == 1;
	const int before = unit ? d2r::api.unitStat(monster, StatLevel, 0) : 0;
	g_modifierOriginal(monster, modifier, enable);
	if (unit && d2r::api.unitStat(monster, StatLevel, 0) != before) {
		d2r::Engine<SetStatFn>(SetStat)(monster, StatLevel, before, 0);
		++g_moved;
	}
}

}  // namespace

void InstallMonsterLevel(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("mltrace");
	const bool ok =
		context->InstallInlineHook(MonsterInit, MonsterInitEntry, sizeof(MonsterInitEntry), Hooked, &g_original);
	const bool okModifier = ok && context->InstallInlineHook(ModifierLevel, ModifierLevelEntry, sizeof(ModifierLevelEntry),
	                                                         HookedModifier, &g_modifierOriginal);
	if (ok && okModifier) {
		std::snprintf(report, size, "on: 1.09d monster level and absolute stats (0x%llx, 0x%llx)%s",
		              static_cast<unsigned long long>(MonsterInit), static_cast<unsigned long long>(ModifierLevel),
		              g_trace ? ", tracing inits" : "");
	} else if (ok) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx (the champion and unique bonus stays)",
		              static_cast<unsigned long long>(ModifierLevel));
	} else {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx", static_cast<unsigned long long>(MonsterInit));
	}
}
