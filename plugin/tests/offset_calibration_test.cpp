// offset_calibration (#323): the sampling rule (exactly one match, width, informative rows, the build cache), 09's
// fields on build 93847's layout from the merged monstats.txt, and on a real compiled table when one is given.
//
//   the 93847 case needs the merged data (python merge/merge_109d.py), else it is skipped;
//   the real-table case reads R09_MONSTATS_DUMP, a file the "offsets" part writes with the word offsetdump in
//   09-rules-off.txt (offsets-monstats-<stamp>.bin next to the plugin), else it is skipped. Never commit that file.
#include "offset_calibration.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

using calib::Cell;
using calib::Kind;
using calib::Status;

constexpr uint32_t Known = 0x11111111, Unknown = 0x22222222;
constexpr size_t Rows = 40, Size = 0x40;

void Put(std::vector<uint8_t>& recs, size_t row, size_t at, int64_t v, int width) {
	std::memcpy(recs.data() + row * Size + at, &v, static_cast<size_t>(width));
}

void Rules() {
	std::string body = "id\ta\tz\ts\tf\n";
	for (size_t i = 0; i < Rows; ++i) {
		body += "r" + std::to_string(i) + "\t" + std::to_string(i * 7 + 3) + "\t0\t" + (i % 3 == 0 ? "" : "n" + std::to_string(i % 4)) +
		        "\t" + std::to_string(i % 2) + "\n";
	}
	calib::Txt txt;
	Check(txt.Parse(body) && txt.rows.size() == Rows && txt.Column("a") == 1, "parse: header and rows");
	calib::Txt names;
	names.Parse("name\r\nn0\r\nn1\r\nExpansion\r\nn2\r\nn3\r\n");
	Check(names.rows.size() == 4 && names.Cell(2, 0) == "n2", "an Expansion row is no record (D2R skips it), CRLF lines");

	const calib::CacheRow cache[] = {{Known, 0x10}};
	const Cell a[] = {{"a", 0, 0}};
	const calib::Field fa {"a", Kind::Signed, 2, a, 1, nullptr, cache, 1};

	std::vector<uint8_t> recs(Rows * Size, 0);
	for (size_t i = 0; i < Rows; ++i) Put(recs, i, 0x10, static_cast<int64_t>(i * 7 + 3), 2);
	calib::Result r = calib::Sample(fa, txt, nullptr, recs.data(), Rows, Size);
	char why[200];
	Check(r.status == Status::Found && r.offset == 0x10, "the column is found where it sits");
	Check(calib::Decide(fa, r, Known, why, sizeof(why)) == 0x10, "found and equal to the build cache: used");
	Check(calib::Decide(fa, r, Unknown, why, sizeof(why)) == 0x10, "found on a build with no cache row: used");

	std::vector<uint8_t> shifted(Rows * Size, 0);
	for (size_t i = 0; i < Rows; ++i) Put(shifted, i, 0x14, static_cast<int64_t>(i * 7 + 3), 2);
	r = calib::Sample(fa, txt, nullptr, shifted.data(), Rows, Size);
	Check(r.status == Status::Found && r.offset == 0x14, "a shifted column is found at its new offset");
	Check(calib::Decide(fa, r, Unknown, why, sizeof(why)) == 0x14, "shifted, new build: the new offset is used");
	Check(calib::Decide(fa, r, Known, why, sizeof(why)) == -1, "shifted against the build cache: off");

	std::vector<uint8_t> twice = recs;
	for (size_t i = 0; i < Rows; ++i) Put(twice, i, 0x20, static_cast<int64_t>(i * 7 + 3), 2);
	r = calib::Sample(fa, txt, nullptr, twice.data(), Rows, Size);
	Check(r.status == Status::Ambiguous && r.offset == 0x10 && r.other == 0x20, "the column at two offsets: ambiguous");
	Check(calib::Decide(fa, r, Known, why, sizeof(why)) == -1, "ambiguous: off, even with a cache row");

	std::vector<uint8_t> odd(Rows * Size, 0);
	for (size_t i = 0; i < Rows; ++i) Put(odd, i, 0x11, static_cast<int64_t>(i * 7 + 3), 2);
	r = calib::Sample(fa, txt, nullptr, odd.data(), Rows, Size);
	Check(r.status == Status::NotFound, "an int16 at an odd offset is no match (alignment)");
	Check(calib::Decide(fa, r, Known, why, sizeof(why)) == -1, "not found: off, even with a cache row");

	const calib::Field narrow {"a8", Kind::Unsigned, 1, a, 1, nullptr, cache, 1};
	r = calib::Sample(narrow, txt, nullptr, recs.data(), Rows, Size);
	Check(r.status == Status::DoesNotFit, "values above 255 in a uint8 field: does not fit");

	const Cell z[] = {{"z", 0, 0}};
	const calib::Field fz {"z", Kind::Signed, 2, z, 1, nullptr, cache, 1};
	r = calib::Sample(fz, txt, nullptr, recs.data(), Rows, Size);
	Check(r.status == Status::TooFewSamples, "an all-zero column is never sampled (it matches any zero bytes)");
	Check(calib::Decide(fz, r, Known, why, sizeof(why)) == 0x10, "not sampled, known build: the cache row");
	Check(calib::Decide(fz, r, Unknown, why, sizeof(why)) == -1, "not sampled, new build: off");

	r = calib::Sample(fa, txt, nullptr, recs.data(), Rows - 1, Size);
	Check(r.status == Status::RowsDiffer, "a txt with another row count than the table: not sampled");

	const Cell s[] = {{"s", 0, 0}};
	const calib::Field fs {"s", Kind::Signed, 2, s, 1, "name", cache, 1};
	std::vector<uint8_t> named(Rows * Size, 0xff);  // the empty cells (no sample) hold -1
	for (size_t i = 0; i < Rows; ++i) if (i % 3 != 0) Put(named, i, 0x08, static_cast<int64_t>(i % 4), 2);
	r = calib::Sample(fs, txt, &names, named.data(), Rows, Size);
	Check(r.status == Status::Found && r.offset == 0x08, "a name column through its lookup table: the row numbers");
	Check(calib::Sample(fs, txt, nullptr, named.data(), Rows, Size).status == Status::NoColumn,
	      "a lookup field without its lookup txt: not sampled");

	const Cell f[] = {{"f", 0, 5}};
	const calib::Field ff {"f", Kind::Bit, 4, f, 1, nullptr, cache, 1};
	std::vector<uint8_t> bits(Rows * Size, 0);
	for (size_t i = 0; i < Rows; ++i) Put(bits, i, 0x0c, (i % 2 != 0 ? 0x20 : 0) | 0x101, 4);
	r = calib::Sample(ff, txt, nullptr, bits.data(), Rows, Size);
	Check(r.status == Status::Found && r.offset == 0x0c, "a flag bit: its word is found, the other bits ignored");
}

// The built mod's tables (modkit build: out/, patches applied, what the game reads), else the merge's (generated/),
// from this file's place in the repo
auto ExcelDir() -> std::filesystem::path {
	const auto root = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path();
	const auto out = root / "out" / "data" / "global" / "excel" / "base";
	return std::filesystem::exists(out / "monstats.txt") ? out : root / "generated" / "data" / "global" / "excel" / "base";
}

auto Load(const std::filesystem::path& p, calib::Txt* t) -> bool {
	return calib::LoadTxt(p.wstring().c_str(), t);
}

// The value a txt cell compiles to (-1: no sample), as Sample() reads it
auto CellValue(const calib::Field& f, const calib::Txt& txt, const calib::Txt& skills, size_t row, const Cell& c) -> int64_t {
	const std::string_view s = txt.Cell(row, txt.Column(c.column));
	if (s.empty()) return -1;
	if (f.lookupKey != nullptr) {
		const int key = skills.Column(f.lookupKey);
		for (size_t i = 0; i < skills.rows.size(); ++i) if (skills.Cell(i, key) == s) return static_cast<int64_t>(i);
		return -1;
	}
	return std::strtoll(std::string(s).c_str(), nullptr, 10);
}

// Records of 93847's layout: every sampled field at its 93847 offset (moved: MonDrain at +moveDrain), the rest zero
auto Layout93847(const calib::Txt& txt, const calib::Txt& skills, int moveDrain) -> std::vector<uint8_t> {
	const size_t size = static_cast<size_t>(offsets::Value93847(offsets::MonStatsSize));
	std::vector<uint8_t> recs(txt.rows.size() * size, 0);
	for (int i = 0; i < offsets::SampledCount; ++i) {
		const calib::Field& f = offsets::Sampled()[i];
		const int base = offsets::Value93847(static_cast<offsets::Field>(i)) + (i == offsets::MonDrain ? moveDrain : 0);
		for (size_t row = 0; row < txt.rows.size(); ++row) {
			for (size_t c = 0; c < f.cellCount; ++c) {
				const int64_t v = CellValue(f, txt, skills, row, f.cells[c]);
				uint8_t* p = recs.data() + row * size + static_cast<size_t>(base) + f.cells[c].at;
				if (f.kind == Kind::Bit) {
					uint32_t w = 0;
					std::memcpy(&w, p, 4);
					w |= v == 1 ? 1u << f.cells[c].bit : 0;
					std::memcpy(p, &w, 4);
				} else if (v != -1 || f.kind == Kind::Signed) {
					std::memcpy(p, &v, f.width);
				}
			}
		}
	}
	return recs;
}

void Build93847() {
	calib::Txt txt, skills;
	if (!Load(ExcelDir() / "monstats.txt", &txt) || !Load(ExcelDir() / "skills.txt", &skills)) {
		std::printf("skip: no merged data at %s (python merge/merge_109d.py)\n", ExcelDir().string().c_str());
		return;
	}
	constexpr uint32_t Stamp93847 = 0x6ab3782c;
	const size_t size = static_cast<size_t>(offsets::Value93847(offsets::MonStatsSize));
	const std::vector<uint8_t> recs = Layout93847(txt, skills, 0);
	for (int i = 0; i < offsets::SampledCount; ++i) {
		const calib::Field& f = offsets::Sampled()[i];
		const calib::Result r = calib::Sample(f, txt, &skills, recs.data(), txt.rows.size(), size);
		char why[200], line[300];
		const int v = calib::Decide(f, r, Stamp93847, why, sizeof(why));
		std::snprintf(line, sizeof(line), "93847 layout: %s %s (fixed 0x%x)", f.name, why,
		              offsets::Value93847(static_cast<offsets::Field>(i)));
		Check(r.status == Status::Found && v == offsets::Value93847(static_cast<offsets::Field>(i)), line);
	}
	const std::vector<uint8_t> moved = Layout93847(txt, skills, 4);
	const calib::Field& drain = offsets::Sampled()[offsets::MonDrain];
	const calib::Result r = calib::Sample(drain, txt, &skills, moved.data(), txt.rows.size(), size);
	char why[200];
	Check(r.status == Status::Found && r.offset == 0xf6, "MonDrain moved by 4 in the merged data: found at 0xf6");
	Check(calib::Decide(drain, r, 0x6ad81202, why, sizeof(why)) == 0xf6, "moved, build without a cache row: 0xf6 used");
	Check(calib::Decide(drain, r, Stamp93847, why, sizeof(why)) == -1, "moved on 93847 (cache 0xf2): off");
}

void RealTable() {
	char* path = nullptr;
	size_t pathLen = 0;
	if (_dupenv_s(&path, &pathLen, "R09_MONSTATS_DUMP") != 0) path = nullptr;
	calib::Txt txt, skills;
	if (path == nullptr || !Load(ExcelDir() / "monstats.txt", &txt) || !Load(ExcelDir() / "skills.txt", &skills)) {
		std::printf("skip: no compiled table (R09_MONSTATS_DUMP) or no merged data\n");
		return;
	}
	FILE* f = nullptr;
	uint32_t head[2] = {};
	std::vector<uint8_t> recs;
	if (fopen_s(&f, path, "rb") == 0 && f != nullptr) {
		if (std::fread(head, sizeof(head), 1, f) == 1) {
			recs.resize(static_cast<size_t>(head[0]) * head[1]);
			recs.resize(std::fread(recs.data(), 1, recs.size(), f));
		}
		std::fclose(f);
	}
	Check(!recs.empty() && recs.size() == static_cast<size_t>(head[0]) * head[1], "read the compiled monstats rows");
	if (recs.empty()) {
		std::free(path);
		return;
	}
	std::printf("compiled table %s: %u rows of 0x%x bytes\n", path, head[0], head[1]);
	Check(static_cast<int>(head[1]) == offsets::Value93847(offsets::MonStatsSize), "record size equals 93847's");
	for (int i = 0; i < offsets::SampledCount; ++i) {
		const calib::Field& fld = offsets::Sampled()[i];
		const calib::Result r = calib::Sample(fld, txt, &skills, recs.data(), head[0], head[1]);
		char why[200], line[300];
		calib::Decide(fld, r, 0, why, sizeof(why));
		std::snprintf(line, sizeof(line), "compiled table: %s %s (93847 0x%x)", fld.name, why,
		              offsets::Value93847(static_cast<offsets::Field>(i)));
		Check(r.status == Status::Found && r.offset == offsets::Value93847(static_cast<offsets::Field>(i)), line);
	}
	std::free(path);
}

}  // namespace

int main() {
	Rules();
	Build93847();
	RealTable();
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
