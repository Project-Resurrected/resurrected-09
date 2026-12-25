// code_numbers: the poison numbers and the hireling's sum are run as code, the two type tests, the jump and the price are read back from the
// patched bytes, and every part writes only over the bytes it expects (#354).
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

using InstallFn = void (*)(const D2RL::PluginContext* context, char* report, size_t size) noexcept;
void InstallMonsterPoison(const D2RL::PluginContext* context, char* report, size_t size) noexcept;
void InstallChampionCc(const D2RL::PluginContext* context, char* report, size_t size) noexcept;
void InstallHellforge(const D2RL::PluginContext* context, char* report, size_t size) noexcept;
void InstallMercExperience(const D2RL::PluginContext* context, char* report, size_t size) noexcept;
void InstallRecharge(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace code_numbers {
struct Edit {
	const char* word;
	uint8_t size;
	uint8_t original[32];
	uint8_t patched[32];
};
extern const Edit PoisonMin, PoisonMax, PoisonLength, Freeze, Stun, Hellforge, Recharge;
extern const uint8_t MercXpSite[4];
constexpr size_t MercXpCaveSize = 38;
auto MercXpCave(uint8_t (&out)[MercXpCaveSize], uint64_t cave, uint64_t highestLevel) noexcept -> bool;
}  // namespace code_numbers

namespace {

using code_numbers::Edit;

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

uint8_t* g_page = nullptr;

// Runs `body` as a function of (ecx, edx); it leaves its result where `after` takes it to eax. r12 to r14, rbx and rbp are saved.
auto Run(const uint8_t* before, size_t beforeSize, const uint8_t* body, size_t bodySize, const uint8_t* after, size_t afterSize, int32_t a,
         int32_t b) -> int32_t {
	const uint8_t enter[] = {0x53, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x48, 0x83, 0xec, 0x30};
	const uint8_t leave[] = {0x48, 0x83, 0xc4, 0x30, 0x41, 0x5e, 0x41, 0x5d, 0x41, 0x5c, 0x5d, 0x5b, 0xc3};
	uint8_t* p = g_page;
	const auto put = [&p](const uint8_t* bytes, size_t n) {
		std::memcpy(p, bytes, n);
		p += n;
	};
	put(enter, sizeof(enter));
	put(before, beforeSize);
	put(body, bodySize);
	put(after, afterSize);
	put(leave, sizeof(leave));
	FlushInstructionCache(GetCurrentProcess(), g_page, 0x100);
	return reinterpret_cast<int32_t (*)(int32_t, int32_t)>(g_page)(a, b);
}

// The stat value (r9d) of one of the three poison numbers for the table's `value`
auto Poison(const Edit& e, bool patched, int32_t value) -> int32_t {
	const uint8_t load[] = {0x44, 0x8b, 0xe1, 0x44, 0x8b, 0xe9, 0x44, 0x8b, 0xf1};  // mov r12d,ecx / mov r13d,ecx / mov r14d,ecx
	const uint8_t take[] = {0x41, 0x8b, 0xc1};                                      // mov eax,r9d
	return Run(load, sizeof(load), patched ? e.patched : e.original, e.size, take, sizeof(take), value, 0);
}

// The hireling's experience after a kill, by the cave: he has `has`, is `level` and his record's Exp/Lvl is `expPerLevel`
auto MercXpSum(int32_t has, int32_t gains, int32_t level, int32_t expPerLevel) -> int32_t {
	const uint8_t enter[] = {0x53, 0x55, 0x41, 0x56, 0x41, 0x57,  // push rbx / rbp / r14 / r15
	                         0x8b, 0xc1, 0x8b, 0xda,              // mov eax,ecx / mov ebx,edx
	                         0x4d, 0x8b, 0xf1, 0x45, 0x8b, 0xf8,  // mov r14,r9 / mov r15d,r8d
	                         0xe8, 0x09, 0x00, 0x00, 0x00};       // call the cave, 9 bytes on
	const uint8_t leave[] = {0x8b, 0xc5, 0x41, 0x5f, 0x41, 0x5e, 0x5d, 0x5b, 0xc3};  // mov eax,ebp / pops / ret
	uint8_t* cave = g_page + sizeof(enter) + sizeof(leave);
	uint8_t code[code_numbers::MercXpCaveSize];
	const uint64_t back = reinterpret_cast<uint64_t>(cave) + sizeof(code);  // a lone ret for D2R's function
	if (!code_numbers::MercXpCave(code, reinterpret_cast<uint64_t>(cave), back)) {
		return -1;
	}
	std::memcpy(g_page, enter, sizeof(enter));
	std::memcpy(g_page + sizeof(enter), leave, sizeof(leave));
	std::memcpy(cave, code, sizeof(code));
	cave[sizeof(code)] = 0xc3;
	FlushInstructionCache(GetCurrentProcess(), g_page, 0x100);
	int32_t record[9] = {};
	record[8] = expPerLevel;  // +0x20
	return reinterpret_cast<int32_t (*)(int32_t, int32_t, int32_t, const int32_t*)>(g_page)(has, gains, level, record);
}

// The type flags asked for with `eax`
auto Flags(const Edit& e, bool patched, int32_t eax) -> int32_t {
	const uint8_t load[] = {0x8b, 0xc1};  // mov eax,ecx
	const uint8_t take[] = {0x8b, 0xc2};  // mov eax,edx
	return Run(load, sizeof(load), patched ? e.patched : e.original, e.size, take, sizeof(take), eax, 0);
}

uint8_t g_image[0x200];

auto FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                    uint32_t size) noexcept -> bool {
	if (rva + size > sizeof(g_image) || std::memcmp(g_image + rva, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(g_image + rva, bytes, size);
	return true;
}

struct Placed {
	uint32_t rva;
	const Edit& edit;
};

// `parts` at their places (rva[i] is what entry i resolves to): refused with nothing there, patched with D2R's bytes there
template <size_t N, size_t E>
void Installs(const D2RL::PluginContext& ctx, const char* word, InstallFn install, const uint32_t (&rva)[E], const Placed (&parts)[N]) {
	const auto uses = own_sigs::UsesOf(word);
	bool ok = uses.size() == E;
	for (size_t i = 0; ok && i < E; ++i) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		ok = sigscan::Parse(uses[i]->pattern, bytes, fixedByte) > 0;
		uses[i]->rva = rva[i];
	}
	std::memset(g_image, 0xcc, sizeof(g_image));
	char report[512] = "";
	install(&ctx, report, sizeof(report));
	ok = ok && std::strncmp(report, "FAILED:", 7) == 0;
	for (const Placed& p : parts) {
		std::memcpy(g_image + p.rva, p.edit.original, p.edit.size);
	}
	install(&ctx, report, sizeof(report));
	ok = ok && std::strncmp(report, "on:", 3) == 0;
	for (const Placed& p : parts) {
		ok = ok && std::memcmp(g_image + p.rva, p.edit.patched, p.edit.size) == 0;
	}
	std::printf("     %s\n", report);
	Check(ok, word);
}

// mercxp calls a cave near the image, which goes on to the function the site called
void InstallsMercXp(D2RL::PluginContext& ctx) {
	auto* exe = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(exe);
	dos->e_magic = IMAGE_DOS_SIGNATURE;
	dos->e_lfanew = 0x80;
	auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(exe + 0x80);
	nt->Signature = IMAGE_NT_SIGNATURE;
	nt->OptionalHeader.SizeOfImage = 0x1000;
	const auto uses = own_sigs::UsesOf("mercxp");
	uses[0]->rva = 0x20;
	ctx.exeBase = reinterpret_cast<uintptr_t>(exe);
	std::memset(g_image, 0xcc, sizeof(g_image));
	char report[512] = "";
	InstallMercExperience(&ctx, report, sizeof(report));
	bool ok = std::strncmp(report, "FAILED:", 7) == 0;
	const uint8_t site[8] = {0x8d, 0x2c, 0x58, 0xe8, 0x11, 0x02, 0x00, 0x00};
	std::memcpy(g_image + 0x20, site, sizeof(site));
	std::memcpy(exe + 0x20, site, sizeof(site));
	InstallMercExperience(&ctx, report, sizeof(report));
	std::printf("     %s\n", report);
	int32_t rel = 0;
	std::memcpy(&rel, g_image + 0x24, sizeof(rel));
	ok = ok && std::strncmp(report, "on:", 3) == 0 && g_image[0x23] == 0xe8;
	const uint8_t* cave = exe + 0x28 + rel;
	uint8_t want[code_numbers::MercXpCaveSize];
	ok = ok && code_numbers::MercXpCave(want, reinterpret_cast<uint64_t>(cave), reinterpret_cast<uint64_t>(exe) + 0x28 + 0x211);
	Check(ok && std::memcmp(cave, want, sizeof(want)) == 0, "mercxp");
}

}  // namespace

int main() {
	using namespace code_numbers;
	g_page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	Check(Poison(PoisonMin, false, 7) == 70 && Poison(PoisonLength, false, 30) == 60, "D2R: 10 times the damage, twice the length");
	Check(Poison(PoisonMin, true, 7) == 7, "poison minimum: the table's");
	Check(Poison(PoisonLength, true, 30) == 150, "poison length: 5 times the table's");
	// PoisonMax writes the stack and needs r12d = 0 only for the stat number, not for r9d
	Check(Poison(PoisonMax, false, 9) == 90 && Poison(PoisonMax, true, 9) == 9, "poison maximum: the table's");
	Check(Flags(Freeze, false, 0) == 8 && Flags(Stun, false, 1) == 8, "D2R: freeze and stun ask for uniques");
	Check(Flags(Freeze, true, 0) == 12 && Flags(Stun, true, 1) == 12, "freeze and stun ask for uniques and champions");
	// Level 20 to 21 at Exp/Lvl 100: 21 * 21 * 22 * 100 - 20 * 20 * 21 * 100 = 130200, / 64 = 2034
	Check(MercXpSum(1000, 50, 20, 100) == 1050 && MercXpSum(1000, 2034, 20, 100) == 3034, "a hireling gains a kill's experience once");
	Check(MercXpSum(1000, 2035, 20, 100) == 3034 && MercXpSum(1000, 0x7fffff, 20, 100) == 3034, "and at most 1/64 of his level");
	Check(Hellforge.patched[0] == 0xeb && 0x5e46a7 + 2 + Hellforge.patched[1] == 0x5e46b0, "Hell's branch jumps to the lea of Nightmare's list");
	int32_t price = 0;
	std::memcpy(&price, Recharge.patched + 1, sizeof(price));
	Check(Recharge.patched[0] == 0xba && price == 20000, "charges cost 20000 parts");

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	Installs(ctx, "monpoison", InstallMonsterPoison, {0x40}, {{0x40, PoisonMin}, {0x40 + 0x5894e1 - 0x5894c0, PoisonMax}, {0x40 + 0x589506 - 0x5894c0, PoisonLength}});
	Installs(ctx, "champcc", InstallChampionCc, {0x20, 0x60}, {{0x20, Freeze}, {0x60, Stun}});
	Installs(ctx, "hellforge", InstallHellforge, {0x20}, {{0x20, Hellforge}});
	InstallsMercXp(ctx);
	Installs(ctx, "recharge", InstallRecharge, {0x20}, {{0x20, Recharge}});
	return g_failures == 0 ? 0 : 1;
}
