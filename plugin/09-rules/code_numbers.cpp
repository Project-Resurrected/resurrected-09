// Numbers and conditions that D2R's code changed and no table reaches (#354): five parts, a few bytes in place each; mercxp also has a
// small cave.
//
// monpoison: a monster's poison hit. 1.09d (D2Game 0x6fc5b540) uses the monstats damage as it is and 5 times the length; D2R
//   (0x5894c0) 10 times the damage and twice the length, so its poison was 4 times as strong.
// champcc: champions can not be frozen and refuse 9 stuns in 10, like uniques. 1.09d does both (0x6fcaee4b, 0x6fcaecb9) on the flag that champions
//   and uniques share; D2R (0x4515f8 freeze, 0x451c67 stun) asks for the monster type flag Unique (8) only. Now Champion (4) or 8.
// hellforge: Hell's Hellforge draws from Nightmare's runes, r12 to r22 (1.09d 0x6fca1d0a has one list for both); D2R gives r15 to r25.
// mercxp: a hireling gains the plain experience of a kill, at most 1/64 of his level's (1.09d 0x6fcb1440); D2R adds it twice and
//   has no limit (0x44f557). 1.09d also stops the sum at the next level's experience; here up to 1/64 of a level carries over.
// recharge: refilling charges costs 1.09d's price, which D2Common 0x6fd8c9e2 doubles; D2R asks for 10000 parts (0x370783), now 20000.
#include <D2RLPlugin/api.h>

#include "near_alloc.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace code_numbers {

struct Edit {
	const char* word;
	uint8_t size;
	uint8_t original[32];
	uint8_t patched[32];
};

// r12d = minimum, r13d = maximum, r14d = length
extern const Edit PoisonMin, PoisonMax, PoisonLength, Freeze, Stun, Hellforge, Recharge;
const Edit PoisonMin {"monpoison", 10,
                      {0x47, 0x8d, 0x0c, 0xa4, 0x45, 0x33, 0xe4, 0x45, 0x03, 0xc9},   // lea r9d,[r12+r12*4] / xor r12d,r12d / add r9d,r9d
                      {0x45, 0x8b, 0xcc, 0x90, 0x45, 0x33, 0xe4, 0x0f, 0x1f, 0x00}};  // mov r9d,r12d
const Edit PoisonMax {"monpoison", 25,
                      {0x46, 0x8d, 0x0c, 0xad, 0x00, 0x00, 0x00, 0x00, 0x90,  // lea r9d,[r13*4]
                       0x44, 0x89, 0x64, 0x24, 0x20,                          // mov [rsp+0x20],r12d
                       0x45, 0x03, 0xcd,                                      // add r9d,r13d
                       0x45, 0x8d, 0x44, 0x24, 0x3a,                          // lea r8d,[r12+0x3a]
                       0x45, 0x03, 0xc9},                                     // add r9d,r9d
                      {0x45, 0x8b, 0xcd, 0x0f, 0x1f, 0x44, 0x00, 0x00, 0x90,  // mov r9d,r13d
                       0x44, 0x89, 0x64, 0x24, 0x20,                          //
                       0x0f, 0x1f, 0x00,                                      //
                       0x45, 0x8d, 0x44, 0x24, 0x3a,                          //
                       0x0f, 0x1f, 0x00}};
const Edit PoisonLength {"monpoison", 4, {0x47, 0x8d, 0x0c, 0x36}, {0x47, 0x8d, 0x0c, 0xb6}};  // lea r9d,[r14+r14] -> [r14+r14*4]
const Edit Freeze {"champcc", 3, {0x8d, 0x50, 0x08}, {0x8d, 0x50, 0x0c}};                      // lea edx,[rax+8], eax = 0
const Edit Stun {"champcc", 3, {0x8d, 0x50, 0x07}, {0x8d, 0x50, 0x0b}};                        // lea edx,[rax+7], eax = 1
const Edit Hellforge {"hellforge", 2, {0x48, 0x8d}, {0xeb, 0x07}};                             // lea rdi,Hell's list -> jmp to Nightmare's lea
const Edit Recharge {"recharge", 5, {0xba, 0x10, 0x27, 0x00, 0x00}, {0xba, 0x20, 0x4e, 0x00, 0x00}};  // mov edx,10000 -> 20000

// The hireling's sum. At the site: eax = his experience, ebx = the kill's, r14 = his hireling.txt record (+0x20 Exp/Lvl), r15d = his
// level, r8 to r11 free. Level n starts at n * n * (n + 1) * Exp/Lvl (0x3c1ac0), so level L is (L + 1) * (3L + 2) * Exp/Lvl long.
extern const uint8_t MercXpSite[4];
const uint8_t MercXpSite[4] = {0x8d, 0x2c, 0x58, 0xe8};  // lea ebp,[rax+rbx*2] / call 0x300c70 (the highest level)
constexpr size_t MercXpCaveSize = 38;

auto Rel32(uint8_t* at, uint64_t next, uint64_t target) noexcept -> bool {
	const int64_t delta = static_cast<int64_t>(target - next);
	const auto rel = static_cast<int32_t>(delta);
	std::memcpy(at, &rel, sizeof(rel));
	return rel == delta;
}

// The cave of the call: ebp = eax + min(ebx, level length / 64), then on to the function D2R calls there. A leaf that ends in a jump,
// so it needs no unwind data.
auto MercXpCave(uint8_t (&out)[MercXpCaveSize], uint64_t cave, uint64_t highestLevel) noexcept -> bool {
	const uint8_t code[MercXpCaveSize] = {
		0x47, 0x8d, 0x44, 0x7f, 0x02,        // +00 lea r8d,[r15+r15*2+2]
		0x45, 0x8d, 0x4f, 0x01,              // +05 lea r9d,[r15+1]
		0x45, 0x0f, 0xaf, 0xc1,              // +09 imul r8d,r9d
		0x45, 0x0f, 0xaf, 0x46, 0x20,        // +0d imul r8d,[r14+0x20]
		0x41, 0xc1, 0xe8, 0x06,              // +12 shr r8d,6
		0x44, 0x3b, 0xc3,                    // +16 cmp r8d,ebx
		0x44, 0x0f, 0x47, 0xc3,              // +19 cmova r8d,ebx
		0x42, 0x8d, 0x2c, 0x00,              // +1d lea ebp,[rax+r8]
		0xe9, 0x00, 0x00, 0x00, 0x00,        // +21 jmp highestLevel
	};
	std::memcpy(out, code, sizeof(code));
	return Rel32(out + 0x22, cave + 0x26, highestLevel);
}

}  // namespace code_numbers

namespace {

using code_numbers::Edit;

sigscan::Entry g_poison {"MonsterPoisonHit", "monpoison", sigscan::Kind::Code, 0, 0,
                         "47 8d 0c a4 45 33 e4 45 03 c9 48 8b d3 90 44 89 64 24 20 40 0f b6 cf 45 8d 44 24 39 e8 ?? ?? ?? ?? "
                         "46 8d 0c ad 00 00 00 00"};
constexpr uint64_t PoisonMaxAt = 0x21;
constexpr uint64_t PoisonLengthAt = 0x46;
sigscan::Entry* const g_poisonOwn[] = {&g_poison};
constexpr sigscan::CacheRow PoisonCache93847[] = {{&g_poison, 0x5894c0}};
constexpr sigscan::Cache PoisonCaches[] = {{0x6ab3782c, PoisonCache93847, 1}};
const own_sigs::Register g_poisonRegister {"monpoison", g_poisonOwn, g_poisonOwn, PoisonCaches};

sigscan::Entry g_freeze {"FreezeUniqueTest", "champcc", sigscan::Kind::Code, 8, 0,
                         "85 c0 0f 85 ?? ?? ?? ?? 8d 50 08 48 8b cf e8 ?? ?? ?? ?? 84 c0 0f 85 ?? ?? ?? ?? 48 8b cf"};
sigscan::Entry g_stun {"StunUniqueTest", "champcc", sigscan::Kind::Code, 9, 0,
                       "83 f8 01 0f 85 ?? ?? ?? ?? 8d 50 07 48 8b cf e8 ?? ?? ?? ?? 84 c0 74 3f"};
sigscan::Entry* const g_ccOwn[] = {&g_freeze, &g_stun};
constexpr sigscan::CacheRow CcCache93847[] = {{&g_freeze, 0x4515f8}, {&g_stun, 0x451c67}};
constexpr sigscan::Cache CcCaches[] = {{0x6ab3782c, CcCache93847, 2}};
const own_sigs::Register g_ccRegister {"champcc", g_ccOwn, g_ccOwn, CcCaches};

// The choice of the rune list by difficulty; the pattern holds the lea of Nightmare's list right after the patched one
sigscan::Entry g_forge {"HellforgeHellList", "hellforge", sigscan::Kind::Code, 17, 0,
                        "48 8d 3d ?? ?? ?? ?? 83 e9 01 74 0e 83 f9 01 75 10 48 8d 3d ?? ?? ?? ?? eb 07 48 8d 3d"};
sigscan::Entry* const g_forgeOwn[] = {&g_forge};
constexpr sigscan::CacheRow ForgeCache93847[] = {{&g_forge, 0x5e46a7}};
constexpr sigscan::Cache ForgeCaches[] = {{0x6ab3782c, ForgeCache93847, 1}};
const own_sigs::Register g_forgeRegister {"hellforge", g_forgeOwn, g_forgeOwn, ForgeCaches};

sigscan::Entry g_mercXp {"HirelingExperienceSum", "mercxp", sigscan::Kind::Code, 13, 0, "0f b6 8f 06 01 00 00 33 d2 89 44 24 30 8d 2c 58 e8"};
sigscan::Entry* const g_mercXpOwn[] = {&g_mercXp};
constexpr sigscan::CacheRow MercXpCache93847[] = {{&g_mercXp, 0x44f557}};
constexpr sigscan::Cache MercXpCaches[] = {{0x6ab3782c, MercXpCache93847, 1}};
const own_sigs::Register g_mercXpRegister {"mercxp", g_mercXpOwn, g_mercXpOwn, MercXpCaches};

sigscan::Entry g_recharge {"ChargeRepairPrice", "recharge", sigscan::Kind::Code, 7, 0, "25 00 00 40 00 75 0f ba 10 27 00 00 48 8b cf e8"};
sigscan::Entry* const g_rechargeOwn[] = {&g_recharge};
constexpr sigscan::CacheRow RechargeCache93847[] = {{&g_recharge, 0x37077b}};
constexpr sigscan::Cache RechargeCaches[] = {{0x6ab3782c, RechargeCache93847, 1}};
const own_sigs::Register g_rechargeRegister {"recharge", g_rechargeOwn, g_rechargeOwn, RechargeCaches};

struct Site {
	uint64_t rva;
	const Edit& edit;
};

template <size_t N>
void Apply(const D2RL::PluginContext* context, const Site (&sites)[N], const char* what, char* report, size_t size) noexcept {
	for (const Site& s : sites) {
		if (!context->PatchBytes(s.rva, s.edit.original, s.edit.size, s.edit.patched, s.edit.size)) {
			std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, not in effect: %s", static_cast<unsigned long long>(s.rva), what);
			return;
		}
	}
	std::snprintf(report, size, "on: %s, as 1.09d (0x%llx)", what, static_cast<unsigned long long>(sites[0].rva));
}

}  // namespace

void InstallMonsterPoison(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const Site sites[] = {{g_poison.rva, code_numbers::PoisonMin},
	                      {g_poison.rva + PoisonMaxAt, code_numbers::PoisonMax},
	                      {g_poison.rva + PoisonLengthAt, code_numbers::PoisonLength}};
	Apply(context, sites, "monster poison is the table's damage for 5 times its length", report, size);
}

void InstallChampionCc(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const Site sites[] = {{g_freeze.rva, code_numbers::Freeze}, {g_stun.rva, code_numbers::Stun}};
	Apply(context, sites, "champions resist freeze and stun like uniques", report, size);
}

void InstallHellforge(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const Site sites[] = {{g_forge.rva, code_numbers::Hellforge}};
	Apply(context, sites, "Hell's Hellforge gives Nightmare's runes", report, size);
}

void InstallMercExperience(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace code_numbers;
	const uint64_t site = context->exeBase + g_mercXp.rva;
	uint8_t original[8];  // the call's target is read from the image; the pattern and the four fixed bytes prove the place
	std::memcpy(original, reinterpret_cast<const void*>(site), sizeof(original));
	int32_t rel = 0;
	std::memcpy(&rel, original + 4, sizeof(rel));
	std::memcpy(original, MercXpSite, sizeof(MercXpSite));
	uint8_t* page = near_alloc::Allocate(context->exeBase);
	uint8_t cave[MercXpCaveSize];
	uint8_t call[8] = {0x0f, 0x1f, 0x00, 0xe8};
	DWORD old = 0;
	bool ok = page != nullptr && MercXpCave(cave, reinterpret_cast<uint64_t>(page), site + 8 + static_cast<int64_t>(rel)) &&
	          Rel32(call + 4, site + 8, reinterpret_cast<uint64_t>(page));
	if (ok) {
		std::memcpy(page, cave, sizeof(cave));
		ok = VirtualProtect(page, near_alloc::PageSize, PAGE_EXECUTE_READ, &old) != 0;
		FlushInstructionCache(GetCurrentProcess(), page, sizeof(cave));
	}
	if (!ok || !context->PatchBytes(g_mercXp.rva, original, sizeof(original), call, sizeof(call))) {
		if (page != nullptr) {
			VirtualFree(page, 0, MEM_RELEASE);
		}
		std::snprintf(report, size, "FAILED: no cave near the exe or bytes differ at 0x%llx, hirelings gain D2R's experience",
		              static_cast<unsigned long long>(g_mercXp.rva));
		return;
	}
	std::snprintf(report, size, "on: hirelings gain experience once, at most 1/64 of a level a kill, as 1.09d (0x%llx)",
	              static_cast<unsigned long long>(g_mercXp.rva));
}

void InstallRecharge(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const Site sites[] = {{g_recharge.rva, code_numbers::Recharge}};
	Apply(context, sites, "recharging costs twice D2R's price", report, size);
}
