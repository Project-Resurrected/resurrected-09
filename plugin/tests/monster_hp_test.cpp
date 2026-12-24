// monster_hp: 1.09d's life and experience percents by player count, the registered signature entries, its life formula, and the fail-closed byte checks.
#include "own_sigs.h"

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
auto ExpPercent(int players) noexcept -> int32_t;
auto BlockExpPercent(int32_t helper, int32_t count, int32_t was) noexcept -> int32_t;
auto ScaledHp(int32_t hp, int32_t pct) noexcept -> int32_t;
auto SitesMatch(const uint8_t* image, int* bad) noexcept -> bool;
auto BlockPercent(int32_t helper, int32_t count, int32_t was) noexcept -> int32_t;
auto BytesAt(const uint8_t* image, uint64_t rva, const uint8_t* bytes, size_t size) noexcept -> bool;
extern const uint8_t CountBytes[78];
extern const uint8_t SetPlayersBytes[19];
constexpr uint64_t CountRva = 0x4251e0;
constexpr uint64_t SetPlayersRva = 0x425a60;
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

	// the experience percent: the second dword of the same rows
	const int32_t exp[9] = {0, 0, 75, 150, 225, 275, 300, 325, 350};
	bool expTable = true;
	for (int n = 1; n <= 8; ++n) {
		expTable = expTable && ExpPercent(n) == exp[n];
	}
	Check(expTable, "1.09d's experience percent: 1 player 0, then 75, 150, 225, 275, 300, 325, 350 for 2 to 8");
	Check(ExpPercent(0) == 0 && ExpPercent(9) == 350 && ExpPercent(11) == 360, "experience: below 1 none, 9 as 8, then 5 each");
	Check(BlockExpPercent(3, 3, 100) == 150 && BlockExpPercent(1, 8, 0) == 350, "the helper ran: 1.09d's experience percent for the game's count");
	Check(BlockExpPercent(0, 5, 77) == 77, "a block the helper did not fill keeps its experience percent");

	// the per-player damage step: the entry's pattern has the patched je (74 25) at `at`
	const auto uses = own_sigs::UsesOf("monhp");
	Check(uses.size() == 3, "monhp registered 3 entries in its uses");
	uint8_t pattern[sigscan::MaxPattern];
	bool fixedByte[sigscan::MaxPattern];
	const int length = uses.empty() ? 0 : sigscan::Parse(uses[0]->pattern, pattern, fixedByte);
	Check(length > 15 && uses[0]->at == 14 && pattern[14] == 0x74 && pattern[15] == 0x25, "the damage step's patch site is its je +0x25");

	// ScaledHp: hp + hp * pct / 100 in 1.09d's life * 256 units
	Check(ScaledHp(100 * 256, 0) == 100 * 256, "no bonus leaves the life");
	Check(ScaledHp(100 * 256, 100) == 200 * 256, "2 players: twice the life");
	Check(ScaledHp(100 * 256, 200) == 300 * 256, "3 players: three times the life");
	Check(ScaledHp(100 * 256, 525) == 625 * 256, "8 players: 6.25 times the life");
	Check(ScaledHp(1000, 275) == 1000 + 2750, "plain hp * pct / 100 below 100000");
	Check(ScaledHp(100001, 100) == 100001 + 1000 * 100, "above 100000: hp / 100 * pct (integer division first)");
	Check(ScaledHp(0x7ffffff0, 100) == 0x7fffffff, "the sum is capped at 0x7fffffff");
	Check(ScaledHp(5, 100) == 10 && ScaledHp(1, 50) == 1, "small values truncate the added part");

	// BlockPercent: (helper's +0x34, players in the game, D2R's percent)
	Check(BlockPercent(3, 3, 123) == 200, "the helper ran, 3 players: 1.09d's 200 replaces D2R's percent");
	Check(BlockPercent(1, 8, 0) == 525,
	      "an Align monster (the helper wrote 1): the game's 8 players give 525, not the helper's 1");
	Check(BlockPercent(1, 1, 55) == 0, "1 player: no bonus");
	Check(BlockPercent(0, 5, 77) == 77, "a block the helper did not fill (count 0) is left alone");
	Check(BlockPercent(-1, 5, 77) == 77, "a negative helper count is left alone");

	// the whole-function checks of D2R's count and setter
	std::vector<uint8_t> code(0x500000, 0xcc);
	std::memcpy(code.data() + CountRva, CountBytes, sizeof(CountBytes));
	std::memcpy(code.data() + SetPlayersRva, SetPlayersBytes, sizeof(SetPlayersBytes));
	Check(BytesAt(code.data(), CountRva, CountBytes, sizeof(CountBytes)) && sizeof(CountBytes) == 78, "the 78 bytes of 0x4251e0 match");
	Check(BytesAt(code.data(), SetPlayersRva, SetPlayersBytes, sizeof(SetPlayersBytes)) && sizeof(SetPlayersBytes) == 19,
	      "the 19 bytes of the setter 0x425a60 match");
	bool changed = true;
	for (size_t b = 0; b < sizeof(CountBytes); ++b) {
		code[CountRva + b] ^= 0xff;
		changed = changed && !BytesAt(code.data(), CountRva, CountBytes, sizeof(CountBytes));
		code[CountRva + b] ^= 0xff;
	}
	for (size_t b = 0; b < sizeof(SetPlayersBytes); ++b) {
		code[SetPlayersRva + b] ^= 0xff;
		changed = changed && !BytesAt(code.data(), SetPlayersRva, SetPlayersBytes, sizeof(SetPlayersBytes));
		code[SetPlayersRva + b] ^= 0xff;
	}
	Check(changed, "a changed byte in 0x4251e0 or 0x425a60 is refused");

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
