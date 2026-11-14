// ai_101_med: the decisions of the 1.09d think functions of CorruptArcher, CorruptLancer, Megademon, FrogDemon and Regurgitator.
#include <cstdint>
#include <cstdio>

namespace ai101med {
enum class FrogContact { Melee4, Melee5, Strike3, Approach, Idle };
enum class FrogFar { Melee5, Back4, Strike4 };
auto IsClassOf109d(int32_t classId) noexcept -> bool;
auto ArcherRetreatPct(int32_t p4, int32_t difficulty) noexcept -> int32_t;
auto ArcherRunDist(int32_t difficulty) noexcept -> int32_t;
auto LancerChargePct(int32_t difficulty) noexcept -> int32_t;
auto FrogContactStep(int32_t roll, int32_t p1) noexcept -> FrogContact;
auto FrogFarStep(int32_t dist, int32_t roll, int32_t p2) noexcept -> FrogFar;
auto FrogDives(int32_t dist) noexcept -> bool;
auto RegArrivedAtCorpse(int32_t dist) noexcept -> bool;
auto RegRetries(int32_t field) noexcept -> bool;
auto RegFieldAfterRetry(int32_t field) noexcept -> int32_t;
auto RegSearchState(bool found) noexcept -> int32_t;
auto RegSearchStarts(int32_t state) noexcept -> bool;
}  // namespace ai101med

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace ai101med;

	Check(IsClassOf109d(0) && IsClassOf109d(575), "class gate: 1.09d classes 0..575");
	Check(!IsClassOf109d(576) && !IsClassOf109d(-1), "class gate: D2R-only classes keep D2R's think");

	Check(ArcherRetreatPct(20, 0) == 20 && ArcherRetreatPct(20, 2) == 40, "archer: retreat roll is aip4 + 10 per difficulty");
	Check(ArcherRunDist(0) == 20 && ArcherRunDist(1) == 17 && ArcherRunDist(2) == 14, "archer: run-in distance 20 - 3 per difficulty");

	Check(LancerChargePct(0) == 0 && LancerChargePct(1) == 15 && LancerChargePct(2) == 30, "lancer: charge roll 15 per difficulty");

	// FrogDemon with aip1 = 60: the cumulative bands 0-59 melee 4, 60-79 melee 5, 80-84 strike 3, 85-89 approach, 90+ idle.
	Check(FrogContactStep(0, 60) == FrogContact::Melee4 && FrogContactStep(59, 60) == FrogContact::Melee4, "frog contact: below aip1 melee 4");
	Check(FrogContactStep(60, 60) == FrogContact::Melee5 && FrogContactStep(79, 60) == FrogContact::Melee5, "frog contact: next 20 melee 5");
	Check(FrogContactStep(80, 60) == FrogContact::Strike3 && FrogContactStep(84, 60) == FrogContact::Strike3, "frog contact: next 5 strike 3");
	Check(FrogContactStep(85, 60) == FrogContact::Approach && FrogContactStep(89, 60) == FrogContact::Approach, "frog contact: next 5 approach");
	Check(FrogContactStep(90, 60) == FrogContact::Idle && FrogContactStep(99, 60) == FrogContact::Idle, "frog contact: the rest idles 0x19");
	Check(FrogFarStep(11, 44, 45) == FrogFar::Melee5, "frog far: dist < 12 and roll < aip2 melee 5");
	Check(FrogFarStep(12, 44, 45) == FrogFar::Back4, "frog far: dist 12 skips the melee roll, roll < 66 steps back");
	Check(FrogFarStep(5, 50, 45) == FrogFar::Back4 && FrogFarStep(5, 65, 45) == FrogFar::Back4, "frog far: 45..65 steps back 4");
	Check(FrogFarStep(5, 66, 45) == FrogFar::Strike4 && FrogFarStep(30, 99, 45) == FrogFar::Strike4, "frog far: 66+ strikes 4");
	Check(FrogDives(0x21) && !FrogDives(0x20), "frog: submerged dives past 0x20 only (D2R 0xc)");

	Check(RegArrivedAtCorpse(2) && !RegArrivedAtCorpse(3), "regurgitator: at the corpse within 2 (D2R 4)");
	Check(RegRetries(5) && !RegRetries(6), "regurgitator: at most 6 retries");
	// 1.09d's shared field: the retry also moves the corpse id up by one.
	Check(RegFieldAfterRetry(1000) == 1001, "regurgitator: a retry adds 1 to the shared id/count field (1.09d quirk)");
	Check(RegSearchState(true) == 2 && RegSearchState(false) == 0, "regurgitator: the search ends in state 2 or back at 0");
	Check(RegSearchStarts(0) && RegSearchStarts(1) && !RegSearchStarts(2) && !RegSearchStarts(3), "regurgitator: the aip5 roll searches in states 0 and 1");

	std::printf("%d failure(s)\n", g_failures);
	return g_failures;
}
