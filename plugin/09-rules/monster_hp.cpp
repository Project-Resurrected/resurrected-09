// monster_hp: monster life by the number of players in the game, as 1.09d has it (#60).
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
// 0x7fffffff, and writes it to stats 6 and 7. Only the life percent is this part's.
//
// D2R 3.3 (build 93847): the init struct builder 0x543b50 (Monster.cpp, called from the init 0x543120) writes the init
// struct, which the consumer 0x543e90 reads: +0x10 level, +0x24 life percent, +0x28 experience percent, +0x2c skill level
// bonus, +0x34 the player count (the consumer sets stat 100 from it, at least 1; crushing blow reads that stat). The
// builder zeroes +0x24..+0x34 (0x543df4..0x543dfa) and has them written by a helper, FUN_143e2b43c, which is a
// `jmp [rip - 0xa0a]` into a protected stub (token 0xc0de): its code is not in the dump, so D2R's own table is unread.
// What is read is its input (game, the block at +0x24, the init flags, the monster) and its output (the block): the
// consumer takes +0x24 as the percent (0x5441cb: movsxd rcx, [r14 + 0x24]; life = roll + roll * pct / 100, at most
// 0x7fffff, shifted left by 8) and +0x34 as the count. The part wraps the builder, lets D2R fill the block, and when the
// count it wrote is at least 1 replaces the life percent with 1.09d's for that count. The experience percent, the skill
// bonus and the count stay D2R's (the experience is not this ticket's; see docs/deviations.md).
//
// What is not verified: that D2R's +0x34 is the same count as 1.09d's (the game check compares it with the `players`
// setting, where the stock helper is the only source), D2R's own life percents (traced as "was"), and the callers that
// bring their own init struct (flag 0x400 in 0x543120), whose block this does not touch. The roll itself is whole life
// points in D2R (the builder 0x3a26c0 returns MinHP and MaxHP) where 1.09d rolls in 1/256 of a point; the mean is the
// same and the difference is under one point of life, so it is not changed here.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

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

// 1.09d's life after the percent (D2Game 0x6fc59710 at 0x298f0..0x2994a): hp + hp * pct / 100, with hp / 100 * pct once hp is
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

// The percent to store in a block whose helper wrote `players` and `was`: 1.09d's for that count when the helper ran
// (a count of 1 or more), else what the block holds.
auto BlockPercent(int32_t players, int32_t was) noexcept -> int32_t {
	return players >= 1 ? HpPercent(players) : was;
}

}  // namespace monster_hp

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr uint64_t Builder = 0x543b50;
// mov [rsp+0x18], r8 / push rbx / rbp / rsi / rdi / r13 / r14 / sub rsp, 0x78
constexpr uint8_t BuilderEntry[] = {0x4c, 0x89, 0x44, 0x24, 0x18, 0x53, 0x55, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x48, 0x83, 0xec, 0x78};
constexpr uint64_t Consumer = 0x543e90;
// push rbp / rbx / rdi / r12 / r14 / lea rbp, [rsp-0x37] / sub rsp, 0xf0
constexpr uint8_t ConsumerEntry[] = {0x40, 0x55, 0x53, 0x57, 0x41, 0x54, 0x41, 0x56, 0x48, 0x8d, 0x6c, 0x24, 0xc9,
                                     0x48, 0x81, 0xec, 0xf0, 0x00, 0x00, 0x00};
constexpr int StatMaxLife = 7;
constexpr int StatPlayers = 100;

using BuilderFn = uint8_t* (*)(uint8_t* init, Game* game, void* flags, Unit* monster) noexcept;
using ConsumerFn = void (*)(Game* game, Unit* monster, uint8_t* init) noexcept;

BuilderFn g_builder = nullptr;
ConsumerFn g_consumer = nullptr;
bool g_trace = false;  // "hptrace" in 09-rules-off.txt: log every init struct and the life it gives (the game check turns it on)
volatile LONG g_inits = 0;

auto Hooked(uint8_t* init, Game* game, void* flags, Unit* monster) noexcept -> uint8_t* {
	uint8_t* result = g_builder(init, game, flags, monster);
	if (result == nullptr) {
		return result;
	}
	const int32_t players = At<int32_t>(result, monster_hp::InitPlayers);
	const int32_t was = At<int32_t>(result, monster_hp::InitHpPercent);
	const int32_t now = monster_hp::BlockPercent(players, was);
	*reinterpret_cast<int32_t*>(result + monster_hp::InitHpPercent) = now;
	if (g_trace) {
		plog::Info("monhp: struct players %d life percent %d -> %d experience percent %d level %d (struct %ld)", players, was, now,
		           At<int32_t>(result, monster_hp::InitExpPercent), At<uint8_t>(result, monster_hp::InitLevel),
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
	plog::Info("monhp: life class %u players %d life percent %d stat100 %d max life %d (x256) = %d", At<uint32_t>(monster, 4),
	           At<int32_t>(init, monster_hp::InitPlayers), At<int32_t>(init, monster_hp::InitHpPercent),
	           d2r::api.unitStat(monster, StatPlayers, 0), life, life >> 8);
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
	if (!context->InstallInlineHook(Builder, BuilderEntry, sizeof(BuilderEntry), Hooked, &g_builder)) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx", static_cast<unsigned long long>(Builder));
		return;
	}
	if (g_trace && !context->InstallInlineHook(Consumer, ConsumerEntry, sizeof(ConsumerEntry), HookedConsumer, &g_consumer)) {
		g_trace = false;  // the builder hook is in; only the life read-back is missing
		plog::Warn("monhp: consumer bytes differ at 0x%llx, life read-back off", static_cast<unsigned long long>(Consumer));
	}
	std::snprintf(report, size,
	              "on: 1.09d life percent by player count (0x%llx, 2 players +100%%, 8 +525%%)%s",
	              static_cast<unsigned long long>(Builder), g_trace ? ", tracing inits" : "");
}
