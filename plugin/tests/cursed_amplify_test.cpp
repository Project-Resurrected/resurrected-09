// cursed_amplify: the byte checks and the patch of the cursed part (#179): D2RCore 0x82096a (the chance) and 0x820985 (the level).
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace cursed {
constexpr uint64_t FunctionRva = 0x8208a0;
constexpr size_t FunctionSize = 0x820a33 - 0x8208a0;
constexpr uint64_t CompareRva = 0x82096a;
constexpr size_t CompareSize = 9;
constexpr uint64_t LevelRva = 0x820985;
constexpr size_t LevelSize = 0x8209ab - 0x820985;
extern const uint8_t Expected[FunctionSize];
extern const uint8_t CompareOld[CompareSize];
extern const uint8_t CompareNew[CompareSize];
extern const uint8_t LevelNew[LevelSize];
auto Matches(const uint8_t* core) noexcept -> bool;
void Apply(uint8_t* core) noexcept;
auto RollOf(uint64_t after) noexcept -> uint32_t;
}  // namespace cursed

namespace {

using namespace cursed;

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

auto MakeCore() -> std::vector<uint8_t> {
	std::vector<uint8_t> core(0x821000, 0xcc);
	std::memcpy(core.data() + FunctionRva, Expected, FunctionSize);
	return core;
}

// 1.09d's rules (0x6fc62270) and D2R's, as the code reads: a roll of 0..99 and the monster's level.
bool Curses109d(uint32_t roll) { return roll >= 0x32; }
int Level109d(int clvl) { const int v = clvl >> 2; return v != 0 ? v : 1; }
int LevelD2R(int clvl) { const int v = clvl / 5 + 1; return v >= 2 ? v : 1; }

}  // namespace

int main() {
	Check(FunctionSize == 403, "the function is 403 bytes, 0x8208a0..0x820a33");
	// The sites sit inside the function as the research names them
	Check(std::memcmp(Expected + (CompareRva - FunctionRva), CompareOld, CompareSize) == 0,
	      "expected bytes at 0x82096a: cmp eax,r14d / jge +0xb5");
	Check(Expected[LevelRva - FunctionRva] == 0x48 && Expected[LevelRva - FunctionRva + 1] == 0xb9 && Expected[LevelRva - 1 - FunctionRva] == 0x90,
	      "0x820985 is the movabs rcx,0x6666666666666667 after the stat call's nop");
	Check(std::memcmp(Expected + (0x8209ab - FunctionRva), "\x0f\xb6\x8f\x06\x01\x00\x00", 7) == 0,
	      "0x8209ab is movzx ecx,byte [rdi+0x106], where the level formula ends");
	Check(std::memcmp(Expected + (0x8209a0 - FunctionRva), "\x83\xf8\x02\xbb\x01\x00\x00\x00\x0f\x4d\xd8", 11) == 0,
	      "0x8209a0..0x8209ab: cmp eax,2 / mov ebx,1 / cmovge ebx,eax, the minimum of 1");
	// The new bytes: cmp eax,0x32 / jb with the same target; ebx = eax>>2 or 1
	Check(CompareNew[0] == 0x83 && CompareNew[1] == 0xf8 && CompareNew[2] == 0x32, "new compare: cmp eax,0x32");
	Check(CompareNew[3] == 0x0f && CompareNew[4] == 0x82 && std::memcmp(CompareNew + 5, CompareOld + 5, 4) == 0, "new jump: jb, same rel32 as the old jge");
	const uint8_t head[12] = {0x89, 0xc3, 0xc1, 0xfb, 0x02, 0x75, 0x05, 0xbb, 0x01, 0x00, 0x00, 0x00};
	bool nops = true;
	for (size_t i = sizeof(head); i < LevelSize; ++i) {
		nops = nops && LevelNew[i] == 0x90;
	}
	Check(std::memcmp(LevelNew, head, sizeof(head)) == 0 && nops, "level code: mov ebx,eax / sar ebx,2 / jne +5 / mov ebx,1 / nops to the end");
	Check(LevelNew[5] == 0x75 && LevelNew[6] == 5 && 7 + 5 == sizeof(head) - 0, "the jne skips exactly the 5-byte mov ebx,1");

	auto core = MakeCore();
	Check(Matches(core.data()), "the shipped function matches");
	Apply(core.data());
	Check(std::memcmp(core.data() + CompareRva, CompareNew, CompareSize) == 0, "patched compare bytes");
	Check(std::memcmp(core.data() + LevelRva, LevelNew, LevelSize) == 0, "patched level bytes");
	auto before = MakeCore();
	size_t changed = 0;
	size_t outside = 0;
	for (size_t i = 0; i < core.size(); ++i) {
		if (core[i] != before[i]) {
			++changed;
			const bool inCompare = i >= CompareRva && i < CompareRva + CompareSize;
			const bool inLevel = i >= LevelRva && i < LevelRva + LevelSize;
			outside += (inCompare || inLevel) ? 0 : 1;
		}
	}
	Check(changed > 0 && outside == 0, "only bytes inside the two sites changed");
	Check(!Matches(core.data()), "an already patched image no longer matches, so the install does not run twice");

	// Fail closed: every byte of the function checked, a one-bit flip anywhere refuses
	bool allRefuse = true;
	for (size_t i = 0; i < FunctionSize; ++i) {
		auto c = MakeCore();
		c[FunctionRva + i] ^= 0x01;
		allRefuse = allRefuse && !Matches(c.data());
	}
	Check(allRefuse, "a flipped bit at any of the 403 bytes of the function is refused");
	{
		std::vector<uint8_t> blank(0x821000, 0);
		Check(!Matches(blank.data()), "an image without the code is refused");
	}

	// ARITHMETIC ONLY: these check the helper formulas above against the numbers of the issue, not the patched bytes (the bytes are
	// covered above; the patched code runs in the game check cursed-amplify).
	Check(!Curses109d(0) && !Curses109d(49) && Curses109d(50) && Curses109d(99), "1.09d: rolls 0..49 do not curse, 50..99 do (50%)");
	int cursed = 0;
	for (uint32_t r = 0; r < 100; ++r) {
		cursed += Curses109d(r) ? 1 : 0;
	}
	Check(cursed == 50, "exactly 50 of the 100 rolls curse");
	Check(Level109d(0) == 1 && Level109d(3) == 1 && Level109d(4) == 1 && Level109d(8) == 2 && Level109d(85) == 21 && Level109d(99) == 24,
	      "1.09d level: clvl>>2, at least 1 (85 -> 21, 99 -> 24)");
	Check(LevelD2R(85) == 18 && LevelD2R(99) == 20 && LevelD2R(0) == 1, "D2R's level for comparison: clvl/5+1 (85 -> 18, 99 -> 20)");
	Check(RollOf(0x1234567800000000ull | 205u) == 5 && RollOf(99) == 99 && RollOf(100) == 0, "the roll is the low dword of the new seed modulo 100");
	return g_failures == 0 ? 0 : 1;
}
