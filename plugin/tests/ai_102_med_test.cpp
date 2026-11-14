// ai_102_med: the BaalThrone notification decision (1.09d against D2R), as a pure function.
#include <cstdint>
#include <cstdio>

namespace ai102med {
auto ThroneNotifies(int32_t before, int32_t after) noexcept -> bool;
}

int main() {
	int failures = 0;
	const auto check = [&](bool ok, const char* what) {
		if (!ok) {
			std::printf("FAIL: %s\n", what);
			++failures;
		}
	};
	check(ai102med::ThroneNotifies(4, 5), "step 4 -> 5 notifies");
	check(!ai102med::ThroneNotifies(3, 4), "step 3 -> 4 does not");
	check(!ai102med::ThroneNotifies(5, 5), "step 5 staying does not");
	check(!ai102med::ThroneNotifies(4, 4), "step 4 staying does not");
	check(!ai102med::ThroneNotifies(5, 6), "step 5 -> 6 does not");
	return failures == 0 ? 0 : 1;
}
