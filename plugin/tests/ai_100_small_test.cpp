// ai_100_small: the byte patches and the Vulture delay of the ai100small part (#255).
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace ai_100_small {
struct Patch {
	uint64_t rva;
	uint8_t expected[3];
	uint8_t patched[3];
	uint8_t size;
	const char* what;
};
extern const Patch Patches[];
extern const size_t PatchCount;
extern const uint32_t VultureRollBound;
auto VultureDelay(uint32_t roll, uint32_t difficulty) noexcept -> int32_t;
auto NeedsDelay(int32_t modeBefore, int32_t modeAfter, bool near) noexcept -> bool;
}  // namespace ai_100_small

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace ai_100_small;
	Check(PatchCount == 3, "three byte patches: MaggotLarva, Brute, Arach");
	for (size_t i = 0; i < PatchCount; ++i) {
		const auto& p = Patches[i];
		bool differs = false;
		for (int k = 0; k < p.size; ++k) {
			differs |= p.expected[k] != p.patched[k];
		}
		Check(p.size >= 2 && p.size <= 3 && differs, p.what);
	}
	Check(Patches[0].patched[0] == 0x90 && Patches[0].patched[1] == 0x90, "MaggotLarva: the forced-idle jnz is two nops");
	Check(Patches[1].expected[0] == 0x7d && Patches[1].patched[0] == 0xeb && Patches[1].patched[1] == Patches[1].expected[1],
	      "Brute: jge becomes jmp to the same target");
	Check(Patches[2].patched[0] == 0x33 && Patches[2].patched[1] == 0xc9, "Arach: the think count is read as 0 (xor ecx,ecx)");
	// 1.09d: rand(7) + 0x11 - 2 * the difficulty byte
	Check(VultureDelay(0, 0) == 17 && VultureDelay(VultureRollBound - 1, 0) == 23 && VultureRollBound == 7, "Vulture delay, Normal: 17 to 23 frames");
	Check(VultureDelay(0, 2) == 13 && VultureDelay(VultureRollBound - 1, 2) == 19, "Vulture delay, Hell: 13 to 19 frames");
	Check(NeedsDelay(1, 4, true), "a near unit turned to the attack mode gets the delay");
	Check(!NeedsDelay(1, 4, false), "not near: no delay");
	Check(!NeedsDelay(1, 1, true), "no attack started: no delay");
	Check(!NeedsDelay(4, 4, true), "already attacking: no delay");
	return g_failures;
}
