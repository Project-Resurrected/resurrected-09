// umod_timer: the fail-closed byte checks, the 89-byte cave and the install order of the umodtimer part (#40).
#include <D2RLPlugin/api.h>

#define NOMINMAX
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void InstallUmodTimer(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace umod_timer {
struct Site {
	uint64_t rva;
	const uint8_t* bytes;
	size_t size;
	const char* what;
};
struct Word {
	uint32_t id;
	uint64_t target;
};
extern const Site Sites[6];
extern const Word Words[2];
extern const uint8_t JumpBytes[6];
constexpr uint64_t JumpRva = 0x49d29c;
constexpr uint64_t TableRva = 0x2396210;
constexpr uint64_t TableStride = 0x30;
constexpr uint64_t Slot2Offset = 0x10;
constexpr size_t CaveSize = 89;
auto ImageMatches(const uint8_t* image, int* bad) noexcept -> bool;
auto BuildCave(uint8_t (&out)[CaveSize], uint64_t cave, uint64_t image) noexcept -> bool;
auto BuildJump(uint8_t (&out)[6], uint64_t cave, uint64_t image) noexcept -> bool;
}  // namespace umod_timer

namespace {

using namespace umod_timer;

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

constexpr size_t ImageSize = 0x5643000;  // SizeOfImage of the dump

// A fake exe with everything the part reads set as in D2R 3.3 build 93847, and a PE header with the image size.
auto MakeImage() -> std::vector<uint8_t> {
	std::vector<uint8_t> image(ImageSize, 0);
	const uint64_t base = reinterpret_cast<uint64_t>(image.data());
	auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image.data());
	dos->e_magic = IMAGE_DOS_SIGNATURE;
	dos->e_lfanew = 0x80;
	auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image.data() + 0x80);
	nt->Signature = IMAGE_NT_SIGNATURE;
	nt->OptionalHeader.SizeOfImage = static_cast<DWORD>(ImageSize);
	for (const Site& s : Sites) {
		std::memcpy(image.data() + s.rva, s.bytes, s.size);
	}
	std::memcpy(image.data() + JumpRva, JumpBytes, sizeof(JumpBytes));
	for (const Word& w : Words) {
		const uint64_t value = base + w.target;
		std::memcpy(image.data() + TableRva + w.id * TableStride + Slot2Offset, &value, sizeof(value));
	}
	return image;
}

// Where the rel32 at `at` (the instruction ends at `next`) points.
auto Target(const uint8_t* at, uint64_t next) -> uint64_t {
	int32_t rel = 0;
	std::memcpy(&rel, at, sizeof(rel));
	return next + static_cast<int64_t>(rel);
}

// The loader's PatchBytes on the fake image: compares, then writes.
std::vector<uint8_t>* g_image = nullptr;
int g_patchCalls = 0;
bool g_patchRefuses = false;
uint8_t g_written[16];
uint64_t g_writtenRva = 0;
uint64_t g_askedCave = 0;  // where the jump pointed, also when the write was refused
DWORD g_protectAtWrite = 0;

bool __cdecl FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                            uint32_t size) noexcept {
	++g_patchCalls;
	if (size == 6 && static_cast<const uint8_t*>(bytes)[0] == 0xe9) {
		g_askedCave = Target(static_cast<const uint8_t*>(bytes) + 1, reinterpret_cast<uint64_t>(g_image->data()) + rva + 5);
		MEMORY_BASIC_INFORMATION m {};
		VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m));
		g_protectAtWrite = m.Protect;
	}
	if (g_patchRefuses || g_image == nullptr || rva + size > g_image->size() || expectedSize != size) {
		return false;
	}
	uint8_t* at = g_image->data() + rva;
	if (std::memcmp(at, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(at, bytes, size);
	std::memcpy(g_written, bytes, size);
	g_writtenRva = rva;
	return true;
}

}  // namespace

int main() {
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	// The cave of the research doc: raw bytes with the three rel32 and the imm64 as the doc gives them.
	constexpr uint64_t Base = 0x140000000;
	constexpr uint64_t Cave = 0x143000000;
	uint8_t cave[CaveSize];
	Check(BuildCave(cave, Cave, Base), "the cave builds for a cave 48 MB above the exe");
	const uint8_t doc[CaveSize] = {
		0x0f, 0x85, 0, 0, 0, 0, 0x83, 0xbc, 0x24, 0x80, 0x00, 0x00, 0x00, 0x28, 0x0f, 0x83, 0, 0, 0, 0, 0x31, 0xdb,
		0x48, 0xbf, 0x10, 0x62, 0x39, 0x42, 0x01, 0x00, 0x00, 0x00, 0x44, 0x0f, 0xb6, 0x04, 0x33, 0x41, 0x83, 0xf8, 0x28,
		0x73, 0x1f, 0x4b, 0x8d, 0x0c, 0x40, 0x48, 0x01, 0xc9, 0x4c, 0x8b, 0x54, 0xcf, 0x10, 0x4d, 0x85, 0xd2, 0x74, 0x0e,
		0x48, 0x8b, 0x54, 0x24, 0x68, 0x45, 0x89, 0xf9, 0x48, 0x89, 0xe9, 0x41, 0xff, 0xd2, 0x48, 0xff, 0xc3, 0x48, 0x83,
		0xfb, 0x09, 0x0f, 0x8d, 0, 0, 0, 0, 0xeb, 0xc7};
	uint8_t expected[CaveSize];
	std::memcpy(expected, doc, CaveSize);
	const int32_t r1 = static_cast<int32_t>(Base + 0x49d3a4 - (Cave + 0x06));
	const int32_t r2 = static_cast<int32_t>(Base + 0x49d2a2 - (Cave + 0x14));
	const int32_t r3 = static_cast<int32_t>(Base + 0x49d42a - (Cave + 0x57));
	std::memcpy(expected + 0x02, &r1, 4);
	std::memcpy(expected + 0x10, &r2, 4);
	std::memcpy(expected + 0x53, &r3, 4);
	Check(std::memcmp(cave, expected, CaveSize) == 0, "the cave is the doc's 89 bytes with the rel32 filled in");
	Check(Target(cave + 2, Cave + 6) == Base + 0x49d3a4, "event other than 2 -> the existing loop at 0x49d3a4");
	Check(Target(cave + 0x10, Cave + 0x14) == Base + 0x49d2a2, "timer id 40 or more -> the explicit branch at 0x49d2a2");
	Check(Target(cave + 0x53, Cave + 0x57) == Base + 0x49d42a, "the loop ends at the common exit 0x49d42a");
	uint64_t table = 0;
	std::memcpy(&table, cave + 0x18, sizeof(table));
	Check(table == 0x142396210, "the table address is exe + 0x2396210");
	Check(cave[0x0d] == 40 && cave[0x28] == 40, "both filters compare against 40");
	Check(0x2b + cave[0x2a] == 0x4a && 0x3c + cave[0x3b] == 0x4a && 0x59 + static_cast<int8_t>(cave[0x58]) == 0x20,
	      "the short jumps land on the increment (+4a) and back on the loop head (+20)");
	{
		// the table is built from the exe base, not a literal
		uint8_t other[CaveSize];
		BuildCave(other, 0x7ff600000000ull + 0x4000000, 0x7ff600000000ull);
		uint64_t t = 0;
		std::memcpy(&t, other + 0x18, sizeof(t));
		Check(t == 0x7ff600000000ull + 0x2396210, "the table address follows a moved exe");
	}
	Check(!BuildCave(cave, Base + 0x90000000ull, Base), "a cave out of reach of the exe is refused");
	Check(!BuildCave(cave, Base - 0x90000000ull, Base), "a cave 2.25 GB below is refused");
	uint8_t jump[6];
	Check(BuildJump(jump, Cave, Base) && jump[0] == 0xe9 && jump[5] == 0x90 && Target(jump + 1, Base + 0x49d29c + 5) == Cave,
	      "the jump at 0x49d29c is E9 rel32 90 to the cave");
	Check(!BuildJump(jump, Base + 0x90000000ull, Base), "a jump out of reach is refused");

	// The byte checks: every site and table word, one flipped bit at a time.
	std::vector<uint8_t> image = MakeImage();
	int bad = -1;
	Check(ImageMatches(image.data(), &bad), "the expected image matches");
	for (int i = 0; i < 6; ++i) {
		const Site& s = Sites[i];
		for (size_t k : {size_t(0), s.size - 1}) {
			std::vector<uint8_t> other = MakeImage();
			other[s.rva + k] ^= 0x01;
			bad = -1;
			char what[160];
			std::snprintf(what, sizeof(what), "a changed byte %zu of the site at 0x%llx fails closed (%s)", k,
			              static_cast<unsigned long long>(s.rva), s.what);
			Check(!ImageMatches(other.data(), &bad) && bad <= i, what);  // sites 0 and 1 overlap by 4 bytes
		}
	}
	for (int i = 0; i < 2; ++i) {
		std::vector<uint8_t> other = MakeImage();
		other[TableRva + Words[i].id * TableStride + Slot2Offset] ^= 0x10;
		bad = -1;
		Check(!ImageMatches(other.data(), &bad) && bad == 6 + i, "a different slot 2 table word fails closed");
	}
	Check(Sites[4].size == 46 && Sites[0].rva == 0x49d294 && Sites[5].rva == 0x49d42a, "six sites, the loop body is 46 bytes");

	// The install, on a fake exe and a fake PatchBytes.
	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];
	// a new fake exe; swap keeps the buffer's address the one the table words were built for
	const auto Reset = [&]() {
		auto fresh = MakeImage();
		image.swap(fresh);
		ctx.exeBase = reinterpret_cast<uintptr_t>(image.data());
	};

	Reset();
	g_image = &image;
	g_patchCalls = 0;
	g_patchRefuses = false;
	InstallUmodTimer(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "expected image: the part reports on");
	Check(g_patchCalls == 1 && g_writtenRva == 0x49d29c && g_written[0] == 0xe9 && g_written[5] == 0x90, "one write: the jump at 0x49d29c");
	const uint64_t exe = reinterpret_cast<uint64_t>(image.data());
	const uint64_t cavePage = Target(g_written + 1, exe + 0x49d29c + 5);
	MEMORY_BASIC_INFORMATION mbi {};
	Check(VirtualQuery(reinterpret_cast<void*>(cavePage), &mbi, sizeof(mbi)) != 0 && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_EXECUTE_READ,
	      "the cave is committed PAGE_EXECUTE_READ");
	Check(g_protectAtWrite == PAGE_EXECUTE_READ, "the cave was already executable when the jump write was asked for");
	Check(cavePage > exe + ImageSize && cavePage - exe < 0x7fffffffull, "the cave is above the image and within 2 GB");
	uint8_t built[CaveSize];
	BuildCave(built, cavePage, exe);
	Check(std::memcmp(reinterpret_cast<void*>(cavePage), built, CaveSize) == 0, "the cave in memory is the built cave");
	for (const Site& s : Sites) {
		if (s.rva == 0x49d299 || s.rva == 0x49d294) {
			continue;  // the jump bytes are inside these two sites
		}
		Check(std::memcmp(image.data() + s.rva, s.bytes, s.size) == 0, "a site other than the jump is untouched");
	}

	// Fail closed: a differing byte writes nothing and allocates nothing the jump could point at.
	Reset();
	image[0x49d3a4] = 0x34;
	g_patchCalls = 0;
	InstallUmodTimer(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::strstr(report, "0x49d3a4") != nullptr, "other bytes: FAILED, names the site");
	Check(g_patchCalls == 0, "other bytes: nothing is written");

	// The jump is refused: the part fails and the cave is freed.
	Reset();
	g_patchRefuses = true;
	g_patchCalls = 0;
	std::vector<uint8_t> before = image;
	InstallUmodTimer(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "jump refused: the part reports FAILED");
	Check(g_patchCalls == 1 && image == before, "jump refused: the exe is unchanged");
	{
		MEMORY_BASIC_INFORMATION m {};
		Check(g_askedCave != 0 && VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m)) != 0 && m.State == MEM_FREE,
		      "jump refused: the cave page is freed");
	}
	g_patchRefuses = false;

	// No PE header: no cave can be placed, nothing is written.
	Reset();
	std::memset(image.data(), 0, 0x100);
	g_patchCalls = 0;
	InstallUmodTimer(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && g_patchCalls == 0, "no PE header: FAILED, nothing written");

	api.patchBytes = nullptr;
	Reset();
	InstallUmodTimer(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "no patch API: FAILED");

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
