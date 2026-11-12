// open_wounds: open wounds as 1.09d has it (#27).
//
// 1.09d D2Game 0x6fce43e0 (the hit event of item stat 135): rand(100) < the attacker's chance; the target gets a timed
// life regen (stat 74) of -(9 * clvl + 40) with state 62 (clvl is the attacker's level, at least 1), 100 frames,
// halved when the target is a player or a monster whose spawn record *(unit+0x70)+8 has field +0xc or +0x10 set (the
// 0x6fc617d0 / 0x6fc61810 test crushing blow uses too: champions, gold uniques, super uniques, promoted monsters, act
// and quest bosses; minions are not in it). No melee or ranged distinction.
//
// D2R 3.3 (build 93847) event 15 is D2R 0x584170 (#21 Finding 7, found by pd2-resurrected): same roll (the attacker's
// seed, rand(100) < chance), same timed stat and state, but
//  - the amount is a five-segment level curve: 40 at level 1, 9 * clvl + 31 up to 15, 18 * clvl - 104 up to 30,
//    27 * clvl - 374 up to 45, 36 * clvl - 779 up to 60, 45 * clvl - 1319 above;
//  - a player target takes it / 8 for a melee hit (event argument 6) and / 4 otherwise, not / 2;
//  - a monster is halved only when 0x38e870(monster, 0xc) holds (champion 4 or gold unique 8), not for a super unique or
//    an act boss.
// In this install that function is dead code: D2RLoader's D2RCore.dll (FileVersion 1.3.1-beta) dispatches the item events
// itself and runs its own copy of the body, D2RCore 0x3ce6c0 (the table slot at D2R 0x238e638 still points at 0x584170, and
// a hook there never fired in game). The copy is the same code: the curve at 0x3ce753..0x3ce7ad, the player divisor at
// 0x3ce7b8 (ecx == 6 ? 8 : 4), the monster test at 0x3ce7ce (0x38e870 with mask 0xc through D2RCore's import slot), then
// "neg ebx" at 0x3ce7ea, the timed stat block and D2RCore's apply at 0x3ce81a..0x3e7650. A hook at the entry would have to
// copy the rip-relative stack cookie load behind its first 8 bytes, and the amount is made inside the body anyway.
//
// So this part overwrites the curve, the player divisor and the monster test (0x3ce753..0x3ce7ea) with one call into
// OpenWoundsAmount(level, target), and everything else stays D2RCore's (the roll, the chance stat, the timed stat block,
// state 62, the apply and its packet). The call goes through an 8-byte pointer slot in the int3 padding behind the
// function (0x3ce878), so no code cave near D2RCore is needed. The duration of the timed stat stays D2R's 200 (1.09d:
// 100; the frame units were not compared), from D2RCore's own parameter block.
//
// Boss is the set crushing blow's follow-up (#117) names: the monstats boss flag (record +0x3c & 0x40, D2R 0x3aeff0), or
// monster type flag 2 / 4 / 8 (Super Unique, Champion, Unique; D2R 0x38e870 returns a bool). Whether the boss flag covers
// exactly 1.09d's act and quest bosses is #117's open item. Pets and hirelings take the full amount, as in 1.09d.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace open_wounds {

// 1.09d's life regen amount (positive: the stat gets its negative): 9 * clvl + 40 for clvl at least 1, halved (rounding
// toward zero) for a player and for a boss monster. targetType is the unit type (0 player, 1 monster).
auto Amount(int32_t level, int targetType, bool boss) noexcept -> int32_t {
	const int32_t clvl = level > 1 ? level : 1;
	int32_t amount = clvl * 9 + 40;
	if (targetType == 0 || (targetType == 1 && boss)) {
		amount /= 2;
	}
	return amount;
}

}  // namespace open_wounds

namespace {

using d2r::At;
using d2r::Unit;

// D2RCore.dll, D2RLoader's own DLL (its PE TimeDateStamp follows the loader release: 1.3.1 is 0x6ab37824; a loader
// update turns the part off with "failed")
constexpr uint32_t CoreStamp = 0x6ab37824;
constexpr uint64_t BodyRva = 0x3ce6c0;     // the event body: push rsi / rdi / rbp / rbx, sub rsp,0x68
constexpr uint8_t BodyEntry[] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x68};
constexpr uint64_t CurveRva = 0x3ce753;    // "mov ebx,0x28" after the level read; the curve, the divisors and the boss test follow
constexpr uint64_t NegRva = 0x3ce7ea;      // "neg ebx": the amount in ebx is negated and stored in the timed stat block
constexpr uint64_t SlotRva = 0x3ce878;     // 8 bytes of int3 padding after the function behind
// The code replaced: mov ebx,0x28 / cmp eax,2 / mov ecx,ebp / jl ..., then the first curve segment (9c+31)
constexpr uint8_t CurveHead[] = {0xbb, 0x28, 0x00, 0x00, 0x00, 0x83, 0xf8, 0x02, 0x89, 0xe9, 0x7c, 0x4e};
// ... and the end of the player divisor: "cdq / idiv ecx / jmp +0x1c" (0x3ce7c9..0x3ce7cc) up to "neg ebx"
constexpr uint64_t DivisorRva = 0x3ce7c7;  // mov eax,ebx / cdq / idiv ecx
constexpr uint8_t Divisor[] = {0x89, 0xd8, 0x99, 0xf7, 0xf9};
constexpr uint8_t NegBytes[] = {0xf7, 0xdb};
constexpr uint8_t Padding[8] = {0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc};
// D2R main module: the predicates the boss test uses
constexpr uint64_t MonsterFlag = 0x3aeff0;  // (statsRecord or 0, monster) -> monstats flag & mask
constexpr uint64_t MonsterType = 0x38e870;  // (monster, mask) -> bool: monster data flags & mask
constexpr uint16_t BossTypes = 0x2 | 0x4 | 0x8;  // Super Unique, Champion, Unique

using MonsterFlagFn = uint64_t (*)(const void* record, Unit* monster) noexcept;
using MonsterTypeFn = uint64_t (*)(Unit* monster, uint16_t mask) noexcept;

bool g_trace = false;  // "owtrace" in 09-rules-off.txt: log every wound (the game check turns it on)
std::atomic<uint32_t> g_calls {0};

auto IsBoss(Unit* monster) noexcept -> bool {
	return static_cast<int32_t>(d2r::Engine<MonsterFlagFn>(MonsterFlag)(nullptr, monster)) != 0 ||
	       (d2r::Engine<MonsterTypeFn>(MonsterType)(monster, BossTypes) & 0xff) != 0;
}

// Called by the patched body (Windows x64 call: ecx = the attacker's level, rdx = the target); the value replaces what the
// curve and the divisors left in ebx.
auto OpenWoundsAmount(int32_t level, Unit* target) noexcept -> int32_t {
	const int targetType = target != nullptr ? At<int32_t>(target, d2r::rva::UnitType) : -1;
	const bool boss = targetType == 1 && IsBoss(target);
	const int32_t amount = open_wounds::Amount(level, targetType, boss);
	if (g_trace) {
		const uint32_t n = ++g_calls;
		plog::Info("openwounds: level %d target %d boss %d amount %d (wound %u)", level, targetType, boss, -amount, n);
	}
	return amount;
}

// Patches the body in D2RCore.dll by hand (the plugin API hooks the game image only). All bytes are checked before any is
// written; fails closed. Runs at plugin load, before any game exists, so the writes need not be atomic.
auto PatchBody(char* detail, size_t size) noexcept -> bool {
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
	uint8_t* curve = base + CurveRva;
	uint8_t* slot = base + SlotRva;
	if (std::memcmp(base + BodyRva, BodyEntry, sizeof(BodyEntry)) != 0 ||
	    std::memcmp(curve, CurveHead, sizeof(CurveHead)) != 0 ||
	    std::memcmp(base + DivisorRva, Divisor, sizeof(Divisor)) != 0 ||
	    std::memcmp(base + NegRva, NegBytes, sizeof(NegBytes)) != 0 || std::memcmp(slot, Padding, sizeof(Padding)) != 0) {
		std::snprintf(detail, size, "bytes differ in D2RCore.dll near +0x%llx, left unpatched",
		              static_cast<unsigned long long>(BodyRva));
		return false;
	}
	// Keep 09-rules mapped for as long as D2RCore calls into it
	HMODULE self = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
	                        reinterpret_cast<LPCWSTR>(&OpenWoundsAmount), &self)) {
		std::snprintf(detail, size, "could not pin 09-rules (%lu), left unpatched", GetLastError());
		return false;
	}
	// The replacement for 0x3ce753..0x3ce7ad (rax = the level, rdi = the target, both live there):
	//   mov ecx,eax / mov rdx,rdi / call [rip+slot] / mov ebx,eax / jmp neg
	uint8_t code[18] = {0x89, 0xc1, 0x48, 0x89, 0xfa, 0xff, 0x15, 0, 0, 0, 0, 0x89, 0xc3, 0xe9, 0, 0, 0, 0};
	const int32_t callDisp = static_cast<int32_t>(SlotRva - (CurveRva + 11));
	const int32_t jumpDisp = static_cast<int32_t>(NegRva - (CurveRva + 18));
	std::memcpy(code + 7, &callDisp, sizeof(callDisp));
	std::memcpy(code + 14, &jumpDisp, sizeof(jumpDisp));
	// The curve through the end of its last segment: 0x3ce753..0x3ce7ad, on D2RCore's page 0x3ce000 with the slot
	const size_t span = static_cast<size_t>((slot + sizeof(Padding)) - curve);
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(curve, span, PAGE_EXECUTE_READWRITE, &old)) {
		std::snprintf(detail, size, "VirtualProtect failed (%lu), left unpatched", GetLastError());
		return false;
	}
	const void* target = reinterpret_cast<const void*>(&OpenWoundsAmount);
	std::memcpy(slot, &target, sizeof(target));
	std::memset(curve, 0x90, 0x3ce7ad - CurveRva);
	std::memcpy(curve, code, sizeof(code));
	VirtualProtect(curve, span, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), curve, span);
	return true;
}

}  // namespace

void InstallOpenWounds(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	g_trace = off_switch::Off("owtrace");
	char detail[160] = "";
	if (d2r::imageBase == 0) {
		std::snprintf(report, size, "failed: the game image is not the build this was made for");
		return;
	}
	if (!PatchBody(detail, sizeof(detail))) {
		std::snprintf(report, size, "failed: %s", detail);
		return;
	}
	std::snprintf(report, size, "on: 1.09d open wounds amount and halving (D2RCore 0x%llx)%s",
	              static_cast<unsigned long long>(BodyRva), g_trace ? ", tracing wounds" : "");
}
