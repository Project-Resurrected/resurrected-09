// ai_107_med: the decisions of the ReanimatedHorde, SiegeBeast, SiegeTower, Overseer and Succubus thinks (1.09d against D2R) and the byte patches.
#include "own_sigs.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai107med {
auto ChargeWindow(int32_t dist, int32_t lower, int32_t upper) noexcept -> bool;
constexpr int32_t ChargeLower109d = 2, ChargeLowerD2r = 5, ChargeUpper109d = 10;
constexpr int PatchCount = 3;
auto PatchRva(int which) noexcept -> uint64_t;
auto PatchSize(int which) noexcept -> size_t;
auto PatchOriginalBytes(int which) noexcept -> const uint8_t*;
auto PatchNewBytes(int which) noexcept -> const uint8_t*;
auto IsActionMode(int32_t mode) noexcept -> bool;
enum class OvStep { Flee, Approach, Strike };
auto OvMove(int32_t dist, int32_t p4) noexcept -> OvStep;
auto OvMeleeMode(int32_t roll) noexcept -> int;
auto OvWhipRoll(int32_t roll, int32_t p3) noexcept -> bool;
auto OvStepRoll(int32_t roll) noexcept -> bool;
auto OvIsMinion(int32_t cls) noexcept -> bool;
auto OvHeals(int32_t cls, int32_t mode, int32_t dist, bool full) noexcept -> bool;
auto OvWhips(int32_t cls, int32_t mode, bool ally, bool bloodlust, bool unique) noexcept -> bool;
auto SuCurse(bool witch, int32_t targetLife, int32_t ownLife, int32_t maxLife, int32_t maxMana) noexcept -> int32_t;
}  // namespace ai107med

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

}  // namespace

int main() {
	using namespace ai107med;
	constexpr int Horde = 0, Beast = 1, Tower = 2;

	Check(ChargeWindow(3, ChargeLower109d, ChargeUpper109d) && ChargeWindow(9, ChargeLower109d, ChargeUpper109d),
	      "ReanimatedHorde 1.09d: charges at distance 3 to 9");
	Check(!ChargeWindow(2, ChargeLower109d, ChargeUpper109d) && !ChargeWindow(10, ChargeLower109d, ChargeUpper109d),
	      "ReanimatedHorde 1.09d: not at 2 or 10");
	Check(!ChargeWindow(4, ChargeLowerD2r, 10) && ChargeWindow(6, ChargeLowerD2r, 10),
	      "ReanimatedHorde D2R: nothing below distance 6 (the gap the byte patch closes)");

	// the patch bytes: same length on both sides, and they differ
	for (int i = 0; i < PatchCount; ++i) {
		Check(PatchSize(i) > 0 && std::memcmp(PatchOriginalBytes(i), PatchNewBytes(i), PatchSize(i)) != 0,
		      "patch changes bytes");
	}
	Check(PatchSize(Horde) == 1 && PatchRva(Horde) == 0x5c3052 + 3 && PatchOriginalBytes(Horde)[0] == 5 &&
	          PatchNewBytes(Horde)[0] == ChargeLower109d && PatchOriginalBytes(Horde)[0] == ChargeLowerD2r,
	      "Horde patch: the immediate of `cmp r13d, 5` (0x5c3052 + 3) becomes 2");

	const uint8_t* b = PatchNewBytes(Beast);
	const uint64_t base = PatchRva(Beast);
	Check(PatchSize(Beast) == 14 && base == 0x5c3348, "Beast patch: 14 bytes at 0x5c3348");
	Check(b[0] == 0x0f && b[1] == 0xbf && b[2] == 0x86, "Beast patch starts with movsx eax, word [rsi+disp32]");
	int32_t disp = 0;
	std::memcpy(&disp, b + 3, 4);
	Check(disp == 0x1c4, "Beast patch reads the Skill1 id at +0x1c4");
	Check(b[7] == 0xeb, "Beast patch: short jmp after the 7-byte movsx");
	const uint64_t jmpTarget = base + 7 + 2 + static_cast<int8_t>(b[8]);
	Check(jmpTarget == 0x5c335b, "Beast patch: the jmp lands on 0x5c335b (xor ebx, ebx), not past it");
	bool nops = true;
	for (size_t i = 9; i < 14; ++i) {
		nops = nops && b[i] == 0x90;
	}
	Check(nops, "Beast patch: the rest is nops");

	uint32_t radius = 0;
	std::memcpy(&radius, PatchNewBytes(Tower), 4);
	uint32_t was = 0;
	std::memcpy(&was, PatchOriginalBytes(Tower), 4);
	Check(PatchSize(Tower) == 4 && PatchRva(Tower) == 0x5c3517 + 4 && was == 400 && radius == 625,
	      "Tower patch: the squared radius 400 (20) becomes 625 (25)");

	Check(IsActionMode(4) && IsActionMode(5) && IsActionMode(8) && IsActionMode(14), "action modes: A1, A2, S1, SQ");
	Check(!IsActionMode(1) && !IsActionMode(2) && !IsActionMode(3) && !IsActionMode(12) && !IsActionMode(15),
	      "not action modes: NU, WL, GH, DD, RN");

	// Overseer (#300): P4 is 17 on every row
	Check(OvMove(6, 17) == OvStep::Flee && OvMove(7, 17) == OvStep::Strike, "Overseer: backs off closer than P4 - 10");
	Check(OvMove(27, 17) == OvStep::Strike && OvMove(28, 17) == OvStep::Approach, "Overseer: walks up farther than P4 + 10");
	Check(OvMeleeMode(0) == 4 && OvMeleeMode(49) == 4 && OvMeleeMode(50) == 5 && OvMeleeMode(99) == 5, "Overseer: melee is half mode 4, half mode 5");
	Check(!OvWhipRoll(50, 50) && OvWhipRoll(51, 50), "Overseer: the whip needs a roll above P3");
	Check(!OvStepRoll(20) && OvStepRoll(21), "Overseer: the last step needs a roll above 20");
	Check(!OvIsMinion(452) && OvIsMinion(453) && OvIsMinion(460) && !OvIsMinion(461), "minion1-8, not the suicide minions");
	Check(!OvIsMinion(681) && OvIsMinion(682) && OvIsMinion(684) && !OvIsMinion(685), "D2R's minion9-11");
	Check(OvHeals(453, 1, 24, false) && !OvHeals(453, 1, 25, false), "Overseer: heals within 24");
	Check(!OvHeals(453, 1, 5, true) && !OvHeals(453, 0, 5, false) && !OvHeals(453, 12, 5, false) && !OvHeals(461, 1, 5, false),
	      "Overseer: no heal for a full, dying, dead or other monster");
	Check(OvWhips(453, 1, true, false, false), "Overseer: whips an allied minion");
	Check(!OvWhips(453, 1, false, false, false) && !OvWhips(453, 1, true, true, false) && !OvWhips(453, 1, true, false, true) &&
	          !OvWhips(453, 12, true, false, false) && !OvWhips(461, 1, true, false, false),
	      "Overseer: no whip for a hostile, Bloodlust, unique, dead or other monster");

	// Succubus and SuccubusWitch (#301): 66 Amplify Damage, 72 Weaken, 309 Defense Curse, 310 Blood Mana
	Check(SuCurse(false, 100, 10, 500, 499) == 309 && SuCurse(false, 100, 10, 500, 500) == 310,
	      "Succubus: Blood Mana when the target's max mana is at least its max life, else Defense Curse");
	Check(SuCurse(true, 81, 10, 500, 100) == 66 && SuCurse(true, 80, 65, 500, 100) == 72, "Witch: Amplify Damage above 80% life, Weaken under 66% own");
	Check(SuCurse(true, 80, 66, 500, 100) == 309 && SuCurse(true, 80, 66, 100, 500) == 310, "Witch: then the Succubus pick");

	Check(own_sigs::UsesOf("ai107ov").size() == 19, "ai107ov registered 19 entries in its uses");
	Check(own_sigs::UsesOf("ai107su").size() == 14, "ai107su registered 14 entries in its uses");
	bool parsed = true;
	for (const char* word : {"ai107ov", "ai107su"}) {
		for (const sigscan::Entry* e : own_sigs::UsesOf(word)) {
			uint8_t bytes[sigscan::MaxPattern];
			bool fixedByte[sigscan::MaxPattern];
			parsed = parsed && (e->pattern[0] == 0 || sigscan::Parse(e->pattern, bytes, fixedByte) > 0);
		}
	}
	Check(parsed, "every pattern parses");
	return g_failures == 0 ? 0 : 1;
}
