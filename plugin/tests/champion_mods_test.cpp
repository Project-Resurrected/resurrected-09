// champion_mods: each mod's stats for a leader, a champion and a follower, the aura table against 1.09d's, and every part writes only
// over the cells, calls and bytes it expects (#354).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "own_sigs.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

void InstallExtraFast(const D2RL::PluginContext* context, char* report, size_t size) noexcept;
void InstallChampionTypes(const D2RL::PluginContext* context, char* report, size_t size) noexcept;
void InstallAuraEnchanted(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace champion_mods {
struct Aura {
	int32_t minLevel, weight, add, multiply, divide, skill;
};
extern const Aura Original[7];
extern const Aura Patched[7];
}  // namespace champion_mods

namespace {

using ModFn = void (*)(void* unit, int32_t mod, int32_t unique) noexcept;

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

constexpr uint32_t Table = 0x100, Fast = 0x800, Champion = 0xa00, Ghostly = 0xb00, Fanatic = 0xc00, Possessed = 0xd00, AuraFn = 0xe00,
                   AuraTable = 0x600, Thunk = 0xf00;
uint8_t* g_image = nullptr;

auto Write(uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes, uint32_t size) noexcept -> bool {
	if (std::memcmp(g_image + rva, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(g_image + rva, bytes, size);
	return true;
}

auto FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                    uint32_t size) noexcept -> bool {
	return Write(rva, expected, expectedSize, bytes, size);
}

auto FakePatchFill(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, uint8_t value, uint32_t size) noexcept
    -> bool {
	uint8_t bytes[16];
	std::memset(bytes, value, sizeof(bytes));
	return Write(rva, expected, expectedSize, bytes, size);
}

auto FakePatchWrite(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, uint64_t value, uint32_t size) noexcept
    -> bool {
	return Write(rva, expected, expectedSize, &value, size);
}

int32_t g_velocity = 0, g_attackRate = 0;

auto BaseStat(void*, int32_t stat, int32_t) noexcept -> int32_t {
	return stat == 0x43 ? g_velocity : stat == 0x44 ? g_attackRate : 0;
}

void SetStat(void*, int32_t stat, int32_t value, int32_t) noexcept {
	(stat == 0x43 ? g_velocity : g_attackRate) = value;
}

void PutCell(int32_t mod, uint64_t rva) {
	const uint64_t address = reinterpret_cast<uint64_t>(g_image) + rva;
	std::memcpy(g_image + Table + mod * 8, &address, sizeof(address));
}

void PutCall(uint32_t at, uint32_t target) {
	const int32_t rel = static_cast<int32_t>(target - (at + 5));
	g_image[at] = 0xe8;
	std::memcpy(g_image + at + 1, &rel, sizeof(rel));
}

// Runs the mod's cell on a monster with no speed bonus and the plain attack rate
void Spawn(int32_t mod, int32_t unique) {
	g_velocity = 0;
	g_attackRate = 100;
	ModFn handler = nullptr;
	std::memcpy(&handler, g_image + Table + mod * 8, sizeof(handler));
	int unit = 1;
	handler(&unit, mod, unique);
}

auto Is(int32_t velocity, int32_t attackRate) -> bool {
	return g_velocity == velocity && g_attackRate == attackRate;
}

template <class F>
void Resolve(sigscan::Entry& e, F fn) {
	e.state = sigscan::State::Ok;
	e.address = reinterpret_cast<uint64_t>(fn);
}

}  // namespace

int main() {
	for (const char* word : {"extrafast", "champtypes", "auraench"}) {
		const auto uses = own_sigs::UsesOf(word);
		bool parsed = !uses.empty();
		for (const sigscan::Entry* e : uses) {
			uint8_t bytes[sigscan::MaxPattern];
			bool fixedByte[sigscan::MaxPattern];
			parsed = parsed && sigscan::Parse(e->pattern, bytes, fixedByte) > 0;
		}
		Check(parsed, word);
	}
	g_image = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	std::memset(g_image, 0, Fast);
	std::memset(g_image + Fast, 0xc3, 0x1000 - Fast);  // every handler returns at once
	own_sigs::UniqueModSpawnHandlers.rva = Table;
	own_sigs::UsesOf("extrafast")[0]->rva = Fast;
	const auto types = own_sigs::UsesOf("champtypes");
	types[0]->rva = Champion;
	types[1]->rva = Ghostly;
	types[2]->rva = Fanatic;
	types[3]->rva = Possessed;
	own_sigs::UsesOf("auraench")[0]->rva = AuraFn;
	own_sigs::UsesOf("auraench")[1]->rva = AuraTable;
	Resolve(d2r::sig::UnitBaseStat, &BaseStat);
	Resolve(d2r::sig::SetUnitStat, &SetStat);

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	api.patchFill = FakePatchFill;
	api.patchWrite = FakePatchWrite;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	ctx.exeBase = reinterpret_cast<uint64_t>(g_image);
	char report[512];
	const auto reports = [&report](const char* start) { return std::strncmp(report, start, std::strlen(start)) == 0; };

	InstallExtraFast(&ctx, report, sizeof(report));
	Check(reports("FAILED:"), "Extra Fast, other bytes: FAILED");
	const uint8_t cap[] = {0x41, 0xb8, 100, 0, 0, 0};
	std::memcpy(g_image + Fast + 0x85, cap, sizeof(cap));
	PutCell(6, Fast);
	InstallExtraFast(&ctx, report, sizeof(report));
	Check(reports("on:") && g_image[Fast + 0x85 + 2] == 60, "Extra Fast: at most 60 speed");
	Spawn(6, 1);
	Check(Is(0, 200), "Extra Fast: the leader attacks at 200%");
	Spawn(6, 0);
	Check(Is(0, 100), "Extra Fast: a follower at 100%");

	PutCell(36, Ghostly);
	PutCell(37, Fanatic);
	PutCell(38, Possessed);
	PutCall(Ghostly + 0x4957ff - 0x495720, Champion);
	PutCall(Fanatic + 0x49599a - 0x495930, Champion);
	PutCall(Possessed + 0x495a24 - 0x4959b0, Champion + 1);
	InstallChampionTypes(&ctx, report, sizeof(report));
	Check(reports("FAILED:"), "champion types, a call of something else: FAILED");
	PutCall(Ghostly + 0x4957ff - 0x495720, Champion);
	PutCall(Fanatic + 0x49599a - 0x495930, Champion);
	PutCall(Possessed + 0x495a24 - 0x4959b0, Champion);
	InstallChampionTypes(&ctx, report, sizeof(report));
	const uint8_t nops[] = {0x90, 0x90, 0x90, 0x90, 0x90};
	Check(reports("on:") && std::memcmp(g_image + Ghostly + 0xdf, nops, 5) == 0 && std::memcmp(g_image + Fanatic + 0x6a, nops, 5) == 0 &&
	          std::memcmp(g_image + Possessed + 0x74, nops, 5) == 0,
	      "the three calls of the champion's handler are out");
	Spawn(36, 1);
	Check(Is(-50, 100), "Ghostly: -50 speed");
	Spawn(37, 1);
	Check(Is(150, 100), "Fanatic: +150 speed");
	Spawn(38, 1);
	Check(Is(0, 100), "Possessed: no speed");
	Spawn(37, 0);
	Check(Is(0, 100), "a follower gets none");

	// 1.09d's table (D2Game 0x6fd0a700): minimum monster level, shift, skill
	constexpr struct { int32_t minLevel, shift, skill; } Old[] = {{0, 2, 98}, {0, 1, 102}, {0, 0, 108}, {0, 1, 114}, {0, 2, 123}, {0, 2, 122}, {20, 2, 118}};
	bool same = true;
	for (size_t i = 0; i < 7; ++i) {
		const champion_mods::Aura& a = champion_mods::Patched[i];
		same = same && a.minLevel == Old[i].minLevel && a.weight == 1 && a.skill == Old[i].skill;
		for (int32_t level = 4; level < 100; ++level) {
			same = same && (level + a.add) * a.multiply / a.divide == level >> Old[i].shift;
		}
	}
	Check(same, "the aura table gives 1.09d's skills, levels and odds");

	std::memcpy(g_image + AuraTable, champion_mods::Original, sizeof(champion_mods::Original));
	PutCell(30, Fast);
	InstallAuraEnchanted(&ctx, report, sizeof(report));
	Check(reports("FAILED:") && std::memcmp(g_image + AuraTable, champion_mods::Original, sizeof(champion_mods::Original)) == 0,
	      "Aura Enchanted, an unknown handler in the cell: FAILED, nothing written");
	g_image[Thunk] = 0xff;
	g_image[Thunk + 1] = 0x25;
	PutCell(30, Thunk);
	InstallAuraEnchanted(&ctx, report, sizeof(report));
	uint64_t cell = 0;
	std::memcpy(&cell, g_image + Table + 30 * 8, sizeof(cell));
	Check(reports("on:") && cell == ctx.exeBase + AuraFn && std::memcmp(g_image + AuraTable, champion_mods::Patched, sizeof(champion_mods::Patched)) == 0,
	      "the loader's handler in the cell: 1.09d's table and the exe's handler");
	return g_failures == 0 ? 0 : 1;
}
