// enchant_missile: the hook against a made-up 0x3c08a0 that adds a unit's fire and raises the sum by its mastery (#354).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

void InstallEnchantMissile(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

struct FakeUnit {
	int32_t enchant[2];  // state 16's fire damage; {0, 0}: not enchanted
	int32_t items[2];    // from items and charms
	int32_t mastery;
};

using AddStatsFn = void (*)(uint8_t* damage, d2r::Unit* unit, int32_t shift) noexcept;

constexpr uint64_t Rva = 0x3c08a0;
AddStatsFn g_hook = nullptr;
bool g_refuse = false, g_argsOk = true;

auto Field(uint8_t* damage, int offset) -> int32_t& { return *reinterpret_cast<int32_t*>(damage + offset); }

void D2rAddStats(uint8_t* damage, d2r::Unit* unit, int32_t shift) noexcept {
	const auto& u = *reinterpret_cast<const FakeUnit*>(unit);
	for (int i = 0; i < 2; ++i) {
		int32_t& fire = Field(damage, 0x0c + 4 * i);
		fire += (u.enchant[i] + u.items[i]) << shift;
		fire += static_cast<int32_t>(int64_t {fire} * u.mastery / 100);
	}
}

void* UnitStateList(d2r::Unit* unit, int32_t state) noexcept {
	auto& u = *reinterpret_cast<FakeUnit*>(unit);
	return state == 16 && u.enchant[1] != 0 ? &u : nullptr;
}

uint8_t UnitDataFlag(d2r::Unit*) noexcept { return 1; }

int32_t ListStatValue(uint32_t dataFlag, void* list, int32_t stat, int32_t layer) noexcept {
	g_argsOk = g_argsOk && dataFlag == 1 && layer == 0 && (stat == 48 || stat == 49);
	return static_cast<FakeUnit*>(list)->enchant[stat - 48];
}

bool __cdecl FakeInstall(const D2RL::PluginContext*, const D2RL::InlineHookRegistration* hook) noexcept {
	if (g_refuse || hook->rva != Rva) {
		return false;
	}
	*hook->original = reinterpret_cast<void*>(&D2rAddStats);
	g_hook = reinterpret_cast<AddStatsFn>(hook->target);
	return true;
}

template <typename Fn>
void Resolve(sigscan::Entry& entry, Fn* fn) {
	entry.state = sigscan::State::Ok;
	entry.address = reinterpret_cast<decltype(entry.address)>(fn);
}

// The fire damage the block ends with, in 1/256, is low-high whole points
auto Gives(AddStatsFn add, FakeUnit unit, int32_t low, int32_t high, int32_t shift = 8, int32_t own = 0) -> bool {
	alignas(8) uint8_t damage[0x88] = {};
	Field(damage, 0x0c) = Field(damage, 0x10) = own;
	add(damage, reinterpret_cast<d2r::Unit*>(&unit), shift);
	const bool ok = Field(damage, 0x0c) >> shift == low && Field(damage, 0x10) >> shift == high;
	Field(damage, 0x0c) = Field(damage, 0x10) = 0;
	for (const uint8_t byte : damage) {
		if (byte != 0) {
			return false;  // another field was touched
		}
	}
	return ok;
}

}  // namespace

int main() {
	const auto uses = own_sigs::UsesOf("enchantmiss");
	bool parsed = uses.size() == 4;
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && sigscan::Parse(e->pattern, bytes, fixedByte) > 0;
	}
	Check(parsed, "four entries in its uses, every pattern parses");
	if (!parsed) {
		return 1;
	}
	uses[0]->rva = Rva;
	Resolve(d2r::sig::UnitStateList, &UnitStateList);
	Resolve(d2r::sig::ListStatValue, &ListStatValue);
	Resolve(d2r::sig::UnitDataFlag, &UnitDataFlag);

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.installInlineHook = FakeInstall;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];
	g_refuse = true;
	InstallEnchantMissile(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && g_hook == nullptr, "changed bytes: FAILED, no hook");
	g_refuse = false;
	InstallEnchantMissile(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0 && g_hook != nullptr, "expected bytes: the part reports on");
	if (g_hook == nullptr) {
		return 1;
	}

	constexpr FakeUnit Ally {{78, 80}, {0, 0}, 0}, Sorceress {{78, 80}, {0, 0}, 163};
	Check(Gives(D2rAddStats, Ally, 78, 80) && Gives(D2rAddStats, Sorceress, 205, 210), "model: D2R adds 78-80 to an ally's arrow, 205-210 to her own");
	Check(Gives(g_hook, Ally, 26, 26), "an ally's arrow gets a third, each end cut off: 26");
	Check(Gives(g_hook, Sorceress, 68, 68), "her own gets the third before Fire Mastery: 68");
	Check(Gives(g_hook, {{78, 80}, {10, 20}, 0}, 36, 46), "fire damage of items stays whole beside it");
	Check(Gives(g_hook, {{0, 0}, {10, 20}, 100}, 20, 40), "without Enchant nothing changes");
	Check(Gives(g_hook, {{1, 2}, {0, 0}, 0}, 0, 0), "1-2 damage: nothing is left, and nothing below 0");
	Check(Gives(g_hook, Ally, 126, 126, 8, 100 << 8), "the missile's own fire damage stays whole");
	Check(Gives(g_hook, {{0, 0}, {26 << 8, 26 << 8}, 0}, 26 << 8, 26 << 8, 0), "a missile made by a missile takes that one's damage as it is");
	Check(g_argsOk, "the list is read with the unit's data flag, stats 48 and 49");
	return g_failures == 0 ? 0 : 1;
}
