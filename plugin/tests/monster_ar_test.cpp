// monster_ar: D2R's sum with the changed bonus is 1.09d's attack rating, which units keep D2R's, and the hook fails closed.
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace monster_ar {
auto KeepsD2r(int32_t baseRating, bool hasOwner, bool mercenary) noexcept -> bool;
auto Bonus(int32_t bonus, int32_t rating, int32_t dexterity) noexcept -> int32_t;
}
void InstallMonsterAr(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// D2R 0x44bc14..0x44bc3e with the bonus the hook hands it
auto D2rSum(int32_t bonus, int32_t rating, int32_t dexterity) -> int32_t {
	return monster_ar::Bonus(bonus, rating, dexterity) + rating + 5 * dexterity;
}

// The first bytes of 0x44ba60 in the dump with stamp 0x6ab3782c
const uint8_t Prologue[] = {0x4c, 0x8b, 0xdc, 0x53, 0x55, 0x56, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0x90, 0x04, 0x00, 0x00};
uint8_t g_image[sizeof(Prologue)];

bool __cdecl FakeInstall(const D2RL::PluginContext*, const D2RL::InlineHookRegistration* hook) noexcept {
	return hook->target != nullptr && hook->original != nullptr && hook->expectedSize == sizeof(g_image) &&
	       std::memcmp(g_image, hook->expected, sizeof(g_image)) == 0;
}

}  // namespace

int main() {
	// minion1 A1TH 95 / 290 / 542 (Normal / Nightmare / Hell)
	Check(D2rSum(0, 95, 0) == 380 && D2rSum(0, 290, 0) == 1160 && D2rSum(0, 542, 0) == 2168, "melee: 4 times the table value");
	Check(D2rSum(542, 542, 0) == 5 * 542, "a missile: 5 times (its copy is the bonus)");
	Check(D2rSum(25, 100, 0) == 425, "a skill's bonus counts once");
	Check(D2rSum(0, 65, 45) == 260, "a mercenary's dexterity adds nothing");
	Check(D2rSum(0, 8070, 0) == 32280, "the largest table value");
	Check(D2rSum(0, 0, 0) == 0, "no rating stays 0");

	Check(!monster_ar::KeepsD2r(0, false, false), "a plain monster is 1.09d's");
	Check(!monster_ar::KeepsD2r(0, true, false), "a minion or a revived monster is 1.09d's");
	Check(!monster_ar::KeepsD2r(90, false, false), "a level trap is 1.09d's");
	Check(!monster_ar::KeepsD2r(16, true, true), "a mercenary is 1.09d's");
	Check(monster_ar::KeepsD2r(529, true, false), "a summon with monlvl's rating stays D2R's");

	const auto uses = own_sigs::UsesOf("monsterar");
	Check(uses.size() == 6, "six entries in uses");
	bool parsed = true;
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.installInlineHook = FakeInstall;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];
	std::memcpy(g_image, Prologue, sizeof(Prologue));
	InstallMonsterAr(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "the dump's bytes: on");
	bool closed = true;
	for (uint8_t& b : g_image) {
		b ^= 1;
		InstallMonsterAr(&ctx, report, sizeof(report));
		closed = closed && std::strncmp(report, "FAILED:", 7) == 0;
		b ^= 1;
	}
	Check(closed, "any changed byte: FAILED");
	return g_failures == 0 ? 0 : 1;
}
