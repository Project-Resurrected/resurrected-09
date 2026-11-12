// reduce_defense: 1.09d's Ignore Target Defense and -% Target Defense arithmetic, the shared boss set, and the hook's
// registration (the site, the expected bytes, fail closed).
#include <D2RLPlugin/api.h>

#include "boss_set.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace reduce_defense {
auto Apply(int32_t defense, int32_t ignore, int32_t reduce, bool monster, bool umbrella) noexcept -> int32_t;
}
void InstallReduceDefense(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// The loader's InstallInlineHook stand-in: records the registration, compares the expected bytes with a fake image.
constexpr uint64_t Entry = 0x4503c0;
uint8_t g_image[64];
uint64_t g_rva = 0;
uint32_t g_expectedSize = 0;
uint8_t g_expected[64];
int g_calls = 0;
int g_installed = 0;

bool __cdecl FakeInstall(const D2RL::PluginContext*, const D2RL::InlineHookRegistration* hook) noexcept {
	++g_calls;
	g_rva = hook->rva;
	g_expectedSize = hook->expectedSize;
	std::memcpy(g_expected, hook->expected, hook->expectedSize < sizeof(g_expected) ? hook->expectedSize : sizeof(g_expected));
	if (hook->target == nullptr || hook->original == nullptr || hook->rva != Entry || hook->expectedSize > sizeof(g_image) ||
	    std::memcmp(g_image, hook->expected, hook->expectedSize) != 0) {
		return false;
	}
	++g_installed;
	return true;
}

// 0x4503c0 in the D2R dump with stamp 0x6ab3782c (D2RLoader_6ab3782c_dump.exe)
const uint8_t Prologue[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89,
                            0x74, 0x24, 0x18, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x20};

}  // namespace

int main() {
	using reduce_defense::Apply;
	// -% Target Defense: stat * defense / 100, the fraction that REMAINS (1.09d 0x6fcb05b6, 32-bit IMUL)
	Check(Apply(1000, 0, 0, true, false) == 1000, "no stat: defense unchanged");
	Check(Apply(1000, 0, 50, true, false) == 500, "stat 50 (a -50% item) leaves 50%");
	Check(Apply(1000, 0, 50, true, true) == 500, "a boss takes the full reduction, not half (D2R halves it)");
	Check(Apply(1000, 0, 50, false, false) == 500, "a player defender takes the full reduction too");
	Check(Apply(1000, 0, 100, true, false) == 1000, "two -50% items sum to 100: no reduction at all");
	Check(Apply(1000, 0, 30, true, false) == 300, "stat 30 leaves 30% (D2R would remove 30%)");
	Check(Apply(999, 0, 50, true, false) == 499, "the divide truncates toward zero");
	Check(Apply(1000, 0, 150, true, false) == 1500, "a sum over 100 raises the defense (1.09d does not clamp)");
	// A negative stat 116 (Eth, -25) gives a negative defense, which the caller turns into attack rating
	Check(Apply(1000, 0, -25, true, false) == -250, "stat -25 leaves a negative defense for the caller");
	Check(Apply(999, 0, -25, true, false) == -249, "a negative result truncates toward zero");
	Check(Apply(-7, 0, 50, true, false) == -3, "a negative incoming defense is scaled the same way");
	Check(Apply(0, 0, 50, true, false) == 0, "zero stays zero");
	// 32-bit wrap: 0x7fffffff * 2 = -2 in IMUL EAX,EBX
	Check(Apply(0x7fffffff, 0, 2, true, false) == -2 / 100, "the 32-bit product wraps as IMUL does");
	Check(Apply(0x40000000, 0, 4, true, false) == 0, "a product of 2^32 wraps to 0");
	Check(Apply(0x20000000, 0, 8, true, false) == 0, "a product of 2^32 wraps to 0 (other factors)");
	// Ignore Target Defense: defense 0 for a monster outside the boss set
	Check(Apply(1000, 1, 0, true, false) == 0, "ITD on a normal monster: defense 0");
	Check(Apply(1000, 1, 0, true, true) == 1000, "ITD on a boss-set monster: refused");
	Check(Apply(1000, 1, 0, false, false) == 1000, "ITD on a player: no effect");
	Check(Apply(1000, 0, 0, true, false) == 1000, "no ITD stat: no effect");
	Check(Apply(1000, 35, 0, true, false) == 0, "any non-zero ITD stat counts");
	Check(Apply(-5, 1, 0, true, false) == 0, "ITD sets even a negative incoming defense to 0");
	// Both: ITD first (defense 0), then the reduction of 0
	Check(Apply(1000, 1, 50, true, false) == 0, "ITD then -50% on a normal monster: 0");
	Check(Apply(1000, 1, 50, true, true) == 500, "ITD refused on a boss, -50% still applies in full");
	Check(Apply(1000, 1, -25, true, true) == -250, "a boss with a negative reduction: negative for the caller");
	Check(Apply(1000, 1, -25, true, false) == 0, "ITD zeroes defense before a negative reduction (0 * -25 = 0)");

	// The boss set is crushing blow's: the same header, so these are its tests' cases for this part's umbrella
	using crushing_blow::BossFlagFor;
	using crushing_blow::Classify;
	using crushing_blow::RuleForClass;
	static uint16_t flags = 0;
	crushing_blow::TypeQuery query = [](void*, uint16_t mask) noexcept -> uint64_t {
		return ((flags & mask) != 0 ? 1u : 0u) | 0xdead00000000ull;
	};
	auto umbrella = [&](int classId, bool monstatsFlag, uint16_t typeFlags) {
		flags = typeFlags;
		const bool flag = BossFlagFor(RuleForClass(classId), monstatsFlag);
		return Classify(flag, monstatsFlag, nullptr, query).boss;
	};
	Check(!umbrella(10, false, 0), "a plain monster is outside the set");
	Check(!umbrella(10, false, 0x10), "a minion is outside the set");
	Check(umbrella(10, false, 0x4), "a champion is in the set (D2R allows ITD on it, 1.09d refuses)");
	Check(umbrella(10, false, 0x8), "a unique is in the set");
	Check(umbrella(10, false, 0x2), "a super unique is in the set");
	Check(umbrella(10, true, 0), "a monster with the boss flag is in the set");
	Check(umbrella(284, false, 0), "a Maggot Queen (class rule: boss) is in the set though the flag is clear");
	Check(!umbrella(547, true, 0), "a Putrid Defiler (class rule: not a boss) is outside though the flag is set");
	Check(umbrella(547, true, 0x4), "a champion Defiler is in the set by its type flag");
	Check(Apply(1000, 1, 0, true, umbrella(10, false, 0x4)) == 1000, "ITD on a champion: refused as in 1.09d");
	Check(Apply(1000, 1, 0, true, umbrella(10, false, 0x10)) == 0, "ITD on a minion: works");
	Check(Apply(1000, 1, 0, true, umbrella(547, true, 0)) == 0, "ITD on a Defiler: works (1.09d does not flag it)");

	// The hook: one site, the 24-byte prologue, all-or-nothing
	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.installInlineHook = FakeInstall;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];

	std::memset(g_image, 0xcc, sizeof(g_image));
	std::memcpy(g_image, Prologue, sizeof(Prologue));
	InstallReduceDefense(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0 && g_installed == 1, "expected bytes: the part reports on");
	Check(g_rva == 0x4503c0, "the hook is on 0x4503c0");
	Check(g_expectedSize == sizeof(Prologue) && std::memcmp(g_expected, Prologue, sizeof(Prologue)) == 0,
	      "the registration carries the 24 prologue bytes of the dump");
	Check(sizeof(Prologue) == 24 && Prologue[0] == 0x48 && Prologue[23] == 0x20, "the prologue ends after sub rsp,0x20");

	for (size_t i = 0; i < sizeof(Prologue); ++i) {
		std::memset(g_image, 0xcc, sizeof(g_image));
		std::memcpy(g_image, Prologue, sizeof(Prologue));
		g_image[i] ^= 0x01;
		g_installed = 0;
		InstallReduceDefense(&ctx, report, sizeof(report));
		if (std::strncmp(report, "FAILED:", 7) != 0 || g_installed != 0) {
			Check(false, "a single changed prologue byte must fail closed");
			break;
		}
		if (i == sizeof(Prologue) - 1) {
			Check(true, "each of the 24 prologue bytes changed in turn: the part reports FAILED and installs nothing");
		}
	}

	api.installInlineHook = nullptr;
	InstallReduceDefense(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "no hook API: reports FAILED");

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
