// mana_burn: 1.09d's drain (4 x physical damage x the difficulty's percent), the Extra Strong order, the table check and the
// registered signature entries (#354).
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace mana_burn {
struct Range {
	int32_t min;
	int32_t max;
};
auto Percent(uint32_t difficulty) noexcept -> int32_t;
auto HasManaBurn(const uint8_t* mods) noexcept -> bool;
auto StrongFirst(const uint8_t* mods) noexcept -> bool;
auto Drain(Range own, Range damage, bool strongFirst, int32_t percent) noexcept -> Range;
auto LoopTable(const uint8_t* image, uint64_t loop) noexcept -> uint64_t;
}  // namespace mana_burn

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

auto Is(mana_burn::Range r, int32_t min, int32_t max) -> bool {
	return r.min == min && r.max == max;
}

}  // namespace

int main() {
	using namespace mana_burn;
	Check(Percent(0) == 90 && Percent(1) == 75 && Percent(2) == 66, "UniqueDamageBonus 90, 75, 66");
	Check(Is(Drain({0, 0}, {10, 20}, false, 90), 36, 72), "Normal: 10..20 damage drains 36..72 mana");
	Check(Is(Drain({0, 0}, {10, 20}, false, 66), 26, 52), "Hell: 10..20 damage drains 26..52 mana");
	Check(Is(Drain({5, 10}, {10, 20}, false, 90), 40, 81), "the attack's own drain is added before the percent");
	Check(Is(Drain({0, 0}, {10, 20}, true, 90), 64, 129), "Extra Strong first: 18..36 damage drains 64..129 mana");
	Check(Is(Drain({3, 4}, {0, 0}, true, 90), 3, 4), "a mode without damage keeps its own drain");
	Check(Is(Drain({0, 0}, {2000000, 4000000}, true, 90), 12960000, 25920000), "a missile's 1/256 units do not overflow");

	const uint8_t strongFirst[9] = {5, 25}, burnFirst[9] = {25, 5}, burn[9] = {17, 9, 25}, none[9] = {5, 17};
	Check(StrongFirst(strongFirst) && !StrongFirst(burnFirst) && !StrongFirst(burn) && !StrongFirst(nullptr), "the mod order counts");
	Check(HasManaBurn(burn) && !HasManaBurn(none) && !HasManaBurn(nullptr), "Mana Burn is found among the 9 mods");

	uint8_t image[0x100] = {};
	const uint8_t lea[] = {0x4c, 0x8d, 0x3d, 0x10, 0x20, 0x00, 0x00};  // at 0x10 + 0x45: lea r15, [rip+0x2010]
	for (int i = 0; i < 7; ++i) {
		image[0x55 + i] = lea[i];
	}
	Check(LoopTable(image, 0x10) == 0x206c, "the table the slot 0 loop reads");
	image[0x57] = 0x05;
	Check(LoopTable(image, 0x10) == 0, "another instruction there: no table, the part fails");

	const auto uses = own_sigs::UsesOf("manaburn");
	bool parsed = uses.size() == 7;
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "seven entries in its uses, every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
