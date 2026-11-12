// tc_drop: a trace of the monster drop's treasure class step, for the guest-monster check (#46). It changes nothing.
//
// D2R 3.3 0x441300 is the TC step of a drop: (game, unit, r8, tc id in r9w, five more arguments) -> void. It asks the TC
// record lookup 0x397290 (call at 0x441438, returns to 0x44143d) for the TC at the unit's level (stat 0xc) or at level 0.
// The level is 0 when game+0x106 is 1, on Normal, with no monstats record, or when the record's byte +0x3c has noRatio (4)
// or boss (0x40); the `monlevel` part (#59) sets noRatio on every record, which is what holds the upgrade of a guest
// monster off. The callers of 0x441300 are the monster drop 0x447b80 (0x447e17), TestTreasure (0x40bb3e), a cheat command
// (0x415c21) and whatever D2RCore calls, so the hook logs the unit it is called for: only a line whose unit is a monster
// (type 1) of the class under test says anything about a monster's drop.
//
// Opt-in: the word "tctrace" in 09-rules-off.txt (not an off-switch: it turns the trace on). The part is independent of
// `monlevel`: with `monlevel` off the trace still runs, which is the positive control (the upgrade must show up there).
// Per call it logs one line:
//   tcdrop: unit type T class C data D difficulty F flags 0xB level L tc N regular X asked A -> row +R (group G, row
//   level V); the group ends at row +E
// `flags` is the monstats byte +0x3c of the unit's class (read from the record the game has now), `level` the
// unit's level stat, `tc` the id the step was called with, `regular` the monster's own regular TC id: the word at monstats
// record +0xc0 + difficulty*0x10 (+0xe0 in Hell), the column D2R's pick 0x447070 reads for a plain monster (0x4471c1 to
// 0x4471c8), -1 when there is no record. `asked` is the level the lookup was given, `row +R` how many rows past the TC's own
// row it returned. A plain monster's `tc` equals `regular`; if it does not, the call is not the monster's own TC.
// A call whose lookup did not happen logs "no lookup".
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

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t TcStep = 0x441300;
// push rbx / push rbp / push rsi / push rdi / push r12 / push r13 / push r14 / push r15 / sub rsp,0x98 (20 bytes, whole
// instructions, nothing RIP-relative; the only branches into the function are to later addresses)
constexpr uint8_t TcStepEntry[] = {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
                                   0x48, 0x81, 0xec, 0x98, 0x00, 0x00, 0x00};
constexpr uint64_t TcLookup = 0x397290;
// mov [rsp+8],rbx / push rbp / push rsi / push rdi / sub rsp,0x30 / mov ebx,r8d
constexpr uint8_t TcLookupEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x48, 0x83, 0xec, 0x30, 0x41, 0x8b, 0xd8};
constexpr uint64_t LookupReturn = 0x44143d;  // the return address of the lookup call inside 0x441300
constexpr uint64_t MonsterRecord = 0x976e0;  // (dataFlag, class) -> monstats record or null
constexpr int RecordFlags = 0x3c;
constexpr int RecordRegularTc = 0xc0;  // + difficulty*0x10, a word: the regular TC id (0x447070)
constexpr int TcRecordSize = 0x150;
constexpr int UnitClass = 0x04;
constexpr int GameDifficulty = 0x104;
constexpr int StatLevel = 12;
constexpr uint32_t MaxLines = 20000;

using StepFn = void (*)(Game* game, Unit* unit, uint64_t r8, uint64_t r9, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8,
                        uint64_t a9, uint64_t a10) noexcept;
using TcFn = uint8_t* (*)(uint32_t dataFlag, uint32_t tcId, int32_t level) noexcept;
using RecordFn = uint8_t* (*)(uint32_t dataFlag, int32_t classId) noexcept;

StepFn g_stepOriginal = nullptr;
TcFn g_tcOriginal = nullptr;
std::atomic<uint32_t> g_lines {0};

// The first lookup made from inside the current call of 0x441300 (per thread: the server runs more than one).
struct Seen {
	bool inStep = false;
	bool have = false;
	uint32_t dataFlag = 0;
	uint32_t tcId = 0;
	int32_t level = 0;
	int rowOffset = 0;
	int groupEnd = 0;
	uint16_t group = 0;
	uint16_t rowLevel = 0;
};
thread_local Seen t_seen;

uint8_t* TcHooked(uint32_t dataFlag, uint32_t tcId, int32_t level) noexcept {
	uint8_t* record = g_tcOriginal(dataFlag, tcId, level);
	Seen& s = t_seen;
	if (!s.inStep || s.have || record == nullptr) {
		return record;
	}
	const uint64_t caller = reinterpret_cast<uint64_t>(_ReturnAddress()) - reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));
	if (caller != LookupReturn) {
		return record;
	}
	const uint8_t* base = level > 0 ? g_tcOriginal(dataFlag, tcId, 0) : record;  // the TC itself, with no upgrade
	const uint8_t* top = g_tcOriginal(dataFlag, tcId, 255);                       // where the group ends
	if (base == nullptr || top == nullptr) {
		return record;
	}
	s.have = true;
	s.dataFlag = dataFlag;
	s.tcId = tcId;
	s.level = level;
	s.rowOffset = static_cast<int>((record - base) / TcRecordSize);
	s.groupEnd = static_cast<int>((top - base) / TcRecordSize);
	s.group = At<uint16_t>(record, 0);
	s.rowLevel = At<uint16_t>(record, 2);
	return record;
}

void StepHooked(Game* game, Unit* unit, uint64_t r8, uint64_t r9, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8, uint64_t a9,
                uint64_t a10) noexcept {
	Seen& s = t_seen;
	const bool outer = !s.inStep;  // 0x441300 does not call itself, but never trust that
	if (outer) {
		s = Seen {};
		s.inStep = true;
	}
	g_stepOriginal(game, unit, r8, r9, a5, a6, a7, a8, a9, a10);
	if (!outer) {
		return;
	}
	const Seen seen = s;
	s = Seen {};
	if (g_lines.load() > MaxLines) {
		return;
	}
	++g_lines;
	const int32_t type = unit != nullptr ? At<int32_t>(unit, d2r::rva::UnitType) : -1;
	const uint32_t classId = unit != nullptr ? At<uint32_t>(unit, UnitClass) : 0;
	const uint32_t dataFlag = game != nullptr ? d2r::DataFlag(game) : 0;
	const uint8_t* record = (type == 1 && game != nullptr) ? d2r::Engine<RecordFn>(MonsterRecord)(dataFlag, static_cast<int32_t>(classId)) : nullptr;
	const int flags = record != nullptr ? record[RecordFlags] : -1;
	const int level = type == 1 ? d2r::api.unitStat(unit, StatLevel, 0) : -1;
	const unsigned difficulty = game != nullptr ? At<uint8_t>(game, GameDifficulty) : 0u;
	const int regular = record != nullptr ? At<uint16_t>(record, RecordRegularTc + static_cast<int>(difficulty & 3u) * 0x10) : -1;
	if (!seen.have) {
		plog::Info("tcdrop: unit type %d class %u data %u difficulty %u flags 0x%x level %d tc %u regular %d no lookup", type, classId, dataFlag,
		           difficulty, flags < 0 ? 0u : static_cast<unsigned>(flags), level, static_cast<unsigned>(r9 & 0xffff),
		           regular);
		return;
	}
	plog::Info("tcdrop: unit type %d class %u data %u difficulty %u flags 0x%x level %d tc %u regular %d asked %d -> row +%d (group %u, "
	           "row level %u); the group ends at row +%d",
	           type, classId, dataFlag, difficulty, flags < 0 ? 0u : static_cast<unsigned>(flags), level, seen.tcId, regular, seen.level,
	           seen.rowOffset, seen.group, seen.rowLevel, seen.groupEnd);
}

}  // namespace

void InstallTcDrop(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	if (!off_switch::Off("tctrace")) {
		std::snprintf(report, size, "idle: the word tctrace in the off-file turns the trace of monster drops on");
		return;
	}
	if (!context->InstallInlineHook(TcLookup, TcLookupEntry, sizeof(TcLookupEntry), TcHooked,
	                                reinterpret_cast<void**>(&g_tcOriginal))) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, no trace", static_cast<unsigned long long>(TcLookup));
		return;
	}
	if (!context->InstallInlineHook(TcStep, TcStepEntry, sizeof(TcStepEntry), StepHooked,
	                                reinterpret_cast<void**>(&g_stepOriginal))) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, no trace", static_cast<unsigned long long>(TcStep));
		return;
	}
	std::snprintf(report, size, "on: tracing the treasure class step of monster drops (0x%llx, lookup 0x%llx)",
	              static_cast<unsigned long long>(TcStep), static_cast<unsigned long long>(TcLookup));
}
