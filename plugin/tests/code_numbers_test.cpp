// code_numbers: the poison numbers are run as code, the two type tests, the jump, the sum and the price are read back from the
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
extern const Edit PoisonMin, PoisonMax, PoisonLength, Freeze, Stun, Hellforge, MercXp, Recharge;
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

auto MercXpSum(bool patched, int32_t has, int32_t gains) -> int32_t {
	const uint8_t load[] = {0x8b, 0xc1, 0x8b, 0xda};  // mov eax,ecx / mov ebx,edx
	const uint8_t take[] = {0x8b, 0xc5};              // mov eax,ebp
	const Edit& e = code_numbers::MercXp;
	return Run(load, sizeof(load), patched ? e.patched : e.original, e.size, take, sizeof(take), has, gains);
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
	Check(MercXpSum(false, 1000, 50) == 1100 && MercXpSum(true, 1000, 50) == 1050, "a hireling gains a kill's experience once");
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
	Installs(ctx, "mercxp", InstallMercExperience, {0x20}, {{0x20, MercXp}});
	Installs(ctx, "recharge", InstallRecharge, {0x20}, {{0x20, Recharge}});
	return g_failures == 0 ? 0 : 1;
}
