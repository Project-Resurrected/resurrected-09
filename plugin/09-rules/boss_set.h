// The boss set crushing blow (#28, #139) and Reduce/Ignore Target Defense (#35) share: 1.09d's umbrella flag of a monster's
// spawn record (champions, uniques, super uniques, promoted monsters, act and quest bosses), as D2R's predicates plus the
// class rule below reproduce it. Pure code (the caller hands in the D2R predicate), so the unit tests of both parts build
// against it without the game. One definition: a part that needs the set includes this and does not copy it.
#pragma once

#include <cstdint>
#include <initializer_list>

namespace crushing_blow {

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

inline auto RuleForClass(int classId) noexcept -> ClassRule {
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
inline auto BossFlagFor(ClassRule rule, bool monstatsFlag) noexcept -> bool {
	return rule == ClassRule::Boss || (rule == ClassRule::Default && monstatsFlag);
}

struct Kind {
	bool boss;         // takes the boss divisor: the (class-corrected) boss flag or any of BossTypeFlags
	bool sinkDoubles;  // D2R's own sink doubles the divisor for it: its own boss flag (the monstats one, uncorrected) or Super Unique
};

inline auto Classify(bool bossFlag, bool sinkFlag, void* monster, TypeQuery query) noexcept -> Kind {
	return {bossFlag || TypeHas(query, monster, BossTypeFlags), sinkFlag || TypeHas(query, monster, TypeSuper)};
}

// The type flags (2, 4, 8, 0x10) a monster has, for the trace: one question per bit.
inline auto TypeBits(void* monster, TypeQuery query) noexcept -> int {
	int bits = 0;
	for (const uint16_t bit : {TypeSuper, TypeChampion, TypeUnique, TypeMinion}) {
		bits |= TypeHas(query, monster, bit) ? bit : 0;
	}
	return bits;
}

}  // namespace crushing_blow
