// pet_defense: the hook against a made-up 0x55fb50 that sets the level and adds monlvl defense and attack rating (#354).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

void InstallPetDefense(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

struct FakePet {
	int32_t type = 1;
	int32_t monster = 0;
	int32_t base[32] = {};  // the unit's own stats; an Iron Golem's item is not in them
};

constexpr uint64_t Rva = 0x55fb50;
constexpr int32_t Level = 12, Rating = 19, Defense = 31;
d2r::SetPetLevelFn g_hook = nullptr;
bool g_refuse = false, g_argsOk = true;

// Hell, single player, at the level given: monlvl L-AC(H) and L-TH(H) of level 80
int64_t D2rPetLevel(d2r::Game* game, d2r::Unit* owner, d2r::Unit* pet, int32_t level, int32_t skillLevel) noexcept {
	auto& p = *reinterpret_cast<FakePet*>(pet);
	g_argsOk = g_argsOk && game == nullptr && owner == nullptr && skillLevel == 20;
	p.base[Level] = level;
	p.base[Defense] += 1563;
	p.base[Rating] += 3218;
	return 1;
}

int32_t BaseStat(d2r::Unit* unit, int32_t stat, int32_t layer) noexcept {
	g_argsOk = g_argsOk && layer == 0;
	return reinterpret_cast<FakePet*>(unit)->base[stat];
}

void SetStat(d2r::Unit* unit, int32_t stat, int32_t value, int32_t layer) noexcept {
	g_argsOk = g_argsOk && layer == 0;
	reinterpret_cast<FakePet*>(unit)->base[stat] = value;
}

bool __cdecl FakeInstall(const D2RL::PluginContext*, const D2RL::InlineHookRegistration* hook) noexcept {
	if (g_refuse || hook->rva != Rva) {
		return false;
	}
	*hook->original = reinterpret_cast<void*>(&D2rPetLevel);
	g_hook = reinterpret_cast<d2r::SetPetLevelFn>(hook->target);
	return true;
}

template <typename Fn>
void Resolve(sigscan::Entry& entry, Fn* fn) {
	entry.state = sigscan::State::Ok;
	entry.address = reinterpret_cast<decltype(entry.address)>(fn);
}

// A pet of that monstats row and table defense ends with `defense`, and always with D2R's level and attack rating
auto Gives(int32_t monster, int32_t own, int32_t defense) -> bool {
	FakePet pet;
	pet.monster = monster;
	pet.base[Defense] = own;
	pet.base[Rating] = 5;
	const int64_t result = g_hook(nullptr, nullptr, reinterpret_cast<d2r::Unit*>(&pet), 80, 20);
	return result == 1 && pet.base[Defense] == defense && pet.base[Level] == 80 && pet.base[Rating] == 5 + 3218;
}

}  // namespace

int main() {
	const auto uses = own_sigs::UsesOf("petdef");
	Check(uses.size() == 4, "four entries in its uses");
	d2r::sig::SetPetLevel.rva = Rva;
	Resolve(d2r::sig::UnitBaseStat, &BaseStat);
	Resolve(d2r::sig::SetUnitStat, &SetStat);

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.installInlineHook = FakeInstall;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];
	g_refuse = true;
	InstallPetDefense(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && g_hook == nullptr, "changed bytes: FAILED, no hook");
	g_refuse = false;
	InstallPetDefense(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0 && g_hook != nullptr, "expected bytes: the part reports on");
	if (g_hook == nullptr) {
		return 1;
	}

	// Hell AC of merged monstats
	constexpr struct { int32_t monster, defense; } Pets[] = {{289, 23}, {290, 106}, {291, 129}, {292, 188}, {420, 67}, {421, 116}, {422, 196}, {423, 123}, {424, 49}};
	bool own = true;
	for (const auto& pet : Pets) {
		own = own && Gives(pet.monster, pet.defense, pet.defense);
	}
	Check(own, "the nine pets keep their own defense, with D2R's level and attack rating");
	// next to the nine rows, then Decoy, Valkyrie, skeleton, mage, sentry, raven, Grizzly
	bool others = true;
	for (const int32_t monster : {288, 293, 419, 425, 356, 357, 363, 364, 411, 428}) {
		others = others && Gives(monster, 100, 1663);
	}
	Check(others, "every other summon keeps D2R's defense");
	Check(g_argsOk, "arguments are passed on, stats use layer 0");
	return g_failures == 0 ? 0 : 1;
}
