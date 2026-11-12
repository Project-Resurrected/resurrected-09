// hirelevel: a hireling on the hire list gets 1.09d's level, min(player level, row Level + rand(5)) (#42). Design and every
// address: docs/research/hirelings-42.md.
//
// 1.09d D2Common 0x57900 (ordinal 11082) picks a random matching row, draws d = rand(5) and gives the hireling the level
// row.Level + d, or the player's level when that is not above it. The stats grow with d (level - row.Level, negative when the
// player is below the row).
//
// D2R's list builder 0x3c17b0 draws rand(HiringMaxLevelDifference) (5 on the Version 0 rows, 1 on the Version 100 rows) and
// gives the hireling that far below the player's level: `level = rand(diff) + (P - diff)`, at least 2, whatever the row's own
// Level. Data cannot reproduce 1.09d (research doc, "Hire level"), so two in-place patches inside 0x3c17b0 change the formula
// and leave the row choice, the stats from `level - row.Level` and everything after it alone:
//   1. 0x3c18f3 (10 bytes) `mov r9d,[rbx+0x7c] / mov r10d,eax / sub r10d,r9d` (the divisor diff, and P - diff) becomes
//      `mov r9d,5 / mov r10d,eax / nop`: the existing draw now takes rand(5), and r10d holds P.
//   2. 0x3c195e (22 bytes) `lea r9d,[rdx+r10] / mov eax,2 / cmp r9d,eax / mov r8d,10 / cmovl r9d,eax` (rand + P - diff, floored
//      at 2) becomes `add edx,[rbx+0x1c] / cmp edx,r10d / cmovg edx,r10d / mov r9d,edx / mov r8d,10 / nop`: r9d = min(row.Level
//      + rand, P). The floor of 2 goes: 1.09d has none (a level 1 character gets a level 1 hireling from a level 1 row).
// rbx is the chosen row (its Level at +0x1c), rdx the draw, eax the player's level (0x2f5020(player, 12, 0)). The Version 0 /
// Version 100 split no longer matters for the level.
//
// Fail closed: the two sites and the function's entry are byte-checked, the patches are written one after the other and the
// first is undone if the second is refused.
//
// Test words in 09-rules-off.txt (the game check turns them on): hiretrace hooks the entry and logs every hireling it makes
// (the row id, the level, the player's level), so the check can read the levels without a hire dialog on screen; hirebaseline
// leaves the patches out (with hiretrace it also traces D2R as shipped, to compare). hiretrace also adds the console command
// `hirelevel-probe <version> <seeds>`, which asks the builder for hirelings of every type and difficulty for the local player.
#include <D2RLPlugin/api.h>

#include "log.h"
#include "off_switch.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace hire_level {

constexpr uint64_t DrawRva = 0x3c18f3;   // diff and P - diff
constexpr uint64_t LevelRva = 0x3c195e;  // the level, floored at 2
constexpr uint64_t EntryRva = 0x3c17b0;  // the list builder (trace only)

extern const uint8_t DrawExpected[10];
extern const uint8_t DrawPatched[10];
extern const uint8_t LevelExpected[22];
extern const uint8_t LevelPatched[22];
extern const uint8_t EntryBytes[20];

const uint8_t DrawExpected[10] = {0x44, 0x8b, 0x4b, 0x7c, 0x44, 0x8b, 0xd0, 0x45, 0x2b, 0xd1};
const uint8_t DrawPatched[10] = {0x41, 0xb9, 0x05, 0x00, 0x00, 0x00, 0x44, 0x8b, 0xd0, 0x90};
const uint8_t LevelExpected[22] = {0x46, 0x8d, 0x0c, 0x12, 0xb8, 0x02, 0x00, 0x00, 0x00, 0x44, 0x3b,
                                       0xc8, 0x41, 0xb8, 0x0a, 0x00, 0x00, 0x00, 0x44, 0x0f, 0x4c, 0xc8};
const uint8_t LevelPatched[22] = {0x03, 0x53, 0x1c, 0x41, 0x3b, 0xd2, 0x41, 0x0f, 0x4f, 0xd2, 0x44,
                                      0x8b, 0xca, 0x41, 0xb8, 0x0a, 0x00, 0x00, 0x00, 0x0f, 0x1f, 0x00};
// push r15 ... sub rsp,0xe8: the first 20 bytes of 0x3c17b0
const uint8_t EntryBytes[20] = {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41,
                                    0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xe8, 0x00, 0x00, 0x00};

}  // namespace hire_level

namespace {

using BuildFn = uint64_t (*)(uint64_t version, void* player, uint64_t seed, uint64_t type, uint64_t difficulty, int32_t* out) noexcept;
using StatFn = int32_t (*)(void* unit, int32_t stat, int32_t layer) noexcept;
BuildFn g_original = nullptr;
StatFn g_stat = nullptr;

// Test only: logs each hireling the builder fills in. out[0] is the row id, out[1] the level.
auto TraceBuild(uint64_t version, void* player, uint64_t seed, uint64_t type, uint64_t difficulty, int32_t* out) noexcept -> uint64_t {
	const uint64_t result = g_original(version, player, seed, type, difficulty, out);
	if ((result & 0xff) != 0 && out != nullptr && player != nullptr && g_stat != nullptr) {
		plog::Info("hirelevel: row %d level %d player %d (version %llu type %llu difficulty %llu)", out[0], out[1],
		           g_stat(player, 12, 0), static_cast<unsigned long long>(version & 0xffffffff),
		           static_cast<unsigned long long>(type & 0xffffffff), static_cast<unsigned long long>(difficulty & 0xffffffff));
	}
	return result;
}

// Test only: `hirelevel-probe <version> <seeds>` asks the list builder for a hireling of every type 0..40 and difficulty 0..3 with
// seeds 1..<seeds>, for the local player (the trace hook logs each one that comes back). version is the builder's first argument
// (the game byte != 1: 0 picks the Version 0 rows, 1 the Version 100 rows).
auto ProbeCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	auto* image = static_cast<uint8_t*>(userData);
	if (command == nullptr || command->args == nullptr || image == nullptr) {
		return D2RL::ConsoleCommandResult::Failed;
	}
	long version = 0;
	long seeds = 0;
	if (std::sscanf(command->args, "%ld %ld", &version, &seeds) != 2 || version < 0 || version > 1 || seeds < 1 || seeds > 64) {
		return D2RL::ConsoleCommandResult::InvalidArguments;
	}
	using SlotFn = uint32_t (*)() noexcept;
	using PlayerFn = void* (*)(uint32_t slot) noexcept;
	void* player = reinterpret_cast<PlayerFn>(image + 0x9a480)(reinterpret_cast<SlotFn>(image + 0x8b2d0)());
	if (player == nullptr) {
		plog::Info("hirelevel: probe has no local player");
		return D2RL::ConsoleCommandResult::Failed;
	}
	const auto build = reinterpret_cast<BuildFn>(image + hire_level::EntryRva);
	int hits = 0;
	for (uint64_t type = 0; type <= 40; ++type) {
		for (uint64_t difficulty = 0; difficulty <= 3; ++difficulty) {
			for (long seed = 1; seed <= seeds; ++seed) {
				int32_t out[64] = {};  // the builder fills a hireling record of at least 0x30 bytes
				hits += (build(static_cast<uint64_t>(version), player, static_cast<uint64_t>(seed), type, difficulty, out) & 0xff) != 0 ? 1 : 0;
			}
		}
	}
	plog::Info("hirelevel: probe version %ld seeds %ld: %d hirelings", version, seeds, hits);
	return D2RL::ConsoleCommandResult::Handled;
}

}  // namespace

void InstallHireLevel(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace hire_level;
	const bool trace = off_switch::Off("hiretrace");
	const auto* image = reinterpret_cast<const uint8_t*>(context->exeBase);
	if (image == nullptr) {
		std::snprintf(report, size, "FAILED: no exe image, nothing changed");
		return;
	}
	if (std::memcmp(image + EntryRva, EntryBytes, sizeof(EntryBytes)) != 0) {
		std::snprintf(report, size, "FAILED: bytes differ at exe+0x%llx (the list builder's entry), left unpatched",
		              static_cast<unsigned long long>(EntryRva));
		return;
	}
	if (std::memcmp(image + DrawRva, DrawExpected, sizeof(DrawExpected)) != 0 ||
	    std::memcmp(image + LevelRva, LevelExpected, sizeof(LevelExpected)) != 0) {
		std::snprintf(report, size, "FAILED: bytes differ at exe+0x%llx or exe+0x%llx (the level draw), left unpatched",
		              static_cast<unsigned long long>(DrawRva), static_cast<unsigned long long>(LevelRva));
		return;
	}
	const bool baseline = off_switch::Off("hirebaseline");  // test only: D2R as shipped, traced
	if (baseline) {  // the patches stay out with or without hiretrace, as hiregear's cave and umod's
		bool traced = false;
		if (trace) {
			g_stat = reinterpret_cast<StatFn>(const_cast<uint8_t*>(image) + 0x2f5020);
			traced = context->InstallInlineHook(EntryRva, EntryBytes, sizeof(EntryBytes), TraceBuild, &g_original) &&
			         context->RegisterConsoleCommand("hirelevel-probe", ProbeCommand, "Test only: hirelevel-probe <version> <seeds> (hiretrace).",
			                                         const_cast<uint8_t*>(image));
		}
		std::snprintf(report, size, "off: hirebaseline, the level patches are not written%s",
		              trace ? (traced ? ", tracing hirelings" : ", trace hook FAILED") : "");
		return;
	}
	if (!context->PatchBytes(DrawRva, DrawExpected, sizeof(DrawExpected), DrawPatched, sizeof(DrawPatched))) {
		std::snprintf(report, size, "FAILED: could not write exe+0x%llx, left unpatched", static_cast<unsigned long long>(DrawRva));
		return;
	}
	if (!context->PatchBytes(LevelRva, LevelExpected, sizeof(LevelExpected), LevelPatched, sizeof(LevelPatched))) {
		(void)context->PatchBytes(DrawRva, DrawPatched, sizeof(DrawPatched), DrawExpected, sizeof(DrawExpected));
		std::snprintf(report, size, "FAILED: could not write exe+0x%llx, the first patch undone, left unpatched",
		              static_cast<unsigned long long>(LevelRva));
		return;
	}
	bool traced = false;
	if (trace) {
		g_stat = reinterpret_cast<StatFn>(const_cast<uint8_t*>(image) + 0x2f5020);
		traced = context->InstallInlineHook(EntryRva, EntryBytes, sizeof(EntryBytes), TraceBuild, &g_original) &&
		         context->RegisterConsoleCommand("hirelevel-probe", ProbeCommand, "Test only: hirelevel-probe <version> <seeds> (hiretrace).",
		                                         const_cast<uint8_t*>(image));
	}
	std::snprintf(report, size, "on: hirelings get min(player level, row level + rand(5)) as 1.09d (exe+0x%llx, exe+0x%llx)%s",
	              static_cast<unsigned long long>(DrawRva), static_cast<unsigned long long>(LevelRva),
	              trace ? (traced ? ", tracing hirelings" : ", trace hook FAILED") : "");
}
