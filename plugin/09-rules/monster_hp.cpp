// monster_hp: monster life and experience by the number of players in the game, as 1.09d has them (#60, #354), and no monster
// damage or attack rating per player (#354).
//
// 1.09d D2Game 0x6fc59710 (Monster.cpp, the monster init) reads the scaling from 0x6fc59e30 (read from the
// disassembly: Ghidra's decompile of both lost registers). 0x6fc59e30 fills a 4-dword block {life percent, experience
// percent, skill level bonus, difficulty}:
//  - the player count n is 0x6fc70310(game): the clients of the game's 128 buckets (game+0x330, chain link +0x108) for
//    which the predicate 0x6fcad880 answers 0 (a client with flag 0x10000 in +0xe8, or in state 0/0x11 (type 0) or
//    0/0xc (type 1), is not counted), and, when the game byte +0x6a is 1..3, at least the global 0x6fd2c578 (0 unless
//    set; the `players` setting); n < 1 reads as 1;
//  - n 1..8: the life percent is the first dword of the 8-byte row n of the table at 0x6fd02d38 (row 1 is 0, then 100,
//    200, 275, 350, 425, 475, 525 for n = 2..8), the experience percent the second dword (0, 75, 150, 225, 275, 300,
//    325, 350); n >= 9: row 8 plus 50 life percent and 5 experience percent for every player past the 9th, so a 9th player
//    adds nothing over 8.
// The init rolls the life as the monstats MinHP..MaxHP of the difficulty in 1/256 units (rand over (max - min) * 256 + 1
// values), then adds percent of it: hp += hp * pct / 100 (hp / 100 * pct once hp is over 100000, 0x186a0), at most
// 0x7fffffff, and writes it to stats 6 and 7. The experience (stat 13) gets its percent the same way.
//
// D2R 3.3 (build 93847): the init struct builder 0x543b50 (Monster.cpp, called from the init 0x543120) writes the init
// struct, which the consumer 0x543e90 reads: +0x10 level, +0x24 life percent, +0x28 experience percent, +0x2c skill level
// bonus, +0x34 the player count (the consumer sets stat 100 from it, at least 1; crushing blow reads that stat). The
// builder zeroes +0x24..+0x34 (0x543df4..0x543dfa) and has them written by a helper. The call path, read in the dump and
// in D2RCore.dll: the stub FUN_143e2b43c jumps through the slot at 0x3e2aa38 to D2RCore 0x513660, which calls D2RCore
// 0x2b0d10 (it sets stat 0xbd for a desecrated monster, then calls through [0x708130]) and that reaches D2R's own plain
// helper 0x542f40(game, block, room, monster). It
//  - takes n = 0x4251e0(game) when the monstats byte +0x87 (Align) is 0, and n = 1 when it is not (summons, hirelings,
//    Act V allies, town NPCs, critters: 121 rows in the slot's monstats); n below 1 becomes 1,
//  - reads the tables at 0x141d3d4a8 (life) and 0x141d3d4d0 (experience), 4 bytes per n: life 0, 0, 50, 100, 150, 200,
//    250, 300, 350 and the same for the experience, n >= 9: (n - 2) * 50 life and (n + 26) * 10 experience,
//  - writes the block: +0x24 life, +0x28 experience, +0x2c the difficulty record's +0xc, +0x30 the difficulty, +0x34 n.
// 0x4251e0(game) is the counterpart of 1.09d's 0x6fc70310: the clients of the game for which 0x34c2c0 (1.09d 0x6fcad880)
// answers true, and, when the game type byte +0x101 is 1..3, at least the global 0x2aa6a30 (set by 0x425a60, the
// counterpart of 1.09d's export 0x6fc70300). Its client iterator 0x490d00 also skips units with state 0xba, which 1.09d's
// 0x6fcad1c0 does not. It counts the players in the game, not the party or the area.
//
// The part wraps the builder and lets D2R fill the block. When the helper ran (the block's +0x34 is at least 1; the
// early-out path 0x543e40 zeroes it and leaves the block alone) the life percent becomes 1.09d's for the count
// 0x4251e0(game) gives, not for +0x34: 1.09d applies the percent to every monster it sets up (0x6fc59e30 reads only the
// block and the game; its stack arguments are never read), while D2R's helper forces +0x34 to 1 for a monster with
// Align 1 or 2. Reading the count again takes the exemption out; +0x34 and stat 100 stay D2R's. The experience percent
// (+0x28) is stored the same way.
// 0x4251e0 is byte-checked (all 78 bytes) before the hook goes in; if it differs the part is FAILED and changes
// nothing. A desecrated monster's count (at least the zone count) is not used: Terror Zones are cut (#24).
//
// Damage and attack rating (#354). When an attack starts, D2R 0x588d50 (Nightmare and Hell, a monster on the enemies' side)
// adds (stat 100 - 1) * 8 / 128 of the attack's damage, element damage and attack rating (table 0x1d3ed50: 6.25% per extra
// player, 43.75% at 8). 1.09d's 0x6fc5b290 has no such step. The bonus is r15d, zeroed at 0x588ee3 and loaded only behind
// `test r12b,r12b / je 0x588f32` (not Normal); that je becomes a jmp, so the bonus stays 0 on every difficulty.
//
// What is not verified: init structs a caller supplies (flag 0x400 in 0x543120, whose block this does not touch), and
// whether 1.09d's pet and hireling code overwrites the life this part now scales for them (that code was not read; the
// monster init 0x6fc59710 gives them the percent like any monster). The roll itself is whole life points in D2R (the
// builder 0x3a26c0 returns MinHP and MaxHP) where 1.09d rolls in 1/256 of a point; the mean is the same and the
// difference is under one point of life, so it is not changed here.
//
// Test only ("hptrace" in 09-rules-off.txt): the console command `monhp-players N` calls D2R's server-side players
// setter 0x425a60 (19 bytes: mov eax,[0x2aa6a30]; cmp ecx,8; cmovbe eax,ecx; mov [0x2aa6a30],eax; ret; byte-checked) so the
// game check can set 1, 3 and 8 players. `/players` typed into the chat is dropped by the command autocomplete and the
// harness console's `players` has no effect.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace monster_hp {

constexpr int InitLevel = 0x10;       // uint8
constexpr int InitHpPercent = 0x24;   // int32: life percent
constexpr int InitExpPercent = 0x28;  // int32: experience percent
constexpr int InitPlayers = 0x34;     // int32: the player count

// 1.09d's table at 0x6fd02d38: the life percent for 1..8 players (row 1 is 0: a lone player gets no bonus).
extern const int32_t HpPercentTable[9];
const int32_t HpPercentTable[9] = {0, 0, 100, 200, 275, 350, 425, 475, 525};

// The life percent 1.09d adds for `players` in the game: 0 below 2, the table to 8, then 50 for every player past the 9th.
auto HpPercent(int players) noexcept -> int32_t {
	if (players < 1) {
		players = 1;
	}
	if (players < 9) {
		return HpPercentTable[players];
	}
	return HpPercentTable[8] + 50 * (players - 9);
}

// 1.09d's experience percent, the second dword of the same rows; past the 9th player 5 each.
extern const int32_t ExpPercentTable[9];
const int32_t ExpPercentTable[9] = {0, 0, 75, 150, 225, 275, 300, 325, 350};

auto ExpPercent(int players) noexcept -> int32_t {
	if (players < 1) {
		players = 1;
	}
	if (players < 9) {
		return ExpPercentTable[players];
	}
	return ExpPercentTable[8] + 5 * (players - 9);
}

// Only the unit test uses this: the hook leaves the arithmetic to D2R's consumer. 1.09d's life after the percent (D2Game 0x6fc59710 at 0x298f0..0x2994a): hp + hp * pct / 100, with hp / 100 * pct once hp is
// over 100000 so the product cannot overflow, and at most 0x7fffffff. `hp` is 1.09d's fixed point (life * 256).
auto ScaledHp(int32_t hp, int32_t pct) noexcept -> int32_t {
	const int64_t add = hp > 100000 ? static_cast<int64_t>(hp / 100) * pct : static_cast<int64_t>(hp) * pct / 100;
	const int64_t total = static_cast<int64_t>(hp) + add;
	return total < 0 || total > 0x7fffffff ? 0x7fffffff : static_cast<int32_t>(total);
}

// One place the part relies on: `bytes` must be at `rva` in the image.
struct Site {
	uint64_t rva;
	uint8_t bytes[8];
	uint32_t size;
	const char* what;
};

// Each one is an instruction that pins down a field of the init struct (the checked structure is the producer's entry too).
extern const Site Sites[5];
const Site Sites[5] = {
	{0x543ddc, {0x48, 0x8d, 0x53, 0x24}, 4, "producer: lea rdx, [rbx + 0x24] (the block handed to the helper)"},
	{0x543e19, {0xe8, 0x1e, 0x76, 0x8e, 0x03}, 5, "producer: call the protected helper 0x3e2b43c"},
	{0x543fca, {0x41, 0x8b, 0x7e, 0x34}, 4, "consumer: mov edi, [r14 + 0x34] (the player count)"},
	{0x5441cb, {0x49, 0x63, 0x4e, 0x24}, 4, "consumer: movsxd rcx, [r14 + 0x24] (the life percent)"},
	{0x5442d2, {0x4d, 0x63, 0x46, 0x28}, 4, "consumer: movsxd r8, [r14 + 0x28] (the experience percent)"},
};

// True when every site matches `image` (image + rva); `bad` is the index of the first that does not.
auto SitesMatch(const uint8_t* image, int* bad) noexcept -> bool {
	for (int i = 0; i < 5; ++i) {
		if (std::memcmp(image + Sites[i].rva, Sites[i].bytes, Sites[i].size) != 0) {
			*bad = i;
			return false;
		}
	}
	return true;
}

// The percent to store in a block whose helper wrote `helper` to +0x34 and `was` to +0x24: 1.09d's for `count` (the
// players in the game, 0x4251e0) when the helper ran (a helper count of 1 or more), else what the block holds.
auto BlockPercent(int32_t helper, int32_t count, int32_t was) noexcept -> int32_t {
	return helper >= 1 ? HpPercent(count) : was;
}

// The same for the experience percent (+0x28).
auto BlockExpPercent(int32_t helper, int32_t count, int32_t was) noexcept -> int32_t {
	return helper >= 1 ? ExpPercent(count) : was;
}

// D2R's player count 0x4251e0(game), whole as in the dump: the hook calls it, so all of it is checked (the rip-relative
// displacements and the call to the client iterator 0x490d00 included).
constexpr uint64_t CountRva = 0x4251e0;
extern const uint8_t CountBytes[78];
const uint8_t CountBytes[78] = {
	0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x4c, 0x8d, 0x44, 0x24, 0x30, 0xc7, 0x44, 0x24, 0x30, 0x00, 0x00, 0x00, 0x00,
	0x48, 0x8d, 0x15, 0x46, 0x0e, 0x00, 0x00, 0x48, 0x8b, 0xd9, 0xe8, 0xfe, 0xba, 0x06, 0x00, 0x0f, 0xb6, 0x8b, 0x01,
	0x01, 0x00, 0x00, 0x8b, 0x54, 0x24, 0x30, 0x83, 0xe9, 0x01, 0x74, 0x0a, 0x83, 0xe9, 0x01, 0x74, 0x05, 0x83, 0xf9,
	0x01, 0x75, 0x0a, 0x8b, 0x05, 0x0e, 0x18, 0x68, 0x02, 0x3b, 0xc2, 0x7f, 0x02, 0x8b, 0xc2, 0x48, 0x83, 0xc4, 0x20,
	0x5b, 0xc3};

// D2R's server-side players setter 0x425a60 (the test command's): mov eax,[rip+0x2680fca] (0x2aa6a30) / cmp ecx,8 /
// cmovbe eax,ecx / mov [rip+0x2680fbe],eax / ret.
constexpr uint64_t SetPlayersRva = 0x425a60;
extern const uint8_t SetPlayersBytes[19];
const uint8_t SetPlayersBytes[19] = {0x8b, 0x05, 0xca, 0x0f, 0x68, 0x02, 0x83, 0xf9, 0x08, 0x0f,
                                     0x46, 0xc1, 0x89, 0x05, 0xbe, 0x0f, 0x68, 0x02, 0xc3};

// True when `image` holds `bytes` at `rva`.
auto BytesAt(const uint8_t* image, uint64_t rva, const uint8_t* bytes, size_t size) noexcept -> bool {
	return std::memcmp(image + rva, bytes, size) == 0;
}

}  // namespace monster_hp

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

// The per-player damage step's difficulty test (0x588f0b, 74 25), between `cmovl eax,ecx` and `cmp eax,2`
sigscan::Entry g_damageStep {"MonsterHpDamageStep", "monhp", sigscan::Kind::Code, 14, 0,
                             "83 f8 01 b9 01 00 00 00 0f 4c c1 45 84 e4 74 25 83 f8 02 7c 20 83 f8 09 7d 13 48 98"};
sigscan::Entry* const g_ownEntries[] = {&g_damageStep};
constexpr sigscan::CacheRow Cache93847[] = {{&g_damageStep, 0x588f0b}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 1}};
sigscan::Entry* const g_uses[] = {&g_damageStep, &d2r::sig::UnitStat, &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"monhp", g_uses, g_ownEntries, Caches};
constexpr uint8_t DamageStepTest[] = {0x74};  // je +0x25, its opcode becomes jmp
constexpr uint8_t Jmp = 0xeb;

constexpr uint64_t Builder = 0x543b50;
// mov [rsp+0x18], r8 / push rbx / rbp / rsi / rdi / r13 / r14 / sub rsp, 0x78
constexpr uint8_t BuilderEntry[] = {0x4c, 0x89, 0x44, 0x24, 0x18, 0x53, 0x55, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x48, 0x83, 0xec, 0x78};
constexpr uint64_t Consumer = 0x543e90;
// push rbp / rbx / rdi / r12 / r14 / lea rbp, [rsp-0x37] / sub rsp, 0xf0
constexpr uint8_t ConsumerEntry[] = {0x40, 0x55, 0x53, 0x57, 0x41, 0x54, 0x41, 0x56, 0x48, 0x8d, 0x6c, 0x24, 0xc9,
                                     0x48, 0x81, 0xec, 0xf0, 0x00, 0x00, 0x00};
constexpr int StatMaxLife = 7;
constexpr int StatExperience = 13;
constexpr int StatPlayers = 100;

using BuilderFn = uint8_t* (*)(uint8_t* init, Game* game, void* room, Unit* monster) noexcept;
using CountFn = int32_t (*)(Game* game) noexcept;
using SetPlayersFn = void (*)(uint32_t players) noexcept;
using ConsumerFn = void (*)(Game* game, Unit* monster, uint8_t* init) noexcept;

BuilderFn g_builder = nullptr;
CountFn g_count = nullptr;            // D2R 0x4251e0: the players in the game
SetPlayersFn g_setPlayers = nullptr;  // D2R 0x425a60, only under hptrace
ConsumerFn g_consumer = nullptr;
bool g_trace = false;  // "hptrace" in 09-rules-off.txt: log every init struct and the life it gives (the game check turns it on)
volatile LONG g_inits = 0;

auto Hooked(uint8_t* init, Game* game, void* room, Unit* monster) noexcept -> uint8_t* {
	uint8_t* result = g_builder(init, game, room, monster);
	if (result == nullptr) {
		return result;
	}
	const int32_t players = At<int32_t>(result, monster_hp::InitPlayers);
	const int32_t was = At<int32_t>(result, monster_hp::InitHpPercent);
	// the helper's +0x34 is 1 for a monster with Align 1 or 2; 1.09d scales every monster, so count the game again
	const int32_t count = players >= 1 ? g_count(game) : players;
	const int32_t now = monster_hp::BlockPercent(players, count, was);
	*reinterpret_cast<int32_t*>(result + monster_hp::InitHpPercent) = now;
	const int32_t wasExp = At<int32_t>(result, monster_hp::InitExpPercent);
	const int32_t nowExp = monster_hp::BlockExpPercent(players, count, wasExp);
	*reinterpret_cast<int32_t*>(result + monster_hp::InitExpPercent) = nowExp;
	if (g_trace) {
		plog::Info("monhp: struct players %d game players %d life percent %d -> %d experience percent %d -> %d level %d (struct %ld)",
		           players, count, was, now, wasExp, nowExp, At<uint8_t>(result, monster_hp::InitLevel),
		           InterlockedIncrement(&g_inits));
	}
	return result;
}

// Trace only: after the consumer, the monster's life as the stats have it.
void HookedConsumer(Game* game, Unit* monster, uint8_t* init) noexcept {
	g_consumer(game, monster, init);
	if (monster == nullptr || init == nullptr || At<int32_t>(monster, d2r::rva::UnitType) != 1) {
		return;
	}
	const int32_t life = d2r::api.unitStat(monster, StatMaxLife, 0);
	plog::Info("monhp: life class %u players %d life percent %d stat100 %d max life %d (x256) = %d experience %d", At<uint32_t>(monster, 4),
	           At<int32_t>(init, monster_hp::InitPlayers), At<int32_t>(init, monster_hp::InitHpPercent),
	           d2r::api.unitStat(monster, StatPlayers, 0), life, life >> 8, d2r::api.unitStat(monster, StatExperience, 0));
}

// Test only: `monhp-players N` sets the players setting through D2R's setter (which clamps it to 8).
auto PlayersCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	(void)userData;
	if (command == nullptr || command->args == nullptr || g_setPlayers == nullptr) {
		return D2RL::ConsoleCommandResult::Failed;
	}
	char* end = nullptr;
	const long n = std::strtol(command->args, &end, 10);
	if (end == command->args || n < 0 || n > 64) {
		return D2RL::ConsoleCommandResult::InvalidArguments;
	}
	g_setPlayers(static_cast<uint32_t>(n));
	plog::Info("monhp: players setting %ld", n);
	return D2RL::ConsoleCommandResult::Handled;
}

}  // namespace

void InstallMonsterHp(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("hptrace");
	const auto* image = reinterpret_cast<const uint8_t*>(d2r::imageBase);
	int bad = 0;
	if (image == nullptr || !monster_hp::SitesMatch(image, &bad)) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx (%s), nothing changed",
		              static_cast<unsigned long long>(image == nullptr ? 0 : monster_hp::Sites[bad].rva),
		              image == nullptr ? "no image" : monster_hp::Sites[bad].what);
		return;
	}
	if (!monster_hp::BytesAt(image, monster_hp::CountRva, monster_hp::CountBytes, sizeof(monster_hp::CountBytes))) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx (the player count), nothing changed",
		              static_cast<unsigned long long>(monster_hp::CountRva));
		return;
	}
	g_count = reinterpret_cast<CountFn>(const_cast<uint8_t*>(image) + monster_hp::CountRva);
	if (!context->InstallInlineHook(Builder, BuilderEntry, sizeof(BuilderEntry), Hooked, &g_builder)) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx", static_cast<unsigned long long>(Builder));
		return;
	}
	if (g_trace && !context->InstallInlineHook(Consumer, ConsumerEntry, sizeof(ConsumerEntry), HookedConsumer, &g_consumer)) {
		g_trace = false;  // the builder hook is in; only the life read-back is missing
		plog::Warn("monhp: consumer bytes differ at 0x%llx, life read-back off", static_cast<unsigned long long>(Consumer));
	}
	if (g_trace) {
		if (monster_hp::BytesAt(image, monster_hp::SetPlayersRva, monster_hp::SetPlayersBytes, sizeof(monster_hp::SetPlayersBytes))) {
			g_setPlayers = reinterpret_cast<SetPlayersFn>(const_cast<uint8_t*>(image) + monster_hp::SetPlayersRva);
			if (!context->RegisterConsoleCommand("monhp-players", PlayersCommand, "Test only: set the players setting (monhp trace).")) {
				g_setPlayers = nullptr;
				plog::Warn("monhp: could not register monhp-players");
			}
		} else {
			plog::Warn("monhp: players setter bytes differ at 0x%llx, monhp-players off",
			           static_cast<unsigned long long>(monster_hp::SetPlayersRva));
		}
	}
	const bool step = context->PatchWriteU8(g_damageStep.rva, DamageStepTest, sizeof(DamageStepTest), Jmp);
	std::snprintf(report, size,
	              "%s: 1.09d life and experience percent by player count (0x%llx, 8 players +525%% and +350%%); damage and attack "
	              "rating per player %s (0x%llx)%s",
	              step ? "on" : "partly on", static_cast<unsigned long long>(Builder), step ? "off" : "left as D2R's, bytes differ",
	              static_cast<unsigned long long>(g_damageStep.rva), g_trace ? ", tracing inits" : "");
}
