// monster_level: monster level and absolute stats in Nightmare and Hell as 1.09d has them (#59).
//
// 1.09d D2Game 0x6fc59710 (Monster.cpp, the monster init): the level stat (12) is the byte monstats Level / Level(N) /
// Level(H) (record +0x1c4 + difficulty; difficulty 0 for a hireling); the life, defense and experience come straight
// from that difficulty's MinHP/MaxHP, AC and Exp columns.
//
// The champion and unique level bonus is in 1.09d too. The unique-mod handlers are reached only through the pointer
// table sgpfnUniqueModInit at 0x6fd0a760 (no function is defined at them in Ghidra, so a search for stat 12 writers
// misses them). Mod 4 (0x6fc61900), enabled, adds 3 to the level and multiplies the experience by 5; mod 16
// (0x6fc61940, every champion spawn passes it) takes 1 off the level and multiplies the experience by 3/5. 0x6fc64020
// runs mods 1, 2, 3, 4 for a unique (the unique spawn 0x6fc63dc0 and the champion spawn 0x6fc64f10 both call it): a
// champion ends at +2 and x3, a unique or super unique at +3 and x5. D2R's handler 4 (0x495390) does the same, and its
// champion mod handlers (0x495500, 0x495720, 0x495930, 0x4959b0, 0x495a40) do not lower the level. So D2R's bonus is
// 1.09d's, and this part leaves it alone.
//
// D2R 3.3 (build 93847) init: 0x543120 (Monster.cpp; a new monster reaches it through 0x48cdb0 case 1, 0x5426c0 is the
// class-change re-init) fills the stats from the init struct 0x543b50 builds, written by 0x543e90. Two paths, chosen by
// the monstats flag byte (record +0x3c, mask 0x04 = bit 2, the noRatio column, loader 0x39db30):
//  - noRatio: the level is Level(N)/Level(H) as 1.09d (the short at record +0xfc + 2 * difficulty, difficulty 0 for a
//    pet, truncated to a byte) and the life, defense, experience, damage and to-hit are read as absolute values
//    (0x3a26c0 returns the record's own numbers);
//  - otherwise, outside Normal: the level is the area level (levels.txt MonLvl, 0x32c700 through 0x508f80) and the
//    stats are monlvl.txt values times the monstats percents. merge/ keeps 1.09d's absolute values in those columns,
//    so without noRatio they would read as percents.
// 0x49a7e0 (the end of 0x543120) then adds up to +3 to a monster whose monstats boss flag is set and that has no
// unique, champion or super unique type (it needs stat 0xbd, which 0x543e90 sets for desecrated monsters only, so it
// is not a general boss bonus), capped at the area level + 3.
//
// D2R bug the part would expose: in 0x3a26c0 the El1, El2 and El3 damage blocks (masks 0x40, 0x80, 0x100) store min
// and max at out+0x2c/+0x30 on the ratio path (0x3a30a0, 0x3a310d and the same in the El2 and El3 blocks) but at
// out+0x24/+0x28 on the noRatio path (0x3a3018, 0x3a3025, 0x3a313c, 0x3a3149, 0x3a3261, 0x3a326e). The attack damage
// builder 0x588d50 (call at 0x5892fd) zeroes its buffer and reads +0x2c/+0x30/+0x34, so with noRatio set every
// elemental min and max would stay 0. (+0x24/+0x28 are the physical min and max slots, written at 0x3a2fe3.) The part
// patches the six disp8 bytes of those stores to +0x2c/+0x30, byte-checked, before it sets noRatio on anything.
//
// The part wraps 0x543120 only. noRatio is set on every record of every monstats table once the tables are loaded (a
// short-lived thread polls for them, so client stat readers such as 0x287a50, 0x28bd20 and 0xcea50, which also call
// 0x3a26c0, see the flag too), and again on the monster's own record before each init (idempotent). Setting it in
// Normal too is right: D2R scales by monlvl there as well, and 1.09d's init reads absolute values. Summon classes get
// the flag too (their stats go through 0x49d790 and 0x49f650 to 0x3a26c0): that overlaps #43. #60's HP code, which
// wraps callees of 0x543120, sees the noRatio this part sets.
// After the call the level stat is set back to the monstats Level when anything moved it (the boss bonus above), except
// for a spawn with flag 0x400 and a caller-supplied init struct (it skips 0x543b50): the caller's stats stay. The Act V
// minions (0x49dd70) and objects are not touched.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#define NOMINMAX
#include <windows.h>

#include <intrin.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace monster_level {

constexpr int RecordFlags = 0x3c;     // uint8 monstats flag byte
constexpr uint8_t NoRatioBit = 0x04;  // mask 0x04 (bit 2): noRatio
constexpr int RecordLevel = 0xfc;     // int16 Level, Level(N) +2, Level(H) +4
constexpr size_t RecordSize = 0x1fc;  // a monstats record

// The flag byte with noRatio set.
auto WithNoRatio(uint8_t flags) noexcept -> uint8_t {
	return static_cast<uint8_t>(flags | NoRatioBit);
}

// Sets noRatio on `count` records of RecordSize bytes from `base`; returns how many were changed.
auto SetNoRatioAll(uint8_t* base, uint64_t count) noexcept -> uint64_t {
	uint64_t changed = 0;
	for (uint64_t i = 0; i < count; ++i) {
		uint8_t& flags = base[i * RecordSize + RecordFlags];
		const uint8_t next = WithNoRatio(flags);
		changed += next != flags ? 1 : 0;
		flags = next;
	}
	return changed;
}

// 1.09d's level: the byte of the monstats Level column of the difficulty; a pet (hireling) reads the Normal one;
// a difficulty above 2 reads Hell's. levels = Level, Level(N), Level(H).
auto ClassicLevel(const int16_t (&levels)[3], int difficulty, bool pet) noexcept -> int {
	const int index = pet || difficulty < 0 ? 0 : (difficulty > 2 ? 2 : difficulty);
	return static_cast<uint8_t>(levels[index]);
}

// One element damage store in 0x3a26c0's noRatio branch: the instruction at `rva` and its replacement, which differs in
// the disp8 only (the ratio branch and the damage builder 0x588d50 use +0x2c/+0x30).
struct ElementalStore {
	uint64_t rva;
	uint8_t expected[4];
	uint8_t patched[4];
};

// 45 89 41 24 = mov [r9+0x24],r8d (min), 41 89 41 28 = mov [r9+0x28],eax (max). El1 (mask 0x40), El2 (0x80), El3 (0x100).
extern const ElementalStore ElementalStores[6];
const ElementalStore ElementalStores[6] = {
	{0x3a3018, {0x45, 0x89, 0x41, 0x24}, {0x45, 0x89, 0x41, 0x2c}},
	{0x3a3025, {0x41, 0x89, 0x41, 0x28}, {0x41, 0x89, 0x41, 0x30}},
	{0x3a313c, {0x45, 0x89, 0x41, 0x24}, {0x45, 0x89, 0x41, 0x2c}},
	{0x3a3149, {0x41, 0x89, 0x41, 0x28}, {0x41, 0x89, 0x41, 0x30}},
	{0x3a3261, {0x45, 0x89, 0x41, 0x24}, {0x45, 0x89, 0x41, 0x2c}},
	{0x3a326e, {0x41, 0x89, 0x41, 0x28}, {0x41, 0x89, 0x41, 0x30}},
};

}  // namespace monster_level

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t MonsterInit = 0x543120;
// mov r11,rsp / push rbp / push rbx / push r12 / push r13 / push r14 / push r15 / lea rbp,[r11-0x78] / sub rsp,0x148
constexpr uint8_t MonsterInitEntry[] = {0x4c, 0x8b, 0xdc, 0x55, 0x53, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
                                        0x49, 0x8d, 0x6b, 0x88, 0x48, 0x81, 0xec, 0x48, 0x01, 0x00, 0x00};
constexpr uint64_t MonsterRecord = 0x976e0;  // (dataFlag, class) -> monstats record or null
constexpr uint64_t DataTables = 0x300a90;    // (set 0..3) -> the data table block: monstats base +0xf58, count +0xf60
constexpr int TablesMonstats = 0xf58;
constexpr int TablesMonstatsCount = 0xf60;
constexpr uint64_t DifficultyOf = 0x48ff40;  // (out, game, unit) -> {difficulty u8, ...}: the monster's own difficulty
constexpr uint64_t IsPet = 0x3af240;         // (unit) -> non-zero for a pet or hireling
constexpr uint64_t SetStat = 0x2f7d10;       // (unit, stat, value, layer)
constexpr int UnitClass = 0x04;
constexpr int UnitId = 0x08;
constexpr int UnitData = 0x10;  // monster data; the type flags are the u16 at +0x1a
constexpr int GameDifficulty = 0x104;
constexpr int StatLevel = 12;
constexpr uint16_t PresetFlag = 0x400;  // flags & 0x400 with a struct at flags+8: the caller supplies the stats
constexpr int TableSets = 4;
constexpr uint64_t MaxRecords = 4096;

using InitFn = void (*)(Game* game, uint64_t room, Unit* monster, uint32_t classId, uint16_t* flags) noexcept;
using RecordFn = uint8_t* (*)(uint32_t dataFlag, int32_t classId) noexcept;
using DifficultyFn = const uint8_t* (*)(void* out, Game* game, Unit* unit) noexcept;
using IsPetFn = int32_t (*)(Unit* unit) noexcept;
using SetStatFn = void (*)(Unit* unit, int32_t stat, int32_t value, int32_t layer) noexcept;
using TablesFn = uint8_t* (*)(uint8_t set) noexcept;
// 0x3a26c0 (dataFlag, class, ratio row, difficulty, area level, mask, out, multiplier): fills the stat buffer for the
// blocks named in the mask. Mask 0x40, 0x80 and 0x100 are the element blocks El1 to El3; min is out+0x2c, max out+0x30.
using StatsFn = uint64_t (*)(uint8_t dataFlag, int32_t classId, int32_t ratioRow, int32_t difficulty, int32_t areaLevel,
                             uint32_t mask, int32_t* out, int32_t multiplier) noexcept;
constexpr uint64_t MonsterStats = 0x3a26c0;
constexpr int ElementMin[3] = {0x160, 0x166, 0x16c};  // int16 [difficulty]: ElNMinD
constexpr int ElementMax[3] = {0x172, 0x178, 0x17e};  // int16 [difficulty]: ElNMaxD
constexpr uint32_t ElementMask[3] = {0x40, 0x80, 0x100};

// Trace only ("tctrace" in 09-rules-off.txt, #46): the TC record lookup 0x397290 (dataFlag, tc id, level) -> record.
// With level > 0 D2R walks forward through the rows of the TC's group to the last whose level is at or below it; the
// monster drop passes level 0 when noRatio is set on the monster's record (the gate this part relies on). The hook logs
// the TC id asked for, the level, and which row came back (row 0 = the TC itself, row n = n rows further on).
constexpr uint64_t TcLookup = 0x397290;
// mov [rsp+8],rbx / push rbp / push rsi / push rdi / sub rsp,0x30 / mov ebx,r8d
constexpr uint8_t TcLookupEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x48, 0x83, 0xec, 0x30, 0x41, 0x8b, 0xd8};
constexpr int TcRecordSize = 0x150;
using TcFn = uint8_t* (*)(uint32_t dataFlag, uint32_t tcId, int32_t level) noexcept;
TcFn g_tcOriginal = nullptr;
std::atomic<uint32_t> g_tcLines {0};

InitFn g_original = nullptr;
std::atomic<bool> g_enabled {false};  // the elemental patch is in: only then is noRatio set
std::atomic<bool> g_allDone {false};  // every record of every table has the flag
std::atomic<bool> g_audited {false};  // trace only: the element audit ran
bool g_trace = false;                 // "mltrace" in 09-rules-off.txt: log every monster init (the game check turns it on)
std::atomic<uint32_t> g_inits {0};
std::atomic<uint32_t> g_moved {0};
// Trace only: the previous monster's identity BY VALUE (class and unit id). It is logged again at the next init, but
// the address is only a place to look: the unit may be gone by then, so the copy is guarded and the type, class and id
// must still match before anything is read through it.
struct Previous {
	const uint8_t* address = nullptr;
	uint32_t classId = 0;
	uint32_t unitId = 0;
} g_last;

// Guarded copy of `n` bytes from a game address; false on an unreadable address.
auto ReadGuarded(const void* from, void* to, size_t n) noexcept -> bool {
	__try {
		std::memcpy(to, from, n);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

// The previous unit's type flags, if the unit at the address still is the same monster.
auto PreviousFlags(const Previous& p, uint16_t* flags) noexcept -> bool {
	uint8_t head[0x20];
	if (p.address == nullptr || !ReadGuarded(p.address, head, sizeof(head))) {
		return false;
	}
	int32_t type = 0;
	uint32_t classId = 0, unitId = 0;
	const uint8_t* data = nullptr;
	std::memcpy(&type, head + d2r::rva::UnitType, 4);
	std::memcpy(&classId, head + UnitClass, 4);
	std::memcpy(&unitId, head + UnitId, 4);
	std::memcpy(&data, head + UnitData, sizeof(data));
	if (type != 1 || classId != p.classId || unitId != p.unitId) {
		return false;
	}
	return data != nullptr && ReadGuarded(data + 0x1a, flags, sizeof(*flags));
}

auto Record(Game* game, Unit* monster) noexcept -> uint8_t* {
	if (monster == nullptr || At<int32_t>(monster, d2r::rva::UnitType) != 1) {
		return nullptr;
	}
	return d2r::Engine<RecordFn>(MonsterRecord)(d2r::DataFlag(game), At<int32_t>(monster, UnitClass));
}

// The monstats table of one data set: false when the block or the table is not there (yet) or not sane.
auto TableOf(int set, uint8_t** base, uint64_t* count) noexcept -> bool {
	uint8_t* block = d2r::Engine<TablesFn>(DataTables)(static_cast<uint8_t>(set));
	if (block == nullptr) {
		return false;
	}
	uint8_t* b = nullptr;
	uint64_t n = 0;
	if (!ReadGuarded(block + TablesMonstats, &b, sizeof(b)) || !ReadGuarded(block + TablesMonstatsCount, &n, sizeof(n)) ||
	    b == nullptr || n == 0 || n > MaxRecords) {
		return false;
	}
	*base = b;
	*count = n;
	return true;
}

auto FlagTable(uint8_t* base, uint64_t count) noexcept -> uint64_t {
	__try {
		return monster_level::SetNoRatioAll(base, count);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return 0;
	}
}

// Sets noRatio on every record of every loaded table; returns the number of tables found.
auto FlagAllTables(uint64_t* changed) noexcept -> int {
	int found = 0;
	for (int set = 0; set < TableSets; ++set) {
		uint8_t* base = nullptr;
		uint64_t count = 0;
		if (TableOf(set, &base, &count)) {
			*changed += FlagTable(base, count);
			++found;
		}
	}
	return found;
}

// Install-time catch-up: the tables are loaded after the plugin, so poll until a table is there and its row count has
// held still for two reads, then flag every record. Plain table writes, no game thread needed.
DWORD WINAPI FlagThread(LPVOID) {
	uint64_t last[TableSets] = {};
	for (int tick = 0; tick < 240 && !g_allDone.load(); ++tick) {
		Sleep(500);
		bool stable = false;
		for (int set = 0; set < TableSets; ++set) {
			uint8_t* base = nullptr;
			uint64_t count = 0;
			const bool have = TableOf(set, &base, &count);
			stable = stable || (have && last[set] == count);
			last[set] = have ? count : 0;
		}
		if (stable && !g_allDone.exchange(true)) {
			uint64_t changed = 0;
			const int found = FlagAllTables(&changed);
			plog::Info("monlevel: noRatio set on %llu records in %d monstats tables (at install)",
			           static_cast<unsigned long long>(changed), found);
			return 0;
		}
	}
	if (!g_allDone.load()) {
		plog::Warn("monlevel: no monstats table found in 120 s; noRatio is set on the first monster init instead");
	}
	return 0;
}

// Trace only, once, on the first init (the tables are loaded): for every class with an element damage in Hell, asks
// 0x3a26c0 for the element (the damage builder 0x588d50 reads the same slots) and compares it with the record's own
// numbers, which noRatio makes the answer. With the stores unpatched the answer is 0/0 for every one of them.
void ElementalAudit(Game* game) noexcept {
	uint8_t* base = nullptr;
	uint64_t count = 0;
	const uint8_t dataFlag = static_cast<uint8_t>(d2r::DataFlag(game));
	if (!TableOf(dataFlag, &base, &count)) {
		plog::Warn("monlevel: element audit: no monstats table for data flag %u", dataFlag);
		return;
	}
	int classes = 0, elements = 0, wrong = 0;
	for (uint64_t cls = 0; cls < count; ++cls) {
		const uint8_t* record = base + cls * monster_level::RecordSize;
		bool any = false;
		for (int e = 0; e < 3; ++e) {
			const int rawMin = At<int16_t>(record, ElementMin[e] + 4);  // Hell
			const int rawMax = At<int16_t>(record, ElementMax[e] + 4);
			if (rawMin == 0 && rawMax == 0) {
				continue;
			}
			alignas(8) int32_t out[32] = {};
			d2r::Engine<StatsFn>(MonsterStats)(dataFlag, static_cast<int32_t>(cls), 0, 2, 0, ElementMask[e], out, 0);
			const bool same = out[0x2c / 4] == rawMin && out[0x30 / 4] == rawMax;
			any = true;
			++elements;
			wrong += same ? 0 : 1;
			plog::Info("monlevel: element class %llu El%d Hell record %d/%d built %d/%d%s",
			           static_cast<unsigned long long>(cls), e + 1, rawMin, rawMax, out[0x2c / 4], out[0x30 / 4],
			           same ? "" : " WRONG");
		}
		classes += any ? 1 : 0;
	}
	plog::Info("monlevel: element audit: %d classes, %d element blocks with damage in Hell, %d wrong", classes, elements,
	           wrong);
}

void Hooked(Game* game, uint64_t room, Unit* monster, uint32_t classId, uint16_t* flags) noexcept {
	if (g_original == nullptr) {
		return;
	}
	if (!g_enabled.load()) {
		g_original(game, room, monster, classId, flags);
		return;
	}
	if (g_trace && g_last.address != nullptr) {
		// The type flags (champion, unique) are written after the init returns: log them, and the level, a moment later
		uint16_t typeFlags = 0;
		if (PreviousFlags(g_last, &typeFlags)) {
			plog::Info("monlevel: late class %u type flags 0x%x level %d", g_last.classId, typeFlags,
			           d2r::api.unitStat(reinterpret_cast<Unit*>(const_cast<uint8_t*>(g_last.address)), StatLevel, 0));
		}
		g_last = Previous {};
	}
	// A spawn with a caller-supplied init struct (0x543120 skips 0x543b50 for it): the caller's stats are not reset below
	const bool preset = flags != nullptr && (*flags & PresetFlag) != 0 && At<const void*>(flags, 8) != nullptr;
	uint8_t* record = game != nullptr ? Record(game, monster) : nullptr;
	if (record != nullptr) {
		record[monster_level::RecordFlags] = monster_level::WithNoRatio(record[monster_level::RecordFlags]);
		if (!g_allDone.exchange(true)) {
			uint64_t changed = 0;  // the poll thread has not got there: do every table now
			const int found = FlagAllTables(&changed);
			plog::Info("monlevel: noRatio set on %llu records in %d monstats tables (at the first init)",
			           static_cast<unsigned long long>(changed), found);
		}
	}
	if (record != nullptr && g_trace && !g_audited.exchange(true)) {
		ElementalAudit(game);
	}
	g_original(game, room, monster, classId, flags);
	if (record == nullptr || preset) {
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
		g_last.address = reinterpret_cast<const uint8_t*>(monster);
		g_last.classId = At<uint32_t>(monster, UnitClass);
		g_last.unitId = At<uint32_t>(monster, UnitId);
	}
}

uint8_t* TcHooked(uint32_t dataFlag, uint32_t tcId, int32_t level) noexcept {
	const uint64_t caller = reinterpret_cast<uint64_t>(_ReturnAddress()) - reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));
	uint8_t* record = g_tcOriginal(dataFlag, tcId, level);
	if (record == nullptr || g_tcLines.load() > 20000) {
		return record;
	}
	const uint8_t* base = level > 0 ? g_tcOriginal(dataFlag, tcId, 0) : record;  // the TC itself, with no upgrade
	const uint8_t* top = g_tcOriginal(dataFlag, tcId, 255);                       // where the group ends
	if (base == nullptr || top == nullptr) {
		return record;
	}
	++g_tcLines;
	plog::Info("monlevel: tc %u level %d -> row +%d (group %u, row level %u); the group would end at row +%d; from 0x%llx", tcId,
	           level,
	           static_cast<int>((record - base) / TcRecordSize), At<uint16_t>(record, 0), At<uint16_t>(record, 2),
	           static_cast<int>((top - base) / TcRecordSize), static_cast<unsigned long long>(caller));
	return record;
}

// Patches the six element stores of 0x3a26c0's noRatio branch; all or none (an earlier store is put back when a later
// one does not match). `bad` is the index of the store that did not match.
auto PatchElementalStores(const D2RL::PluginContext* context, int* bad) noexcept -> bool {
	using monster_level::ElementalStores;
	int done = 0;
	for (; done < 6; ++done) {
		const auto& s = ElementalStores[done];
		if (!context->PatchBytes(s.rva, s.expected, sizeof(s.expected), s.patched, sizeof(s.patched))) {
			break;
		}
	}
	if (done == 6) {
		return true;
	}
	*bad = done;
	for (int i = 0; i < done; ++i) {
		const auto& s = ElementalStores[i];
		(void)context->PatchBytes(s.rva, s.patched, sizeof(s.patched), s.expected, sizeof(s.expected));
	}
	return false;
}

}  // namespace

void InstallMonsterLevel(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("mltrace");
	if (!context->InstallInlineHook(MonsterInit, MonsterInitEntry, sizeof(MonsterInitEntry), Hooked, &g_original)) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx", static_cast<unsigned long long>(MonsterInit));
		return;
	}
	// The hook is in and passes through until the elemental stores are fixed: noRatio would zero the elements without it
	int bad = 0;
	if (!PatchElementalStores(context, &bad)) {
		std::snprintf(report, size,
		              "FAILED: bytes differ at 0x%llx (element store %d of 6 in 0x3a26c0); noRatio is not set, nothing changed",
		              static_cast<unsigned long long>(monster_level::ElementalStores[bad].rva), bad + 1);
		return;
	}
	g_enabled = true;
	HANDLE thread = CreateThread(nullptr, 0, FlagThread, nullptr, 0, nullptr);
	if (thread != nullptr) {
		CloseHandle(thread);
	}
	const bool tcTrace = off_switch::Off("tctrace") &&
	                     context->InstallInlineHook(TcLookup, TcLookupEntry, sizeof(TcLookupEntry), TcHooked,
	                                                reinterpret_cast<void**>(&g_tcOriginal));
	std::snprintf(report, size,
	              "on: 1.09d monster level and absolute stats (0x%llx; noRatio on every monstats record, 6 element stores "
	              "of 0x3a26c0 fixed)%s%s",
	              static_cast<unsigned long long>(MonsterInit), g_trace ? ", tracing inits" : "",
	              tcTrace ? ", tracing TC lookups" : "");
}
