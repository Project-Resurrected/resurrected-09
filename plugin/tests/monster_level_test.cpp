// monster_level: the flag byte and the 1.09d level pick.
#include <cstdint>
#include <cstdio>

namespace monster_level {
auto WithNoRatio(uint8_t flags) noexcept -> uint8_t;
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
	Check(WithNoRatio(0x00) == 0x04, "noRatio is bit 4 of the flag byte");
	Check(WithNoRatio(0x42) == 0x46, "other flags (boss 0x40) are kept");
	Check(WithNoRatio(0x04) == 0x04, "setting it twice changes nothing");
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
