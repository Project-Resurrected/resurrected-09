// ai100small: the act I-II basic monster AIs play as in 1.09d (#255). Most of it is data (merge/ai-slot-map.tsv,
// patches/255-drowned-carcass.json); this part holds the branches data cannot reach. Every address was read from D2R build
// 93847 and 1.09d D2Game.dll's decompiles.
//
//  - MaggotLarva (D2R 0x5b1b50, 1.09d 0x94710): D2R forces an idle after an attack through a state word (+0x44 of the AI
//    state, set to 1 at 0x5b1bde) tested at 0x5b1b9b (jnz). 1.09d attacks on every successful roll: the jnz becomes two nops.
//  - Brute (0x5acc20, 1.09d 0x8e9c0): a near Brute whose attack roll failed rerolls against aip3 (its attack chance) and
//    circle-walks. 1.09d tests its own P3 (0 on every Brute), so it idles 15 frames: the jge at 0x5acd22 becomes a jmp.
//  - Arach (0x5b4980, 1.09d 0x911f0): D2R counts its thinks in the AI state (+0x4c) and rolls the flee test only when the count
//    is 0 (once in 21). 1.09d never counts, so the test runs every think: the count is read as 0 (0x5b4c66, mov ecx,[rsi+0x4c]).
//  - Vulture (0x5b8620, 1.09d 0x8ec10): after its near attack (mode 4) 1.09d idles rand(7) + 17 - 2 * difficulty frames;
//    D2R returns at once. The think function is wrapped: when it turns a near vulture to mode 4, the delay is set after it.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace ai_100_small {

struct Patch {
	uint64_t rva;
	uint8_t expected[3];
	uint8_t patched[3];
	uint8_t size;
	const char* what;
};

extern const Patch Patches[];  // external linkage: the unit test reads the table
extern const size_t PatchCount;
const Patch Patches[] = {
	{0x5b1b9b, {0x75, 0x5c, 0}, {0x90, 0x90, 0}, 2, "MaggotLarva"},        // jnz 0x5b1bf9 -> nop nop
	{0x5acd22, {0x7d, 0x16, 0}, {0xeb, 0x16, 0}, 2, "Brute"},              // jge 0x5acd3a -> jmp 0x5acd3a
	{0x5b4c66, {0x8b, 0x4e, 0x4c}, {0x33, 0xc9, 0x90}, 3, "Arach"},        // mov ecx,[rsi+0x4c] -> xor ecx,ecx; nop
};
const size_t PatchCount = sizeof(Patches) / sizeof(Patches[0]);

constexpr int32_t ModeAttack = 4;
extern const uint32_t VultureRollBound;
const uint32_t VultureRollBound = 7;  // 1.09d 0x8f16b: rand(7)

// 1.09d's think delay after a Vulture's near attack: the roll is rand(7).
auto VultureDelay(uint32_t roll, uint32_t difficulty) noexcept -> int32_t {
	return static_cast<int32_t>(roll) + 17 - 2 * static_cast<int32_t>(difficulty);
}

// The think function turned a near unit to the attack mode: that is the one place 1.09d adds the delay.
auto NeedsDelay(int32_t modeBefore, int32_t modeAfter, bool near) noexcept -> bool {
	return near && modeBefore != ModeAttack && modeAfter == ModeAttack;
}

}  // namespace ai_100_small

namespace {

constexpr uint64_t VultureThink = 0x5b8620;
constexpr uint64_t SetThinkDelay = 0x4a6e50;
// mov [rsp+0x20],rbx / push rbp,rsi,rdi,r12,r13,r14,r15 (16 bytes, whole instructions)
constexpr uint8_t VultureEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57};

using ThinkFn = void (*)(d2r::Game* game, d2r::Unit* unit, const uint8_t* ctx) noexcept;
using DelayFn = void (*)(d2r::Game* game, d2r::Unit* unit, int32_t frames) noexcept;
ThinkFn g_original = nullptr;
std::atomic<uint32_t> g_delays{0};
constexpr uint32_t LogMax = 12;

void VultureHooked(d2r::Game* game, d2r::Unit* unit, const uint8_t* ctx) noexcept {
	const int32_t before = unit != nullptr ? d2r::At<int32_t>(unit, d2r::rva::UnitMode) : 0;
	g_original(game, unit, ctx);
	if (unit == nullptr || ctx == nullptr || d2r::api.unitSeed == nullptr) {
		return;
	}
	const int32_t after = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
	if (!ai_100_small::NeedsDelay(before, after, d2r::At<int32_t>(ctx, 0x24) != 0)) {
		return;
	}
	const uint32_t difficulty = d2r::At<uint8_t>(ctx, 0x38);
	const int32_t frames = ai_100_small::VultureDelay(d2r::RandomBelow(d2r::api.unitSeed(unit), ai_100_small::VultureRollBound), difficulty);
	d2r::Engine<DelayFn>(SetThinkDelay)(game, unit, frames);
	if (g_delays.fetch_add(1, std::memory_order_relaxed) < LogMax) {
		plog::Info("ai100small: Vulture attacked, think delay %d frames (difficulty %u)", frames, difficulty);
	}
}

const D2RL::PluginContext* g_context = nullptr;

void Revert(size_t done) noexcept {
	for (size_t i = 0; i < done; ++i) {
		const auto& p = ai_100_small::Patches[i];
		(void)g_context->PatchBytes(p.rva, p.patched, p.size, p.expected, p.size);
	}
}

}  // namespace

void InstallAi100Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_context = context;
	size_t done = 0;
	for (; done < ai_100_small::PatchCount; ++done) {
		const auto& p = ai_100_small::Patches[done];
		if (!context->PatchBytes(p.rva, p.expected, p.size, p.patched, p.size)) {
			Revert(done);
			std::snprintf(report, size, "FAILED: %s bytes differ at 0x%llx, nothing changed", p.what, static_cast<unsigned long long>(p.rva));
			return;
		}
	}
	if (!context->InstallInlineHook(VultureThink, VultureEntry, sizeof(VultureEntry), VultureHooked, &g_original)) {
		Revert(done);
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, nothing changed", static_cast<unsigned long long>(VultureThink));
		return;
	}
	std::snprintf(report, size,
	              "on: MaggotLarva 0x5b1b9b, Brute 0x5acd22, Arach 0x5b4c66 patched; Vulture 0x5b8620 sets 1.09d's think delay after an attack");
}
