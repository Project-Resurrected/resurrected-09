// absentee: a missile keeps dealing damage while its owner stands in town, as in 1.09d (#49).
//
// 1.09d has no attacker-in-town test on a missile's damage (D2Game 0x6fcad8e0). D2R's hostility check 0x48e060 returns
// "not hostile" when the attacking player (a monster attacker is replaced by its master first) stands in a town room: the
// call of the town test at 0x48e1c3 with the attacker in rbx. The call goes to a thunk here that answers "not town" for
// the player whose missile is hitting right now: the missile hit 0x462e40 records that player for this thread and puts
// the old value back. Every other damage (melee, direct skills) still sees D2R's test, and so does the defender's own
// mirror of it, so nobody is hurt in town. The data half (`SrcTown`, the missile ending itself) is merge_109d.py's.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "near_alloc.h"
#include "off_switch.h"
#include "own_sigs.h"
#include "signatures.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace absentee {

using d2r::At;
using d2r::Unit;

using HitFn = uint64_t (*)(void* game, Unit* missile, Unit* target, void* damage) noexcept;
using OwnerFn = Unit* (*)(void* game, Unit* missile) noexcept;
using MasterFn = Unit* (*)(Unit* monster) noexcept;
using TownFn = int32_t (*)(void* room) noexcept;
using StatFn = int32_t (*)(Unit* unit, int32_t stat, int32_t layer) noexcept;

constexpr int UnitTypeMonster = 1;
constexpr int UnitTypeMissile = 3;
constexpr int StatLife = 6;
constexpr size_t ThunkSize = 17;

HitFn g_hit = nullptr;
OwnerFn g_owner = nullptr;
MasterFn g_master = nullptr;
TownFn g_town = nullptr;
StatFn g_stat = nullptr;
bool g_trace = false;     // "absenteetrace" in 09-rules-off.txt: log each hit on a monster made with the owner in town
bool g_baseline = false;  // "absenteebaseline": answer as D2R does (the game check's control)
thread_local bool t_ownerInTown = false;  // the running hit's town test saw the owner in town
thread_local const Unit* t_attacker = nullptr;  // whom D2R will see as the attacker of the missile hit running now

// The unit 0x48e060 ends up testing for a missile's hit: the owner, or a monster owner's master (a hydra's or sentry's
// player), as 0x48e060 maps it
auto Attacker(void* game, Unit* missile) noexcept -> const Unit* {
	if (missile == nullptr || At<int32_t>(missile, d2r::rva::UnitType) != UnitTypeMissile) {
		return nullptr;
	}
	Unit* owner = g_owner(game, missile);
	if (owner != nullptr && At<int32_t>(owner, d2r::rva::UnitType) == UnitTypeMonster) {
		Unit* master = g_master(owner);
		return master != nullptr ? master : owner;
	}
	return owner;
}

auto Hit(void* game, Unit* missile, Unit* target, void* damage) noexcept -> uint64_t {
	const Unit* before = t_attacker;  // a hit's side effects may hit again: put the outer value back, not null
	const bool beforeInTown = t_ownerInTown;
	t_attacker = Attacker(game, missile);
	t_ownerInTown = false;
	const bool watch = g_trace && missile != nullptr && target != nullptr &&
	                   At<int32_t>(target, d2r::rva::UnitType) == UnitTypeMonster;
	const int32_t life = watch ? g_stat(target, StatLife, 0) : 0;
	const uint64_t result = g_hit(game, missile, target, damage);
	if (watch && t_ownerInTown) {
		plog::Info("absentee: owner in town, missile %d hits monster %d id %d: life %d -> %d",
		           At<int32_t>(missile, d2r::rva::UnitClassId), At<int32_t>(target, d2r::rva::UnitClassId),
		           At<int32_t>(target, d2r::rva::UnitIdField), life, g_stat(target, StatLife, 0));
	}
	t_attacker = before;
	t_ownerInTown = beforeInTown;
	return result;
}

// What the redirected call runs: the town test on the attacker's room, with the attacker the thunk passes on
auto TownTest(void* room, const Unit* attacker) noexcept -> int32_t {
	const int32_t town = g_town(room);
	if (town == 0 || attacker == nullptr || attacker != t_attacker) {
		return town;
	}
	t_ownerInTown = true;
	return g_baseline ? town : 0;
}

// mov rdx,rbx / jmp [rip+0] / dq target: a tail jump, so the stack is the call site's and the target returns to it
void BuildThunk(uint8_t (&out)[ThunkSize], uint64_t target) noexcept {
	const uint8_t code[9] = {0x48, 0x89, 0xda, 0xff, 0x25, 0, 0, 0, 0};
	std::memcpy(out, code, sizeof(code));
	std::memcpy(out + sizeof(code), &target, sizeof(target));
}

// call rel32 from `at` to `target`; false out of reach
auto BuildCall(uint8_t (&out)[5], uint64_t at, uint64_t target) noexcept -> bool {
	const int64_t disp = static_cast<int64_t>(target) - static_cast<int64_t>(at + 5);
	if (disp != static_cast<int32_t>(disp)) {
		return false;
	}
	const int32_t rel = static_cast<int32_t>(disp);
	out[0] = 0xe8;
	std::memcpy(out + 1, &rel, sizeof(rel));
	return true;
}

// push rbx / push rdi / push r14 / push r15 / sub rsp,0x38 / mov rbx,r9 (14 bytes, whole instructions, none position
// dependent)
constexpr uint8_t HitEntry[] = {0x40, 0x53, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x38, 0x49, 0x8b, 0xd9};

sigscan::Entry g_missileHit {"AbsenteeMissileHit", "absentee", sigscan::Kind::Code, 0, 0,
                             "40 53 57 41 56 41 57 48 83 ec 38 49 8b d9 4d 8b f8 48 8b fa 4c 8b f1"};
// Both on 0x48e060's attacker clause (from its "attacker is not a player" jump): the call of the town test, and its target
constexpr const char* TownClause =
    "85 c0 75 19 48 8b cb e8 ?? ?? ?? ?? 48 85 c0 74 ?? 48 8b c8 e8 ?? ?? ?? ?? 85 c0 75 ??";
sigscan::Entry g_townCall {"AbsenteeTownCall", "absentee", sigscan::Kind::Code, 20, 0, TownClause};
sigscan::Entry g_townTest {"AbsenteeTownTest", "absentee", sigscan::Kind::Rip, 21, 25, TownClause};
sigscan::Entry g_monsterMaster {"AbsenteeMonsterMaster", "absentee", sigscan::Kind::Code, 0, 0,
                                "40 53 48 83 ec 20 48 8b d9 e8 ?? ?? ?? ?? 83 f8 01 0f 85 ?? ?? ?? ?? 48 85 db 74 0d "
                                "48 8b cb e8 ?? ?? ?? ??"};
sigscan::Entry* const g_ownEntries[] = {&g_missileHit, &g_townCall, &g_townTest, &g_monsterMaster};
constexpr sigscan::CacheRow Cache93847[] = {
    {&g_missileHit, 0x462e40}, {&g_townCall, 0x48e1c3}, {&g_townTest, 0x2f0750}, {&g_monsterMaster, 0x4a53c0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 4}};
sigscan::Entry* const g_uses[] = {&g_missileHit,       &g_townCall,          &g_townTest,
                                  &g_monsterMaster,    &d2r::sig::MissileOwner, &d2r::sig::UnitStat,
                                  &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"absentee", g_uses, g_ownEntries, Caches};

}  // namespace absentee

void InstallAbsenteeSkills(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace absentee;
	g_trace = off_switch::Off("absenteetrace");
	g_baseline = off_switch::Off("absenteebaseline");
	g_stat = d2r::Engine<StatFn>(d2r::sig::UnitStat);
	g_owner = d2r::Engine<OwnerFn>(d2r::sig::MissileOwner);
	g_master = d2r::Engine<MasterFn>(g_monsterMaster);
	g_town = d2r::Engine<TownFn>(g_townTest);
	const uint64_t exe = context->exeBase;
	auto* page = near_alloc::Allocate(exe);
	if (page == nullptr) {
		std::snprintf(report, size, "FAILED: no memory within 2 GB of the exe for the thunk, left unpatched");
		return;
	}
	uint8_t thunk[ThunkSize];
	BuildThunk(thunk, reinterpret_cast<uint64_t>(&TownTest));
	std::memcpy(page, thunk, sizeof(thunk));
	DWORD old = 0;
	const uint64_t site = g_townCall.rva;
	uint8_t original[5];
	uint8_t call[5];
	if (!VirtualProtect(page, near_alloc::PageSize, PAGE_EXECUTE_READ, &old) ||
	    !BuildCall(original, exe + site, exe + g_townTest.rva) ||
	    !BuildCall(call, exe + site, reinterpret_cast<uint64_t>(page))) {
		VirtualFree(page, 0, MEM_RELEASE);
		std::snprintf(report, size, "FAILED: could not prepare the thunk, left unpatched");
		return;
	}
	FlushInstructionCache(GetCurrentProcess(), page, ThunkSize);
	// The hit hook first: alone it only records the attacker, so a failed call patch leaves D2R's behaviour
	if (!context->InstallInlineHook(g_missileHit.rva, HitEntry, sizeof(HitEntry), Hit, &g_hit)) {
		g_hit = nullptr;
		VirtualFree(page, 0, MEM_RELEASE);
		std::snprintf(report, size, "FAILED: bytes differ at the missile hit 0x%llx, left unpatched",
		              static_cast<unsigned long long>(g_missileHit.rva));
		return;
	}
	if (!context->PatchBytes(site, original, sizeof(original), call, sizeof(call))) {
		VirtualFree(page, 0, MEM_RELEASE);
		std::snprintf(report, size, "FAILED: bytes differ at the town test call 0x%llx, D2R's rule stays",
		              static_cast<unsigned long long>(site));
		return;
	}
	std::snprintf(report, size, "on: a missile deals damage while its owner is in town (0x%llx, 0x%llx)%s%s",
	              static_cast<unsigned long long>(g_missileHit.rva), static_cast<unsigned long long>(site),
	              g_trace ? ", tracing" : "", g_baseline ? ", baseline (D2R's answer)" : "");
}
