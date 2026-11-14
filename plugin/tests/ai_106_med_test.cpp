// ai_106_med: the GoodNpcRanged decision (1.09d against D2R), as pure functions.
#include <cstdint>
#include <cstdio>

namespace ai106med {
auto RangedModeD2r(bool gate, int32_t aip2, int32_t aip3) noexcept -> int32_t;
auto RangedMode109d() noexcept -> int32_t;
auto GateDiverts(bool gate) noexcept -> bool;
auto CreeperSpawns109d(bool spawned) noexcept -> bool;
auto CreeperSpawnsD2r(bool spawned, int32_t skill68, int32_t global) noexcept -> bool;
}  // namespace ai106med

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace ai106med;

	Check(RangedModeD2r(false, 0, 0) == 4, "D2R GoodNpcRanged, gate clear: plain attack mode 4");
	Check(RangedModeD2r(true, 0, 0) == 0, "D2R GoodNpcRanged, gate set, Scout's aip2 0 aip3 0: mode 0 (the bug the patch removes)");
	Check(RangedModeD2r(true, 0, 7) == 7, "D2R GoodNpcRanged, gate set, aip2 0: mode aip3");
	Check(RangedMode109d() == 4, "1.09d GoodNpcRanged: mode 4 whatever the flags");
	Check(GateDiverts(true) && !GateDiverts(false), "the patch matters only with the gate bit set");
	Check(CreeperSpawns109d(false) && !CreeperSpawns109d(true), "1.09d BladeCreeper: spawns once, whatever else is alive");
	Check(!CreeperSpawnsD2r(false, 5, 5) && !CreeperSpawnsD2r(false, 5, 3), "D2R BladeCreeper: no spawn while skill +0x68 >= the global count (the gate the patch removes)");
	Check(CreeperSpawnsD2r(false, 3, 5) && !CreeperSpawnsD2r(true, 3, 5) && !CreeperSpawnsD2r(false, -1, 5), "D2R BladeCreeper: spawns once while 0 <= +0x68 < the count");
	return g_failures == 0 ? 0 : 1;
}
