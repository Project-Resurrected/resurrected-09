// royal_strike: a bolt makes 1.09d's 6 jumps and no more, and the registered signature entries (#354).
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace royal_strike {
auto Count(int32_t count, int32_t param2) noexcept -> int32_t;
}

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// The hit function: it jumps while the count is above 1, and the new missile has the count less 1
auto Jumps(int32_t param2) -> int {
	int jumps = 0;
	for (int32_t count = royal_strike::Count(0, param2); count > 1 && jumps < 100; count = royal_strike::Count(count - 1, param2)) {
		++jumps;
	}
	return jumps;
}

}  // namespace

int main() {
	Check(royal_strike::Count(0, 6) == 7, "a bolt from the release starts at Param2 + 1");
	Check(royal_strike::Count(1, 6) == 1, "the last jump's missile is not started again");
	Check(Jumps(6) == 6, "Param2 6: six jumps, then it ends");
	Check(Jumps(0) == 0, "Param2 0: no jump");

	const auto uses = own_sigs::UsesOf("royalstrike");
	bool parsed = uses.size() == 5;
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "five entries in its uses, every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
