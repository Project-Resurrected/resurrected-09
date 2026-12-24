// missile_skill: which skill levels name a missile, and the part's signature entries.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace missileskill {
auto MissileFor(int32_t level) noexcept -> int32_t;
}  // namespace missileskill

int main() {
	using missileskill::MissileFor;
	int failures = 0;
	const auto check = [&failures](bool ok, const char* what) {
		std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
		failures += ok ? 0 : 1;
	};
	check(MissileFor(170) == 170 && MissileFor(277) == 277 && MissileFor(323) == 323 && MissileFor(326) == 326,
	      "the levels the AIs set name their missile");
	check(MissileFor(277 & 0xff) == 277 && MissileFor(323 & 0xff) == 323 && MissileFor(326 & 0xff) == 326,
	      "a level cut to a byte on the way to the client names the same missile");
	check(MissileFor(1) == -1 && MissileFor(0) == -1 && MissileFor(20) == -1 && MissileFor(327) == -1, "any other level keeps D2R");
	check(own_sigs::UsesOf("missileskill").size() == 5, "missileskill registered five entries in its uses");
	return failures == 0 ? 0 : 1;
}
