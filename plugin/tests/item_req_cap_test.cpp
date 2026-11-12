// item_req_cap: the byte checks and the patch of the itemreq part (#45): D2RCore 0x3d45a6, cmovl -> 3-byte nop.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace item_req_cap {
constexpr uint64_t BranchRva = 0x3d4582;
constexpr uint64_t PatchRva = 0x3d45a6;
constexpr size_t BranchSize = 0x3d45b1 - 0x3d4582;
extern const uint8_t Expected[BranchSize];
extern const uint8_t Cmovl[3];
extern const uint8_t Nop3[3];
auto Matches(const uint8_t* core) noexcept -> bool;
void Apply(uint8_t* core) noexcept;
}  // namespace item_req_cap

namespace {

using namespace item_req_cap;

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// A fake D2RCore image with the crafted branch of D2RCore 1.3.1 (stamp 0x6ab37824) at 0x3d4582, bytes as read from the file.
auto MakeCore() -> std::vector<uint8_t> {
	std::vector<uint8_t> core(0x3d5000, 0xcc);
	std::memcpy(core.data() + BranchRva, Expected, BranchSize);
	return core;
}

// D2R's crafted requirement and the patched one, from the code: ebx = affixMax + 10 + 3n, ecx = MaxLvl(99) - 1.
int Shipped(int top, int n) { const int cap = 99 - 1; const int v = top + 10 + 3 * n; return cap < v ? cap : v; }
int Patched(int top, int n) { return top + 10 + 3 * n; }

}  // namespace

int main() {
	// The bytes: the whole branch from "cmp r8d,8" to the "jmp" out, and the 10 bytes the issue names (dec ecx ... cmovl)
	const uint8_t shipped10[10] = {0xff, 0xc9, 0x44, 0x01, 0xf3, 0x39, 0xd9, 0x0f, 0x4c, 0xd9};
	const uint8_t patched10[10] = {0xff, 0xc9, 0x44, 0x01, 0xf3, 0x39, 0xd9, 0x0f, 0x1f, 0x00};
	Check(PatchRva == 0x3d459f + 7, "the cmovl sits at 0x3d45a6, 7 bytes after the dec at 0x3d459f");
	Check(std::memcmp(Expected + (0x3d459f - BranchRva), shipped10, sizeof(shipped10)) == 0,
	      "expected bytes: dec ecx / add ebx,r14d / cmp ecx,ebx / cmovl ebx,ecx at 0x3d459f");
	Check(std::memcmp(Cmovl, shipped10 + 7, 3) == 0 && std::memcmp(Nop3, patched10 + 7, 3) == 0, "cmovl 0f 4c d9, nop 0f 1f 00");

	auto core = MakeCore();
	Check(Matches(core.data()), "the shipped branch matches");
	Apply(core.data());
	Check(std::memcmp(core.data() + 0x3d459f, patched10, sizeof(patched10)) == 0, "patched bytes: ... 39 d9 0f 1f 00");
	// Only the three cmovl bytes changed
	auto before = MakeCore();
	size_t changed = 0;
	for (size_t i = 0; i < core.size(); ++i) {
		changed += core[i] != before[i] ? 1 : 0;
	}
	Check(changed == 2, "two bytes differ (4c -> 1f, d9 -> 00; the 0f stays)");
	Check(!Matches(core.data()), "an already patched image no longer matches, so the install does not run twice");

	// Fail closed: every byte of the branch checked, a one-bit flip anywhere refuses
	bool allRefuse = true;
	for (size_t i = 0; i < BranchSize; ++i) {
		auto c = MakeCore();
		c[BranchRva + i] ^= 0x01;
		allRefuse = allRefuse && !Matches(c.data());
	}
	Check(allRefuse, "a flipped bit at any of the 47 bytes of the branch (0x3d4582..0x3d45b1) is refused");
	{
		auto c = MakeCore();
		c[PatchRva] = 0x0f;
		c[PatchRva + 1] = 0x4f;  // cmovg
		Check(!Matches(c.data()), "cmovg in place of cmovl is refused");
	}
	{
		std::vector<uint8_t> blank(0x3d5000, 0);
		Check(!Matches(blank.data()), "an image without the code is refused");
	}

	// ARITHMETIC ONLY: the checks below test this file's own Shipped and Patched helpers (the formulas read from the code), not the patched bytes
	// (the real patch is exercised by the byte checks above and by the game check item-req, whose itemreq-probe runs the patched code).
	// The clip thresholds of the review of #45: a crafted item clips from a top affix level requirement of 86, 83, 80, 77 for
	// n = 1..4 (89 - 3n); one below, shipped and patched agree
	const int threshold[5] = {0, 86, 83, 80, 77};
	bool thresholds = true;
	for (int n = 1; n <= 4; ++n) {
		thresholds = thresholds && threshold[n] == 89 - 3 * n;
		thresholds = thresholds && Shipped(threshold[n] - 1, n) == Patched(threshold[n] - 1, n);
		thresholds = thresholds && Shipped(threshold[n], n) == 98 && Patched(threshold[n], n) == 99;
	}
	Check(thresholds, "clip thresholds 86 / 83 / 80 / 77 for n = 1..4: below them the two agree, at them 98 shipped and 99 patched");
	Check(Patched(85, 1) == 98 && Patched(86, 1) == 99, "n=1: top 85 gives 98, top 86 gives 99");
	Check(Patched(82, 2) == 98 && Patched(83, 2) == 99, "n=2: top 82 gives 98, top 83 gives 99");
	Check(Patched(79, 3) == 98 && Patched(80, 3) == 99, "n=3: top 79 gives 98, top 80 gives 99");
	Check(Patched(76, 4) == 98 && Patched(77, 4) == 99, "n=4: top 76 gives 98, top 77 gives 99");
	Check(Shipped(92, 4) == 98 && Patched(92, 4) == 114, "Shocking (92) with three others: 98 shipped, 114 patched (the doc's runtime test)");
	return g_failures == 0 ? 0 : 1;
}
