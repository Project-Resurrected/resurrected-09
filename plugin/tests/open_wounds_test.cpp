// open_wounds::Amount: 1.09d's open wounds life regen, -(9 * clvl + 40), halved on players and bosses.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace open_wounds {
constexpr size_t PatchSize = 50;
auto Amount(int32_t level, int targetType, bool boss) noexcept -> int32_t;
void BuildPatch(uint8_t (&out)[PatchSize]) noexcept;
}

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using open_wounds::Amount;
	Check(Amount(1, 1, false) == 49, "level 1 on a monster: 9 + 40 (D2R: 40)");
	Check(Amount(0, 1, false) == 49, "level 0 counts as level 1");
	Check(Amount(-5, 1, false) == 49, "a negative level counts as level 1");
	Check(Amount(15, 1, false) == 175, "level 15 on a monster: 175 (D2R: 166)");
	Check(Amount(31, 1, false) == 319, "level 31 on a monster: 319 (D2R: 463)");
	Check(Amount(61, 1, false) == 589, "level 61 on a monster: 589 (D2R: 1426)");
	Check(Amount(99, 1, false) == 931, "level 99 on a monster: 931 (D2R: 3136)");
	Check(Amount(30, 1, true) == 155, "level 30 on a boss: 310 / 2");
	Check(Amount(1, 1, true) == 24, "level 1 on a boss: 49 / 2 rounds toward zero");
	Check(Amount(30, 0, false) == 155, "level 30 on a player: 310 / 2 (D2R: / 8 melee, / 4 other)");
	Check(Amount(30, 0, true) == 155, "a player is halved once, boss or not");
	Check(Amount(30, 2, true) == 310, "another unit type is not halved");
	Check(Amount(99, 0, false) == 465, "level 99 on a player: 931 / 2 rounds toward zero");

	// The patch encoding (D2RCore 0x3ce753..0x3ce785), byte by byte as disassembled
	uint8_t code[open_wounds::PatchSize];
	open_wounds::BuildPatch(code);
	const uint8_t want[] = {
	    0x89, 0xc1,                                      // 0x3ce753 mov ecx,eax
	    0x48, 0x89, 0xfa,                                // 0x3ce755 mov rdx,rdi
	    0xff, 0x15, 0x1a, 0x01, 0x00, 0x00,              // 0x3ce758 call [rip+0x11a] -> 0x3ce878, the slot
	    0x89, 0xc3,                                      // 0x3ce75e mov ebx,eax
	    0xf7, 0xdb,                                      // 0x3ce760 neg ebx
	    0x48, 0x89, 0x74, 0x24, 0x20,                    // 0x3ce762 mov [rsp+0x20],rsi
	    0x48, 0x89, 0x7c, 0x24, 0x28,                    // 0x3ce767 mov [rsp+0x28],rdi
	    0x0f, 0x28, 0x05, 0xed, 0x19, 0x26, 0x00,        // 0x3ce76c movaps xmm0,[rip+0x2619ed] -> .rdata 0x630160
	    0x0f, 0x11, 0x44, 0x24, 0x30,                    // 0x3ce773 movups [rsp+0x30],xmm0
	    0xc7, 0x44, 0x24, 0x38, 0x64, 0x00, 0x00, 0x00,  // 0x3ce778 mov dword [rsp+0x38],100
	    0xe9, 0x7d, 0x00, 0x00, 0x00,                    // 0x3ce780 jmp 0x3ce802
	};
	static_assert(sizeof(want) == open_wounds::PatchSize, "the expected encoding is the patch's size");
	Check(std::memcmp(code, want, sizeof(want)) == 0, "the patch is the expected 50 bytes");
	int32_t disp = 0;
	std::memcpy(&disp, code + 7, 4);
	Check(0x3ce753 + 11 + disp == 0x3ce878, "the call reads the slot at 0x3ce878");
	std::memcpy(&disp, code + 28, 4);
	Check(0x3ce753 + 32 + disp == 0x630160, "the movaps reads the stat block at .rdata 0x630160");
	std::memcpy(&disp, code + 46, 4);
	Check(0x3ce753 + 50 + disp == 0x3ce802, "the jump resumes at the amount store 0x3ce802");
	Check(code[41] == 100 && code[40] == 0x38, "the duration, 100 frames, is stored at [rsp+0x38]");
	Check(0x3ce753 + open_wounds::PatchSize <= 0x3ce7ea, "the patch stays inside the replaced range");
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
