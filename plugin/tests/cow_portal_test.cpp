// cow_portal: the refusal rule and D2R's own rule for a portal to the Secret Cow Level.
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace cow_portal {
auto QuestFor(uint32_t dataFlag) noexcept -> int32_t;
auto Refuse(int32_t portalLevel, int32_t destLevel, bool questDone) noexcept -> bool;
auto D2rAllows(int32_t portalLevel, int32_t destLevel, int32_t objectClass, bool own, bool questDone) noexcept -> bool;
}  // namespace cow_portal

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using cow_portal::D2rAllows;
	using cow_portal::QuestFor;
	using cow_portal::Refuse;

	Check(QuestFor(1) == 0x1a, "classic asks quest 26");
	Check(QuestFor(0) == 0x28 && QuestFor(2) == 0x28, "an expansion asks quest 40");

	Check(Refuse(1, 39, false), "Rogue Encampment portal to the cow level, quest not done: refuse");
	Check(!Refuse(1, 39, true), "quest done: let in");
	Check(!Refuse(1, 40, false), "another destination: not ours");
	Check(!Refuse(2, 39, false), "a portal outside the Rogue Encampment: not ours");
	Check(!Refuse(39, 1, false), "the way back out of the cow level: not ours");

	Check(!D2rAllows(1, 39, 59, false, false), "D2R: another player's town portal, quest not done: refused");
	Check(D2rAllows(1, 39, 59, false, true), "D2R: another player's town portal, quest done: allowed");
	Check(D2rAllows(1, 39, 59, true, false), "D2R: the player's own town portal, quest not done: allowed (the gap)");
	Check(D2rAllows(1, 39, 60, false, false), "D2R: a class 60 portal, quest not done: allowed (the gap)");
	Check(D2rAllows(1, 40, 59, false, false), "D2R: another destination: allowed");
	// The part registered its signature entries: three of its own, six shared ones and the record offsets, every own
	// pattern well formed
	const auto uses = own_sigs::UsesOf("cowportal");
	Check(uses.size() == 10, "cowportal registered ten entries in its uses");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");
	Check(own_sigs::UsesOf("nosuchpart").empty(), "an unregistered part has no uses");
	return g_failures == 0 ? 0 : 1;
}
