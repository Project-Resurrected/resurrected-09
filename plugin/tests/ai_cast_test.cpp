// ai_cast: the helper's 10-frame idle after a failed cast (D2R) is dropped inside SandMaggot (its caller's 30/20/25, 1.09d)
// and kept for every other caller.
#include <cstdint>
#include <cstdio>

namespace ai_cast {
auto DropHelperIdle(bool inSandMaggot, bool started) noexcept -> bool;
}

int main() {
	using ai_cast::DropHelperIdle;
	int failures = 0;
	auto check = [&](bool ok, const char* what) {
		std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
		failures += ok ? 0 : 1;
	};
	check(DropHelperIdle(true, false), "SandMaggot, cast failed: the helper's 10 is dropped");
	check(!DropHelperIdle(true, true), "SandMaggot, cast started: nothing changed");
	check(!DropHelperIdle(false, false), "other caller (Scarab, BloodRaven), cast failed: D2R's 10 stays");
	check(!DropHelperIdle(false, true), "other caller, cast started: nothing changed");
	return failures == 0 ? 0 : 1;
}
