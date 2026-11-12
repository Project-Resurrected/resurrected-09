// knockback_gate: a player in knockback (mode 0x13) takes a new reaction, as in 1.09d (#37, D10).
//
// 1.09d D2Game 0x6fc74c90 (the request gate): a current mode above 0x12 (0x13 included) allows every request.
//
// D2R refuses at two places:
//  1. The reaction function 0x44a9b0 builds `bVar3 = !FUN_14034ce40(victim) && buffer + stat 0xb7 <= tick` (call at 0x44adf6,
//     returning to 0x44adfb). 0x34ce40 is true for modes 4, 9, 0x13 and a passive 0xd, so a player in knockback takes no
//     get-hit, block, dodge or knockback from a new hit. The hook below answers 0 for mode 0x13 when it was called from
//     0x44adf6, and passes everything else through; 0x34ce40 has seven other callers (the two start wrappers among them,
//     where it feeds stat 0xb7) that are left alone.
//  2. The start wrappers 0x42bfb0 and 0x42ced0 send a current mode of 0x13 to the hit-recovery gate 0x42d700, which refuses
//     most requests. Slot 0x13 of each wrapper's jump table (an rva, 4 bytes) is moved to the wrapper's own "allowed" label:
//     0x42bfb0's slot at 0x42c108 from 0x42c085 (the call into 0x42d700) to 0x42c06a (return 0), and 0x42ced0's slot at 0x42d010
//     from 0x42cf4d (the call into 0x42d700) to 0x42cf5c (the code after the gate).
//
// This is the D10 handling at #38's 0x42d700 entry: 0x42d700 itself is not hooked and not edited. It is simply never reached
// with a current mode of 0x13, because the two jump-table slots that sent it there now skip it. #38 can hook 0x42d700 as it
// likes (its current modes 4 and 9 are other slots), and, if it ever needs 0x13 back at that gate, restore these two slots.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <intrin.h>

namespace knockback_gate {

constexpr int32_t ModeKnockback = 0x13;
constexpr uint64_t ReactionCall = 0x44adf6;     // call 0x34ce40 in the reaction function
constexpr uint64_t ReactionReturn = 0x44adfb;   // the instruction after it

// The answer for a call of 0x34ce40: original is what D2R's function returned.
auto Answer(bool original, int32_t mode, bool fromReaction) noexcept -> bool {
	return (fromReaction && mode == ModeKnockback) ? false : original;
}

struct Slot {
	uint64_t rva;
	uint8_t expected[4];
	uint8_t patched[4];
};

extern const Slot Slots[];  // external linkage: the unit test reads the table
const Slot Slots[] = {
	{0x42c108, {0x85, 0xc0, 0x42, 0x00}, {0x6a, 0xc0, 0x42, 0x00}},  // 0x42bfb0: 0x42c085 -> 0x42c06a
	{0x42d010, {0x4d, 0xcf, 0x42, 0x00}, {0x5c, 0xcf, 0x42, 0x00}},  // 0x42ced0: 0x42cf4d -> 0x42cf5c
};

}  // namespace knockback_gate

namespace {

constexpr uint64_t StateCheck = 0x34ce40;
// push rbx / sub rsp,0x20 / mov rbx,rcx / test rcx,rcx
constexpr uint8_t StateCheckEntry[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0x48, 0x85, 0xc9};

using StateCheckFn = bool (*)(const uint8_t* unit) noexcept;
StateCheckFn g_original = nullptr;
bool g_trace = false;  // "kbtrace" in 09-rules-off.txt: log every call from the reaction function, and every call for a unit in mode 0x13

auto Hooked(const uint8_t* unit) noexcept -> bool {
	const uintptr_t from = reinterpret_cast<uintptr_t>(_ReturnAddress());
	const bool original = g_original(unit);
	if (unit == nullptr) {
		return original;
	}
	const bool fromReaction = from == d2r::imageBase + knockback_gate::ReactionReturn;
	const int32_t mode = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
	const bool answer = knockback_gate::Answer(original, mode, fromReaction);
	if (g_trace && (fromReaction || mode == knockback_gate::ModeKnockback)) {
		plog::Info("knockback: caller +0x%llx mode 0x%x D2R %d -> %d", static_cast<unsigned long long>(from - d2r::imageBase), mode,
		           original, answer);
	}
	return answer;
}

auto PatchSlots(const D2RL::PluginContext* context, int* bad) noexcept -> bool {
	using knockback_gate::Slots;
	int done = 0;
	for (; done < 2; ++done) {
		if (!context->PatchBytes(Slots[done].rva, Slots[done].expected, 4, Slots[done].patched, 4)) {
			break;
		}
	}
	if (done == 2) {
		return true;
	}
	*bad = done;
	for (int i = 0; i < done; ++i) {
		(void)context->PatchBytes(Slots[i].rva, Slots[i].patched, 4, Slots[i].expected, 4);
	}
	return false;
}

}  // namespace

void InstallKnockbackGate(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("kbtrace");
	int bad = 0;
	if (!PatchSlots(context, &bad)) {
		std::snprintf(report, size, "FAILED: bytes differ at jump-table slot %d of 2 (0x%llx), nothing changed", bad + 1,
		              static_cast<unsigned long long>(knockback_gate::Slots[bad].rva));
		return;
	}
	if (!context->InstallInlineHook(StateCheck, StateCheckEntry, sizeof(StateCheckEntry), Hooked, &g_original)) {
		for (const auto& s : knockback_gate::Slots) {
			(void)context->PatchBytes(s.rva, s.patched, 4, s.expected, 4);
		}
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, nothing changed", static_cast<unsigned long long>(StateCheck));
		return;
	}
	std::snprintf(report, size,
	              "on: a player in knockback takes a new reaction (0x34ce40 from 0x44adf6, slots 0x42c108 and 0x42d010; 0x42d700 untouched)%s",
	              g_trace ? ", tracing calls" : "");
}
