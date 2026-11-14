// ai_100_med1: the pure decisions of SandRaider, PantherWoman and FallenShaman (#256).
#include <cstdint>
#include <cstdio>

namespace ai100med1 {
constexpr int32_t SandRegroupCap = 10;
auto SandOverlayNow(int32_t s14, int32_t p5) noexcept -> bool;
auto SandEnraged(int32_t s14, int32_t p5) noexcept -> bool;
auto SandRegroups(int32_t s1c, int32_t lifePct, int32_t p1) noexcept -> bool;
auto SandCircles(int32_t roll, int32_t p2, int32_t s18, int32_t dist) noexcept -> bool;
auto SandResets(int32_t s14, int32_t p5) noexcept -> bool;
auto SandIdleFrames(int32_t p4, int32_t aidel) noexcept -> int32_t;
auto SandCandidate(bool isSelf, int32_t type, bool skip, bool dead, int32_t dist, int32_t best) noexcept -> bool;
auto PantherRunsIn(int32_t roll, int32_t p1) noexcept -> bool;
auto PantherWanders(int32_t roll, int32_t p5) noexcept -> bool;
auto PantherFollows(bool found, int32_t dist, int32_t p3) noexcept -> bool;
auto PantherCandidate(bool isSelf, int32_t type, bool sameClass, bool dead, int32_t dist, int32_t best) noexcept -> bool;
auto ShamanHasCorpse(bool found, int32_t count) noexcept -> bool;
auto ShamanFires(bool haveTarget, int32_t dist) noexcept -> bool;
auto ShamanFiresOther(bool found, int32_t dist) noexcept -> bool;
}  // namespace ai100med1

namespace {
int g_failures = 0;
void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}
}  // namespace

int main() {
	using namespace ai100med1;
	Check(SandRegroupCap == 10, "SandRaider regroup cap is 10 (D2R 7)");
	Check(SandRegroups(9, 49, 50) && !SandRegroups(10, 49, 50) && !SandRegroups(0, 50, 50), "regroup: fewer than 10 tries, life below P1");
	Check(SandOverlayNow(18, 18) && !SandOverlayNow(17, 18) && SandEnraged(19, 18) && !SandEnraged(18, 18), "overlay at P5, enraged past it");
	Check(SandResets(25, 18) && !SandResets(24, 18), "cycle resets past P5 + 6 (D2R max(24, P5 + 6))");
	Check(SandCircles(69, 70, 0, 4) && !SandCircles(70, 70, 0, 4) && !SandCircles(0, 70, 0, 3), "circle: dist > 3, roll < P2");
	Check(SandCircles(34, 70, 1, 4) && !SandCircles(35, 70, 1, 4), "circle while enraged: roll < P2 - 35");
	Check(!SandCircles(0, 10, 1, 9), "P2 = 10 enraged never circles (signed compare, 1.09d would wrap)");
	Check(SandIdleFrames(15, 3) == 15 && SandIdleFrames(0, 3) == 4, "idle P4 frames, D2R aidel + 1 without a P4");
	Check(SandCandidate(false, 1, false, false, 3, 100) && !SandCandidate(false, 1, false, false, 2, 100), "regroup target is 3 or more away");
	Check(!SandCandidate(true, 1, false, false, 9, 100) && !SandCandidate(false, 2, false, false, 9, 100) &&
	          !SandCandidate(false, 1, true, false, 9, 100) && !SandCandidate(false, 1, false, true, 9, 100) &&
	          !SandCandidate(false, 1, false, false, 100, 100),
	      "regroup target: not self, a monster, not skipped, alive, nearer than best");
	Check(PantherRunsIn(69, 70) && !PantherRunsIn(70, 70), "Panther runs in below P1");
	Check(PantherWanders(14, 15) && !PantherWanders(15, 15) && !PantherWanders(0, 0), "Panther wanders below P5 (D2R fixed 25)");
	Check(PantherFollows(true, 9, 8) && !PantherFollows(true, 8, 8) && !PantherFollows(false, 99, 8), "Panther follows when farther than P3");
	Check(PantherCandidate(false, 1, true, false, 5, 9) && !PantherCandidate(true, 1, true, false, 5, 9) &&
	          !PantherCandidate(false, 1, false, false, 5, 9) && !PantherCandidate(false, 1, true, true, 5, 9) &&
	          !PantherCandidate(false, 1, true, false, 9, 9),
	      "Panther pack member: not self, same class, alive, nearer");
	Check(ShamanHasCorpse(true, 1) && !ShamanHasCorpse(true, 0) && !ShamanHasCorpse(false, 1), "Shaman needs a corpse and a count");
	Check(ShamanFires(true, 14) && !ShamanFires(true, 15) && !ShamanFires(false, 1), "Shaman fires under 15 at its target");
	Check(ShamanFiresOther(true, 14) && !ShamanFiresOther(true, 15) && !ShamanFiresOther(false, 1), "Shaman fires under 15 at the nearest");
	return g_failures == 0 ? 0 : 1;
}
