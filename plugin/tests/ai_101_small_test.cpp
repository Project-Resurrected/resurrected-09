// ai_101_small: the pure decisions of the casters and archers part (#261).
#include <cstdint>
#include <cstdio>

namespace ai101small {
auto PantherNear(int32_t flag, int32_t dist) noexcept -> bool;
auto PantherCloseIn(int32_t dist) noexcept -> bool;
auto PantherSearch(bool haveTarget, int32_t dist) noexcept -> bool;
auto LimbNear(int32_t flag, int32_t dist, int32_t aip6) noexcept -> bool;
auto LimbClassRolls(int32_t cls) noexcept -> bool;
auto HeadContact(int32_t flag) noexcept -> bool;
auto HeadNeedsRoll(int32_t flag, bool haveTarget) noexcept -> bool;
auto MageRetreatPct(int32_t difficulty) noexcept -> int32_t;
auto FetishNoTarget(const void* target) noexcept -> bool;
auto FingerSpeed(int32_t a, int32_t b) noexcept -> int32_t;
auto FingerKeepsFleeing(int32_t life, int32_t aip3, int32_t roll, int32_t flees) noexcept -> bool;
}  // namespace ai101small

namespace {
int g_failures = 0;
void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}
}  // namespace

int main() {
	using namespace ai101small;
	Check(PantherNear(1, 20) && PantherNear(0, 7) && !PantherNear(0, 8), "Panther flees on contact or dist < 8");
	Check(!PantherCloseIn(12) && PantherCloseIn(13), "Panther closes in above 12");
	Check(PantherSearch(false, 5) && PantherSearch(true, 30) && !PantherSearch(true, 29), "Panther searches without a target or from 30");
	Check(LimbNear(1, 50, 12) && LimbNear(0, 11, 12) && !LimbNear(0, 12, 12), "Tentacle is near on contact or dist < aip6");
	Check(LimbClassRolls(0xe) && !LimbClassRolls(0xd), "only class 0xe rolls the 5%");
	Check(HeadContact(1) && !HeadContact(0), "TentacleHead casts on contact");
	Check(HeadNeedsRoll(0, true) && !HeadNeedsRoll(0, false) && !HeadNeedsRoll(1, true), "TentacleHead rolls 75% without contact, with a target");
	Check(MageRetreatPct(0) == 0 && MageRetreatPct(1) == 30 && MageRetreatPct(2) == 50, "SkeletonMage retreat 0/30/50 by difficulty");
	Check(MageRetreatPct(9) == 50 && MageRetreatPct(-1) == 0, "SkeletonMage difficulty is clamped");
	int x = 0;
	Check(FetishNoTarget(nullptr) && !FetishNoTarget(&x), "Fetish idles without a target");
	Check(FingerSpeed(0, 50) == 0 && FingerSpeed(100, 50) == 0 && FingerSpeed(100, 150) == 50 && FingerSpeed(100, 900) == 0x78,
	      "FingerMage speed 0..0x78");
	Check(FingerKeepsFleeing(10, 30, 25, 4) && !FingerKeepsFleeing(10, 30, 24, 0) && !FingerKeepsFleeing(10, 30, 50, 5) &&
	          !FingerKeepsFleeing(31, 30, 50, 0),
	      "FingerMage keeps fleeing: life <= aip3, roll >= 25, fewer than 5 flees");
	return g_failures == 0 ? 0 : 1;
}
