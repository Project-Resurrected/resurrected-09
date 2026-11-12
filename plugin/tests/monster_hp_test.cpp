// monster_hp: 1.09d's life percent by player count, its life formula, and the fail-closed byte checks.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace monster_hp {
struct Site {
	uint64_t rva;
	uint8_t bytes[8];
	uint32_t size;
	const char* what;
};
extern const Site Sites[5];
auto HpPercent(int players) noexcept -> int32_t;
auto ScaledHp(int32_t hp, int32_t pct) noexcept -> int32_t;
auto SitesMatch(const uint8_t* image, int* bad) noexcept -> bool;
auto BlockPercent(int32_t players, int32_t was) noexcept -> int32_t;
}  // namespace monster_hp

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace monster_hp;
	// 1.09d's table at D2Game 0x6fd02d38 (read from the DLL): life percent for 2..8 players
	const int32_t want[9] = {0, 0, 100, 200, 275, 350, 425, 475, 525};
	bool table = true;
	for (int n = 1; n <= 8; ++n) {
		table = table && HpPercent(n) == want[n];
	}
	Check(table, "1.09d's life percent: 1 player 0, then 100, 200, 275, 350, 425, 475, 525 for 2 to 8");
	Check(HpPercent(0) == 0 && HpPercent(-3) == 0, "a count below 1 reads as 1 (no bonus)");
	Check(HpPercent(9) == 525, "a 9th player adds nothing over 8");
	Check(HpPercent(10) == 575 && HpPercent(12) == 675, "past the 9th player: 50 life percent each");

	// ScaledHp: hp + hp * pct / 100 in 1.09d's life * 256 units
	Check(ScaledHp(100 * 256, 0) == 100 * 256, "no bonus leaves the life");
	Check(ScaledHp(100 * 256, 100) == 200 * 256, "2 players: twice the life");
	Check(ScaledHp(100 * 256, 200) == 300 * 256, "3 players: three times the life");
	Check(ScaledHp(100 * 256, 525) == 625 * 256, "8 players: 6.25 times the life");
	Check(ScaledHp(1000, 275) == 1000 + 2750, "plain hp * pct / 100 below 100000");
	Check(ScaledHp(100001, 100) == 100001 + 1000 * 100, "above 100000: hp / 100 * pct (integer division first)");
	Check(ScaledHp(0x7ffffff0, 100) == 0x7fffffff, "the sum is capped at 0x7fffffff");
	Check(ScaledHp(5, 100) == 10 && ScaledHp(1, 50) == 1, "small values truncate the added part");

	// BlockPercent: the helper's block
	Check(BlockPercent(3, 123) == 200, "the helper wrote a count of 3: 1.09d's 200 replaces D2R's percent");
	Check(BlockPercent(1, 55) == 0, "a count of 1: no bonus");
	Check(BlockPercent(0, 77) == 77, "a block the helper did not fill (count 0) is left alone");
	Check(BlockPercent(-1, 77) == 77, "a negative count is left alone");

	// byte checks: all pass on the right bytes, each single-byte change fails closed and names its site
	std::vector<uint8_t> image(0x600000, 0xcc);
	for (const Site& s : Sites) {
		std::memcpy(image.data() + s.rva, s.bytes, s.size);
	}
	int bad = -1;
	Check(SitesMatch(image.data(), &bad), "the expected bytes match");
	bool all = true;
	for (int i = 0; i < 5; ++i) {
		for (uint32_t b = 0; b < Sites[i].size; ++b) {
			image[Sites[i].rva + b] ^= 0xff;
			int where = -1;
			all = all && !SitesMatch(image.data(), &where) && where == i;
			image[Sites[i].rva + b] ^= 0xff;
		}
	}
	Check(all, "a changed byte at any of the 5 sites is refused and names the site");
	const bool pins = Sites[0].rva == 0x543ddc && Sites[1].rva == 0x543e19 && Sites[2].rva == 0x543fca &&
	                  Sites[3].rva == 0x5441cb && Sites[4].rva == 0x5442d2;
	Check(pins, "the sites are the producer's block handoff and the consumer's reads of +0x34, +0x24 and +0x28");
	Check(Sites[3].bytes[3] == 0x24 && Sites[4].bytes[3] == 0x28 && Sites[2].bytes[3] == 0x34,
	      "the consumer reads the life percent at +0x24, the experience percent at +0x28 and the count at +0x34");

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
