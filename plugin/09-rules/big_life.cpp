// biglife: a monster has all of the life its monstats row gives it, as in 1.09d.
//
// 1.09d keeps monstats MinHP and MaxHP as 32-bit numbers (record +0x174 and +0x180, D2Game 0x6fc59710). D2R's record has 16 bits for each
// (+0x102 and +0x108), and its stat builder 0x3a26c0 reads them signed (0x3a2838, 0x3a2846). Hell's Duriel (48250) had -17286 life and
// died to the first hit, Baal (69431) had 3895. The hook reads the builder's two numbers as unsigned, which is right up to 65535, and adds
// the lost 65536 for the five rows above that. Every caller, on the server and the client, comes through it.
//
// monlevel makes the builder return the row's own numbers (noRatio), so a value is never negative by itself.
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace big_life {

constexpr uint32_t LifeMask = 1;  // out[0] = MinHP, out[1] = MaxHP

// monstats rows with 65536 to 131071 life in Hell: Diablo, Izual, Navi, Baal in the throne room, Baal. merge/test_merge_109d.py keeps
// this list equal to the merged table. The game does not count the table's "Expansion" line.
extern const int32_t Above65535[5];
const int32_t Above65535[5] = {243, 256, 266, 543, 544};

auto Life(int32_t read, int32_t monster, int32_t difficulty) noexcept -> int32_t {
	if (read < INT16_MIN || read > INT16_MAX) {
		return read;  // not a bare 16-bit number
	}
	int32_t life = static_cast<uint16_t>(read);
	if (difficulty >= 2) {
		for (const int32_t row : Above65535) {
			life += row == monster ? 0x10000 : 0;
		}
	}
	return life;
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
                             int32_t* out, int32_t multiplier) noexcept;
StatsFn g_original = nullptr;

auto Stats(uint8_t dataFlag, int32_t monster, int32_t ratioRow, int32_t difficulty, int32_t areaLevel, uint32_t mask, int32_t* out,
           int32_t multiplier) noexcept -> uint64_t {
	const uint64_t result = g_original(dataFlag, monster, ratioRow, difficulty, areaLevel, mask, out, multiplier);
	if ((mask & big_life::LifeMask) != 0 && out != nullptr) {
		out[0] = big_life::Life(out[0], monster, difficulty);
		out[1] = big_life::Life(out[1], monster, difficulty);
	}
	return result;
}

}  // namespace

void InstallBigLife(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const bool on = context->InstallInlineHook(g_stats.rva, Entry, sizeof(Entry), Stats, &g_original);
	std::snprintf(report, size, on ? "on: monsters have their life above 32767, as 1.09d (0x%llx)" : "FAILED: bytes differ at 0x%llx, life above 32767 is cut off",
	              static_cast<unsigned long long>(g_stats.rva));
}
