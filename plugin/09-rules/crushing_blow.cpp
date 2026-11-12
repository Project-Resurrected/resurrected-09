// crushing_blow: crushing blow's divisors as 1.09d has them (#28).
//
// 1.09d D2Game 0x6fce44f0 (the hit event of item stat 136, from the table at 0x6fd1e038): rand(100) < the chance; the
// target loses current life / divisor; the divisor is 4, 10 when the target is a player, a hireling (D2Common 11067) or
// a boss (D2Game 0x6fc617d0 / 0x6fc61810 on the monster's combat record), doubled for a ranged hit; then less the
// target's damage resist percent. The kill flag is set when the life reaches 0. No player-count term.
//
// D2R 3.3 (build 93847): D2R's body at 0x581bd0 is only a "jmp [0x3e2a448]" in this install, D2RCore owns the real
// code. Its sink is D2RCore.dll 0x3cec90 (the D2RCore event dispatcher calls it for every item hit, D2R's own event
// 16 at 0x583150 and the API wrapper call it too); the stock D2R body it copies sits behind the jump at 0x581bda.
// Rolled the same way (rand(100) < chance, the attacker's seed), same resist step, same kill flag, but:
//  - a boss is doubled, not set to 10: the divisor is the params' 4, doubled for a boss (D2R 0x3aeff0(0, monster) or
//    0x38e870(monster, 2)) to 8, the 1.13c rule. (A pet, D2R 0x3af240, gets the params' 10 first: as 1.09d.)
//  - a monster divisor grows with the players in the game: + divisor * 50 * (players - 1) / 100 (0 for one player, 8+
//    players one step less) before the ranged doubling. 1.09d has no such term.
//  - the blow plays overlay 0x93 (cosmetic).
//
// The hook hands D2RCore's sink params whose base is 5 for a boss monster, which its own doubling makes 10. Everything
// else (the roll, the resist, the life write, the kill flag, the damage event) stays D2RCore's. Not fixed: the player
// count term (the sink reads the count itself; only the base is ours), listed in docs/deviations.md.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace crushing_blow {

// The params D2R's event 16 and D2RCore's dispatcher hand the sink (r9): {damage struct*, base, player, pet, missile}.
struct Params {
	void* damage;       // +0x00 the hit's damage struct (the sink sets the kill flag in it)
	int32_t base;       // +0x08 4
	int32_t player;     // +0x0c 10: the divisor for a player target
	int32_t pet;        // +0x10 10: the divisor for a pet or hireling
	uint8_t missile;    // +0x14 the sink shifts the divisor left by it
};
static_assert(offsetof(Params, base) == 0x8 && offsetof(Params, pet) == 0x10 && offsetof(Params, missile) == 0x14);

// The base to hand the sink so that its own doubling for a boss gives the divisor 1.09d uses for a boss (the same 10 as
// for a hireling). Any other target keeps the base unchanged.
auto BossBase(int targetType, bool pet, bool boss, int32_t base, int32_t bossDivisor) noexcept -> int32_t {
	if (targetType != 1 || pet || !boss || bossDivisor < 2 || bossDivisor % 2 != 0) {
		return base;
	}
	return bossDivisor / 2;
}

}  // namespace crushing_blow

namespace {

using crushing_blow::Params;
using d2r::At;
using d2r::Unit;

// D2RCore.dll (its PE TimeDateStamp follows the game build: 93847 + D2RLoader 1.3.1 is 0x6ab37824)
constexpr uint32_t CoreStamp = 0x6ab37824;
constexpr uint64_t SinkRva = 0x3cec90;
// push r15 / r14 / r13 / r12 / rsi / rdi / rbp / rbx, sub rsp,0x68, mov r14,r9, mov rsi,r8
constexpr uint8_t SinkEntry[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x68,
                                 0x4d, 0x89, 0xce, 0x4c, 0x89, 0xc6};
constexpr size_t StolenBytes = 16;  // whole instructions, none position dependent
// D2R main module: the predicates the sink calls (entry bytes in the comments at the call, checked by the image stamp)
constexpr uint64_t MonsterFlag = 0x3aeff0;  // (statsRecord or 0, monster) -> monstats flag & mask
constexpr uint64_t MonsterType = 0x38e870;  // (monster, mask) -> monster data flags & mask
constexpr uint64_t IsPet = 0x3af240;        // (monster) -> non-zero for a pet or hireling
constexpr int StatLife = 6;
constexpr int StatDamageResist = 36;
constexpr int StatPlayerCount = 100;

using SinkFn = int32_t (*)(void* gameRef, Unit* attacker, Unit* target, Params* params) noexcept;
using MonsterFlagFn = uint64_t (*)(const void* record, Unit* monster) noexcept;
using MonsterTypeFn = uint64_t (*)(Unit* monster, uint16_t mask) noexcept;
using IsPetFn = int32_t (*)(Unit* monster) noexcept;

SinkFn g_original = nullptr;
bool g_trace = false;  // "cbtrace" in 09-rules-off.txt: log every blow (the game check turns it on)
std::atomic<uint32_t> g_calls {0};

auto IsBoss(Unit* monster) noexcept -> bool {
	return static_cast<int32_t>(d2r::Engine<MonsterFlagFn>(MonsterFlag)(nullptr, monster)) != 0 ||
	       (d2r::Engine<MonsterTypeFn>(MonsterType)(monster, 2) & 0xff) != 0;
}

auto Hooked(void* gameRef, Unit* attacker, Unit* target, Params* params) noexcept -> int32_t {
	if (g_original == nullptr) {
		return 0;
	}
	if (target == nullptr || params == nullptr) {
		return g_original(gameRef, attacker, target, params);
	}
	const int targetType = At<int32_t>(target, d2r::rva::UnitType);
	const bool pet = targetType == 1 && d2r::Engine<IsPetFn>(IsPet)(target) != 0;
	const bool boss = targetType == 1 && !pet && IsBoss(target);
	Params own = *params;
	own.base = crushing_blow::BossBase(targetType, pet, boss, params->base, params->pet);
	const int32_t lifeBefore = g_trace ? d2r::api.unitStat(target, StatLife, 0) : 0;
	const int32_t result = g_original(gameRef, attacker, target, &own);
	if (g_trace) {
		const uint32_t n = ++g_calls;
		plog::Info("crushblow: target %d pet %d boss %d base %d -> %d player %d pet divisor %d missile %d players %d "
		           "resist %d life %d -> %d result %d (blow %u)",
		           targetType, pet, boss, params->base, own.base, params->player, params->pet, params->missile,
		           d2r::api.unitStat(target, StatPlayerCount, 0), d2r::api.unitStat(target, StatDamageResist, 0),
		           lifeBefore, d2r::api.unitStat(target, StatLife, 0), result, n);
	}
	return result;
}

// Hooks the sink in D2RCore.dll by hand (the plugin API hooks the game image only): the first StolenBytes bytes are
// copied to a trampoline that jumps back behind them, and the entry becomes an absolute jump to Hooked. Fails closed.
auto PatchSink(char* detail, size_t size) noexcept -> bool {
	HMODULE core = GetModuleHandleW(L"D2RCore.dll");
	if (core == nullptr) {
		std::snprintf(detail, size, "D2RCore.dll is not loaded");
		return false;
	}
	auto* base = reinterpret_cast<uint8_t*>(core);
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
	const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || nt->Signature != IMAGE_NT_SIGNATURE ||
	    nt->FileHeader.TimeDateStamp != CoreStamp) {
		std::snprintf(detail, size, "D2RCore.dll is not the build this was made for (stamp 0x%08x)",
		              nt->Signature == IMAGE_NT_SIGNATURE ? static_cast<unsigned>(nt->FileHeader.TimeDateStamp) : 0u);
		return false;
	}
	uint8_t* entry = base + SinkRva;
	if (std::memcmp(entry, SinkEntry, sizeof(SinkEntry)) != 0) {
		std::snprintf(detail, size, "bytes differ at D2RCore+0x%llx", static_cast<unsigned long long>(SinkRva));
		return false;
	}
	// jmp [rip+0] / the 8-byte target
	auto jump = [](uint8_t* at, const void* target) {
		const uint8_t op[6] = {0xff, 0x25, 0, 0, 0, 0};
		std::memcpy(at, op, sizeof(op));
		std::memcpy(at + 6, &target, sizeof(target));
	};
	auto* trampoline = static_cast<uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	if (trampoline == nullptr) {
		std::snprintf(detail, size, "no memory for the trampoline");
		return false;
	}
	std::memcpy(trampoline, entry, StolenBytes);
	jump(trampoline + StolenBytes, entry + StolenBytes);
	DWORD old = 0;
	if (!VirtualProtect(entry, StolenBytes, PAGE_EXECUTE_READWRITE, &old)) {
		std::snprintf(detail, size, "VirtualProtect failed (%lu)", GetLastError());
		return false;
	}
	g_original = reinterpret_cast<SinkFn>(trampoline);
	jump(entry, reinterpret_cast<const void*>(&Hooked));
	std::memset(entry + 14, 0x90, StolenBytes - 14);
	DWORD ignored = 0;
	VirtualProtect(entry, StolenBytes, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), entry, StolenBytes);
	return true;
}

}  // namespace

void InstallCrushingBlow(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	g_trace = off_switch::Off("cbtrace");
	char detail[160] = "";
	const bool ok = PatchSink(detail, sizeof(detail));
	std::snprintf(report, size, ok ? "on: 1.09d boss divisor (D2RCore 0x%llx)%s" : "FAILED: %s%s",
	              ok ? static_cast<unsigned long long>(SinkRva) : 0ULL, g_trace ? ", tracing blows" : "");
	if (!ok) {
		std::snprintf(report, size, "FAILED: %s", detail);
	}
}
