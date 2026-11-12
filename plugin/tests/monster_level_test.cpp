// monster_level: the flag byte, the table sweep, the element store patch table and the 1.09d level pick.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace monster_level {
struct ElementalStore {
	uint64_t rva;
	uint8_t expected[4];
	uint8_t patched[4];
};
extern const ElementalStore ElementalStores[6];
auto WithNoRatio(uint8_t flags) noexcept -> uint8_t;
auto SetNoRatioAll(uint8_t* base, uint64_t count) noexcept -> uint64_t;
auto ClassicLevel(const int16_t (&levels)[3], int difficulty, bool pet) noexcept -> int;
}  // namespace monster_level

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace monster_level;
	const int16_t levels[3] = {5, 38, 69};
	Check(WithNoRatio(0x00) == 0x04, "noRatio is mask 0x04 (bit 2) of the flag byte");
	Check(WithNoRatio(0x42) == 0x46, "other flags (boss 0x40) are kept");
	Check(WithNoRatio(0x04) == 0x04, "setting it twice changes nothing");

	// the table sweep: 5 records of 0x1fc bytes, flag byte at +0x3c; two already have it
	std::vector<uint8_t> table(5 * 0x1fc, 0);
	table[1 * 0x1fc + 0x3c] = 0x04;
	table[2 * 0x1fc + 0x3c] = 0x42;
	table[3 * 0x1fc + 0x3d] = 0xaa;  // the next byte is not touched
	Check(SetNoRatioAll(table.data(), 5) == 4, "the sweep changes the 4 records that lacked the flag");
	bool all = true;
	for (int i = 0; i < 5; ++i) {
		all = all && (table[i * 0x1fc + 0x3c] & 0x04) != 0;
	}
	Check(all, "every record has noRatio after the sweep");
	Check(table[2 * 0x1fc + 0x3c] == 0x46 && table[3 * 0x1fc + 0x3d] == 0xaa, "the sweep keeps the other bits and bytes");
	Check(SetNoRatioAll(table.data(), 5) == 0, "a second sweep changes nothing");

	// the element store patches: min and max of El1 to El3, disp8 0x24 -> 0x2c and 0x28 -> 0x30, nothing else
	bool shape = true;
	for (int i = 0; i < 6; ++i) {
		const ElementalStore& s = ElementalStores[i];
		shape = shape && s.expected[0] == s.patched[0] && s.expected[1] == s.patched[1] && s.expected[2] == s.patched[2];
		shape = shape && s.expected[1] == 0x89 && s.expected[2] == 0x41;  // mov [r9+disp8], reg
		const bool min = i % 2 == 0;
		shape = shape && s.expected[3] == (min ? 0x24 : 0x28) && s.patched[3] == (min ? 0x2c : 0x30);
	}
	Check(shape, "each element store changes only its disp8: 0x24 -> 0x2c (min), 0x28 -> 0x30 (max)");
	Check(ElementalStores[0].rva == 0x3a3018 && ElementalStores[1].rva == 0x3a3025 && ElementalStores[2].rva == 0x3a313c &&
	          ElementalStores[3].rva == 0x3a3149 && ElementalStores[4].rva == 0x3a3261 && ElementalStores[5].rva == 0x3a326e,
	      "the six sites are the El1, El2 and El3 noRatio stores of 0x3a26c0");

	Check(ClassicLevel(levels, 0, false) == 5, "Normal reads Level");
	Check(ClassicLevel(levels, 1, false) == 38, "Nightmare reads Level(N)");
	Check(ClassicLevel(levels, 2, false) == 69, "Hell reads Level(H)");
	Check(ClassicLevel(levels, 2, true) == 5, "a hireling or pet reads Level in every difficulty");
	Check(ClassicLevel(levels, 7, false) == 69, "a difficulty above 2 reads Hell's");
	Check(ClassicLevel(levels, -1, false) == 5, "a negative difficulty reads Normal's");
	const int16_t wide[3] = {1, 300, 0};
	Check(ClassicLevel(wide, 1, false) == 44, "the level is truncated to a byte as 1.09d stores it");
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
