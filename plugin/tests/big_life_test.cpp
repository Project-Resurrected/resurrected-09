// big_life: the hook against a made-up 0x3a26c0 that cuts the table's life to signed 16 bits, as D2R's does.
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

void InstallBigLife(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace {

using StatsFn = uint64_t (*)(uint8_t dataFlag, int32_t monster, int32_t ratioRow, int32_t difficulty, int32_t areaLevel, uint32_t mask,
                             int32_t* out, int32_t multiplier) noexcept;

int g_failures = 0;
int32_t g_min = 0, g_max = 0;
StatsFn g_hook = nullptr;
bool g_refuse = false, g_argsOk = true;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

uint64_t D2rStats(uint8_t dataFlag, int32_t, int32_t ratioRow, int32_t, int32_t areaLevel, uint32_t mask, int32_t* out,
                  int32_t multiplier) noexcept {
	g_argsOk = g_argsOk && dataFlag == 2 && ratioRow == 1 && areaLevel == 85 && multiplier == 7;
	if ((mask & 1) != 0) {
		out[0] = static_cast<int16_t>(g_min);
		out[1] = static_cast<int16_t>(g_max);
	}
	if ((mask & 4) != 0) {
		out[4] = -3284;  // the experience, which the part leaves alone
	}
	return 9;
}

bool __cdecl FakeInstall(const D2RL::PluginContext*, const D2RL::InlineHookRegistration* hook) noexcept {
	if (g_refuse || hook->rva != 0x3a26c0) {
		return false;
	}
	*hook->original = reinterpret_cast<void*>(&D2rStats);
	g_hook = reinterpret_cast<StatsFn>(hook->target);
	return true;
}

// The builder gives the monster the table's life back
auto Keeps(int32_t monster, int32_t difficulty, int32_t least, int32_t most) -> bool {
	g_min = least;
	g_max = most;
	int32_t out[16] = {};
	const uint64_t result = g_hook(2, monster, 1, difficulty, 85, 7, out, 7);
	return result == 9 && out[0] == least && out[1] == most && out[4] == -3284;
}

}  // namespace

int main() {
	const auto uses = own_sigs::UsesOf("biglife");
	uint8_t bytes[sigscan::MaxPattern];
	bool fixedByte[sigscan::MaxPattern];
	Check(uses.size() == 1 && sigscan::Parse(uses[0]->pattern, bytes, fixedByte) > 0, "one entry, its pattern parses");
	uses[0]->rva = 0x3a26c0;

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.installInlineHook = FakeInstall;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];
	g_refuse = true;
	InstallBigLife(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && g_hook == nullptr, "changed bytes: FAILED, no hook");
	g_refuse = false;
	InstallBigLife(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0 && g_hook != nullptr, "expected bytes: the part reports on");
	if (g_hook == nullptr) {
		return 1;
	}
	Check(Keeps(211, 2, 48250, 48250) && Keeps(242, 2, 59213, 59213), "Duriel and Mephisto in Hell");
	Check(Keeps(243, 2, 67108, 67108) && Keeps(256, 2, 98688, 98688) && Keeps(266, 2, 83929, 83929) && Keeps(543, 2, 65785, 65785) &&
	          Keeps(544, 2, 69431, 69431),
	      "Diablo, Izual, Navi and both Baals in Hell");
	Check(Keeps(256, 1, 39000, 39000) && Keeps(243, 1, 29920, 29920) && Keeps(256, 0, 5688, 5688) && Keeps(544, 0, 7666, 7666),
	      "the same rows in Nightmare and Normal");
	Check(Keeps(545, 2, 0, 1) && Keeps(5, 2, 200, 32767), "every other monster is as it was");
	int32_t out[2] = {-1, -1};
	g_hook(2, 243, 1, 2, 85, 8, out, 7);
	Check(out[0] == -1 && out[1] == -1, "a caller that asks for no life gets none");
	Check(g_argsOk, "arguments are passed on");
	return g_failures == 0 ? 0 : 1;
}
