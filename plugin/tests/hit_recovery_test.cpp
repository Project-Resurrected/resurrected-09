// hit_recovery::Answer: 1.09d's rule for a player in get-hit or block (#38).
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace hit_recovery {
auto Answer(int32_t original, int32_t currentMode, int32_t requested, bool timerPending) noexcept -> int32_t;
}

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using hit_recovery::Answer;
	for (int mode : {4, 9}) {
		for (int req : {7, 8, 10, 11, 12, 13, 14, 15, 16, 18, 4, 9, 0xd}) {
			Check(Answer(0, mode, req, true) == 1, "D2R accepts in get-hit/block with a mode-end timer: refused");
		}
		for (int req : {2, 3, 6}) {
			Check(Answer(0, mode, req, true) == 4, "walk, run and town walk are buffered as D2R does outside its window");
		}
		for (int req : {0, 1, 5, 0x11}) {
			Check(Answer(0, mode, req, true) == 0, "requested 0, 1, 5, 0x11 stay D2R's (accepted)");
		}
		Check(Answer(0, mode, 7, false) == 0, "no mode-end timer pending: D2R's answer");
		Check(Answer(1, mode, 7, true) == 1, "D2R's refusal stays");
		Check(Answer(4, mode, 2, true) == 4, "D2R's buffering stays");
	}
	for (int mode : {0, 1, 2, 3, 5, 6, 7, 8, 10, 11, 12, 13, 0xd, 0x12, 0x13}) {
		Check(Answer(0, mode, 7, true) == 0, "other current modes (0x13 included) are D2R's");
	}
	return g_failures == 0 ? 0 : 1;
}
