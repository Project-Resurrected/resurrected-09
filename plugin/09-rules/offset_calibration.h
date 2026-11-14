// Record offsets found at table load (#323) instead of fixed per build. docs/offset-calibration.md says how to add one.
//
// The generic calibration (calib::, the toolkit's shared/plugin-common calib.h) samples any txt table and field;
// `offsets` is 09's own list: which fields, sampled from which columns, and the value each had on the builds already
// checked.
#pragma once

#include <atomic>

#include "calib.h"

namespace offsets {

// 09's record offsets: sampled from monstats.txt, or taken from the loader's table view (sizes, DataTables slots).
enum Field : int {
	MonFlags,        // uint32 flags (bits: 2 noRatio, 7 primeevil, 11 lUndead, 12 hUndead, 13 demon)
	MonLevel,        // int16 Level, Level(N), Level(H)
	MonAiParams,     // int16 aip1-8 x 3 difficulties
	MonSkills,       // int16 Skill1-8 (skills.txt rows)
	MonDrain,        // uint8 Drain, Drain(N), Drain(H)
	MonElMinD,       // int16 El1-3MinD x 3 difficulties
	MonElMaxD,       // int16 El1-3MaxD x 3 difficulties
	MonStatsSize,    // monstats record size
	TcSize,          // treasure class record size
	AffixSize,       // magic affix record size
	TablesMonStats,  // DataTables block: the monstats records pointer; the count is the int64 after it
	Count
};

struct Slot {
	std::atomic<int> value {-1};
};
inline Slot Known[Count];

// The offset of `field` in the loaded tables, -1 while unknown (tables not loaded yet, not found, ambiguous, or not
// the build cache's value). A part reading a field does D2R's own thing on -1.
inline auto Get(Field field) noexcept -> int {
	return Known[field].value.load(std::memory_order_acquire);
}

// The sampled fields, indexed by Field (MonFlags .. SampledCount - 1), and the 93847 cache value of every Field.
inline constexpr int SampledCount = MonStatsSize;
auto Sampled() noexcept -> const calib::Field*;
auto Value93847(Field field) noexcept -> int;
auto Name(Field field) noexcept -> const char*;

}  // namespace offsets
