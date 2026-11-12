// hire_level: the two patches of the hirelevel part run as machine code (#42), their byte checks and the install order.
#include <D2RLPlugin/api.h>

#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void InstallHireLevel(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace hire_level {
constexpr uint64_t DrawRva = 0x3c18f3;
constexpr uint64_t LevelRva = 0x3c195e;
constexpr uint64_t EntryRva = 0x3c17b0;
extern const uint8_t DrawExpected[10];
extern const uint8_t DrawPatched[10];
extern const uint8_t LevelExpected[22];
extern const uint8_t LevelPatched[22];
extern const uint8_t EntryBytes[20];
}  // namespace hire_level

namespace {

using namespace hire_level;

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// Runs `code` the way 0x3c195e does: rbx = the row (Level at +0x1c), edx = the draw, r10d = r10. Returns r9d | r8d << 32.
using LevelStub = uint64_t (*)(const void* row, uint32_t draw, uint32_t r10);
auto MakeLevelStub(const uint8_t* code, size_t size) -> LevelStub {
	std::vector<uint8_t> b = {0x53, 0x48, 0x89, 0xcb, 0x45, 0x89, 0xc2};  // push rbx / mov rbx,rcx / mov r10d,r8d
	b.insert(b.end(), code, code + size);
	const uint8_t tail[] = {0x49, 0xc1, 0xe0, 0x20, 0x44, 0x89, 0xc8, 0x4c, 0x09, 0xc0, 0x5b, 0xc3};  // shl r8,32 / mov eax,r9d / or rax,r8 / pop rbx / ret
	b.insert(b.end(), tail, tail + sizeof(tail));
	void* exec = VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	std::memcpy(exec, b.data(), b.size());
	return reinterpret_cast<LevelStub>(exec);
}

// Runs `code` the way 0x3c18f3 does: rbx = the row (diff at +0x7c), eax = the player's level. Returns r9d | r10d << 32.
using DrawStub = uint64_t (*)(const void* row, uint32_t player);
auto MakeDrawStub(const uint8_t* code, size_t size) -> DrawStub {
	std::vector<uint8_t> b = {0x53, 0x48, 0x89, 0xcb, 0x89, 0xd0};  // push rbx / mov rbx,rcx / mov eax,edx
	b.insert(b.end(), code, code + size);
	const uint8_t tail[] = {0x49, 0xc1, 0xe2, 0x20, 0x44, 0x89, 0xc8, 0x4c, 0x09, 0xd0, 0x5b, 0xc3};  // shl r10,32 / mov eax,r9d / or rax,r10 / pop rbx / ret
	b.insert(b.end(), tail, tail + sizeof(tail));
	void* exec = VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	std::memcpy(exec, b.data(), b.size());
	return reinterpret_cast<DrawStub>(exec);
}

struct Row {
	uint8_t pad0[0x1c];
	int32_t level;
	uint8_t pad1[0x7c - 0x20];
	int32_t diff;
};

constexpr size_t ImageSize = 0x5643000;

auto MakeImage() -> std::vector<uint8_t> {
	std::vector<uint8_t> image(ImageSize, 0);
	std::memcpy(image.data() + EntryRva, EntryBytes, sizeof(EntryBytes));
	std::memcpy(image.data() + DrawRva, DrawExpected, sizeof(DrawExpected));
	std::memcpy(image.data() + LevelRva, LevelExpected, sizeof(LevelExpected));
	return image;
}

std::vector<uint8_t>* g_image = nullptr;
int g_patchCalls = 0;
uint64_t g_refuseRva = 0;
std::vector<uint64_t> g_written;

bool __cdecl FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                            uint32_t size) noexcept {
	++g_patchCalls;
	if (rva == g_refuseRva || g_image == nullptr || rva + size > g_image->size() || expectedSize != size) {
		return false;
	}
	uint8_t* at = g_image->data() + rva;
	if (std::memcmp(at, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(at, bytes, size);
	g_written.push_back(rva);
	return true;
}

}  // namespace

int main() {
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	static_assert(sizeof(Row) > 0x7c);
	static_assert(sizeof(DrawExpected) == sizeof(DrawPatched) && sizeof(LevelExpected) == sizeof(LevelPatched));

	// The original 22 bytes, as the model of D2R: r10d = P - diff, level = draw + P - diff, at least 2.
	const LevelStub original = MakeLevelStub(LevelExpected, sizeof(LevelExpected));
	const LevelStub patched = MakeLevelStub(LevelPatched, sizeof(LevelPatched));
	const auto level = [](uint64_t r) { return static_cast<int32_t>(r & 0xffffffff); };
	Check(level(original(nullptr, 3, 30 - 5)) == 28, "model: D2R at player 30, diff 5, draw 3: 28");
	Check(level(original(nullptr, 0, 1 - 5)) == 2, "model: D2R floors the level at 2");
	Check(static_cast<int32_t>(original(nullptr, 0, 0) >> 32) == 10, "model: r8d is 10 afterwards");

	// The patched level: min(row.Level + draw, P), r8d still 10.
	Row row {};
	for (int rowLevel : {1, 3, 25, 49, 80}) {
		for (int player : {1, 2, 5, 8, 20, 30, 80, 99}) {
			for (int draw = 0; draw < 5; ++draw) {
				row.level = rowLevel;
				const uint64_t r = patched(&row, static_cast<uint32_t>(draw), static_cast<uint32_t>(player));
				const int want = std::min(rowLevel + draw, player);
				if (level(r) != want || static_cast<int32_t>(r >> 32) != 10) {
					char what[160];
					std::snprintf(what, sizeof(what), "row level %d, draw %d, player %d: got %d (r8d %d), want %d", rowLevel, draw, player,
					              level(r), static_cast<int32_t>(r >> 32), want);
					Check(false, what);
				}
			}
		}
	}
	Check(g_failures == 0, "min(row level + draw, player) for 5 row levels x 8 player levels x 5 draws, r8d 10");
	row.level = 3;
	Check(level(patched(&row, 4, 20)) == 7 && level(patched(&row, 0, 20)) == 3, "row level 3, player 20: 3 to 7 (D2R gave 15 to 19)");
	row.level = 25;
	Check(level(patched(&row, 4, 20)) == 20, "row level 25, player 20: the player's level (below the row, as 1.09d)");
	row.level = 1;
	Check(level(patched(&row, 0, 1)) == 1, "player 1, row level 1: 1 (no floor of 2)");

	// The patched draw: the divisor is 5 whatever the row says, r10d is the player's level.
	const DrawStub drawOriginal = MakeDrawStub(DrawExpected, sizeof(DrawExpected));
	const DrawStub drawPatched = MakeDrawStub(DrawPatched, sizeof(DrawPatched));
	for (int diff : {0, 1, 5, 7}) {
		row.diff = diff;
		const uint64_t o = drawOriginal(&row, 30);
		Check(static_cast<int32_t>(o & 0xffffffff) == diff && static_cast<int32_t>(o >> 32) == 30 - diff,
		      "model: D2R's divisor is the row's diff and r10d is player - diff");
		const uint64_t p = drawPatched(&row, 30);
		Check(static_cast<int32_t>(p & 0xffffffff) == 5 && static_cast<int32_t>(p >> 32) == 30,
		      "patched: divisor 5, r10d the player's level, whatever the row's diff");
	}

	// The byte checks.
	std::vector<uint8_t> image = MakeImage();
	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];
	const auto Reset = [&]() {
		auto fresh = MakeImage();
		image.swap(fresh);
		ctx.exeBase = reinterpret_cast<uintptr_t>(image.data());
		g_image = &image;
		g_patchCalls = 0;
		g_refuseRva = 0;
		g_written.clear();
	};

	Reset();
	InstallHireLevel(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "expected image: the part reports on");
	Check(g_written.size() == 2 && g_written[0] == DrawRva && g_written[1] == LevelRva, "two writes, the draw then the level");
	Check(std::memcmp(image.data() + DrawRva, DrawPatched, sizeof(DrawPatched)) == 0 &&
	          std::memcmp(image.data() + LevelRva, LevelPatched, sizeof(LevelPatched)) == 0,
	      "both sites hold the patched bytes");
	Check(std::memcmp(image.data() + EntryRva, EntryBytes, sizeof(EntryBytes)) == 0, "the entry is untouched without the trace word");

	struct Flip {
		uint64_t rva;
		size_t size;
		const char* what;
	};
	for (const Flip& f : {Flip {EntryRva, sizeof(EntryBytes), "entry"}, Flip {DrawRva, sizeof(DrawExpected), "draw"},
	                      Flip {LevelRva, sizeof(LevelExpected), "level"}}) {
		for (size_t k : {size_t(0), f.size - 1}) {
			Reset();
			image[f.rva + k] ^= 0x01;
			InstallHireLevel(&ctx, report, sizeof(report));
			char what[160];
			std::snprintf(what, sizeof(what), "a changed byte %zu of the %s site: FAILED, nothing written", k, f.what);
			Check(std::strncmp(report, "FAILED:", 7) == 0 && g_patchCalls == 0, what);
		}
	}

	// The second write is refused: the first is undone.
	Reset();
	g_refuseRva = LevelRva;
	const std::vector<uint8_t> before = image;
	InstallHireLevel(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "level write refused: FAILED");
	Check(image == before, "level write refused: the draw patch is undone, the exe is unchanged");

	// The first write is refused: nothing else is tried.
	Reset();
	g_refuseRva = DrawRva;
	InstallHireLevel(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && g_patchCalls == 1 && image == MakeImage(), "draw write refused: FAILED, one try, unchanged");

	api.patchBytes = nullptr;
	Reset();
	InstallHireLevel(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "no patch API: FAILED");

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
