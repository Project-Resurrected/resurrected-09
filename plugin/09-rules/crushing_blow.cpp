// crushing_blow: crushing blow as 1.09d has it (#28).
//
// 1.09d D2Game 0x6fce44f0 (the hit event of item stat 136, from the table at 0x6fd1e038): rand(100) < the chance; the
// target loses current life / divisor; the divisor is 4, 10 when the target is a player, a hireling (D2Common 11067) or
// a monster whose record *(unit+0x70)+8 has field +0xc or +0x10 set, doubled for a ranged hit; then less the target's
// damage resist percent. The kill flag is set when the life reaches 0. No player-count term.
//
// D2R 3.3 (build 93847): D2R's body at 0x581bd0 is only a "jmp [0x3e2a448]" in this install; the code is in
// D2RCore.dll, D2RLoader's own DLL (FileVersion 1.3.1-beta, not part of the stock game; its PE stamp follows the loader
// release). Its sink is D2RCore 0x3cec90. Every item crushing blow ends there: D2RCore's event dispatcher (0x3cebdb),
// the wrappers (0x3cec5b, and 0x833a9b behind the 0x581bd0 slot, which D2R's event 16 at 0x583150 uses) and 0x3cf1cc,
// D2RCore's replacement of D2R 0x51d7b0, whose base comes from record +0x1a8/+0x1ac and whose player and pet divisors
// from +0x1b0 (through calcs, so they need not be 4/10/10). The stock D2R body the sink copies sits behind the jump at
// 0x581bda. Rolled the same way (rand(100) < chance, the attacker's seed), same resist step, same kill flag, but:
//  - a boss is doubled, not set to 10: the divisor is the params' base, doubled for a boss to 8 (the 1.13c rule). D2R's
//    boss set is the monstats boss flag (record +0x3c & 0x40, D2R 0x3aeff0(0, monster)) plus monster type flag 2, Super
//    Unique (0x38e870(monster, 2), a bool in AL); champions and plain uniques take the plain divisor. (A pet, D2R 0x3af240, gets the
//    params' pet divisor first: as 1.09d.) The hook widens the set to 1.09d's: the boss flag or the type flags 2 Super
//    Unique, 4 Champion, 8 Unique; a Minion (0x10) stays out. The boss flag is corrected by class id to 1.09d's set (ClassRule). A Herald is spawned through 0x49e980, carries 1|8|0x200 and would take /10 (Heralds are off in this mod, #24).
//  - a monster divisor grows with the players in the game: + divisor * 50 * (players - 1) / 100 (0 for one player, one
//    step less for 9+ players) before the ranged doubling. 1.09d has no such term.
//  - the blow plays overlay 0x93 (cosmetic).
//
// The hook hands the sink params whose base is half the pet divisor for a boss monster the sink doubles (5 for the usual
// 10, so the sink's own doubling makes 10; an odd pet divisor is left unchanged), and the pet divisor itself for a
// champion or a unique, which the sink does not double. The player-count term is cut by patching the
// imm8 of the sink's "imul ecx, edx, 0x32" (0x3ced39) to 0. Everything else (the roll, the resist, the life write, the
// kill flag, the damage event) stays D2RCore's. The resist step of a blow of 0x100001 or more (D2RCore takes (blow / 100) * resist, up to
// 99 * resist / 100 fixed-point points less than 1.09d) is made exact by turning the "jl" over it into a "jmp" (0x3cedec) onto the
// small-blow code, which is 1.09d's step, 32-bit multiply included: it wraps as 1.09d's does once blow * resist reaches 2^31
// (a blow of 21.4 million fixed-point points at resist 100, a target of about 335000 life at /4). The overlay stays (docs/deviations.md).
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

// D2R 0x38e870(monster, mask) answers a BOOL in AL (the low byte; the rest of RAX is not defined), not the flag bits:
// it says whether any bit of the mask is set in the monster's type flags. So every question is one mask.
using TypeQuery = uint64_t (*)(void* monster, uint16_t mask) noexcept;

// Monster type flags: Super Unique, Champion, Unique, Minion. 1.09d gives life / 10 to the first three (and to the quest
// and act bosses), not to a Minion.
constexpr uint16_t TypeSuper = 0x2, TypeChampion = 0x4, TypeUnique = 0x8, TypeMinion = 0x10;
constexpr uint16_t BossTypeFlags = TypeSuper | TypeChampion | TypeUnique;

inline auto TypeHas(TypeQuery query, void* monster, uint16_t mask) noexcept -> bool {
	return (query(monster, mask) & 0xff) != 0;
}

// Class ids (the monstats rows with the "Expansion" separator row not counted, 1.09d's own numbering) where the monstats
// boss flag and 1.09d's boss set (#139) differ. 1.09d D2Game 0x6fc5f9b0 switches on the class id less out2, where out2
// comes from D2Common ordinal 10592 (0x6fd5ac70): the table 0x6fd5ad40 builds from runs of consecutive monstats rows with
// the same BaseId (record +0x168). So a switch case reaches every class of its BaseId run, keyed on the run's first class.
// It flags a monster's spawn record through 0x6fc64e60(.., 0x16, 1) for the runs starting at: Andariel 156, Duriel 211,
// Mephisto 242 (via 0x6fc600f3), Diablo 243, Izual 256, Bloodraven 267, the Maggot Queen run 284-288 (the queens 285-288
// share BaseId 114), Compelling Orb 366, The Smith 402, Nihlathak 526, the Ancients 540-542 (541 and 542 reach case 540)
// and Baal 544 (via 0x6fc60291). The merge maps 1.09d's eBoss onto the boss flag, which also marks 333, Baal Throne 543,
// the Putrid Defilers 546-550, 559 and 570 (not flagged in 1.09d: /4) and misses 284-288, 366, 402 and 540-542 (flagged:
// /10). The Defilers 546-550 are a run whose head, 546, is in no switch.
enum class ClassRule : uint8_t { Default, Boss, NotBoss };

auto RuleForClass(int classId) noexcept -> ClassRule {
	switch (classId) {
		case 284: case 285: case 286: case 287: case 288: case 366: case 402: case 540: case 541: case 542:
			return ClassRule::Boss;
		case 333: case 543: case 546: case 547: case 548: case 549: case 550: case 559: case 570:
			return ClassRule::NotBoss;
		default:
			return ClassRule::Default;
	}
}

// The monstats boss flag as 1.09d has it: the class rule wins over the flag. The type flags are separate (Classify).
auto BossFlagFor(ClassRule rule, bool monstatsFlag) noexcept -> bool {
	return rule == ClassRule::Boss || (rule == ClassRule::Default && monstatsFlag);
}

struct Kind {
	bool boss;         // takes the boss divisor: the (class-corrected) boss flag or any of BossTypeFlags
	bool sinkDoubles;  // D2R's own sink doubles the divisor for it: its own boss flag (the monstats one, uncorrected) or Super Unique
};

auto Classify(bool bossFlag, bool sinkFlag, void* monster, TypeQuery query) noexcept -> Kind {
	return {bossFlag || TypeHas(query, monster, BossTypeFlags), sinkFlag || TypeHas(query, monster, TypeSuper)};
}

// The type flags (2, 4, 8, 0x10) a monster has, for the trace: one question per bit.
auto TypeBits(void* monster, TypeQuery query) noexcept -> int {
	int bits = 0;
	for (const uint16_t bit : {TypeSuper, TypeChampion, TypeUnique, TypeMinion}) {
		bits |= TypeHas(query, monster, bit) ? bit : 0;
	}
	return bits;
}

// The base to hand the sink so that it ends at the divisor 1.09d uses for a boss (the same 10 as for a hireling). Where
// the sink doubles the base (Kind::sinkDoubles) the base is half the divisor; for a champion or a unique, which the sink does
// not double, it is the divisor itself. A monster the sink doubles but 1.09d does not count as a boss (the Putrid Defilers...)
// is fed half the base so the doubling ends at it. Any other target keeps the base unchanged.
auto BossBase(int targetType, bool pet, bool boss, bool sinkDoubles, int32_t base, int32_t bossDivisor) noexcept -> int32_t {
	if (targetType != 1 || pet) {
		return base;
	}
	if (!boss) {
		return sinkDoubles && base % 2 == 0 ? base / 2 : base;
	}
	if (bossDivisor < 1) {
		return base;
	}
	if (!sinkDoubles) {
		return bossDivisor;
	}
	return bossDivisor < 2 || bossDivisor % 2 != 0 ? base : bossDivisor / 2;
}

}  // namespace crushing_blow

namespace {

using crushing_blow::Params;
using d2r::At;
using d2r::Unit;

// D2RCore.dll, D2RLoader's own DLL (its PE TimeDateStamp follows the loader release: 1.3.1 is 0x6ab37824; a loader
// update turns the part off with "failed")
constexpr uint32_t CoreStamp = 0x6ab37824;
constexpr uint64_t SinkRva = 0x3cec90;
// push r15 / r14 / r13 / r12 / rsi / rdi / rbp / rbx, sub rsp,0x68, mov r14,r9, mov rsi,r8
constexpr uint8_t SinkEntry[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x68,
                                 0x4d, 0x89, 0xce, 0x4c, 0x89, 0xc6};
constexpr size_t StolenBytes = 16;  // whole instructions, none position dependent
constexpr uint64_t BossDoubleRva = 0x3ced0e;  // add ebx, ebx: the boss doubling (the code the base is chosen for)
constexpr uint8_t BossDouble[] = {0x01, 0xdb};
constexpr uint64_t PlayerTermRva = 0x3ced39;  // imul ecx, edx, 0x32: the player-count term, the imm8 is patched to 0
constexpr uint8_t PlayerTerm[] = {0x6b, 0xca, 0x32};
// The resist step: "cmp edi, 0x100001 / jl 0x3cee08" (0x3cede6, 0x3cedec). The fall-through (0x3cedee..0x3cedff) takes
// (blow / 100) * resist, the target 0x3cee08 blow * resist / 100 (32-bit imul, then a signed divide by 100) as 1.09d's
// 0x6fce44f0 does. The jl's opcode becomes jmp short (same rel8 0x1a), so every blow takes the exact step.
constexpr uint64_t ResistBranchRva = 0x3cedec;
constexpr uint8_t ResistBranch[] = {0x7c, 0x1a};
constexpr uint8_t ResistBranchPatched = 0xeb;
constexpr uint64_t ResistExactRva = 0x3cee08;  // mov eax, r13d / imul eax, edi / cdqe / imul rax, rax, 0x51eb851f ...
constexpr uint8_t ResistExact[] = {0x44, 0x89, 0xe8, 0x0f, 0xaf, 0xc7, 0x48, 0x98};
// D2R main module: the predicates the sink calls (entry bytes in the comments at the call, checked by the image stamp)
constexpr uint64_t MonsterFlag = 0x3aeff0;  // (statsRecord or 0, monster) -> monstats flag & mask
constexpr uint64_t MonsterType = 0x38e870;  // (monster, mask) -> bool in AL: any of the mask's bits set
constexpr uint64_t UnitClassId = 0x349860;  // (unit, file, line) -> class id (the assert pair is only used on a bad unit)
constexpr uint64_t IsPet = 0x3af240;        // (monster) -> non-zero for a pet or hireling
constexpr int StatLife = 6;
constexpr int StatDamageResist = 36;
constexpr int StatPlayerCount = 100;

using SinkFn = int32_t (*)(void* gameRef, Unit* attacker, Unit* target, Params* params) noexcept;
using MonsterFlagFn = uint64_t (*)(const void* record, Unit* monster) noexcept;
using MonsterTypeFn = uint64_t (*)(Unit* monster, uint16_t mask) noexcept;
using UnitClassFn = int32_t (*)(Unit* unit, const char* file, int line) noexcept;
using IsPetFn = int32_t (*)(Unit* monster) noexcept;

SinkFn g_original = nullptr;
bool g_trace = false;  // "cbtrace" in 09-rules-off.txt: log every blow (the game check turns it on)
std::atomic<uint32_t> g_calls {0};

auto QueryType(void* monster, uint16_t mask) noexcept -> uint64_t {
	return d2r::Engine<MonsterTypeFn>(MonsterType)(static_cast<Unit*>(monster), mask);
}

auto BossFlag(Unit* monster) noexcept -> bool {
	return static_cast<int32_t>(d2r::Engine<MonsterFlagFn>(MonsterFlag)(nullptr, monster)) != 0;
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
	const bool monster = targetType == 1 && !pet;
	const int classId = monster ? d2r::Engine<UnitClassFn>(UnitClassId)(target, "crushing_blow.cpp", 0) : -1;
	const bool sinkFlag = monster && BossFlag(target);
	const bool flag = monster && crushing_blow::BossFlagFor(crushing_blow::RuleForClass(classId), sinkFlag);
	const crushing_blow::Kind kind = monster ? crushing_blow::Classify(flag, sinkFlag, target, QueryType)
	                                              : crushing_blow::Kind {false, false};
	const bool boss = kind.boss;
	Params own = *params;
	own.base = crushing_blow::BossBase(targetType, pet, boss, kind.sinkDoubles, params->base, params->pet);
	const int32_t lifeBefore = g_trace ? d2r::api.unitStat(target, StatLife, 0) : 0;
	const int32_t result = g_original(gameRef, attacker, target, &own);
	if (g_trace) {
		const uint32_t n = ++g_calls;
		const int types = monster ? crushing_blow::TypeBits(target, QueryType) : 0;
		plog::Info("crushblow: target %d class %d pet %d boss %d types %d base %d -> %d player %d pet divisor %d missile %d players %d "
		           "resist %d life %d -> %d result %d (blow %u)",
		           targetType, classId, pet, boss, types, params->base, own.base, params->player, params->pet, params->missile,
		           d2r::api.unitStat(target, StatPlayerCount, 0), d2r::api.unitStat(target, StatDamageResist, 0),
		           lifeBefore, d2r::api.unitStat(target, StatLife, 0), result, n);
	}
	return result;
}

// Hooks the sink in D2RCore.dll by hand (the plugin API hooks the game image only): the first StolenBytes bytes are
// copied to a trampoline that jumps back behind them, and the entry becomes an absolute jump to Hooked. The player
// count term's imm8 becomes 0, and the resist branch's jl becomes a jmp so a big blow takes 1.09d's resist step (#155). All bytes are checked before any is written; fails closed. Runs at plugin load, before
// any game exists, which is why the 14-byte write need not be atomic.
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
	uint8_t* term = base + PlayerTermRva;
	uint8_t* branch = base + ResistBranchRva;
	if (std::memcmp(entry, SinkEntry, sizeof(SinkEntry)) != 0 ||
	    std::memcmp(base + BossDoubleRva, BossDouble, sizeof(BossDouble)) != 0 ||
	    std::memcmp(term, PlayerTerm, sizeof(PlayerTerm)) != 0 ||
	    std::memcmp(branch, ResistBranch, sizeof(ResistBranch)) != 0 ||
	    std::memcmp(base + ResistExactRva, ResistExact, sizeof(ResistExact)) != 0) {
		std::snprintf(detail, size, "bytes differ in D2RCore.dll near +0x%llx, left unpatched",
		              static_cast<unsigned long long>(SinkRva));
		return false;
	}
	// Keep 09-rules mapped for as long as D2RCore jumps into it
	HMODULE self = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
	                        reinterpret_cast<LPCWSTR>(&Hooked), &self)) {
		std::snprintf(detail, size, "could not pin 09-rules (%lu), left unpatched", GetLastError());
		return false;
	}
	// jmp [rip+0] / the 8-byte target
	auto jump = [](uint8_t* at, const void* target) {
		const uint8_t op[6] = {0xff, 0x25, 0, 0, 0, 0};
		std::memcpy(at, op, sizeof(op));
		std::memcpy(at + 6, &target, sizeof(target));
	};
	auto* trampoline = static_cast<uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (trampoline == nullptr) {
		std::snprintf(detail, size, "no memory for the trampoline, left unpatched");
		return false;
	}
	std::memcpy(trampoline, entry, StolenBytes);
	jump(trampoline + StolenBytes, entry + StolenBytes);
	// One range covers the entry, the term and the resist branch (all on D2RCore's page 0x3ce000), so the page is restored once
	const size_t span = static_cast<size_t>((branch + sizeof(ResistBranch)) - entry);
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(trampoline, 64, PAGE_EXECUTE_READ, &ignored) ||
	    !VirtualProtect(entry, span, PAGE_EXECUTE_READWRITE, &old)) {
		std::snprintf(detail, size, "VirtualProtect failed (%lu), left unpatched", GetLastError());
		VirtualFree(trampoline, 0, MEM_RELEASE);
		return false;
	}
	g_original = reinterpret_cast<SinkFn>(trampoline);
	term[2] = 0;  // imul ecx, edx, 0: no extra divisor for the players in the game
	branch[0] = ResistBranchPatched;  // jmp short: the resist step is blow * resist / 100 for every blow
	jump(entry, reinterpret_cast<const void*>(&Hooked));
	std::memset(entry + 14, 0x90, StolenBytes - 14);
	VirtualProtect(entry, span, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), entry, span);
	return true;
}

}  // namespace

void InstallCrushingBlow(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	g_trace = off_switch::Off("cbtrace");
	char detail[160] = "";
	if (!PatchSink(detail, sizeof(detail))) {
		std::snprintf(report, size, "failed: %s", detail);
		return;
	}
	std::snprintf(report, size, "on: 1.09d boss divisor, no player-count term and exact resist rounding (D2RCore 0x%llx)%s",
	              static_cast<unsigned long long>(SinkRva), g_trace ? ", tracing blows" : "");
}
