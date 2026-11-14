// Record offsets found at table load (#323): docs/offset-calibration.md. The "offsets" part: after every table load
// (D2RLoader's DataTablesLoaded event) it samples the loaded monstats records against the mod's own monstats.txt, finds
// the byte offset of each field in offsets.h's list, checks it against the build cache, logs one line per field and
// publishes it for the parts (offsets::Get). Off ("offsets" in 09-rules-off.txt): every field stays -1.
#include "offset_calibration.h"

#include <D2RLPlugin/api.h>

#include "build_guard.h"
#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

// --- calib: generic, moves to the toolkit ---------------------------------------------------------------------------
namespace calib {

namespace {

constexpr int64_t NoSample = INT64_MIN;

auto ParseInt(std::string_view s, int64_t* out) noexcept -> bool {
	if (s.empty() || s.size() > 20) {
		return false;
	}
	char buf[24];
	std::memcpy(buf, s.data(), s.size());
	buf[s.size()] = '\0';
	char* end = nullptr;
	const long long v = std::strtoll(buf, &end, 10);
	if (end == buf || *end != '\0') {
		return false;
	}
	*out = v;
	return true;
}

auto Fits(Kind kind, uint8_t width, int64_t v) noexcept -> bool {
	const int bits = width * 8;
	if (kind == Kind::Bit) {
		return v == 0 || v == 1;
	}
	if (kind == Kind::Unsigned) {
		return v >= 0 && (bits >= 63 || v < (int64_t {1} << bits));
	}
	return bits >= 63 || (v >= -(int64_t {1} << (bits - 1)) && v < (int64_t {1} << (bits - 1)));
}

auto Read(const uint8_t* p, Kind kind, uint8_t width) noexcept -> int64_t {
	uint64_t u = 0;
	std::memcpy(&u, p, width);  // little endian
	if (kind == Kind::Signed && width < 8 && (u >> (width * 8 - 1)) != 0) {
		u |= ~uint64_t {0} << (width * 8);
	}
	return static_cast<int64_t>(u);
}

}  // namespace

auto Txt::Parse(std::string body) noexcept -> bool {
	try {
		text = std::move(body);
		header.clear();
		rows.clear();
		std::string_view all(text);
		bool first = true;
		while (!all.empty()) {
			const size_t nl = all.find('\n');
			std::string_view line = all.substr(0, nl);
			all = nl == std::string_view::npos ? std::string_view {} : all.substr(nl + 1);
			if (!line.empty() && line.back() == '\r') {
				line.remove_suffix(1);
			}
			if (line.empty()) {
				continue;
			}
			std::vector<std::string_view> cells;
			for (;;) {
				const size_t tab = line.find('\t');
				cells.push_back(line.substr(0, tab));
				if (tab == std::string_view::npos) {
					break;
				}
				line.remove_prefix(tab + 1);
			}
			if (first) {
				header = std::move(cells);
				first = false;
			} else if (cells[0] != "Expansion") {  // D2R skips its Expansion marker rows: they compile to no record
				rows.push_back(std::move(cells));
			}
		}
		return !header.empty();
	} catch (...) {
		header.clear();
		rows.clear();
		return false;
	}
}

auto Txt::Column(std::string_view name) const noexcept -> int {
	for (size_t i = 0; i < header.size(); ++i) {
		if (header[i] == name) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

auto Txt::Cell(size_t row, int column) const noexcept -> std::string_view {
	if (row >= rows.size() || column < 0 || static_cast<size_t>(column) >= rows[row].size()) {
		return {};
	}
	return rows[row][static_cast<size_t>(column)];
}

auto LoadTxt(const wchar_t* path, Txt* txt) noexcept -> bool {
	FILE* f = nullptr;
	if (path == nullptr || _wfopen_s(&f, path, L"rb") != 0 || f == nullptr) {
		return false;
	}
	std::string body;
	bool ok = true;
	try {
		char buf[65536];
		size_t n = 0;
		while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
			body.append(buf, n);
		}
	} catch (...) {
		ok = false;
	}
	std::fclose(f);
	return ok && txt->Parse(std::move(body));
}

auto Sample(const Field& field, const Txt& txt, const Txt* lookup, const uint8_t* records, size_t count,
            size_t rowSize) noexcept -> Result {
	Result r;
	if (records == nullptr || count == 0 || txt.header.empty() || field.cellCount == 0 || field.width == 0) {
		return r;  // NoTable
	}
	if (count != txt.rows.size()) {
		r.status = Status::RowsDiffer;
		return r;
	}
	const size_t cells = field.cellCount;
	int key = -1;
	if (field.lookupKey != nullptr) {
		key = lookup != nullptr ? lookup->Column(field.lookupKey) : -1;
		if (key < 0) {
			r.status = Status::NoColumn;
			return r;
		}
	}
	size_t span = 0;
	std::vector<int> columns(cells);
	for (size_t c = 0; c < cells; ++c) {
		columns[c] = txt.Column(field.cells[c].column);
		if (columns[c] < 0) {
			r.status = Status::NoColumn;
			return r;
		}
		span = span > field.cells[c].at + field.width ? span : field.cells[c].at + field.width;
	}
	if (span > rowSize) {
		r.status = Status::NotFound;
		return r;
	}
	// The expected value of every cell of every row (NoSample: an empty cell, an unknown name, not a number)
	std::vector<int64_t> want;
	try {
		want.assign(count * cells, NoSample);
	} catch (...) {
		return r;
	}
	for (size_t row = 0; row < count; ++row) {
		for (size_t c = 0; c < cells; ++c) {
			const std::string_view s = txt.Cell(row, columns[c]);
			int64_t v = NoSample;
			if (s.empty()) {
				continue;
			}
			if (key >= 0) {
				for (size_t i = 0; i < lookup->rows.size(); ++i) {
					if (lookup->Cell(i, key) == s) {
						v = static_cast<int64_t>(i);
						break;
					}
				}
			} else if (!ParseInt(s, &v)) {
				v = NoSample;
			}
			if (v == NoSample) {
				continue;
			}
			if (!Fits(field.kind, field.width, v)) {
				r.status = Status::DoesNotFit;
				return r;
			}
			want[row * cells + c] = v;
		}
	}
	// Informative rows: a cell other than its column's most common value
	std::vector<int64_t> mode(cells, NoSample);
	for (size_t c = 0; c < cells; ++c) {
		size_t best = 0;
		for (size_t row = 0; row < count; ++row) {
			const int64_t v = want[row * cells + c];
			if (v == NoSample || v == mode[c]) {
				continue;
			}
			size_t n = 0;
			for (size_t k = 0; k < count; ++k) {
				n += want[k * cells + c] == v ? 1 : 0;
			}
			if (n > best) {
				best = n;
				mode[c] = v;
			}
		}
	}
	for (size_t row = 0; row < count; ++row) {
		bool any = false, differs = false;
		for (size_t c = 0; c < cells; ++c) {
			const int64_t v = want[row * cells + c];
			any = any || v != NoSample;
			differs = differs || (v != NoSample && v != mode[c]);
		}
		r.samples += any ? 1 : 0;
		r.informative += differs ? 1 : 0;
	}
	if (r.informative < MinInformative) {
		r.status = Status::TooFewSamples;
		return r;
	}
	int matches = 0;
	for (size_t at = 0; at + span <= rowSize; at += field.width) {
		bool ok = true;
		for (size_t row = 0; row < count && ok; ++row) {
			const uint8_t* rec = records + row * rowSize + at;
			for (size_t c = 0; c < cells && ok; ++c) {
				const int64_t v = want[row * cells + c];
				if (v == NoSample) {
					continue;
				}
				const int64_t got = Read(rec + field.cells[c].at, field.kind == Kind::Bit ? Kind::Unsigned : field.kind,
				                         field.width);
				ok = field.kind == Kind::Bit ? ((got >> field.cells[c].bit) & 1) == v : got == v;
			}
		}
		if (ok) {
			if (matches == 0) {
				r.offset = static_cast<int>(at);
			} else if (matches == 1) {
				r.other = static_cast<int>(at);
			}
			++matches;
		}
	}
	r.status = matches == 1 ? Status::Found : (matches == 0 ? Status::NotFound : Status::Ambiguous);
	if (matches == 0) {
		r.offset = -1;
	}
	return r;
}

auto Cached(const Field& field, uint32_t stamp) noexcept -> int {
	for (size_t i = 0; i < field.cacheCount; ++i) {
		if (field.cache[i].stamp == stamp) {
			return field.cache[i].offset;
		}
	}
	return -1;
}

auto Decide(const Field& field, const Result& result, uint32_t stamp, char* why, size_t size) noexcept -> int {
	const int cached = Cached(field, stamp);
	switch (result.status) {
	case Status::Found:
		if (cached >= 0 && cached != result.offset) {
			std::snprintf(why, size, "found at 0x%x but the build cache says 0x%x: off", result.offset, cached);
			return -1;
		}
		std::snprintf(why, size, "found at 0x%x (%zu rows, %zu informative)%s", result.offset, result.samples,
		              result.informative, cached >= 0 ? ", equals the build cache" : ", no cache row for this build");
		return result.offset;
	case Status::Ambiguous:
		std::snprintf(why, size, "ambiguous: found at 0x%x and 0x%x: off", result.offset, result.other);
		return -1;
	case Status::NotFound:
	case Status::DoesNotFit:
		std::snprintf(why, size, "%s: off", StatusText(result.status));
		return -1;
	default:
		if (cached >= 0) {
			std::snprintf(why, size, "not sampled (%s): the build cache's 0x%x", StatusText(result.status), cached);
			return cached;
		}
		std::snprintf(why, size, "not sampled (%s) and no cache row for this build: off", StatusText(result.status));
		return -1;
	}
}

auto StatusText(Status status) noexcept -> const char* {
	switch (status) {
	case Status::Found: return "found";
	case Status::NotFound: return "no offset holds the txt values";
	case Status::Ambiguous: return "ambiguous";
	case Status::DoesNotFit: return "a txt value does not fit the width";
	case Status::TooFewSamples: return "too few informative rows";
	case Status::NoColumn: return "a column is missing";
	case Status::RowsDiffer: return "the txt is not the loaded table";
	case Status::NoTable: return "no table";
	}
	return "?";
}

}  // namespace calib

// --- offsets: 09's fields -------------------------------------------------------------------------------------------
namespace offsets {

namespace {

using calib::Cell;
using calib::Kind;

constexpr uint32_t Stamp93847 = 0x6ab3782c;

// Columns. Each field samples every cell of the record it covers, so a match needs the whole group in place.
constexpr Cell FlagCells[] = {{"primeevil", 0, 7}, {"lUndead", 0, 11}, {"hUndead", 0, 12}, {"demon", 0, 13}};
constexpr Cell LevelCells[] = {{"Level", 0, 0}, {"Level(N)", 2, 0}, {"Level(H)", 4, 0}};
constexpr Cell AiCells[] = {
	{"aip1", 0, 0}, {"aip1(N)", 2, 0}, {"aip1(H)", 4, 0}, {"aip2", 6, 0}, {"aip2(N)", 8, 0}, {"aip2(H)", 10, 0},
	{"aip3", 12, 0}, {"aip3(N)", 14, 0}, {"aip3(H)", 16, 0}, {"aip4", 18, 0}, {"aip4(N)", 20, 0}, {"aip4(H)", 22, 0},
	{"aip5", 24, 0}, {"aip5(N)", 26, 0}, {"aip5(H)", 28, 0}, {"aip6", 30, 0}, {"aip6(N)", 32, 0}, {"aip6(H)", 34, 0},
	{"aip7", 36, 0}, {"aip7(N)", 38, 0}, {"aip7(H)", 40, 0}, {"aip8", 42, 0}, {"aip8(N)", 44, 0}, {"aip8(H)", 46, 0},
};
constexpr Cell SkillCells[] = {{"Skill1", 0, 0}, {"Skill2", 2, 0}, {"Skill3", 4, 0}, {"Skill4", 6, 0},
                               {"Skill5", 8, 0}, {"Skill6", 10, 0}, {"Skill7", 12, 0}, {"Skill8", 14, 0}};
constexpr Cell DrainCells[] = {{"Drain", 0, 0}, {"Drain(N)", 1, 0}, {"Drain(H)", 2, 0}};
constexpr Cell MinCells[] = {{"El1MinD", 0, 0}, {"El1MinD(N)", 2, 0}, {"El1MinD(H)", 4, 0},
                             {"El2MinD", 6, 0}, {"El2MinD(N)", 8, 0}, {"El2MinD(H)", 10, 0},
                             {"El3MinD", 12, 0}, {"El3MinD(N)", 14, 0}, {"El3MinD(H)", 16, 0}};
constexpr Cell MaxCells[] = {{"El1MaxD", 0, 0}, {"El1MaxD(N)", 2, 0}, {"El1MaxD(H)", 4, 0},
                             {"El2MaxD", 6, 0}, {"El2MaxD(N)", 8, 0}, {"El2MaxD(H)", 10, 0},
                             {"El3MaxD", 12, 0}, {"El3MaxD(N)", 14, 0}, {"El3MaxD(H)", 16, 0}};

// The build cache: every field's verified offset per build (a new build: add its rows once the log shows them found)
constexpr calib::CacheRow C3c[] = {{Stamp93847, 0x3c}};
constexpr calib::CacheRow Cfc[] = {{Stamp93847, 0xfc}};
constexpr calib::CacheRow C90[] = {{Stamp93847, 0x90}};
constexpr calib::CacheRow C1c4[] = {{Stamp93847, 0x1c4}};
constexpr calib::CacheRow Cf2[] = {{Stamp93847, 0xf2}};
constexpr calib::CacheRow C160[] = {{Stamp93847, 0x160}};
constexpr calib::CacheRow C172[] = {{Stamp93847, 0x172}};
constexpr calib::CacheRow C1fc[] = {{Stamp93847, 0x1fc}};
constexpr calib::CacheRow C150[] = {{Stamp93847, 0x150}};
constexpr calib::CacheRow C8c[] = {{Stamp93847, 0x8c}};
constexpr calib::CacheRow Cf58[] = {{Stamp93847, 0xf58}};

#define CELLS(a) a, std::size(a)
const calib::Field Fields[Count] = {
	{"MonFlags", Kind::Bit, 4, CELLS(FlagCells), nullptr, CELLS(C3c)},
	{"MonLevel", Kind::Signed, 2, CELLS(LevelCells), nullptr, CELLS(Cfc)},
	{"MonAiParams", Kind::Signed, 2, CELLS(AiCells), nullptr, CELLS(C90)},
	{"MonSkills", Kind::Signed, 2, CELLS(SkillCells), "skill", CELLS(C1c4)},
	{"MonDrain", Kind::Unsigned, 1, CELLS(DrainCells), nullptr, CELLS(Cf2)},
	{"MonElMinD", Kind::Signed, 2, CELLS(MinCells), nullptr, CELLS(C160)},
	{"MonElMaxD", Kind::Signed, 2, CELLS(MaxCells), nullptr, CELLS(C172)},
	// From the loader's table view, not sampled
	{"MonStatsSize", Kind::Unsigned, 0, nullptr, 0, nullptr, CELLS(C1fc)},
	{"TcSize", Kind::Unsigned, 0, nullptr, 0, nullptr, CELLS(C150)},
	{"AffixSize", Kind::Unsigned, 0, nullptr, 0, nullptr, CELLS(C8c)},
	{"TablesMonStats", Kind::Unsigned, 0, nullptr, 0, nullptr, CELLS(Cf58)},
};
#undef CELLS

const D2RL::PluginContext* g_context = nullptr;
const D2RL::DataTableService* g_tables = nullptr;
uint32_t g_stamp = 0;
char* g_report = nullptr;
size_t g_reportSize = 0;
bool g_dump = false;  // "offsetdump" in 09-rules-off.txt: write the sampled monstats rows next to the plugin (#323 test)
constexpr size_t MaxBlock = 0x2000;  // the DataTables block bytes searched for the monstats pointer

auto View(D2RL::DataTables::Bank bank, D2RL::DataTables::TableId id, D2RL::DataTables::TableView* view) noexcept -> bool {
	*view = {.structSize = D2RL::DataTables::TableViewSize, .tableId = id, .bank = bank};
	return g_tables->getTable(g_context, bank, id, view) == D2RL::DataTables::Result::Success &&
	       D2RL::DataTables::HasTableViewField(view, D2RL::DataTables::TableViewRequiredSize) && view->rows != nullptr &&
	       view->rowCount != 0;
}

auto ReadGuarded(const void* from, void* to, size_t n) noexcept -> bool {
	__try {
		std::memcpy(to, from, n);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

// The DataTables block slot holding the monstats records pointer (the int64 count after it): exactly one slot in all
// data sets may hold both.
auto FindTablesSlot(const D2RL::DataTables::TableView& monstats) noexcept -> calib::Result {
	calib::Result r;
	using TablesFn = uint8_t* (*)(uint8_t set) noexcept;
	const auto tables = d2r::Engine<TablesFn>(d2r::sig::DataTables);
	if (tables == nullptr) {
		return r;  // NoTable: DataTables not found on this image
	}
	int matches = 0;
	for (int set = 0; set < 4; ++set) {
		uint8_t* block = tables(static_cast<uint8_t>(set));
		uint8_t copy[MaxBlock + 8];
		if (block == nullptr || !ReadGuarded(block, copy, sizeof(copy))) {
			continue;
		}
		for (size_t at = 0; at < MaxBlock; at += 8) {
			uint64_t p = 0, n = 0;
			std::memcpy(&p, copy + at, 8);
			std::memcpy(&n, copy + at + 8, 8);
			// Data sets can share one block: the same slot found again is still one match
			if (p == reinterpret_cast<uint64_t>(monstats.rows) && n == monstats.rowCount &&
			    static_cast<int>(at) != r.offset && static_cast<int>(at) != r.other) {
				(matches == 0 ? r.offset : r.other) = static_cast<int>(at);
				++matches;
			}
		}
	}
	r.status = matches == 1 ? calib::Status::Found : (matches == 0 ? calib::Status::NotFound : calib::Status::Ambiguous);
	r.samples = r.informative = 1;
	return r;
}

auto FromSize(uint32_t rowSize) noexcept -> calib::Result {
	calib::Result r;
	if (rowSize != 0) {
		r.status = calib::Status::Found;
		r.offset = static_cast<int>(rowSize);
		r.samples = r.informative = 1;
	}
	return r;
}

void Publish(Field f, const calib::Result& result, int stockValue) noexcept {
	char why[200];
	const int value = calib::Decide(Fields[f], result, g_stamp, why, sizeof(why));
	Known[f].value.store(value, std::memory_order_release);
	plog::Info("offsets: %s %s; 93847: 0x%x%s", Fields[f].name, why, stockValue,
	           value < 0 ? "" : (value == stockValue ? ", same" : ", MOVED"));
}

void Dump(const D2RL::DataTables::TableView& view) noexcept {
	if (!g_dump || g_context->pluginDirectory == nullptr) {
		return;
	}
	wchar_t path[600];
	std::swprintf(path, std::size(path), L"%ls\\offsets-monstats-%08x.bin", g_context->pluginDirectory, g_stamp);
	FILE* f = nullptr;
	if (_wfopen_s(&f, path, L"wb") == 0 && f != nullptr) {
		const uint32_t head[2] = {view.rowCount, view.rowSize};
		std::fwrite(head, sizeof(head), 1, f);
		std::fwrite(view.rows, view.rowSize, view.rowCount, f);
		std::fclose(f);
		plog::Info("offsets: wrote %u monstats rows of %u bytes to %ls", view.rowCount, view.rowSize, path);
	}
}

// Sample() on the loader's rows; a fault reads as no table
auto SampleGuarded(const calib::Field& field, const calib::Txt& txt, const calib::Txt* lookup, const uint8_t* rows,
                   size_t count, size_t rowSize) noexcept -> calib::Result {
	calib::Result r;
	__try {
		r = calib::Sample(field, txt, lookup, rows, count, rowSize);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		r = calib::Result {};
	}
	return r;
}

// Rows of the first loaded bank and its txt folder (Lod and Classic read excel/base/, Reign of the Warlock excel/)
struct Bank {
	D2RL::DataTables::Bank bank;
	const char* name;
	const wchar_t* folder;
};
constexpr Bank Banks[] = {
	{D2RL::DataTables::Bank::Lod, "Lod", L"excel\\base"},
	{D2RL::DataTables::Bank::Rotw, "Rotw", L"excel"},
	{D2RL::DataTables::Bank::Classic, "Classic", L"excel\\base"},
};

auto LoadModTxt(const wchar_t* folder, const wchar_t* file, calib::Txt* txt) noexcept -> bool {
	if (g_context->activeMod == nullptr) {
		return false;
	}
	// <mod>\<mod>.mpq\data\global\...: the mod folder from the loader, else two up from the plugin
	const wchar_t* roots[] = {g_context->modDirectory, g_context->pluginDirectory};
	const wchar_t* up[] = {L"", L"\\..\\.."};
	for (int i = 0; i < 2; ++i) {
		wchar_t path[700];
		if (roots[i] != nullptr &&
		    std::swprintf(path, std::size(path), L"%ls%ls\\%hs.mpq\\data\\global\\%ls\\%ls", roots[i], up[i],
		                  g_context->activeMod, folder, file) > 0 &&
		    calib::LoadTxt(path, txt)) {
			return true;
		}
	}
	plog::Warn("offsets: no %ls\\%ls under the mod folder %ls", folder, file,
	           g_context->modDirectory != nullptr ? g_context->modDirectory : L"?");
	return false;
}

void Calibrate(uint64_t revision) noexcept {
	using D2RL::DataTables::TableId;
	D2RL::DataTables::TableView monstats {};
	const Bank* bank = nullptr;
	for (const Bank& b : Banks) {
		if (View(b.bank, TableId::MonStats, &monstats)) {
			bank = &b;
			break;
		}
	}
	calib::Txt txt, skills;
	const bool haveTxt = bank != nullptr && LoadModTxt(bank->folder, L"monstats.txt", &txt);
	const bool haveSkills = bank != nullptr && LoadModTxt(bank->folder, L"skills.txt", &skills);
	plog::Info("offsets: table load %llu: monstats %s (%u rows of %u bytes), monstats.txt %s (%zu rows), skills.txt %s",
	           static_cast<unsigned long long>(revision), bank != nullptr ? bank->name : "not loaded",
	           bank != nullptr ? monstats.rowCount : 0, bank != nullptr ? monstats.rowSize : 0,
	           haveTxt ? "read" : "missing", txt.rows.size(), haveSkills ? "read" : "missing");
	if (bank != nullptr) {
		Dump(monstats);
	}
	const uint8_t* rows = bank != nullptr ? static_cast<const uint8_t*>(monstats.rows) : nullptr;
	for (int f = 0; f < SampledCount; ++f) {
		const calib::Result r = rows != nullptr && haveTxt
			? SampleGuarded(Fields[f], txt, haveSkills ? &skills : nullptr, rows, monstats.rowCount, monstats.rowSize)
			: calib::Result {};
		Publish(static_cast<Field>(f), r, Value93847(static_cast<Field>(f)));
	}
	D2RL::DataTables::TableView view {};
	Publish(MonStatsSize, FromSize(bank != nullptr ? monstats.rowSize : 0), Value93847(MonStatsSize));
	Publish(TcSize, FromSize(bank != nullptr && View(bank->bank, TableId::TreasureClasses, &view) ? view.rowSize : 0),
	        Value93847(TcSize));
	Publish(AffixSize, FromSize(bank != nullptr && View(bank->bank, TableId::MagicAffixes, &view) ? view.rowSize : 0),
	        Value93847(AffixSize));
	Publish(TablesMonStats, bank != nullptr ? FindTablesSlot(monstats) : calib::Result {}, Value93847(TablesMonStats));
	int known = 0;
	for (const Slot& s : Known) {
		known += s.value.load() >= 0 ? 1 : 0;
	}
	if (g_report != nullptr) {
		std::snprintf(g_report, g_reportSize, "on: %d of %d offsets known (table load %llu, bank %s)", known,
		              static_cast<int>(Count), static_cast<unsigned long long>(revision),
		              bank != nullptr ? bank->name : "none");
	}
	plog::Info("offsets: %d of %d known", known, static_cast<int>(Count));
}

void __cdecl OnTablesLoaded(const D2RL::PluginContext* context, const D2RL::Lifecycle::DataTablesLoadedEvent* event,
                            void*) noexcept {
	if (context == nullptr || !D2RL::Lifecycle::HasDataTablesLoadedEventField(event, D2RL::Lifecycle::DataTablesLoadedEventRequiredSize)) {
		return;
	}
	for (Slot& s : Known) {
		s.value.store(-1, std::memory_order_release);  // the old tables' pointers and sizes are gone
	}
	Calibrate(event->revision);
}

}  // namespace

auto Sampled() noexcept -> const calib::Field* {
	return Fields;
}

auto Value93847(Field field) noexcept -> int {
	return calib::Cached(Fields[field], Stamp93847);
}

auto Name(Field field) noexcept -> const char* {
	return Fields[field].name;
}

}  // namespace offsets

void InstallOffsetCalibration(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace offsets;
	g_context = context;
	g_stamp = build_guard::ImageStamp(context->exeBase);
	g_dump = off_switch::Off("offsetdump");
	const D2RL::DataTableService* tables = nullptr;
	const D2RL::LifecycleService* lifecycle = nullptr;
	if (context->QueryService(&tables) != D2RL::ServiceQueryResult::Success ||
	    !D2RL::HasDataTableServiceField(tables, D2RL::DataTableServiceRequiredSize) ||
	    context->QueryService(&lifecycle) != D2RL::ServiceQueryResult::Success ||
	    !D2RL::HasLifecycleServiceField(lifecycle, D2RL::LifecycleServiceRequiredSize)) {
		std::snprintf(report, size, "off: D2RLoader has no data table or lifecycle service");
		return;
	}
	g_tables = tables;
	const D2RL::Lifecycle::DataTablesLoadedListener listener {
		.structSize = D2RL::Lifecycle::DataTablesLoadedListenerSize,
		.flags = 0,
		.callback = OnTablesLoaded,
		.userData = nullptr,
	};
	D2RL::Lifecycle::ListenerHandle handle = D2RL::Lifecycle::InvalidHandle;
	if (lifecycle->registerDataTablesLoadedListener(context, &listener, &handle) != D2RL::Lifecycle::Result::Success) {
		std::snprintf(report, size, "off: the table load listener was refused");
		return;
	}
	g_report = report;
	g_reportSize = size;
	std::snprintf(report, size, "on: waiting for the tables%s", g_dump ? ", dumping monstats" : "");
}
