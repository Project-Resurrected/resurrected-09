// biglife: a monster has all of the life and gives all of the experience of its monstats row, as in 1.09d.
//
// 1.09d keeps monstats MinHP, MaxHP and Exp as 32-bit numbers (record +0x174, +0x180, +0x1b8, D2Game 0x6fc59710). D2R's record has 16 bits
// for each (+0x102, +0x108, +0x126), and its stat builder 0x3a26c0 reads them signed. Hell's Duriel (48250) had -17286 life and died to
// the first hit; he gave -3284 experience for 389932, and a kill below 1 gives 1 (0x44ece0). The hook reads the builder's numbers as
// unsigned, which is right up to 65535, and adds the lost multiples of 65536 for the rows above that. Every caller, on the server and the
// client, comes through it.
//
// monlevel makes the builder return the row's own numbers (noRatio), so a value is never negative by itself.
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace big_life {

constexpr uint32_t LifeMask = 1;  // out[0] = MinHP, out[1] = MaxHP
constexpr uint32_t ExpMask = 4;   // out[4] = Exp

struct Row {
	int32_t monster;
	uint8_t life;    // in Hell, / 65536
	uint8_t exp[3];  // Normal, Nightmare, Hell, / 65536
};

// Every monstats row with a life or an experience above 65535. merge/test_merge_109d.py keeps this list equal to the merged table. The game
// does not count the table's "Expansion" line.
extern const Row Rows[13];
const Row Rows[13] = {
	{156, 0, {0, 0, 1}},   // Andariel
	{211, 0, {0, 0, 5}},   // Duriel
	{242, 0, {0, 1, 8}},   // Mephisto
	{243, 1, {0, 3, 8}},   // Diablo
	{256, 1, {0, 2, 13}},  // Izual
	{266, 1, {0, 0, 0}},   // Navi
	{401, 0, {0, 0, 2}},   // Mephisto's spirit
	{409, 0, {0, 0, 1}},   // Hephasto
	{543, 1, {4, 3, 8}},   // Baal in the throne room
	{544, 1, {4, 4, 11}},  // Baal
	{571, 0, {0, 0, 1}},   // Baal's minions
	{572, 0, {0, 0, 1}},   //
	{573, 0, {0, 0, 1}},   //
};

// The table's number from the 16 bits read and what lies above them
auto Whole(int32_t read, int32_t above) noexcept -> int32_t {
	if (read < INT16_MIN || read > INT16_MAX) {
		return read;  // not a bare 16-bit number
	}
	return static_cast<uint16_t>(read) + (above << 16);
}

void Restore(int32_t* out, uint32_t mask, int32_t monster, int32_t difficulty) noexcept {
	const int32_t d = difficulty < 0 ? 0 : difficulty > 2 ? 2 : difficulty;  // as the builder does
	Row row {};
	for (const Row& r : Rows) {
		row = r.monster == monster ? r : row;
	}
	if ((mask & LifeMask) != 0) {
		out[0] = Whole(out[0], d == 2 ? row.life : 0);
		out[1] = Whole(out[1], d == 2 ? row.life : 0);
	}
	if ((mask & ExpMask) != 0) {
		out[4] = Whole(out[4], row.exp[d]);
	}
}

}  // namespace big_life

namespace {

sigscan::Entry g_stats {"MonsterStats", "biglife", sigscan::Kind::Code, 0, 0,
                        "48 89 5c 24 18 55 56 57 41 54 41 56 48 83 ec 40 4c 63 b4 24 a8 00 00 00"};
sigscan::Entry* const g_own[] = {&g_stats};
constexpr sigscan::CacheRow Cache93847[] = {{&g_stats, 0x3a26c0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 1}};
const own_sigs::Register g_register {"biglife", g_own, g_own, Caches};

// mov [rsp+0x18],rbx / push rbp / push rsi / push rdi / push r12 / push r14 / sub rsp,0x40
constexpr uint8_t Entry[] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x48, 0x83, 0xec, 0x40};

using StatsFn = uint64_t (*)(uint8_t dataFlag, int32_t monster, int32_t ratioRow, int32_t difficulty, int32_t areaLevel, uint32_t mask,
                             int32_t* out, int32_t expBonus) noexcept;
StatsFn g_original = nullptr;

// `expBonus` is a percent the builder adds to the experience in 16 bits, so it is added here instead
auto Stats(uint8_t dataFlag, int32_t monster, int32_t ratioRow, int32_t difficulty, int32_t areaLevel, uint32_t mask, int32_t* out,
           int32_t expBonus) noexcept -> uint64_t {
	const uint64_t result = g_original(dataFlag, monster, ratioRow, difficulty, areaLevel, mask, out, 0);
	if (result != 0 && out != nullptr) {
		big_life::Restore(out, mask, monster, difficulty);
		if ((mask & big_life::ExpMask) != 0) {
			out[4] += static_cast<int32_t>(static_cast<int64_t>(out[4]) * expBonus / 100);
		}
	}
	return result;
}

}  // namespace

void InstallBigLife(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const bool on = context->InstallInlineHook(g_stats.rva, Entry, sizeof(Entry), Stats, &g_original);
	std::snprintf(report, size, on ? "on: monsters have their life and experience above 32767, as 1.09d (0x%llx)" : "FAILED: bytes differ at 0x%llx, life and experience above 32767 are cut off",
	              static_cast<unsigned long long>(g_stats.rva));
}
