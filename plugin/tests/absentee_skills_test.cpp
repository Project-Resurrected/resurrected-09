// absentee: the hook sites, the thunk and call bytes, and the missile owner's save and restore.
#include "d2r.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace absentee {
using d2r::Unit;
using HitFn = uint64_t (*)(void* game, Unit* missile, Unit* target, void* damage) noexcept;
using OwnerFn = Unit* (*)(void* game, Unit* missile) noexcept;
using MasterFn = Unit* (*)(Unit* monster) noexcept;
using TownFn = int32_t (*)(void* room) noexcept;
extern HitFn g_hit;
extern OwnerFn g_owner;
extern MasterFn g_master;
extern TownFn g_town;
extern bool g_baseline;
auto Hit(void* game, Unit* missile, Unit* target, void* damage) noexcept -> uint64_t;
auto TownTest(void* room, const Unit* attacker) noexcept -> int32_t;
void BuildThunk(uint8_t (&out)[17], uint64_t target) noexcept;
auto BuildCall(uint8_t (&out)[5], uint64_t at, uint64_t target) noexcept -> bool;
}  // namespace absentee

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

struct FakeUnit {
	alignas(8) uint8_t bytes[64] {};
	explicit FakeUnit(int32_t type) { std::memcpy(bytes + d2r::rva::UnitType, &type, sizeof(type)); }
	auto get() -> d2r::Unit* { return reinterpret_cast<d2r::Unit*>(bytes); }
};

FakeUnit g_player(0), g_other(0), g_hydra(1), g_missile(3), g_nested(3);
int g_room = 0;
bool g_inTown = true;
bool g_baselineRun = false;

// The hit's two damage calls as the engine would make them, and a nested hit of a hydra's bolt in between
auto FakeHit(void*, d2r::Unit* missile, d2r::Unit*, void*) noexcept -> uint64_t {
	using absentee::TownTest;
	if (g_baselineRun) {
		Check(TownTest(&g_room, g_player.get()) == 1, "baseline: D2R's answer for the owner");
		return 0;
	}
	if (missile == g_missile.get()) {
		Check(TownTest(&g_room, g_player.get()) == 0, "the hitting missile's owner is not in town");
		Check(TownTest(&g_room, g_other.get()) == 1, "another player in town still is");
		Check(TownTest(&g_room, nullptr) == 1, "no attacker stays D2R's answer");
		absentee::Hit(nullptr, g_nested.get(), nullptr, nullptr);
		Check(TownTest(&g_room, g_player.get()) == 0, "after a nested hit the outer owner is back");
		g_inTown = false;
		Check(TownTest(&g_room, g_player.get()) == 0, "outside town stays outside");
		g_inTown = true;
		return 7;
	}
	Check(TownTest(&g_room, g_other.get()) == 0, "a pet's missile: its master is not in town");
	Check(TownTest(&g_room, g_player.get()) == 1, "and the outer missile's owner is, inside the nested hit");
	return 0;
}

auto FakeOwner(void*, d2r::Unit* missile) noexcept -> d2r::Unit* {
	return missile == g_missile.get() ? g_player.get() : g_hydra.get();
}

auto FakeMaster(d2r::Unit* monster) noexcept -> d2r::Unit* {
	return monster == g_hydra.get() ? g_other.get() : nullptr;
}

auto FakeTown(void*) noexcept -> int32_t {
	return g_inTown ? 1 : 0;
}

}  // namespace

int main() {
	absentee::g_hit = FakeHit;
	absentee::g_owner = FakeOwner;
	absentee::g_master = FakeMaster;
	absentee::g_town = FakeTown;

	Check(absentee::TownTest(&g_room, g_player.get()) == 1, "no missile hit: melee and skills from town stay refused");
	Check(absentee::Hit(nullptr, g_missile.get(), nullptr, nullptr) == 7, "the hit's return value passes through");
	Check(absentee::TownTest(&g_room, g_player.get()) == 1, "after the hit nobody is let out");
	uint8_t thunk[17];
	absentee::BuildThunk(thunk, 0x1122334455667788ull);
	const uint8_t wantThunk[17] = {0x48, 0x89, 0xda, 0xff, 0x25, 0, 0, 0, 0, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11};
	Check(std::memcmp(thunk, wantThunk, sizeof(thunk)) == 0, "the thunk: mov rdx,rbx; jmp to the stub");

	uint8_t call[5];
	const uint8_t wantCall[5] = {0xe8, 0x88, 0x25, 0xe6, 0xff};  // the site's own bytes: call 0x2f0750 at 0x48e1c3
	Check(absentee::BuildCall(call, 0x14048e1c3ull, 0x1402f0750ull) && std::memcmp(call, wantCall, 5) == 0,
	      "the original call bytes come out of the two entries");
	absentee::g_baseline = true;
	g_baselineRun = true;
	absentee::Hit(nullptr, g_missile.get(), nullptr, nullptr);
	absentee::g_baseline = false;
	Check(!absentee::BuildCall(call, 0x140000000ull, 0x7ff000000000ull), "out of rel32 reach is refused");

	const auto uses = own_sigs::UsesOf("absentee");
	Check(uses.size() == 7, "absentee registered seven entries in its uses");
	bool parsed = !uses.empty();
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
	}
	Check(parsed, "every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
