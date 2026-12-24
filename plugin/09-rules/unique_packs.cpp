// The followers of a unique or super unique as in 1.09d (#354): two parts, `minionbonus` and `followers`.
//
// minionbonus: followers get no 3 levels and no 5 times the experience.
//   Both builds spawn the followers first, then run unique mods 1 to 4 and the leader's own mods on the leader with the unique
//   flag 1, and after each mod run it on every follower with flag 0 (1.09d D2Game 0x6fc64020, list walk 0x6fcbca90, callback
//   0x6fc64290; D2R 0x49e780 and 0x49e860, list walk 0x4a5680, callback 0x49e960). A follower restored with its room also gets
//   mods 1 to 4 with flag 0 (1.09d 0x6fc64dac, D2R 0x499210). Mod 4 adds the levels and the experience: 1.09d's (0x6fc61900)
//   does nothing with flag 0, D2R's (0x495390) never reads the flag. The part puts that test in front of D2R's handler, in the
//   handler table's cell. Every leader and champion, fresh (0x49e780) or restored (0x49af30), comes with flag 1.
//   Life is mod 2's and stays. The followers' attack rating, damage and element cells of monumod are 0 (rows 12, 14, 16 to 21,
//   patches/354-hard-coded-numbers.json), so the element mods, which read the level, still add nothing.
//
// followers: they are the leader's own class.
//   1.09d 0x6fc64020 takes the leader's class (Radament: class 3; Griswold: class 6, but his group is 0 in both). D2R 0x49ead0
//   takes monstats.minion1 when it is set. Only the two unique creators call it (0x499880, 0x499ba0; it leaves at once for a
//   champion), so normal packs, which read minion1 elsewhere, are not touched. The part puts "is it Radament" where D2R tests
//   minion1 for being empty: his minion1 is skeleton4, class 3. No other class with followers of another kind is an exception
//   in 1.09d. The count is rolled later and stays.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>

namespace unique_packs {

constexpr size_t PatchSize = 15;

extern const uint8_t ClassOriginal[PatchSize];
extern const uint8_t ClassPatched[PatchSize];
// 0x49eb4a: rax = the leader's monstats record, r13d = its class; both jumps go to 0x49eb9b, "keep r13d"
const uint8_t ClassOriginal[PatchSize] = {
	0x48, 0x8b, 0xf8,              // mov rdi,rax
	0x48, 0x85, 0xc0, 0x74, 0x49,  // test rax,rax / je keep (a living leader has a record)
	0x66, 0x83, 0x78, 0x5a, 0x00,  // cmp word [rax+0x5a],0: minion1
	0x7c, 0x42,                    // jl keep
};
const uint8_t ClassPatched[PatchSize] = {
	0x48, 0x8b, 0xf8,                          // mov rdi,rax
	0x41, 0x81, 0xfd, 0xe5, 0x00, 0x00, 0x00,  // cmp r13d,229: Radament
	0x75, 0x45,                                // jne keep
	0x0f, 0x1f, 0x00,                          // nop
};

}  // namespace unique_packs

namespace {

using d2r::Unit;
using ModFn = void (*)(Unit* unit, int32_t mod, int32_t unique) noexcept;

constexpr uint64_t LevelAddCell = 4 * 8;  // mod 4 in the table of spawn handlers, one pointer per mod

// The table, from the follower callback (0x49e960)
sigscan::Entry g_table {"UniqueModSpawnHandlers", "minionbonus", sigscan::Kind::Rip, 6, 10,
                        "48 63 c2 4c 8d 0d ?? ?? ?? ?? 4d 8b 0c c1 4d 85 c9 74 07 45 0f b6 c0"};
// Mod 4's handler, from its "level + 3, experience x5"
sigscan::Entry g_levelAdd {"UniqueModLevelAdd", "minionbonus", sigscan::Kind::Code, -0x11a, 0,
                           "45 33 c0 48 8b cb 8d 78 03 41 8d 50 0d e8 ?? ?? ?? ?? 8d 34 80"};
sigscan::Entry* const g_bonusOwn[] = {&g_table, &g_levelAdd};
constexpr sigscan::CacheRow BonusCache93847[] = {{&g_table, 0x2395fe0}, {&g_levelAdd, 0x495390}};
constexpr sigscan::Cache BonusCaches[] = {{0x6ab3782c, BonusCache93847, 2}};
const own_sigs::Register g_bonusRegister {"minionbonus", g_bonusOwn, g_bonusOwn, BonusCaches};

// ClassOriginal in the follower spawn, with the two calls before it (the leader's class into r13d, its record)
sigscan::Entry g_followerClass {"UniqueFollowerClass", "followers", sigscan::Kind::Code, 0x13, 0,
                                "44 8b e8 e8 ?? ?? ?? ?? 0f b6 c8 41 8b d5 e8 ?? ?? ?? ?? 48 8b f8 48 85 c0 74 49 66 83 78 5a 00 "
                                "7c 42"};
sigscan::Entry* const g_followersOwn[] = {&g_followerClass};
constexpr sigscan::CacheRow FollowersCache93847[] = {{&g_followerClass, 0x49eb4a}};
constexpr sigscan::Cache FollowersCaches[] = {{0x6ab3782c, FollowersCache93847, 1}};
const own_sigs::Register g_followersRegister {"followers", g_followersOwn, g_followersOwn, FollowersCaches};

ModFn g_original = nullptr;

void OnLevelAdd(Unit* unit, int32_t mod, int32_t unique) noexcept {
	if (unique != 0) {
		g_original(unit, mod, unique);
	}
}

}  // namespace

void InstallMinionBonus(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const uint64_t cell = g_table.rva + LevelAddCell;
	const uint64_t handler = context->exeBase + g_levelAdd.rva;
	g_original = reinterpret_cast<ModFn>(handler);
	if (!context->PatchWriteU64(cell, &handler, sizeof(handler), reinterpret_cast<uint64_t>(&OnLevelAdd))) {
		std::snprintf(report, size, "FAILED: the cell at 0x%llx is not mod 4's handler, followers keep D2R's 3 levels",
		              static_cast<unsigned long long>(cell));
		return;
	}
	std::snprintf(report, size, "on: followers of uniques get no levels and no extra experience, as 1.09d (table cell 0x%llx)",
	              static_cast<unsigned long long>(cell));
}

void InstallFollowers(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace unique_packs;
	const auto rva = static_cast<unsigned long long>(g_followerClass.rva);
	if (!context->PatchBytes(g_followerClass.rva, ClassOriginal, PatchSize, ClassPatched, PatchSize)) {
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, followers of uniques stay D2R's", rva);
		return;
	}
	std::snprintf(report, size, "on: uniques lead their own class, as 1.09d (0x%llx)", rva);
}
