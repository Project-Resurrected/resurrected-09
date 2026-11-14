// A part's engine addresses as signature entries (toolkit plugin-common sig.h), registered by the part's own file so
// that plugin.cpp needs no edit per part: one `own_sigs::Register` object per part, at namespace scope.
//
//   sigscan::Entry g_foo {"FooSendRefusal", "cowportal", sigscan::Kind::Code, 0, 0, "48 89 5c 24 ..."};  // 09's own
//   sigscan::Entry* const g_ownEntries[] = {&g_foo};
//   constexpr sigscan::CacheRow Cache93847[] = {{&g_foo, 0x491960}};                  // its RVA on each known build
//   constexpr sigscan::CacheRow Cache95032[] = {{&g_foo, 0x4a1b20}};
//   constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 1}, {0x6ad81202, Cache95032, 1}};
//   sigscan::Entry* const g_uses[] = {&g_foo, &d2r::sig::UnitPlayerData, &d2r::sig::RecordOffsets};
//   const own_sigs::Register g_register {"cowportal", g_uses, g_ownEntries, Caches};   // "cowportal" = the part's word
//
// plugin.cpp resolves every registered entry after d2r::Bind(), and installs the part only when every entry of its
// `uses` resolved (parts::SkipReason: otherwise it stays off alone and its report names the entry). A part that
// reads any `d2r::rva::` offset (UnitType, SkCalc1, ...) lists `&d2r::sig::RecordOffsets`. Header only, so the
// part's unit test links without plugin.cpp.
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

struct Register {
	Register(const char* word, std::span<sigscan::Entry* const> uses, std::span<sigscan::Entry* const> own,
	         std::span<const sigscan::Cache> caches) noexcept {
		if (g_count < MaxGroups) {
			g_groups[g_count++] = Group {word, uses, own, caches};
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

}  // namespace own_sigs
