// curse_immune: a curse's per-stat value against a monster at 100 resist or more (1.09d), and D2R's fifth it replaces.
#include <cstdint>
#include <cstdio>

namespace curse_immune {
auto Covered(int32_t stat) noexcept -> bool;
auto Apply(int32_t stat, int32_t value, bool exempt, int32_t total) noexcept -> int32_t;
auto D2r(int32_t stat, int32_t value, bool exempt, int32_t base) noexcept -> int32_t;
}  // namespace curse_immune

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using curse_immune::Apply;
	using curse_immune::Covered;
	using curse_immune::D2r;
	constexpr int32_t Fire = 0x27;
	constexpr int32_t Cold = 0x2b;

	Check(Covered(0x24) && Covered(0x25) && Covered(0x27) && Covered(0x29) && Covered(0x2b) && Covered(0x2d), "the six resists are covered");
	Check(!Covered(0x26) && !Covered(0x28) && !Covered(0x2a) && !Covered(0x2c) && !Covered(0) && !Covered(0x2e), "the max-resist and other stats are not");

	Check(Apply(Fire, -30, false, 100) == 0, "monster at exactly 100: no reduction (1.09d)");
	Check(Apply(Fire, -30, false, 125) == 0, "monster above 100: no reduction");
	Check(Apply(Fire, -30, false, 99) == -30, "monster at 99: the full reduction");
	Check(Apply(Fire, -30, false, 0) == -30, "monster at 0: the full reduction");
	Check(Apply(Fire, -30, false, -50) == -30, "monster below 0: the full reduction");
	Check(Apply(Fire, -30, true, 100) == -30, "a player or pet at 100: the full reduction (1.09d exempts them)");
	Check(Apply(Cold, 0, false, 100) == 0, "a zero value stays 0");
	Check(Apply(Cold, 25, false, 100) == 25, "a positive value (a bonus) is left alone");
	Check(Apply(0x26, -30, false, 100) == -30, "a stat that is not a resist is left alone");
	Check(Apply(Fire, -1, false, 100) == 0, "a one-point reduction on an immune monster is dropped too");

	Check(D2r(Fire, -30, false, 100) == -6, "D2R: a fifth at base 100 (-30 -> -6)");
	Check(D2r(Fire, -34, false, 100) == -6, "D2R: truncates toward zero (-34 -> -6)");
	Check(D2r(Fire, -4, false, 100) == 0, "D2R: -4 -> 0");
	Check(D2r(Fire, -30, false, 99) == -30, "D2R: base 99 takes the full value");
	Check(D2r(Fire, -30, true, 100) == -30, "D2R: a player takes the full value");
	Check(D2r(Fire, 5, false, 100) == 5, "D2R: a positive value is unchanged");
	Check(D2r(0x26, -30, false, 100) == -30, "D2R: other stats unchanged");
	return g_failures == 0 ? 0 : 1;
}
