// ai_100_med2: the byte patches and the ClawViper far-branch decisions of the ai100med2 part (#257).
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace ai_100_med2 {
struct Patch {
	uint64_t rva;
	uint8_t expected[19];
	uint8_t patched[19];
	uint8_t size;
	const char* what;
};
extern const Patch Patches[];
extern const size_t PatchCount;
extern const int32_t ClawChargeRange;
enum class ClawStep { Approach, TryCast, Idle };
auto ClawState(int32_t stateWord, int32_t aip6) noexcept -> int32_t;
auto ClawFirst(int32_t approachRoll, int32_t aip2, int32_t dist) noexcept -> ClawStep;
auto ClawCasts(int32_t castRoll, int32_t aip1, bool castable) noexcept -> bool;
}  // namespace ai_100_med2

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace ai_100_med2;
	Check(PatchCount == 4, "four byte patches: GreaterMummy, ThornHulk (jg, idle), PinHead");
	for (size_t i = 0; i < PatchCount; ++i) {
		const auto& p = Patches[i];
		bool nops = true;
		for (int k = 0; k < p.size; ++k) {
			nops &= p.patched[k] == 0x90;
		}
		Check(p.size >= 2 && p.size <= 19 && (nops || i == 2), p.what);
	}
	Check(Patches[0].expected[0] == 0x7d && Patches[0].size == 2, "GreaterMummy: the jge past the strafe (rand >= 50 idles 6) is nopped");
	Check(Patches[1].expected[0] == 0x0f && Patches[1].expected[1] == 0x8f && Patches[1].size == 6,
	      "ThornHulk: the jg on the cooldown (ctrl +0x48 > 0) is nopped");
	// ThornHulk idle: the first cast becomes AiIdle(game, unit, 1) (mov r8d,1 .. call 0x4a6d10) and jumps to 0x5b5a38 (count = aip6)
	const auto& idle = Patches[2];
	Check(idle.rva == 0x5b59d8 && idle.size == 19 && idle.patched[0] == 0x41 && idle.patched[1] == 0xb8 && idle.patched[2] == 1 &&
	          idle.patched[12] == 0xe8 && idle.patched[13] == 0x27 && idle.patched[14] == 0x13 && idle.patched[15] == 0xef &&
	          idle.patched[16] == 0xff && idle.patched[17] == 0xeb && idle.patched[18] == 0x4d,
	      "ThornHulk: the first cast of the burst is AiIdle(1) then a jump to the count store");
	Check(Patches[3].expected[0] == 0x74 && Patches[3].size == 2, "PinHead: the je that skips the P1 gate on the first near think is nopped");

	// ClawViper far branch, 1.09d 0x9429a: rand < P3 approaches, else dist < 8 rolls P4 for the Charge, else idle P5.
	Check(ClawFirst(49, 50, 20) == ClawStep::Approach && ClawFirst(0, 1, 2) == ClawStep::Approach, "approach when the roll is below aip2");
	Check(ClawFirst(50, 50, 7) == ClawStep::TryCast, "roll at aip2 does not approach; dist 7 rolls the charge");
	Check(ClawChargeRange == 8 && ClawFirst(99, 50, 8) == ClawStep::Idle, "dist 8 is out of charge range: idle");
	Check(ClawCasts(39, 40, true) && !ClawCasts(40, 40, true), "charge when roll < aip1 (P4)");
	Check(!ClawCasts(0, 40, false), "no charge when the skill cannot be cast");
	// state: D2R clears after a cast when aip6 is set (1.09d: always 0x5a); 2 picks 0x5b
	Check(ClawState(1, 1) == 0x5a && ClawState(1, 2) == 0x5b, "charge state 0x5a, 0x5b for aip6 2");
	Check(ClawState(0, 1) == 0 && ClawState(1, 0) == 0, "no state word or no aip6: nothing to clear");
	return g_failures;
}
