// reduce_defense: Ignore Target Defense (stat 115) and -% Target Defense (stat 116) as 1.09d has them (#35, research
// docs/research/reduce-defense-35.md).
//
// 1.09d D2Game 0x6fcb0510 (the to-hit roll, player attackers only), from the defender's defense EBX:
//  - Ignore Target Defense: stat 115 non-zero, the defender a monster (type 1) and not "umbrella" (the spawn record flag
//    at +0x10: champions, uniques, super uniques, promoted monsters, act and quest bosses; minions, pets and hirelings
//    are not in it): defense = 0.
//  - -% Target Defense: stat 116 non-zero: defense = stat * defense / 100 (32-bit IMUL, so it wraps), the fraction that
//    REMAINS. No boss, player or pet distinction. A negative result is left for the caller: if defense < 0 the attack
//    rating gains its magnitude (after the attack rating percent) and defense is 0.
//
// D2R 3.3 (build 93847) does both in 0x4503c0 (called once, from the to-hit function 0x44ba60, for a player attacker):
// ITD refuses Super, Unique, the monstats boss flag and pets, but works on champions; the reduction removes stat% (not
// leaves it), halved for bosses, Super Uniques, pets and players, ignored below 1, clamped to 0..100. Then it adds stats
// 0x7b and 0x7c to the attack rating against demons and undead (the same as 1.09d).
//
// The hook calls D2R's function with the defense it was given, so the 0x7b/0x7c lines run unchanged and *ar is left as
// D2R computed it, then overwrites *defense with 1.09d's value computed from the incoming one. It never writes *ar. The
// caller 0x44ba60 reloads defense and attack rating after the call, applies the attack rating percent (stat 0x77), then
// runs "if (def < 0) { ar -= def; def = 0; }" (0x44bd11): 1.09d's order (0x6fcb0660..0x6fcb067e), so a negative defense
// left here gives the attack rating gain, scaled as 1.09d scales it.
//
// The boss set for ITD is crushing blow's (boss_set.h, #28/#139): the class-corrected monstats boss flag or the type
// flags Super, Champion, Unique. 1.09d's +0x10 test differs from crushing blow's +0xc / +0x10 test in name only: every
// writer of +0xc also writes +0x10.
#include <D2RLPlugin/api.h>

#include "boss_set.h"
#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstdint>
#include <cstdio>

namespace reduce_defense {

constexpr int32_t StatIgnoreTargetDefense = 115;  // item_ignoretargetac
constexpr int32_t StatReduceTargetDefense = 116;  // item_fractionaltargetac

// 1.09d's defense after the two effects. ignore, reduce: the attacker's stats 115 and 116. monster: the defender is a
// monster (unit type 1, a pet included). umbrella: the defender is in the boss set (ITD is refused).
auto Apply(int32_t defense, int32_t ignore, int32_t reduce, bool monster, bool umbrella) noexcept -> int32_t {
	if (ignore != 0 && monster && !umbrella) {
		defense = 0;
	}
	if (reduce != 0) {
		// IMUL EAX,EBX: 32-bit, wraps. The divide truncates toward zero (the 0x51eb851f sequence); a negative result stays
		// negative for the caller.
		defense = static_cast<int32_t>(static_cast<uint32_t>(reduce) * static_cast<uint32_t>(defense)) / 100;
	}
	return defense;
}

}  // namespace reduce_defense

namespace {

using d2r::At;
using d2r::Unit;

constexpr uint64_t Entry = 0x4503c0;
// mov [rsp+8],rbx / mov [rsp+0x10],rbp / mov [rsp+0x18],rsi / push rdi / push r14 / push r15 / sub rsp,0x20
// (24 bytes, whole instructions, none position dependent; the dump with stamp 0x6ab3782c)
constexpr uint8_t EntryBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89,
                                  0x74, 0x24, 0x18, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x20};
// The predicates crushing_blow.cpp uses for the same set
constexpr uint64_t MonsterFlag = 0x3aeff0;  // (statsRecord or 0, monster) -> monstats flag & mask
constexpr uint64_t MonsterType = 0x38e870;  // (monster, mask) -> bool in AL
constexpr uint64_t UnitClassId = 0x349860;  // (unit, file, line) -> class id

using HookFn = void (*)(Unit* attacker, Unit* defender, int32_t* ar, int32_t* defense) noexcept;
using MonsterFlagFn = uint64_t (*)(const void* record, Unit* monster) noexcept;
using MonsterTypeFn = uint64_t (*)(Unit* monster, uint16_t mask) noexcept;
using UnitClassFn = int32_t (*)(Unit* unit, const char* file, int line) noexcept;

HookFn g_original = nullptr;
bool g_trace = false;  // "rdtrace" in 09-rules-off.txt: log every hit that has stat 115 or 116 (the game check turns it on)
std::atomic<uint32_t> g_calls {0};

auto QueryType(void* monster, uint16_t mask) noexcept -> uint64_t {
	return d2r::Engine<MonsterTypeFn>(MonsterType)(static_cast<Unit*>(monster), mask);
}

// Crushing blow's boss set (Kind::boss) for a monster
auto Umbrella(Unit* monster, int* classId) noexcept -> bool {
	*classId = d2r::Engine<UnitClassFn>(UnitClassId)(monster, "reduce_defense.cpp", 0);
	const bool sinkFlag = static_cast<int32_t>(d2r::Engine<MonsterFlagFn>(MonsterFlag)(nullptr, monster)) != 0;
	const bool flag = crushing_blow::BossFlagFor(crushing_blow::RuleForClass(*classId), sinkFlag);
	return crushing_blow::Classify(flag, sinkFlag, monster, QueryType).boss;
}

void Hooked(Unit* attacker, Unit* defender, int32_t* ar, int32_t* defense) noexcept {
	if (g_original == nullptr) {
		return;
	}
	if (attacker == nullptr || defender == nullptr || defense == nullptr || d2r::api.unitStat == nullptr) {
		g_original(attacker, defender, ar, defense);
		return;
	}
	const int32_t incoming = *defense;
	g_original(attacker, defender, ar, defense);  // D2R's stat 0x7b / 0x7c attack rating lines; *defense is replaced below
	const int32_t ignore = d2r::api.unitStat(attacker, reduce_defense::StatIgnoreTargetDefense, 0);
	const int32_t reduce = d2r::api.unitStat(attacker, reduce_defense::StatReduceTargetDefense, 0);
	const int defenderType = At<int32_t>(defender, d2r::rva::UnitType);
	const bool monster = defenderType == 1;
	int classId = -1;
	const bool umbrella = ignore != 0 && monster && Umbrella(defender, &classId);
	*defense = reduce_defense::Apply(incoming, ignore, reduce, monster, umbrella);
	if (g_trace && (ignore != 0 || reduce != 0)) {
		const uint32_t n = ++g_calls;
		if (classId < 0 && monster) {
			classId = d2r::Engine<UnitClassFn>(UnitClassId)(defender, "reduce_defense.cpp", 0);
		}
		const int types = monster ? crushing_blow::TypeBits(defender, QueryType) : 0;
		plog::Info("reducedef: defender %d class %d types %d umbrella %d itd %d reduce %d defense %d -> %d (hit %u)", defenderType,
		           classId, types, umbrella, ignore, reduce, incoming, *defense, n);
	}
}

}  // namespace

void InstallReduceDefense(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("rdtrace");
	// The loader compares the whole prologue before it writes anything; one site, so one all-or-nothing check
	const bool ok = context->InstallInlineHook(Entry, EntryBytes, sizeof(EntryBytes), Hooked, &g_original);
	std::snprintf(report, size, ok ? "on: 1.09d Ignore Target Defense and -%% Target Defense (0x%llx)%s"
	                               : "FAILED: bytes differ at 0x%llx, defense effects stay D2R's%s",
	              static_cast<unsigned long long>(Entry), g_trace ? ", tracing hits" : "");
}
