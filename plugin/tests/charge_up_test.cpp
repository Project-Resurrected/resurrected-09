// charge_up: when the second call is made, the counter read and the registered signature entries. The expected-bytes
// check itself is D2RLoader's InstallInlineHook; a mismatch leaves the part "FAILED".
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace charge_up {
auto Ours(int32_t skill) noexcept -> bool;
auto Calls(const uint8_t* unit) noexcept -> int32_t;
auto Again(int32_t skill, int32_t callsBefore, uint32_t flagsAfter) noexcept -> bool;
}  // namespace charge_up

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using charge_up::Again;

	Check(Again(259, 0, 0x40) && Again(269, 0, 0x40) && Again(274, 0, 0x40), "one hit marked done: call again");
	Check(!Again(259, 0, 0) && !Again(259, 1, 0x40), "two claws: neither of D2R's two calls adds one");
	Check(!Again(259, -1, 0x40), "no current skill: nothing");
	Check(!Again(254, 0, 0x40) && !Again(255, 0, 0x40), "other skills: nothing");

	uint8_t skill[0x28] = {};
	uint8_t list[0x20] = {};
	uint8_t unit[0x108] = {};
	Check(charge_up::Calls(nullptr) == -1 && charge_up::Calls(unit) == -1, "no skill list: -1");
	skill[0x24] = 1;
	uint8_t* p = skill;
	std::memcpy(list + 0x18, &p, sizeof(p));
	p = list;
	std::memcpy(unit + 0x100, &p, sizeof(p));
	Check(charge_up::Calls(unit) == 1, "the counter at skill+0x24");

	const auto uses = own_sigs::UsesOf("chargeup");
	Check(uses.size() == 2, "chargeup registered two entries");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && sigscan::Parse(e->pattern, bytes, fixedByte) > 0;
	}
	Check(parsed, "every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
