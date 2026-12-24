// chargeup: Fists of Fire (259), Claws of Thunder (269) and Blades of Ice (274) hit twice per use with any weapons, as
// in 1.09d (#243).
//
// D2R 0x570650 (srvdofunc 35, only these three skills; rcx game, rdx unit, r8d skill, r9d level) does one attack per
// call. It counts calls in the current skill's +0x24 (the start function 0x571f10 zeroes it for each use) and sets unit
// flag 0x40 (+0x124) from it: two claws `calls & 1` (clear on the first call), anything else set. Two claws then get a
// second call from their sequence's second action frame. Other weapons play a one-frame attack, so leaving the flag clear
// would add no call: the wrapper calls D2R's function a second time itself, on a use's first call, when D2R set the flag.
// Two claws leave it clear there, so they stay at D2R's two calls. 1.09d lands the second hit at the end of the attack;
// here both land on the action frame.
//
// Test words in 09-rules-off.txt: "cutrace" logs each call of 0x570650 and each hit (the hit reaction 0x44a9b0) of a unit
// using one of the three skills; "cubase" makes no second call (D2R's behaviour, the game check's control).
#include <D2RLPlugin/api.h>

#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace charge_up {

auto Ours(int32_t skill) noexcept -> bool {
	return skill == 259 || skill == 269 || skill == 274;
}

// The current skill's call counter before D2R's function runs: [[unit+0x100]+0x18]+0x24, -1 when there is none
auto Calls(const uint8_t* unit) noexcept -> int32_t {
	const uint8_t* list = nullptr;
	const uint8_t* skill = nullptr;
	if (unit == nullptr) {
		return -1;
	}
	std::memcpy(&list, unit + 0x100, sizeof(list));
	if (list == nullptr) {
		return -1;
	}
	std::memcpy(&skill, list + 0x18, sizeof(skill));
	if (skill == nullptr) {
		return -1;
	}
	int32_t calls = 0;
	std::memcpy(&calls, skill + 0x24, sizeof(calls));
	return calls;
}

// A second call is due: one of the three skills, the use's first call, and D2R marked the use done (not two claws)
auto Again(int32_t skill, int32_t callsBefore, uint32_t flagsAfter) noexcept -> bool {
	return Ours(skill) && callsBefore == 0 && (flagsAfter & 0x40) != 0;
}

}  // namespace charge_up

namespace {

sigscan::Entry g_srvDo {"ChargeUpSrvDo", "chargeup", sigscan::Kind::Code, 0, 0,
                        "48 89 5c 24 20 41 54 41 56 41 57 48 83 ec 20 4c 8b e1 45 8b f1 48 8b ca 45 8b f8 48 8b da "
                        "e8 ?? ?? ?? ?? 48 8b d0"};
sigscan::Entry g_hitReaction {"ChargeUpHitReaction", "chargeup", sigscan::Kind::Code, 0, 0,
                              "40 53 55 57 41 56 48 81 ec 88 00 00 00 49 8b d9 49 8b f8 4c 8b f2 48 8b e9 "
                              "e8 ?? ?? ?? ?? 85 c0 75 0c f7 03 00 10 00 00"};
sigscan::Entry* const g_ownEntries[] = {&g_srvDo, &g_hitReaction};
constexpr sigscan::CacheRow Cache93847[] = {{&g_srvDo, 0x570650}, {&g_hitReaction, 0x44a9b0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 2}};
sigscan::Entry* const g_uses[] = {&g_srvDo, &g_hitReaction};
const own_sigs::Register g_register {"chargeup", g_uses, g_ownEntries, Caches};

// Whole instructions, none position dependent: mov [rsp+0x20],rbx / push r12 / push r14 / push r15 / sub rsp,0x20
constexpr uint8_t SrvDoEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x20};
// push rbx / push rbp / push rdi / push r14 / sub rsp,0x88
constexpr uint8_t HitEntry[] = {0x40, 0x53, 0x55, 0x57, 0x41, 0x56, 0x48, 0x81, 0xec, 0x88, 0x00, 0x00, 0x00};
constexpr int UnitFlags = 0x124;

using SrvDoFn = int32_t (*)(void* game, uint8_t* unit, int32_t skill, int32_t level) noexcept;
using HitFn = uint64_t (*)(void* game, uint8_t* attacker, uint8_t* defender, uint8_t* damage) noexcept;
SrvDoFn g_srvDoOriginal = nullptr;
HitFn g_hitOriginal = nullptr;
const uint8_t* g_attacker = nullptr;  // trace only: the last unit that used one of the three skills
bool g_trace = false;
bool g_base = false;

auto Flags(const uint8_t* unit) noexcept -> uint32_t {
	uint32_t flags = 0;
	std::memcpy(&flags, unit + UnitFlags, sizeof(flags));
	return flags;
}

auto Hooked(void* game, uint8_t* unit, int32_t skill, int32_t level) noexcept -> int32_t {
	if (!charge_up::Ours(skill) || unit == nullptr) {
		return g_srvDoOriginal(game, unit, skill, level);
	}
	const int32_t calls = charge_up::Calls(unit);
	if (g_trace) {
		g_attacker = unit;
		plog::Info("chargeup: call unit=%p skill=%d calls=%d", static_cast<void*>(unit), skill, calls);
	}
	const int32_t result = g_srvDoOriginal(game, unit, skill, level);
	if (result == 0 || g_base || !charge_up::Again(skill, calls, Flags(unit))) {
		return result;
	}
	if (g_trace) {
		plog::Info("chargeup: call unit=%p skill=%d calls=%d second", static_cast<void*>(unit), skill, charge_up::Calls(unit));
	}
	return g_srvDoOriginal(game, unit, skill, level);
}

auto HitTrace(void* game, uint8_t* attacker, uint8_t* defender, uint8_t* damage) noexcept -> uint64_t {
	if (attacker != nullptr && attacker == g_attacker && damage != nullptr) {
		uint16_t flags = 0;  // hit flags, a word at damage+4; the trace's arguments are (game, attacker, defender, damage)
		std::memcpy(&flags, damage + 4, sizeof(flags));
		plog::Info("chargeup: hit unit=%p target=%p flags=0x%x", static_cast<void*>(attacker), static_cast<void*>(defender), flags);
	}
	return g_hitOriginal(game, attacker, defender, damage);
}

}  // namespace

void InstallChargeUp(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("cutrace");
	g_base = off_switch::Off("cubase");
	const uint64_t rva = g_srvDo.rva;  // the part runs only when its `uses` all resolved
	if (!context->InstallInlineHook(rva, SrvDoEntry, sizeof(SrvDoEntry), Hooked, &g_srvDoOriginal)) {
		g_srvDoOriginal = nullptr;
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, the three charge-ups hit once without two claws",
		              static_cast<unsigned long long>(rva));
		return;
	}
	const bool hits = g_trace && context->InstallInlineHook(g_hitReaction.rva, HitEntry, sizeof(HitEntry), HitTrace, &g_hitOriginal);
	std::snprintf(report, size, "%s (0x%llx)%s%s", g_base ? "baseline: no second call" : "on: Fists of Fire, Claws of Thunder and Blades of Ice hit twice",
	              static_cast<unsigned long long>(rva), g_trace ? ", tracing" : "", g_trace && !hits ? " without hits" : "");
}
