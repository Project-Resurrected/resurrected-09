// ai_cast: the idle after a failed cast (SandMaggot 30, 1.09d; every other caller keeps D2R's 10).
#include <cstdint>
#include <cstdio>

namespace ai_cast {
auto FailedCastIdle(bool inSandMaggot, bool started) noexcept -> int32_t;
}

int main() {
	using ai_cast::FailedCastIdle;
	int failures = 0;
	auto check = [&](bool ok, const char* what) {
		std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
		failures += ok ? 0 : 1;
	};
	check(FailedCastIdle(true, false) == 30, "SandMaggot, cast failed: 30 frames");
	check(FailedCastIdle(true, true) == 0, "SandMaggot, cast started: nothing changed");
	check(FailedCastIdle(false, false) == 0, "other caller (Scarab, BloodRaven), cast failed: D2R's 10 stays");
	check(FailedCastIdle(false, true) == 0, "other caller, cast started: nothing changed");
	return failures == 0 ? 0 : 1;
}
