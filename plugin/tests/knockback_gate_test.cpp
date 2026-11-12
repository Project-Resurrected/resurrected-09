// knockback_gate: the jump-table slots and the 0x34ce40 answer of the knockback part (#37, D10).
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace knockback_gate {
struct Slot {
	uint64_t rva;
	uint8_t expected[4];
	uint8_t patched[4];
};
extern const Slot Slots[];
auto Answer(bool original, int32_t mode, bool fromReaction) noexcept -> bool;
}

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

uint32_t Rva(const uint8_t (&b)[4]) { return b[0] | (b[1] << 8) | (b[2] << 16) | (static_cast<uint32_t>(b[3]) << 24); }

}  // namespace

int main() {
	const auto& startWrapper = knockback_gate::Slots[0];
	const auto& moveWrapper = knockback_gate::Slots[1];
	// 0x42bfb0's table is at 0x42c0bc; slot 0x13 is 0x42c0bc + 4 * 0x13 = 0x42c108
	Check(startWrapper.rva == 0x42c0bc + 4 * 0x13, "slot 1 is entry 0x13 of 0x42bfb0's table");
	Check(Rva(startWrapper.expected) == 0x42c085, "slot 1 expects the call into 0x42d700 (0x42c085)");
	Check(Rva(startWrapper.patched) == 0x42c06a, "slot 1 goes to 0x42c06a (xor eax,eax: allowed)");
	// 0x42ced0's table is at 0x42cfc4; slot 0x13 is 0x42cfc4 + 4 * 0x13 = 0x42d010
	Check(moveWrapper.rva == 0x42cfc4 + 4 * 0x13, "slot 2 is entry 0x13 of 0x42ced0's table");
	Check(Rva(moveWrapper.expected) == 0x42cf4d, "slot 2 expects the call into 0x42d700 (0x42cf4d)");
	Check(Rva(moveWrapper.patched) == 0x42cf5c, "slot 2 goes to 0x42cf5c (the code after the gate)");
	// 0x34ce40: D2R's answer is true for mode 0x13; only the reaction function's call is turned to false
	using knockback_gate::Answer;
	Check(!Answer(true, 0x13, true), "reaction function, mode 0x13: false");
	Check(Answer(true, 0x13, false), "another caller, mode 0x13: D2R's true");
	Check(Answer(true, 4, true), "reaction function, mode 4: D2R's true");
	Check(Answer(true, 9, true), "reaction function, mode 9: D2R's true");
	Check(Answer(true, 0xd, true), "reaction function, mode 0xd: D2R's true");
	Check(!Answer(false, 1, true), "reaction function, mode 1: D2R's false");
	return g_failures == 0 ? 0 : 1;
}
