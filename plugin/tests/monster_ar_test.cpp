// monster_ar: D2R's sum with the changed bonus is 1.09d's attack rating, which units keep D2R's, the character sheet's
// patched code (run here) gives 1.09d's number, and the part fails closed.
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace monster_ar {
auto KeepsD2r(int32_t baseRating, bool hasOwner, bool mercenary) noexcept -> bool;
auto Bonus(int32_t bonus, int32_t rating, int32_t dexterity) noexcept -> int32_t;
extern const uint8_t SheetOriginal[55];
extern const uint8_t SheetPatched[55];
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

uint8_t g_sheet[55];  // the sheet's block in the fake image

bool __cdecl FakePatch(const D2RL::PluginContext*, uint64_t, const void* expected, uint32_t expectedSize, const void* bytes,
                       uint32_t size) noexcept {
	if (expectedSize != sizeof(g_sheet) || size != sizeof(g_sheet) || std::memcmp(g_sheet, expected, size) != 0) {
		return false;
	}
	std::memcpy(g_sheet, bytes, size);
	return true;
}

// Runs a sheet block as the game does: rating in EDX, defense at [rbp-0x71], EDI 0; returns the percent at [rbp-0x75]
auto RunSheet(const uint8_t (&block)[55], int32_t rating, int32_t defense) -> int32_t {
	static uint8_t* code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	if (code == nullptr) {
		return -1;
	}
	const uint8_t head[] = {0x55, 0x57, 0x48, 0x8b, 0xe9, 0x33, 0xff};  // push rbp / push rdi / mov rbp,rcx / xor edi,edi
	const uint8_t tail[] = {0x5f, 0x5d, 0xc3};                          // pop rdi / pop rbp / ret
	std::memcpy(code, head, sizeof(head));
	std::memcpy(code + sizeof(head), block, sizeof(block));
	std::memcpy(code + sizeof(head) + sizeof(block), tail, sizeof(tail));
	FlushInstructionCache(GetCurrentProcess(), code, 4096);
	uint8_t frame[0x100] = {};
	uint8_t* rbp = frame + 0x80;
	int32_t percent = 100;  // what D2R stores before the block (0x1514a33)
	std::memcpy(rbp - 0x71, &defense, 4);
	std::memcpy(rbp - 0x75, &percent, 4);
	reinterpret_cast<void (*)(uint8_t*, int32_t)>(code)(rbp, rating);
	std::memcpy(&percent, rbp - 0x75, 4);
	return percent;
}

// 1.09d D2Client 0x6fac9de4..0x6fac9e48 for `times` 4; D2R's own for 1
auto SheetPercent(int32_t rating, int32_t defense, int32_t times) -> int32_t {
	int32_t ar = times * rating;
	if (defense < 0) {
		ar -= defense;
		defense = 0;
	}
	if (ar < 0) {
		defense -= ar;
		ar = 0;
	}
	return ar == 0 && defense == 0 ? 100 : ar * 100 / (ar + defense);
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
	Check(uses.size() == 7, "seven entries in uses");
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
	api.patchBytes = FakePatch;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];
	using monster_ar::SheetOriginal;
	using monster_ar::SheetPatched;
	bool d2rSame = true, classic = true;
	for (const int32_t rating : {-20, 0, 1, 95, 290, 542, 8070}) {
		for (const int32_t defense : {-300, -1, 0, 1, 300, 2005, 20000}) {
			d2rSame = d2rSame && RunSheet(SheetOriginal, rating, defense) == SheetPercent(rating, defense, 1);
			classic = classic && RunSheet(SheetPatched, rating, defense) == SheetPercent(rating, defense, 4);
		}
	}
	Check(d2rSame, "the sheet's own code, run: the rating once (the harness reads the block right)");
	Check(classic, "the patched sheet code, run: 4 times the rating, as 1.09d");
	Check(RunSheet(SheetOriginal, 542, 2005) == 21 && RunSheet(SheetPatched, 542, 2005) == 51, "Enslaved in Hell: 21% becomes 51%");

	std::memcpy(g_image, Prologue, sizeof(Prologue));
	std::memcpy(g_sheet, SheetOriginal, sizeof(g_sheet));
	InstallMonsterAr(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "the dump's bytes: on");
	Check(std::memcmp(g_sheet, SheetPatched, sizeof(g_sheet)) == 0, "the sheet is patched");
	bool closed = true;
	for (uint8_t& b : g_image) {
		b ^= 1;
		std::memcpy(g_sheet, SheetOriginal, sizeof(g_sheet));
		InstallMonsterAr(&ctx, report, sizeof(report));
		closed = closed && std::strncmp(report, "FAILED:", 7) == 0 && std::memcmp(g_sheet, SheetOriginal, sizeof(g_sheet)) == 0;
		b ^= 1;
	}
	Check(closed, "any changed byte of the roll: FAILED, the sheet put back");
	closed = true;
	for (uint8_t& b : g_sheet) {
		b ^= 1;
		InstallMonsterAr(&ctx, report, sizeof(report));
		closed = closed && std::strncmp(report, "FAILED:", 7) == 0;
		b ^= 1;
	}
	Check(closed, "any changed byte of the sheet: FAILED");
	return g_failures == 0 ? 0 : 1;
}
