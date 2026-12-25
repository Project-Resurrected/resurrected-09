// A part's engine addresses as signature entries (toolkit plugin-common sig.h), registered by the part's own file so
// that plugin.cpp needs no edit per part: one `own_sigs::Register` object per part, at namespace scope.
//
//   sigscan::Entry g_foo {"FooSendRefusal", "cowportal", sigscan::Kind::Code, 0, 0, "48 89 5c 24 ..."};  // 09's own
//   sigscan::Entry* const g_ownEntries[] = {&g_foo};
//   constexpr sigscan::CacheRow Cache93847[] = {{&g_foo, 0x491960}};                  // its RVA on each known build
//   constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 1}};
//   // A row for another build (stamp, rows, count) is added only when that code has been dumped and the pattern checked
//   // on it: parked until a loader runs 3.4 code (#309); today the only image is the loader's own, 0x6ab3782c.
//   sigscan::Entry* const g_uses[] = {&g_foo, &d2r::sig::UnitPlayerData, &d2r::sig::RecordOffsets};
//   const own_sigs::Register g_register {"cowportal", g_uses, g_ownEntries, Caches};   // "cowportal" = the part's word
//
// plugin.cpp resolves every registered entry after d2r::Bind(), and installs the part only when every entry of its
// `uses` resolved (parts::SkipReason: otherwise it stays off alone and its report names the entry). A part that
// reads any `d2r::rva::` offset (UnitType, SkCalc1, ...) lists `&d2r::sig::RecordOffsets`. Header only, so the
// part's unit test links without plugin.cpp.
//
// Converting a file (the worked example is cow_portal.cpp):
//   1. `d2r::rva::<Function>` becomes `d2r::sig::<Function>` (the toolkit's shared entry, also listed in `uses`).
//   2. The hook's RVA comes from `entry.rva` (a 09 entry, resolved by the gate), not a literal; the `*Entry` bytes array
//      stays: it is the expected-bytes check of InstallInlineHook / PatchWrite.
//   3. Take a pattern from docs/research/address-scan-93847.tsv only after reading the row's note column: a row flagged
//      D2RCore.dll, size expression or chance match is not an exe pattern.
//   4. Add the `own_sigs::UsesOf("<word>")` check to the part's test (cow_portal_test.cpp: the expected count, and that
//      every own pattern parses).
#pragma once

#include "sig.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace own_sigs {

struct Group {
	const char* word = nullptr;
	std::span<sigscan::Entry* const> uses {};
	std::span<sigscan::Entry* const> own {};
	std::span<const sigscan::Cache> caches {};
};

inline constexpr size_t MaxGroups = 64;
inline Group g_groups[MaxGroups];  // zero-initialised before any Register runs
inline size_t g_count = 0;
inline size_t g_dropped = 0;  // registrations past MaxGroups: plugin.cpp logs it (a part not registered runs ungated)

struct Register {
	Register(const char* word, std::span<sigscan::Entry* const> uses, std::span<sigscan::Entry* const> own,
	         std::span<const sigscan::Cache> caches) noexcept {
		if (g_count < MaxGroups) {
			g_groups[g_count++] = Group {word, uses, own, caches};
		} else {
			++g_dropped;
		}
	}
};

// Resolves every registered own entry on the image at exeBase (0 on no image: nothing is scanned).
inline void ResolveAll(uint64_t exeBase) noexcept {
	for (size_t i = 0; i < g_count; ++i) {
		sigscan::Resolve(g_groups[i].own.data(), g_groups[i].own.size(), exeBase, g_groups[i].caches.data(),
		                 g_groups[i].caches.size());
	}
}

// The entries the part with this off-switch word reads; empty when the part has not registered (it then gates on the
// fixed 93847 image, as before).
inline auto UsesOf(const char* word) noexcept -> std::span<sigscan::Entry* const> {
	for (size_t i = 0; i < g_count; ++i) {
		if (std::strcmp(g_groups[i].word, word) == 0) {
			return g_groups[i].uses;
		}
	}
	return {};
}

// Entries two or more parts read: resolved here, listed in each such part's `uses`.
// (unit, skill, level, flag, file, line): D2R's set-skill-base-level (1.09d D2Common 10953)
inline sigscan::Entry SetSkillLevel {"SetSkillLevel", "shared", sigscan::Kind::Code, 0, 0,
                                     "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 48 83 ec 30 41 8b e8"};
// The table of unique mod handlers that run at spawn, one pointer per mod, from the follower callback (0x49e960)
inline sigscan::Entry UniqueModSpawnHandlers {"UniqueModSpawnHandlers", "shared", sigscan::Kind::Rip, 6, 10,
                                              "48 63 c2 4c 8d 0d ?? ?? ?? ?? 4d 8b 0c c1 4d 85 c9 74 07 45 0f b6 c0"};
inline sigscan::Entry* const g_sharedOwn[] = {&SetSkillLevel, &UniqueModSpawnHandlers};
inline constexpr sigscan::CacheRow SharedCache93847[] = {{&SetSkillLevel, 0x33efb0}, {&UniqueModSpawnHandlers, 0x2395fe0}};
inline constexpr sigscan::Cache SharedCaches[] = {{0x6ab3782c, SharedCache93847, 2}};
inline const Register g_sharedRegister {"shared", {}, g_sharedOwn, SharedCaches};

}  // namespace own_sigs
