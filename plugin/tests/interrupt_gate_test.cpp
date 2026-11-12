// interrupt_gate::Decide: 1.09d's request-gate table for the current modes 0xc, 0xd and 0x12 (#37, D12 and D2).
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace interrupt_gate {
enum class Verdict { Original, Refuse };
auto Decide(int32_t currentMode, int32_t classId, int32_t requested, int32_t skill) noexcept -> Verdict;
}

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using interrupt_gate::Decide;
	using interrupt_gate::Verdict;
	constexpr int Amazon = 0, Sorceress = 1, Paladin = 3;
	// kick (0xc): every request but the four table modes is refused, whoever the class
	for (int req : {2, 3, 4, 7, 8, 9, 10, 0xb, 0xc, 0xd, 0x13}) {
		Check(Decide(0xc, Paladin, req, -1) == Verdict::Refuse, "kick refuses a request");
	}
	for (int req : {0, 1, 5, 0x11}) {
		Check(Decide(0xc, Paladin, req, -1) == Verdict::Original, "kick leaves requested modes 0, 1, 5, 0x11 to D2R");
	}
	// sequence (0x12): only the current skills 0x29, 0xe6, 0x10a pass
	Check(Decide(0x12, Paladin, 4, 0x29) == Verdict::Original, "sequence with skill 0x29 passes");
	Check(Decide(0x12, Paladin, 4, 0xe6) == Verdict::Original, "sequence with skill 0xe6 passes");
	Check(Decide(0x12, Paladin, 4, 0x10a) == Verdict::Original, "sequence with skill 0x10a passes");
	Check(Decide(0x12, Paladin, 4, 0x28) == Verdict::Refuse, "sequence with skill 0x28 refuses");
	Check(Decide(0x12, Paladin, 7, 0x2a) == Verdict::Refuse, "sequence with skill 0x2a refuses");
	Check(Decide(0x12, Paladin, 4, -1) == Verdict::Refuse, "sequence with no current skill refuses");
	Check(Decide(0x12, Paladin, 1, 0x28) == Verdict::Original, "sequence: requested mode 1 is D2R's");
	// Dodge, Avoid, Evade animation (0xd): an Amazon refuses, others are D2R's
	Check(Decide(0xd, Amazon, 4, -1) == Verdict::Refuse, "an Amazon in mode 0xd refuses a get-hit");
	Check(Decide(0xd, Amazon, 2, -1) == Verdict::Refuse, "an Amazon in mode 0xd refuses a walk");
	Check(Decide(0xd, Amazon, 8, -1) == Verdict::Refuse, "an Amazon in mode 0xd refuses an attack");
	Check(Decide(0xd, Amazon, 0x13, -1) == Verdict::Refuse, "an Amazon in mode 0xd refuses a knockback");
	Check(Decide(0xd, Amazon, 0, -1) == Verdict::Original, "an Amazon in mode 0xd: death is D2R's");
	Check(Decide(0xd, Amazon, 0x11, -1) == Verdict::Original, "an Amazon in mode 0xd: requested 0x11 is D2R's");
	Check(Decide(0xd, Sorceress, 4, -1) == Verdict::Original, "a Sorceress in mode 0xd is D2R's (1.09d allows)");
	// every other current mode is D2R's
	constexpr int others[] = {1, 2, 3, 4, 7, 8, 9, 10, 11, 14, 15, 16, 19};
	for (int mode : others) {
		Check(Decide(mode, Amazon, 4, 0x28) == Verdict::Original, "other current modes are D2R's");
	}
	return g_failures == 0 ? 0 : 1;
}
