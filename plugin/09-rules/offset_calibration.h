// Record offsets found at table load (#323) instead of fixed per build. docs/offset-calibration.md says how to add one.
//
// Two halves. `calib` is generic (any txt table, any field) and moves to the toolkit's shared/plugin-common (calib.h)
// once that change lands; `offsets` is 09's own list: which fields, sampled from which columns, and the value each
// had on the builds already checked.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace calib {

// A txt table as D2R reads it: tab separated, the first line names the columns, every later line is one row, in order.
struct Txt {
	std::string text;
	std::vector<std::string_view> header;
	std::vector<std::vector<std::string_view>> rows;

	auto Parse(std::string body) noexcept -> bool;  // false when there is no header line
	auto Column(std::string_view name) const noexcept -> int;  // -1 when absent
	auto Cell(size_t row, int column) const noexcept -> std::string_view;  // "" out of range
};
auto LoadTxt(const wchar_t* path, Txt* txt) noexcept -> bool;

enum class Kind : uint8_t { Signed, Unsigned, Bit };

// One sampled column: where its value sits from the field's start, and for Kind::Bit which bit of the flag word.
struct Cell {
	const char* column;
	uint16_t at;
	uint8_t bit;
};

// A field's verified offset on one build (PE TimeDateStamp).
struct CacheRow {
	uint32_t stamp;
	int offset;
};

// A record field found by sampling: the byte offset in the record where every row holds exactly the txt values.
struct Field {
	const char* name;
	Kind kind;
	uint8_t width;  // bytes of one cell; Kind::Bit: of the flag word holding the bits
	const Cell* cells;
	size_t cellCount;
	const char* lookupKey;  // non-null: a cell names a row of the lookup txt by this column, and the value is its row
	const CacheRow* cache;
	size_t cacheCount;
};

enum class Status : uint8_t {
	Found,
	NotFound,       // no offset holds the values: off
	Ambiguous,      // more than one offset holds them: off
	DoesNotFit,     // a txt value does not fit the field's width: off
	TooFewSamples,  // the column is too uniform to tell a real match from a coincidence: not sampled
	NoColumn,       // the txt lacks a column (or the lookup txt its key): not sampled
	RowsDiffer,     // the txt is not the table the game loaded (row count): not sampled
	NoTable,        // no records or no txt: not sampled
};

// The sampling rule. Only rows with a value count (an empty cell or an unknown lookup name is no sample), and a row
// is informative when one of its cells differs from that column's most common value. A field needs this many
// informative rows: another offset can then only match by holding the same column, which the exactly-one rule catches.
inline constexpr size_t MinInformative = 16;

struct Result {
	Status status = Status::NoTable;
	int offset = -1;  // Found: the offset; Ambiguous: the first match
	int other = -1;   // Ambiguous: the second match
	size_t samples = 0;
	size_t informative = 0;
};

// Matches `field` against `count` records of `rowSize` bytes. A candidate offset is a multiple of the width (the
// compiled records keep their fields aligned) and must hold every sample of every row; exactly one may.
auto Sample(const Field& field, const Txt& txt, const Txt* lookup, const uint8_t* records, size_t count,
            size_t rowSize) noexcept -> Result;

// The offset to use: the found one unless the build's cache row says otherwise; when the table could not be sampled,
// the build's cache row; else -1 (the parts reading it stay off). `why` gets one line for the log.
auto Decide(const Field& field, const Result& result, uint32_t stamp, char* why, size_t size) noexcept -> int;

// The field's cache row for `stamp`, or -1.
auto Cached(const Field& field, uint32_t stamp) noexcept -> int;

auto StatusText(Status status) noexcept -> const char*;

}  // namespace calib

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
