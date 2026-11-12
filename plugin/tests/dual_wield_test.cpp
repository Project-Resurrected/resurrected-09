// dual_wield: the rule, the null guard, the fail-closed byte checks, the 38-byte cave and the install order of the dualwield part (#30).
#include <D2RLPlugin/api.h>

#define NOMINMAX
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void InstallDualWield(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace dual_wield {
struct Site {
	uint64_t rva;
	const uint8_t* bytes;
	size_t size;
	const char* what;
};
enum class Hand { None, First, Second };
using GetStatFn = int32_t (*)(void* unit, int32_t stat, int32_t layer) noexcept;
using SwingFn = void* (*)(void* unit) noexcept;
using SkillFn = void (*)(void* unit, int32_t* weapsel, int32_t* id) noexcept;
extern SkillFn g_skill;
extern GetStatFn g_getStat;
extern SwingFn g_swing;
extern volatile long g_baseline;
extern bool g_trace;
extern const Site Sites[11];
extern const uint8_t Average[14];
constexpr uint64_t SiteRva = 0x3513ff;
constexpr uint64_t BackRva = 0x35140d;
constexpr size_t CaveSize = 38;
constexpr size_t SiteSize = 14;
auto ImageMatches(const uint8_t* image, int* bad) noexcept -> bool;
auto BuildCave(uint8_t (&out)[CaveSize], uint64_t cave, uint64_t image, uint64_t fn) noexcept -> bool;
auto BuildJump(uint8_t (&out)[SiteSize], uint64_t cave, uint64_t image) noexcept -> bool;
auto TruncHalf(int32_t n) noexcept -> int32_t;
auto D2rAverage(int32_t v1, int32_t v2) noexcept -> int32_t;
auto Classic(int32_t vSwing, int32_t a, int32_t b) noexcept -> int32_t;
auto Rate(Hand swing, int32_t v1, int32_t v2, int32_t a, int32_t b) noexcept -> int32_t;
auto D2rValue(int32_t weapsel, int32_t base, int32_t avg) noexcept -> int32_t;
auto Hook(void* unit, void* first, void* second, const int32_t* v, int32_t base) noexcept -> int32_t;
}  // namespace dual_wield

namespace {

using namespace dual_wield;

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

constexpr size_t ImageSize = 0x5643000;  // SizeOfImage of the dump

auto MakeImage() -> std::vector<uint8_t> {
	std::vector<uint8_t> image(ImageSize, 0);
	auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image.data());
	dos->e_magic = IMAGE_DOS_SIGNATURE;
	dos->e_lfanew = 0x80;
	auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image.data() + 0x80);
	nt->Signature = IMAGE_NT_SIGNATURE;
	nt->OptionalHeader.SizeOfImage = static_cast<DWORD>(ImageSize);
	for (const Site& s : Sites) {
		std::memcpy(image.data() + s.rva, s.bytes, s.size);
	}
	return image;
}

auto Target(const uint8_t* at, uint64_t next) -> uint64_t {
	int32_t rel = 0;
	std::memcpy(&rel, at, sizeof(rel));
	return next + static_cast<int64_t>(rel);
}

std::vector<uint8_t>* g_image = nullptr;
int g_patchCalls = 0;
bool g_patchRefuses = false;
uint8_t g_written[16];
uint64_t g_writtenRva = 0;
bool g_gateRefuses = false;
uint64_t g_gateRva = 0;
uint8_t g_gateBytes[2] = {0, 0};
uint64_t g_askedCave = 0;
DWORD g_protectAtWrite = 0;

bool __cdecl FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                            uint32_t size) noexcept {
	++g_patchCalls;
	if (size == 14 && static_cast<const uint8_t*>(bytes)[0] == 0xe9) {
		g_askedCave = Target(static_cast<const uint8_t*>(bytes) + 1, reinterpret_cast<uint64_t>(g_image->data()) + rva + 5);
		MEMORY_BASIC_INFORMATION m {};
		VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m));
		g_protectAtWrite = m.Protect;
	}
	if (size == 2 && g_gateRefuses) {
		return false;
	}
	if (g_patchRefuses || g_image == nullptr || rva + size > g_image->size() || expectedSize != size) {
		return false;
	}
	uint8_t* at = g_image->data() + rva;
	if (std::memcmp(at, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(at, bytes, size);
	if (size == 2) {
		std::memcpy(g_gateBytes, bytes, size);
		g_gateRva = rva;
	} else if (size == 14 && static_cast<const uint8_t*>(bytes)[0] == 0xe9) {
		std::memcpy(g_written, bytes, size);
		g_writtenRva = rva;
	}
	return true;
}

// Fake game: two hand items with a stat 0x44 each, and the swing getter.
int32_t g_statFirst = 0;
int32_t g_statSecond = 0;
void* g_itemFirst = nullptr;
void* g_itemSecond = nullptr;
void* g_swingItem = nullptr;
int g_statCalls = 0;

int32_t FakeGetStat(void* unit, int32_t stat, int32_t) noexcept {
	++g_statCalls;
	if (stat != 0x44) {
		return -9999;
	}
	return unit == g_itemFirst ? g_statFirst : unit == g_itemSecond ? g_statSecond : -7777;
}

void* FakeSwing(void*) noexcept {
	return g_swingItem;
}

int32_t g_weapselValue = 0;
void FakeSkill(void*, int32_t* weapsel, int32_t* id) noexcept {
	*weapsel = g_weapselValue;
	*id = 133;
}

}  // namespace

int main() {
	std::setvbuf(stdout, nullptr, _IONBF, 0);

	// The rule. Worked cases of the research doc (other terms zero).
	Check(TruncHalf(-15) == -7 && TruncHalf(15) == 7 && TruncHalf(-16) == -8 && TruncHalf(0) == 0 && TruncHalf(-1) == 0 && TruncHalf(1) == 0,
	      "halving is toward zero, as cdq / sub / sar");
	Check(Classic(100, 0, -15) == 93 && D2rAverage(100, 85) == 92,
	      "r = 100, s = -15 (Legend Sword + a speed-0 weapon, A = 0): 1.09d 93, D2R 92");
	// IAS 0 on the right weapon, dim(40) = 30 on the left, A = B = 0: right swing v = 0, left swing v = 30.
	Check(Rate(Hand::First, 0, 30, 0, 0) == 0 && Rate(Hand::Second, 0, 30, 0, 0) == 30 && D2rAverage(0, 30) == 15,
	      "unequal weapon IAS: 1.09d right 0, left 30; D2R 15 for both");
	// A = -20, B = 30, equal IAS (r = 100, so v1 = 80, v2 = 130): right r + 5, left r + 55; D2R r + 5 for both.
	Check(Rate(Hand::First, 80, 130, -20, 30) == 105 && Rate(Hand::Second, 80, 130, -20, 30) == 155 && D2rAverage(80, 130) == 105,
	      "unequal speeds: 1.09d right r + 5, left r + 55; D2R r + 5 for both");
	Check(Rate(Hand::None, 80, 130, -20, 30) == 105, "no swing hand found: D2R's average");
	Check(Rate(Hand::First, 50, 50, 10, 10) == 50 && Rate(Hand::Second, 50, 50, 10, 10) == 50, "same weapons, same IAS: 1.09d and D2R agree");
	Check(Classic(40, 5, 10) == 40 - 5 + 7 && Classic(40, -5, -10) == 40 + 5 - 7, "odd sums halve toward zero on both sides of zero");

	// D2R's own value: base for weapsel 0 and 1, the average above, the average when unreadable.
	Check(D2rValue(0, 99, 105) == 99 && D2rValue(1, 99, 105) == 99 && D2rValue(2, 99, 105) == 105 && D2rValue(3, 99, 105) == 105 &&
	          D2rValue(4, 99, 105) == 105 && D2rValue(-1, 99, 105) == 105,
	      "D2R's value: the unchanged rate for weapsel 0 and 1, the average above");

	// The hook with the null guard. base (r15d before the step) is 99 throughout.
	g_getStat = FakeGetStat;
	g_swing = FakeSwing;
	g_skill = FakeSkill;
	g_baseline = 0;
	g_trace = false;
	g_weapselValue = 0;
	int unit = 0;
	int itemA = 0, itemB = 0, other = 0;
	g_itemFirst = &itemA;
	g_itemSecond = &itemB;
	g_statFirst = -20;
	g_statSecond = 30;
	const int32_t v[2] = {130, 80};  // v2 first, v1 after it
	g_swingItem = &itemA;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 105, "hook: first hand swings -> v1 - A + trunc(s/2)");
	g_swingItem = &itemB;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 155, "hook: second hand swings -> v2 - A + trunc(s/2)");
	g_swingItem = &other;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 105, "hook: the swing item is neither hand -> D2R's average");
	g_statFirst = -10;  // now the average (105) and the first hand's rate (80 + 10 + 10 = 100) differ
	g_swingItem = &other;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 105, "hook: a non-null swing item that is neither hand keeps the average");
	g_swingItem = nullptr;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 100, "hook: a null swing item (weapsel 4) is the first hand");
	g_statFirst = -20;
	g_swingItem = &itemB;
	g_statCalls = 0;
	Check(Hook(&unit, nullptr, &itemB, v, 99) == 99 && Hook(&unit, &itemA, nullptr, v, 99) == 99 && Hook(&unit, nullptr, nullptr, v, 99) == 99,
	      "hook: a null hand item (the monster path) keeps the unchanged rate, r15d");
	Check(Hook(nullptr, &itemA, &itemB, v, 99) == 99, "hook: a null unit keeps the unchanged rate");
	Check(g_statCalls == 0, "hook: a null item is never passed to GetStat");
	g_baseline = 1;
	g_weapselValue = 3;
	Check(Hook(&unit, nullptr, &itemB, v, 99) == 105, "hook with dwbaseline, weapsel 3: a null hand gives D2R's average");
	g_weapselValue = 0;
	Check(Hook(&unit, nullptr, &itemB, v, 99) == 99 && Hook(&unit, &itemA, nullptr, v, 99) == 99,
	      "hook with dwbaseline, weapsel 0: a null hand (the monster path) gives D2R's unchanged rate");
	g_weapselValue = 1;
	Check(Hook(&unit, nullptr, nullptr, v, 99) == 99, "hook with dwbaseline, weapsel 1: a null hand gives D2R's unchanged rate");
	g_weapselValue = 0;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 99, "hook with dwbaseline, weapsel 0 (Attack): D2R's unchanged rate");
	g_weapselValue = 1;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 99, "hook with dwbaseline, weapsel 1: D2R's unchanged rate");
	g_weapselValue = 3;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 105, "hook with dwbaseline, weapsel 3 (Double Swing): D2R's average, even when the second hand swings");
	g_baseline = 0;
	g_weapselValue = 0;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 155, "hook without dwbaseline, weapsel 0: 1.09d's rule (the gate no longer matters)");
	g_getStat = nullptr;
	Check(Hook(&unit, &itemA, &itemB, v, 99) == 99, "hook: no GetStat pointer keeps the unchanged rate");
	g_getStat = FakeGetStat;

	// The cave: the 38 bytes, with the rel32 and the imm64 filled in.
	constexpr uint64_t Base = 0x140000000;
	constexpr uint64_t Cave = 0x143000000;
	constexpr uint64_t Fn = 0x1122334455667788ull;
	uint8_t cave[CaveSize];
	Check(BuildCave(cave, Cave, Base, Fn), "the cave builds for a cave 48 MB above the exe");
	uint8_t expected[CaveSize] = {
		0x48, 0x89, 0xf1,  // mov rcx, rsi
		0x48, 0x89, 0xfa,  // mov rdx, rdi
		0x49, 0x89, 0xd8,  // mov r8, rbx
		0x4c, 0x8d, 0x4d, 0xd0,  // lea r9, [rbp-0x30]
		0x44, 0x89, 0x7c, 0x24, 0x20,  // mov [rsp+0x20], r15d
		0x48, 0xb8, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,  // mov rax, Fn
		0xff, 0xd0,  // call rax
		0x44, 0x8b, 0xf8,  // mov r15d, eax
		0xe9, 0, 0, 0, 0,  // jmp 0x35140d
	};
	const int32_t back = static_cast<int32_t>(Base + 0x35140d - (Cave + CaveSize));
	std::memcpy(expected + 0x22, &back, 4);
	Check(std::memcmp(cave, expected, CaveSize) == 0, "the cave is the expected 38 bytes");
	Check(Target(cave + 0x22, Cave + CaveSize) == Base + 0x35140d, "the cave jumps back to 0x35140d, after the 14 bytes");
	Check(!BuildCave(cave, Base + 0x90000000ull, Base, Fn) && !BuildCave(cave, Base - 0x90000000ull, Base, Fn), "a cave out of reach is refused");
	uint8_t jump[SiteSize];
	Check(BuildJump(jump, Cave, Base) && jump[0] == 0xe9 && Target(jump + 1, Base + 0x3513ff + 5) == Cave, "the patch is E9 rel32 to the cave");
	bool nops = true;
	for (size_t i = 5; i < SiteSize; ++i) {
		nops = nops && jump[i] == 0x90;
	}
	Check(nops, "the other 9 of the 14 bytes are nops");
	const uint8_t doc[SiteSize] = {0x8b, 0x45, 0xd0, 0x03, 0x45, 0xd4, 0x99, 0x2b, 0xc2, 0xd1, 0xf8, 0x44, 0x8b, 0xf8};
	Check(std::memcmp(Average, doc, SiteSize) == 0 && Sites[6].rva == 0x3513ff && Sites[6].size == 14, "the expected bytes are the 14 of the doc at 0x3513ff");
	Check(!BuildJump(jump, Base + 0x90000000ull, Base), "a jump out of reach is refused");

	// The byte checks: every site, first and last byte flipped.
	std::vector<uint8_t> image = MakeImage();
	int bad = -1;
	Check(ImageMatches(image.data(), &bad), "the expected image matches");
	for (int i = 0; i < 11; ++i) {
		const Site& s = Sites[i];
		for (size_t k : {size_t(0), s.size - 1}) {
			std::vector<uint8_t> other2 = MakeImage();
			other2[s.rva + k] ^= 0x01;
			bad = -1;
			char what[160];
			std::snprintf(what, sizeof(what), "a changed byte %zu of the site at 0x%llx fails closed (%s)", k,
			              static_cast<unsigned long long>(s.rva), s.what);
			Check(!ImageMatches(other2.data(), &bad) && bad == i, what);
		}
	}

	Check(Sites[10].rva == 0x35129c && Sites[10].size == 9 && std::memcmp(Sites[10].bytes, "\x80\xbb\x08\x02\x00\x00\x01\x77\x1f", 9) == 0,
	      "the 11th site is cmp byte [rbx+0x208],1 / ja at 0x35129c");
	{
		std::vector<uint8_t> gate = MakeImage();
		gate[0x3512a3] ^= 0x04;  // 77 -> 73 (jae): the byte that is patched
		bad = -1;
		Check(!ImageMatches(gate.data(), &bad) && bad == 10, "a changed ja opcode at 0x3512a3 fails closed");
	}

	// The install, on a fake exe and a fake PatchBytes.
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
	};

	Reset();
	g_image = &image;
	g_patchCalls = 0;
	g_patchRefuses = false;
	g_gateRefuses = false;
	InstallDualWield(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "expected image: the part reports on");
	Check(g_patchCalls == 2 && g_writtenRva == 0x3513ff && g_written[0] == 0xe9, "two writes: the jump at 0x3513ff, 14 bytes, then the gate");
	Check(g_gateRva == 0x3512a3 && g_gateBytes[0] == 0xeb && g_gateBytes[1] == 0x1f && image[0x3512a3] == 0xeb && image[0x3512a4] == 0x1f,
	      "the gate: 77 1f at 0x3512a3 becomes eb 1f (ja -> jmp)");
	const uint64_t exe = reinterpret_cast<uint64_t>(image.data());
	const uint64_t cavePage = Target(g_written + 1, exe + 0x3513ff + 5);
	MEMORY_BASIC_INFORMATION mbi {};
	Check(VirtualQuery(reinterpret_cast<void*>(cavePage), &mbi, sizeof(mbi)) != 0 && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_EXECUTE_READ,
	      "the cave is committed PAGE_EXECUTE_READ");
	Check(g_protectAtWrite == PAGE_EXECUTE_READ, "the cave was already executable when the jump write was asked for");
	Check(cavePage > exe + ImageSize && cavePage - exe < 0x7fffffffull, "the cave is above the image and within 2 GB");
	uint8_t built[CaveSize];
	uint64_t fn = 0;
	std::memcpy(&fn, reinterpret_cast<void*>(cavePage + 0x14), sizeof(fn));
	BuildCave(built, cavePage, exe, fn);
	Check(std::memcmp(reinterpret_cast<void*>(cavePage), built, CaveSize) == 0 && fn == reinterpret_cast<uint64_t>(&Hook),
	      "the cave in memory calls the hook");
	for (const Site& s : Sites) {
		if (s.rva == 0x3513ff) {
			continue;
		}
		if (s.rva == 0x35129c) {
			Check(std::memcmp(image.data() + s.rva, s.bytes, 7) == 0, "the gate site's bytes before the patched ja are untouched");
			continue;
		}
		Check(std::memcmp(image.data() + s.rva, s.bytes, s.size) == 0, "a site other than the 14 bytes is untouched");
	}

	// Fail closed: a differing byte writes nothing.
	Reset();
	image[0x3513e2] = 0x46;
	g_patchCalls = 0;
	InstallDualWield(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::strstr(report, "0x3513e2") != nullptr, "other bytes: FAILED, names the site");
	Check(g_patchCalls == 0, "other bytes: nothing is written");
	Reset();
	image[0x3512a3] = 0x73;
	g_patchCalls = 0;
	InstallDualWield(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::strstr(report, "0x35129c") != nullptr && g_patchCalls == 0,
	      "a different ja at 0x3512a3: FAILED, names the gate site, nothing is written");

	// The jump is refused: the part fails and the cave is freed.
	Reset();
	g_patchRefuses = true;
	g_patchCalls = 0;
	std::vector<uint8_t> before = image;
	InstallDualWield(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "jump refused: the part reports FAILED");
	Check(g_patchCalls == 1 && image == before, "jump refused: the exe is unchanged, the gate is not touched");
	{
		MEMORY_BASIC_INFORMATION m {};
		Check(g_askedCave != 0 && VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m)) != 0 && m.State == MEM_FREE,
		      "jump refused: the cave page is freed");
	}
	g_patchRefuses = false;

	// The gate write is refused: the jump is put back, the cave is freed, the exe is as it was.
	Reset();
	g_gateRefuses = true;
	g_patchCalls = 0;
	before = image;
	InstallDualWield(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::strstr(report, "gate") != nullptr, "gate refused: the part reports FAILED");
	Check(image == before, "gate refused: the jump is put back, the exe is unchanged");
	{
		MEMORY_BASIC_INFORMATION m {};
		Check(g_askedCave != 0 && VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m)) != 0 && m.State == MEM_FREE,
		      "gate refused: the cave page is freed");
	}
	g_gateRefuses = false;

	// No PE header: no cave can be placed, nothing is written.
	Reset();
	std::memset(image.data(), 0, 0x100);
	g_patchCalls = 0;
	InstallDualWield(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && g_patchCalls == 0, "no PE header: FAILED, nothing written");

	api.patchBytes = nullptr;
	Reset();
	InstallDualWield(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "no patch API: FAILED");

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
