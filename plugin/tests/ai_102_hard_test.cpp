// ai_102_hard: the pure decisions of Mephisto and Izual as 1.09d (#267), and the part's registered signature entries.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace ai102hard {
constexpr int32_t SkillPrimeBolt = 186, SkillPrimeLightning = 185, SkillMephistoMissile = 334;
enum class Far { Idle, Strike, Approach };
enum class Three { Melee, Nova, Walk };
enum class Izual { Attack, Idle, Approach, Cast, Follow };
auto MephBonus(int32_t lifePct) noexcept -> int32_t;
auto MephMeleeToState2(int32_t roll) noexcept -> bool;
auto MephNeedsRollForState1(int32_t lifePct, int32_t dist) noexcept -> bool;
auto MephState1(int32_t roll) noexcept -> bool;
auto MephState2(int32_t roll, int32_t bonus) noexcept -> bool;
auto MephFar(int32_t roll1, int32_t roll2, int32_t dist) noexcept -> Far;
auto MephCastSkill(int32_t roll) noexcept -> int32_t;
auto MephClearsToggle(int32_t roll, int32_t bonus) noexcept -> bool;
auto MephState3(int32_t roll1, int32_t roll2, int32_t bonus) noexcept -> Three;
auto MephNextState(int32_t incoming, int32_t counterAfter) noexcept -> int32_t;
auto IzualMelee(int32_t roll, int32_t p1) noexcept -> Izual;
auto IzualApproaches(int32_t roll, int32_t p2) noexcept -> bool;
auto IzualCasts(int32_t roll, int32_t p3, int32_t dist) noexcept -> bool;
auto IzualFollows(int32_t dist) noexcept -> bool;
}  // namespace ai102hard

namespace {
int g_failures = 0;
void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}
}  // namespace

int main() {
	using namespace ai102hard;
	Check(MephBonus(100) == 0 && MephBonus(50) == 10 && MephBonus(0) == 20 && MephBonus(120) == 0, "bonus (100 - life%) / 5, never negative");
	Check(MephMeleeToState2(10) && !MephMeleeToState2(11), "melee: roll <= 10 starts state 2 (constant 10, not D2R aip1)");
	Check(MephNeedsRollForState1(20, 4) && !MephNeedsRollForState1(21, 4) && !MephNeedsRollForState1(20, 5), "state 1 needs life <= 20 and dist < 5");
	Check(MephState1(39) && !MephState1(40), "state 1 on roll < 40");
	Check(MephState2(49, 0) && !MephState2(50, 0) && MephState2(69, 20) && !MephState2(70, 20), "state 2 on roll < bonus + 50");
	Check(MephFar(65, 0, 0) == Far::Idle && MephFar(64, 65, 5) == Far::Approach && MephFar(64, 65, 6) == Far::Strike &&
	          MephFar(64, 64, 1) == Far::Strike,
	      "far action: idle on >= 65, walk in on a second >= 65 within 5, else strike");
	Check(MephCastSkill(0) == SkillPrimeBolt && MephCastSkill(32) == SkillPrimeBolt && MephCastSkill(33) == SkillPrimeLightning &&
	          MephCastSkill(65) == SkillPrimeLightning && MephCastSkill(66) == SkillMephistoMissile && MephCastSkill(99) == SkillMephistoMissile,
	      "state 2 cast: a third each of 186, 185, 334");
	Check(MephClearsToggle(29, 20) && !MephClearsToggle(30, 20) && MephClearsToggle(49, 0) && !MephClearsToggle(50, 0), "toggle clears on roll < 50 - bonus");
	Check(MephState3(80, 0, 0) == Three::Walk && MephState3(79, 79, 0) == Three::Melee && MephState3(79, 80, 0) == Three::Nova &&
	          MephState3(99, 59, 20) == Three::Melee && MephState3(99, 60, 20) == Three::Nova && MephState3(100, 0, 20) == Three::Walk,
	      "state 3: walk past bonus + 80, attack under 80 - bonus, else the nova");
	Check(MephNextState(2, 1) == 2 && MephNextState(2, 0) == 0 && MephNextState(0, 3) == 0, "state 2 keeps itself until its counter is spent");
	Check(IzualMelee(34, 35) == Izual::Attack && IzualMelee(35, 35) == Izual::Idle, "Izual in melee: attack on roll < aip1, else idle");
	Check(IzualApproaches(49, 50) && !IzualApproaches(50, 50), "Izual approaches on roll < aip2");
	Check(IzualCasts(65, 66, 9) && !IzualCasts(66, 66, 9) && !IzualCasts(0, 66, 10), "Izual casts on roll < aip3 within 10");
	Check(IzualFollows(11) && !IzualFollows(10), "Izual follows past 10");
	// Registered entries: nine of its own, nine shared ones and the record offsets, every own pattern well formed
	const auto uses = own_sigs::UsesOf("ai102hard");
	Check(uses.size() == 18, "ai102hard registered eighteen entries in its uses");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
