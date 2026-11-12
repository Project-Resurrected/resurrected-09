// hit_click_trace: the trace for research step 5 of the hit recovery rule (#225, follow-up to #38). Idle unless the word
// `hitclicktrace` is in 09-rules-off.txt. It changes nothing in play except with `hitalive` (below). Research:
// docs/research/hit-recovery-38.md, "Runtime test".
//
// Two hooks, both on players only:
//  - the start wrapper 0x42bfb0 (the same function #37's `wraptrace` hooks; do not use both words in one run: the second
//    install fails its byte check and reports FAILED). One line per request: the game frame, the current mode before, the
//    requested mode, the flag, the mode-end frame pending in D2R's timer list (0 for none), the return value (0 accepted,
//    1 refused, 4 buffered) and the mode after. An accepted start of a mode is a line with ret 0 and a new mode after.
//  - the player's regen event 0x42e600, which D2R runs every frame for every player: one line whenever the unit's mode
//    differs from the last frame's, with the game frame and the mode-end frame pending. The line "4 -> 1" is the frame a
//    player leaves get-hit; the event runs in the frame's event step, so the frame it logs can differ by one from the frame
//    of a mode start made in the same step.
//
// `hitalive` (test only, with `hitclicktrace`): the regen event tops the player's life up to its maximum whenever it is below
// half. The game checks used `cheat stat hitpoints` from the driver every 0.3 s and the character still died (pr38b A, B).
// This runs every frame on the game thread. It does not change what starts a get-hit (damage against maxhp / 16).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

constexpr uint64_t StartWrapper = 0x42bfb0;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi
constexpr uint8_t StartWrapperEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
constexpr uint64_t RegenEvent = 0x42e600;
// mov [rsp+0x20],rbx / push rbp / sub rsp,0x40 / mov eax,r9d / mov dword [rsp+0x30],0
constexpr uint8_t RegenEventEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x48, 0x83, 0xec, 0x40, 0x41,
                                       0x8b, 0xc1, 0xc7, 0x44, 0x24, 0x30, 0x00, 0x00, 0x00, 0x00};
constexpr int32_t StatLife = 6;
constexpr int32_t StatMaxLife = 7;

using WrapperFn = int32_t (*)(void* game, uint8_t* unit, int32_t requested, void* skill, int32_t forced) noexcept;
using RegenFn = uint64_t (*)(void* game, uint8_t* unit, uint64_t a, uint64_t b) noexcept;
using EventFrameFn = int32_t (*)(void* game, uint8_t* unit, int64_t type, int64_t zero) noexcept;
using StatFn = int32_t (*)(const void* unit, int32_t stat, int32_t layer) noexcept;
using SetStatFn = void (*)(void* unit, int32_t stat, int32_t value, int32_t layer) noexcept;

WrapperFn g_wrapper = nullptr;
RegenFn g_regen = nullptr;
bool g_alive = false;
constexpr int Units = 8;
const uint8_t* g_seenUnit[Units] = {};
int32_t g_seenMode[Units] = {};

// The mode this unit had at the last frame (-1 for a unit not seen yet), and the slot to store the new one in.
auto Seen(const uint8_t* unit) noexcept -> int {
	for (int i = 0; i < Units; ++i) {
		if (g_seenUnit[i] == unit) {
			return i;
		}
	}
	for (int i = 0; i < Units; ++i) {
		if (g_seenUnit[i] == nullptr) {
			g_seenUnit[i] = unit;
			g_seenMode[i] = -1;
			return i;
		}
	}
	return -1;
}

auto Tag(const uint8_t* unit) noexcept -> unsigned {
	return static_cast<unsigned>(reinterpret_cast<uintptr_t>(unit) & 0xffffff);
}

auto IsPlayer(const uint8_t* unit) noexcept -> bool {
	return unit != nullptr && d2r::At<int32_t>(unit, d2r::rva::UnitType) == 0;
}

auto ModeEnd(void* game, uint8_t* unit) noexcept -> int32_t {
	return d2r::Engine<EventFrameFn>(d2r::rva::UnitEventFrame)(game, unit, 1, 0);
}

auto Wrapper(void* game, uint8_t* unit, int32_t requested, void* skill, int32_t forced) noexcept -> int32_t {
	if (game == nullptr || !IsPlayer(unit)) {
		return g_wrapper(game, unit, requested, skill, forced);
	}
	const int32_t before = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
	const int32_t end = ModeEnd(game, unit);
	const int32_t frame = d2r::At<int32_t>(game, d2r::rva::GameFrame);
	const int32_t ret = g_wrapper(game, unit, requested, skill, forced);
	plog::Info("hitclick: req unit %x frame %d before %d requested 0x%x forced %d end %d ret %d after %d", Tag(unit), frame, before, requested, forced,
	           end, ret, d2r::At<int32_t>(unit, d2r::rva::UnitMode));
	return ret;
}

auto Regen(void* game, uint8_t* unit, uint64_t a, uint64_t b) noexcept -> uint64_t {
	if (game != nullptr && IsPlayer(unit)) {
		if (g_alive) {
			const int32_t life = d2r::Engine<StatFn>(d2r::rva::UnitStat)(unit, StatLife, 0);
			const int32_t max = d2r::Engine<StatFn>(d2r::rva::UnitStat)(unit, StatMaxLife, 0);
			const int32_t now = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
			if (max > 0 && life < max / 2 && now != 0 && now != 17) {
				d2r::Engine<SetStatFn>(d2r::rva::SetUnitStat)(unit, StatLife, max, 0);
			}
		}
		const int32_t mode = d2r::At<int32_t>(unit, d2r::rva::UnitMode);
		const int slot = Seen(unit);
		if (slot >= 0 && mode != g_seenMode[slot]) {
			plog::Info("hitclick: mode unit %x frame %d from %d to %d end %d", Tag(unit), d2r::At<int32_t>(game, d2r::rva::GameFrame),
			           g_seenMode[slot], mode, ModeEnd(game, unit));
			g_seenMode[slot] = mode;
		}
	}
	return g_regen(game, unit, a, b);
}

}  // namespace

void InstallHitClickTrace(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	if (!off_switch::Off("hitclicktrace")) {
		std::snprintf(report, size, "idle: the word hitclicktrace in the off-file turns the get-hit click trace on (#225)");
		return;
	}
	g_alive = off_switch::Off("hitalive");
	const bool wrapper = context->InstallInlineHook(StartWrapper, StartWrapperEntry, sizeof(StartWrapperEntry), Wrapper, &g_wrapper);
	const bool regen = context->InstallInlineHook(RegenEvent, RegenEventEntry, sizeof(RegenEventEntry), Regen, &g_regen);
	std::snprintf(report, size, "%s: start wrapper 0x%llx %s, regen event 0x%llx %s%s", wrapper && regen ? "on" : "FAILED",
	              static_cast<unsigned long long>(StartWrapper), wrapper ? "traced" : "bytes differ",
	              static_cast<unsigned long long>(RegenEvent), regen ? "traced" : "bytes differ",
	              g_alive ? ", life kept above half (hitalive)" : "");
}
