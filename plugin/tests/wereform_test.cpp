// wereform: the rule, the weapon choice, the fail-closed byte checks, the 31-byte cave and the install order of the wereform part (#31).
#include <D2RLPlugin/api.h>

#define NOMINMAX
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void InstallWereform(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace wereform {
struct Site {
	uint64_t rva;
	const uint8_t* bytes;
	size_t size;
	const char* what;
};
using GetStatFn = int32_t (*)(void* unit, int32_t stat, int32_t layer) noexcept;
using InventoryFn = void* (*)(void* unit, const void* file, int32_t line) noexcept;
using SlotFn = void* (*)(void* inventory, int32_t slot) noexcept;
using UsableFn = int32_t (*)(void* item) noexcept;
using TypeFn = int32_t (*)(void* item, int32_t type) noexcept;
extern GetStatFn g_getStat;
extern InventoryFn g_inventory;
extern SlotFn g_slot;
extern UsableFn g_usable;
extern TypeFn g_type;
extern const void* g_file;
extern volatile long g_baseline;
extern bool g_trace;
extern const Site Sites[10];
extern const uint8_t Block[102];
extern const uint8_t CapCode[13];
constexpr uint64_t CapRva = 0x351466;
constexpr uint64_t SiteRva = 0x351531;
constexpr uint64_t BackRva = 0x351597;
constexpr size_t CaveSize = 31;
constexpr size_t SiteSize = 102;
auto ImageMatches(const uint8_t* image, int* bad) noexcept -> bool;
auto BuildCave(uint8_t (&out)[CaveSize], uint64_t cave, uint64_t image, uint64_t fn) noexcept -> bool;
auto BuildJump(uint8_t (&out)[SiteSize], uint64_t cave, uint64_t image) noexcept -> bool;
auto WeaponFrames(int32_t df, int32_t ds, bool hasWeapon, int32_t s93, int32_t s44) noexcept -> int32_t;
auto D2rSpeed(uint32_t w, uint32_t df, uint32_t ds, uint32_t r) noexcept -> uint32_t;
auto ClassicSpeed(uint32_t w, uint32_t df, uint32_t ds, uint32_t r, bool hasWeapon, int32_t s93, int32_t s44) noexcept -> uint32_t;
auto SwingWeapon(void* unit) noexcept -> void*;
auto Hook(void* unit, const void* form, const void* druid, int32_t rate) noexcept -> int32_t;
}  // namespace wereform

namespace {

using namespace wereform;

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

// --- fake PatchBytes ---
std::vector<uint8_t>* g_image = nullptr;
struct Write {
	uint64_t rva;
	uint32_t size;
};
std::vector<Write> g_writes;
uint64_t g_refuseRva = 0;  // a write at this rva is refused
uint64_t g_askedCave = 0;
DWORD g_protectAtWrite = 0;
uint8_t g_jump[SiteSize];

bool __cdecl FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                            uint32_t size) noexcept {
	g_writes.push_back({rva, size});
	if (rva == SiteRva && static_cast<const uint8_t*>(bytes)[0] == 0xe9) {
		g_askedCave = Target(static_cast<const uint8_t*>(bytes) + 1, reinterpret_cast<uint64_t>(g_image->data()) + rva + 5);
		MEMORY_BASIC_INFORMATION m {};
		VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m));
		g_protectAtWrite = m.Protect;
	}
	if (rva == g_refuseRva || g_image == nullptr || rva + size > g_image->size() || expectedSize != size) {
		return false;
	}
	uint8_t* at = g_image->data() + rva;
	if (std::memcmp(at, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(at, bytes, size);
	if (rva == SiteRva && static_cast<const uint8_t*>(bytes)[0] == 0xe9) {
		std::memcpy(g_jump, bytes, size);
	}
	return true;
}

// --- fake game: a unit with two hand slots, their items and stats ---
int g_inv = 0;
int g_unit = 0;
int g_sword = 0, g_shield = 0, g_axe = 0, g_broken = 0;
void* g_right = nullptr;
void* g_left = nullptr;
int g_getStatCalls = 0;


void* FakeInventory(void*, const void* file, int32_t) noexcept {
	(void)file;
	return &g_inv;
}
void* FakeSlot(void* inventory, int32_t slot) noexcept {
	if (inventory != &g_inv) {
		return nullptr;
	}
	return slot == 5 ? g_right : slot == 6 ? g_left : nullptr;
}
int32_t FakeUsable(void* item) noexcept {
	return item != nullptr && item != &g_broken ? 1 : 0;
}
int32_t FakeType(void* item, int32_t type) noexcept {
	return type == 0x2d && (item == &g_sword || item == &g_axe || item == &g_broken) ? 1 : 0;
}
int32_t FakeGetStat(void* item, int32_t stat, int32_t layer) noexcept {
	++g_getStatCalls;
	if (layer != 0) {
		return -5555;
	}
	if (item == &g_sword) {
		return stat == 93 ? 30 : stat == 0x44 ? 20 : -9999;
	}
	if (item == &g_axe) {
		return stat == 93 ? 0 : stat == 0x44 ? 0 : -9999;
	}
	return -7777;
}

// the animdata records the hook reads: frames at +8, speed at +0xc
struct Record {
	uint8_t name[8];
	uint32_t frames;
	uint32_t speed;
};

// ticks the game shows for an animation of `frames` at speed `speed` (frames * 256 / speed, floor)
uint32_t Ticks(uint32_t frames, uint32_t speed) {
	return (frames << 8) / speed;
}

}  // namespace

int main() {
	std::setvbuf(stdout, nullptr, _IONBF, 0);

	// The weapon frames N. DF = 19 (one-handed sword), DS = 256.
	Check(WeaponFrames(19, 256, true, 0, 0) == 19, "N: a plain one-handed sword is 19");
	Check(WeaponFrames(19, 256, false, 0, 0) == 19 && WeaponFrames(16, 256, false, 0, 0) == 19, "N: empty hands are 19, not the 16 of the hth record");
	Check(WeaponFrames(19, 256, true, 0, 20) == 15, "N: WSM +20 (stat 0x44 = 20) gives 15 ((4864) / 307)");
	Check(WeaponFrames(19, 256, true, 30, 0) == 14, "N: weapon IAS 30 gives 14 (4864 / 332)");
	Check(WeaponFrames(19, 256, true, 60, 0) == 11, "N: weapon IAS 60 gives 11 (4864 / 409)");
	Check(WeaponFrames(19, 256, true, 0, -20) == 23, "N: a slower weapon (stat 0x44 = -20) gives 23 (4864 / 204)");
	Check(WeaponFrames(19, 256, true, -100, 0) == 0, "N: a zero denominator is refused, not divided by");
	Check(WeaponFrames(19, 256, true, -150, 0) == 0, "N: a negative denominator gives no N");
	Check(WeaponFrames(21, 256, true, 0, 0) == 21, "N: a two-handed sword (21 frames) is 21");

	// Speed, the worked cases of the corrected plan: ticks = frames * 256 / speed, floor, wolf 13 frames, bear 12.
	const auto wolfTicks = [](uint32_t r, bool weapon, int32_t s93, int32_t s44) { return Ticks(13, ClassicSpeed(13, 19, 256, r, weapon, s93, s44)); };
	const auto bearTicks = [](uint32_t r, bool weapon, int32_t s93, int32_t s44) { return Ticks(12, ClassicSpeed(12, 19, 256, r, weapon, s93, s44)); };
	Check(wolfTicks(168, true, 0, 0) == 11, "level 20 wolf, plain sword, IAS 0 (R 168): 11 ticks");
	Check(wolfTicks(175, true, 0, 0) == 10, "level 20 wolf, plain sword, R at the 175 cap: 10 ticks");
	Check(wolfTicks(175, true, 0, 20) == 8, "test 5: wolf with WSM +20 (R capped at 175): 8 ticks");
	Check(bearTicks(120, true, 0, 20) == 12, "test 5: bear with WSM +20 (R 120): 12 ticks");
	Check(bearTicks(100, true, 0, 0) == 19 && bearTicks(117, true, 0, 0) == 16 && bearTicks(130, true, 0, 0) == 14 && bearTicks(154, true, 0, 0) == 12,
	      "test 4: bear, plain sword, IAS 0 / 20 / 40 / 100: 19 / 16 / 14 / 12 ticks");
	Check(wolfTicks(168, false, 0, 0) == 11, "test 3: wolf, fists, IAS 0: 11 ticks (D2R gives 9)");
	Check(bearTicks(100, false, 0, 0) == 19, "test 4: bear, fists, IAS 0: 19 ticks (D2R gives 16)");
	Check(wolfTicks(175, true, 30, 0) == 8, "test 2: wolf, weapon IAS 30 (R capped): 8 ticks");
	Check(wolfTicks(175, true, 60, 0) == 6, "test 2: wolf, weapon IAS 60 (R capped): 6 ticks");
	Check(bearTicks(124, true, 30, 0) == 11, "test 4: bear, weapon IAS 30 (R 124): 11 ticks");
	// the formula itself: ((W << 8) / N) * R / 100
	Check(ClassicSpeed(13, 19, 256, 175, true, 0, 0) == (3328u / 19u) * 175u / 100u && ClassicSpeed(13, 19, 256, 175, true, 0, 0) == 306,
	      "speed = ((W << 8) / N) * R / 100: 306 for W 13, N 19, R 175");
	Check(ClassicSpeed(13, 19, 256, 175, true, -100, 0) == D2rSpeed(13, 19, 256, 175), "a weapon with a zero denominator gives D2R's value, not a fault");

	// D2R's own value, to compare: Q = R * DS / 100, speed = W * Q / DF, +1 when (DF << 8) / Q < (W << 8) / speed.
	Check(D2rSpeed(13, 19, 256, 168) == 294, "D2R: W 13, DF 19, R 168: Q 430, 13 * 430 / 19 = 294, no +1 (11 is not below 11)");
	{
		const uint32_t w = 13, df = 19, ds = 256, r = 168;
		const uint32_t q = r * ds / 100;
		uint32_t s = w * q / df;
		if ((df << 8) / q < (w << 8) / s) {
			++s;
		}
		Check(D2rSpeed(w, df, ds, r) == s, "D2R's value follows the original sequence step by step");
	}
	Check(Ticks(13, D2rSpeed(13, 16, 256, 168)) == 9, "D2R with fists (DF 16), R 168: 9 ticks, the value 1.09d does not give");
	Check(D2rSpeed(13, 0, 256, 168) == 0 && D2rSpeed(13, 19, 256, 0) == 0, "D2R's value: no division by zero");
	Check(wolfTicks(168, false, 0, 0) != Ticks(13, D2rSpeed(13, 16, 256, 168)), "1.09d and D2R differ with empty hands");
	Check(wolfTicks(175, true, 0, 20) != Ticks(13, D2rSpeed(13, 19, 256, 175)), "1.09d and D2R differ with a WSM +20 weapon");

	// The weapon choice: right hand first, then left; a shield, a broken item and an empty slot are passed over.
	g_inventory = FakeInventory;
	g_slot = FakeSlot;
	g_usable = FakeUsable;
	g_type = FakeType;
	g_getStat = FakeGetStat;
	g_baseline = 0;
	g_trace = false;
	g_right = &g_sword;
	g_left = &g_axe;
	Check(SwingWeapon(&g_unit) == &g_sword, "weapon: the right hand first");
	g_right = nullptr;
	Check(SwingWeapon(&g_unit) == &g_axe, "weapon: an empty right hand falls through to the left");
	g_right = &g_shield;
	g_left = &g_sword;
	Check(SwingWeapon(&g_unit) == &g_sword, "weapon: a shield in the right hand is not a weapon (type 45 test)");
	g_right = &g_broken;
	g_left = &g_axe;
	Check(SwingWeapon(&g_unit) == &g_axe, "weapon: an unusable item is passed over");
	g_right = &g_shield;
	g_left = nullptr;
	Check(SwingWeapon(&g_unit) == nullptr, "weapon: only a shield: none");
	g_right = nullptr;
	Check(SwingWeapon(&g_unit) == nullptr, "weapon: both hands empty: none");

	// The hook on fake records. Wolf 13 frames, Druid 19 frames at speed 256, R 175.
	Record wolf {{'4', '0', 'A', '1', 'H', 'T', 'H', 0}, 13, 256};
	Record druid {{'D', 'Z', 'A', '1', '1', 'H', 'S', 0}, 19, 256};
	// The unit: mode at +0xc, the stored speed at +0x54
	uint32_t unit[32] = {};
	unit[3] = 4;
	unit[0x54 / 4] = 77;
	g_right = &g_sword;  // IAS 30, WSM +20: denominator (150 * 256) / 100 = 384, N = 12
	g_left = nullptr;
	g_getStatCalls = 0;
	const int32_t withSword = Hook(unit, &wolf, &druid, 175);
	Check(withSword == static_cast<int32_t>((3328u / 12u) * 175u / 100u) && withSword == 484, "hook: a sword with IAS 30 and WSM +20: N 12, speed 484");
	Check(g_getStatCalls == 2, "hook: GetStat is called twice (stats 93 and 0x44) on the weapon");
	g_right = &g_axe;
	Check(Hook(unit, &wolf, &druid, 175) == 306, "hook: a plain axe: N 19, speed 306");
	g_right = nullptr;
	g_left = nullptr;
	Check(Hook(unit, &wolf, &druid, 175) == 306, "hook: empty hands: N 19, speed 306 (DF is not used)");
	druid.frames = 16;
	Check(Hook(unit, &wolf, &druid, 175) == 306, "hook: empty hands with the hth record (16 frames): still N 19");
	druid.frames = 19;
	g_baseline = 1;
	g_right = &g_sword;
	Check(Hook(unit, &wolf, &druid, 175) == static_cast<int32_t>(D2rSpeed(13, 19, 256, 175)), "hook with wfbaseline: D2R's own value");
	g_baseline = 0;
	g_right = &g_shield;
	g_left = &g_shield;
	Check(Hook(unit, &wolf, &druid, 175) == 306, "hook: only shields: empty hands");
	g_trace = true;
	g_right = &g_sword;
	Check(Hook(unit, &wolf, &druid, 175) == 484, "hook: tracing does not change the result");
	g_trace = false;

	// The cave: the 31 bytes, with the imm64 and the rel32 filled in.
	constexpr uint64_t Base = 0x140000000;
	constexpr uint64_t Cave = 0x143000000;
	constexpr uint64_t Fn = 0x1122334455667788ull;
	uint8_t cave[CaveSize];
	Check(BuildCave(cave, Cave, Base, Fn), "the cave builds for a cave 48 MB above the exe");
	uint8_t expected[CaveSize] = {
		0x48, 0x89, 0xf1,  // mov rcx, rsi
		0x48, 0x89, 0xfa,  // mov rdx, rdi
		0x49, 0x89, 0xc0,  // mov r8, rax
		0x45, 0x89, 0xf9,  // mov r9d, r15d
		0x48, 0xb8, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,  // mov rax, Fn
		0xff, 0xd0,  // call rax
		0x89, 0xc7,  // mov edi, eax
		0xe9, 0, 0, 0, 0,  // jmp 0x351597
	};
	const int32_t back = static_cast<int32_t>(Base + 0x351597 - (Cave + CaveSize));
	std::memcpy(expected + 0x1b, &back, 4);
	Check(std::memcmp(cave, expected, CaveSize) == 0, "the cave is the expected 31 bytes");
	Check(Target(cave + 0x1b, Cave + CaveSize) == Base + 0x351597, "the cave jumps to 0x351597, after the 102 bytes");
	Check(!BuildCave(cave, Base + 0x90000000ull, Base, Fn) && !BuildCave(cave, Base - 0x90000000ull, Base, Fn), "a cave out of reach is refused");
	uint8_t jump[SiteSize];
	Check(BuildJump(jump, Cave, Base) && jump[0] == 0xe9 && Target(jump + 1, Base + 0x351531 + 5) == Cave, "the patch is E9 rel32 to the cave");
	bool nops = true;
	for (size_t i = 5; i < SiteSize; ++i) {
		nops = nops && jump[i] == 0x90;
	}
	Check(nops, "the other 97 of the 102 bytes are nops");
	Check(!BuildJump(jump, Base + 0x90000000ull, Base), "a jump out of reach is refused");
	Check(Sites[2].rva == 0x351531 && Sites[2].size == 102 && Block[0] == 0x44 && Block[1] == 0x8b && Block[2] == 0x57 && Block[3] == 0x08 &&
	          Block[101] == 0xcc,
	      "the block starts with mov r10d,[rdi+8] at 0x351531 and ends with the int3 at 0x351596");
	Check(Sites[0].rva == 0x351460 && CapCode[6] == 0xfa && Sites[0].rva + 6 == CapRva, "the cap immediate is the 0xfa at 0x351466");

	// The byte checks: every site, first and last byte flipped.
	std::vector<uint8_t> image = MakeImage();
	int bad = -1;
	Check(ImageMatches(image.data(), &bad), "the expected image matches");
	for (int i = 0; i < 10; ++i) {
		const Site& s = Sites[i];
		for (size_t k : {size_t(0), s.size - 1}) {
			std::vector<uint8_t> other = MakeImage();
			other[s.rva + k] ^= 0x01;
			bad = -1;
			char what[160];
			std::snprintf(what, sizeof(what), "a changed byte %zu of the site at 0x%llx fails closed (%s)", k,
			              static_cast<unsigned long long>(s.rva), s.what);
			Check(!ImageMatches(other.data(), &bad) && bad == i, what);
		}
	}
	{
		std::vector<uint8_t> other = MakeImage();
		other[CapRva] = 0xaf;  // the cap already lowered
		bad = -1;
		Check(!ImageMatches(other.data(), &bad) && bad == 0, "a cap byte that is already 0xaf is not 'expected': fails closed");
	}

	// The install, on a fake exe and a fake PatchBytes.
	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[600];
	const auto Reset = [&]() {
		auto fresh = MakeImage();
		image.swap(fresh);
		ctx.exeBase = reinterpret_cast<uintptr_t>(image.data());
		g_writes.clear();
		g_refuseRva = 0;
		g_askedCave = 0;
		g_protectAtWrite = 0;
	};

	Reset();
	g_image = &image;
	InstallWereform(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "expected image: the part reports on");
	Check(g_writes.size() == 2 && g_writes[0].rva == 0x351531 && g_writes[0].size == 102 && g_writes[1].rva == 0x351466 && g_writes[1].size == 1,
	      "two writes: the jump (102 bytes) at 0x351531, then the cap byte");
	Check(image[0x351466] == 0xaf, "the cap byte is 0xaf");
	const uint64_t exe = reinterpret_cast<uint64_t>(image.data());
	const uint64_t cavePage = Target(g_jump + 1, exe + 0x351531 + 5);
	MEMORY_BASIC_INFORMATION mbi {};
	Check(VirtualQuery(reinterpret_cast<void*>(cavePage), &mbi, sizeof(mbi)) != 0 && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_EXECUTE_READ,
	      "the cave is committed PAGE_EXECUTE_READ");
	Check(g_protectAtWrite == PAGE_EXECUTE_READ, "the cave was already executable when the jump write was asked for");
	Check(cavePage > exe + ImageSize && cavePage - exe < 0x7fffffffull, "the cave is above the image and within 2 GB");
	uint8_t built[CaveSize];
	uint64_t fn = 0;
	std::memcpy(&fn, reinterpret_cast<void*>(cavePage + 0x0e), sizeof(fn));
	BuildCave(built, cavePage, exe, fn);
	Check(std::memcmp(reinterpret_cast<void*>(cavePage), built, CaveSize) == 0 && fn == reinterpret_cast<uint64_t>(&Hook),
	      "the cave in memory calls the hook");
	for (const Site& s : Sites) {
		if (s.rva == 0x351531 || s.rva == 0x351460) {
			continue;
		}
		Check(std::memcmp(image.data() + s.rva, s.bytes, s.size) == 0, "a site other than the block and the cap is untouched");
	}
	Check(std::memcmp(image.data() + 0x351460, CapCode, 6) == 0 && std::memcmp(image.data() + 0x351467, CapCode + 7, 6) == 0,
	      "the cap instruction is untouched but for its immediate");
	Check(g_getStat == reinterpret_cast<GetStatFn>(exe + 0x2f5020) && g_inventory == reinterpret_cast<InventoryFn>(exe + 0x34a360) &&
	          g_slot == reinterpret_cast<SlotFn>(exe + 0x3885e0) && g_usable == reinterpret_cast<UsableFn>(exe + 0x36ad20) &&
	          g_type == reinterpret_cast<TypeFn>(exe + 0x373890),
	      "the five game functions are resolved from the exe base");

	Check(g_file == image.data() + 0x350b89 + 0x19afc37, "the source-file string is the lea's target (exe + 0x1d007c0)");

	// Fail closed: a differing byte writes nothing.
	Reset();
	image[0x351540] ^= 0x01;
	InstallWereform(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::strstr(report, "0x351531") != nullptr, "block changed: FAILED, names the site");
	Check(g_writes.empty(), "block changed: nothing is written");
	Reset();
	image[0x351466] = 0xaf;
	InstallWereform(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::strstr(report, "0x351460") != nullptr && g_writes.empty(),
	      "cap already lowered: FAILED, names the cap site, nothing is written");

	// The jump is refused: the part fails and the cave is freed.
	Reset();
	g_refuseRva = 0x351531;
	std::vector<uint8_t> before = image;
	InstallWereform(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "jump refused: the part reports FAILED");
	Check(g_writes.size() == 1 && image == before, "jump refused: the exe is unchanged, the cap is not touched");
	{
		MEMORY_BASIC_INFORMATION m {};
		Check(g_askedCave != 0 && VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m)) != 0 && m.State == MEM_FREE,
		      "jump refused: the cave page is freed");
	}

	// The cap write is refused: the jump is put back, the cave is freed, the exe is as it was.
	Reset();
	g_refuseRva = 0x351466;
	before = image;
	InstallWereform(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::strstr(report, "cap") != nullptr, "cap refused: the part reports FAILED");
	Check(image == before, "cap refused: the jump is put back, the exe is unchanged");
	{
		MEMORY_BASIC_INFORMATION m {};
		Check(g_askedCave != 0 && VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m)) != 0 && m.State == MEM_FREE,
		      "cap refused: the cave page is freed");
	}

	// No PE header: no cave can be placed, nothing is written.
	Reset();
	std::memset(image.data(), 0, 0x100);
	InstallWereform(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && g_writes.empty(), "no PE header: FAILED, nothing written");

	api.patchBytes = nullptr;
	Reset();
	InstallWereform(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "no patch API: FAILED");

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
