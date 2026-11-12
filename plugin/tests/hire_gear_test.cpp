// hire_gear: the byte checks, the cave (run as machine code on fake units) and the install order of the hiregear part (#42).
#include <D2RLPlugin/api.h>

#define NOMINMAX
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void InstallHireGear(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace hire_gear {
struct Site {
	uint64_t rva;
	const uint8_t* bytes;
	size_t size;
	const char* what;
};
extern const Site Sites[3];
extern const uint8_t CallBytes[5];
extern const uint8_t Cave[25];
constexpr uint64_t CallRva = 0x36c247;
constexpr size_t CaveSize = 25;
auto ImageMatches(const uint8_t* image) noexcept -> int;
auto BuildCall(uint8_t (&out)[5], uint64_t cave, uint64_t image) noexcept -> bool;
}  // namespace hire_gear

namespace {

using namespace hire_gear;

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

std::vector<uint8_t>* g_image = nullptr;
int g_patchCalls = 0;
bool g_patchRefuses = false;
uint8_t g_written[8];
uint64_t g_writtenRva = 0;
uint64_t g_askedCave = 0;
DWORD g_protectAtWrite = 0;

bool __cdecl FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                            uint32_t size) noexcept {
	++g_patchCalls;
	if (size == 5 && static_cast<const uint8_t*>(bytes)[0] == 0xe8) {
		int32_t rel = 0;
		std::memcpy(&rel, static_cast<const uint8_t*>(bytes) + 1, sizeof(rel));
		g_askedCave = reinterpret_cast<uint64_t>(g_image->data()) + rva + 5 + static_cast<int64_t>(rel);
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

using CaveFn = uint32_t (*)(const void* unit);

}  // namespace

int main() {
	std::setvbuf(stdout, nullptr, _IONBF, 0);

	// The cave as machine code: a unit whose dword at +4 is the monster class.
	void* exec = VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	Check(exec != nullptr, "an executable page for the cave");
	std::memcpy(exec, Cave, CaveSize);
	const auto cave = reinterpret_cast<CaveFn>(exec);
	const auto answer = [&](uint32_t cls) {
		alignas(16) uint8_t unit[0x200] = {};
		const uint32_t type = 1;
		std::memcpy(unit, &type, sizeof(type));
		std::memcpy(unit + 4, &cls, sizeof(cls));
		return cave(unit);
	};
	Check(answer(560) == 4, "monster class 560 (Act 5 Barbarian, 2 handed): Barbarian (4)");
	Check(answer(561) == 4, "monster class 561 (Act 5 Barbarian): Barbarian (4)");
	Check(answer(559) == 8 && answer(562) == 8, "the classes next to them: none (8)");
	Check(answer(271) == 8, "the Rogue (271): none, so no Amazon item");
	Check(answer(338) == 8, "the Desert Mercenary (338): none");
	Check(answer(359) == 8, "the Eastern Sorceror (359): none");
	Check(answer(0) == 8 && answer(1) == 8, "a low class: none");
	Check(answer(0xffffffffu) == 8 && answer(0x230u + 0x80000000u) == 8, "a huge class is not read as 560 or 561: none");
	VirtualFree(exec, 0, MEM_RELEASE);

	// The rel32.
	constexpr uint64_t Base = 0x140000000;
	constexpr uint64_t Page = 0x143000000;
	uint8_t call[5];
	Check(BuildCall(call, Page, Base) && call[0] == 0xe8, "the call is E8 rel32");
	int32_t rel = 0;
	std::memcpy(&rel, call + 1, sizeof(rel));
	Check(Base + CallRva + 5 + static_cast<int64_t>(rel) == Page, "the call lands on the cave");
	Check(!BuildCall(call, Base + 0x90000000ull, Base) && !BuildCall(call, Base - 0x90000000ull, Base), "a cave out of reach is refused");
	Check(CallBytes[0] == 0xe8 && std::memcmp(Sites[1].bytes + 3, CallBytes, 5) == 0 && Sites[1].rva + 3 == CallRva,
	      "the call being replaced is inside the compare site");

	// The byte checks: each site, one flipped bit at its first and last byte.
	std::vector<uint8_t> image = MakeImage();
	Check(ImageMatches(image.data()) == -1, "the expected image matches");
	for (int i = 0; i < 3; ++i) {
		const Site& s = Sites[i];
		for (size_t k : {size_t(0), s.size - 1}) {
			std::vector<uint8_t> other = MakeImage();
			other[s.rva + k] ^= 0x01;
			char what[160];
			std::snprintf(what, sizeof(what), "a changed byte %zu of the site at 0x%llx fails closed (%s)", k,
			              static_cast<unsigned long long>(s.rva), s.what);
			Check(ImageMatches(other.data()) == i, what);
		}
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
	InstallHireGear(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "expected image: the part reports on");
	Check(g_patchCalls == 1 && g_writtenRva == 0x36c247 && g_written[0] == 0xe8, "one write: the call at 0x36c247");
	const uint64_t exe = reinterpret_cast<uint64_t>(image.data());
	int32_t wrel = 0;
	std::memcpy(&wrel, g_written + 1, sizeof(wrel));
	const uint64_t page = exe + 0x36c247 + 5 + static_cast<int64_t>(wrel);
	MEMORY_BASIC_INFORMATION mbi {};
	Check(VirtualQuery(reinterpret_cast<void*>(page), &mbi, sizeof(mbi)) != 0 && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_EXECUTE_READ,
	      "the cave is committed PAGE_EXECUTE_READ");
	Check(g_protectAtWrite == PAGE_EXECUTE_READ, "the cave was already executable when the call was written");
	Check(page > exe + ImageSize && page - exe < 0x7fffffffull, "the cave is above the image and within 2 GB");
	Check(std::memcmp(reinterpret_cast<void*>(page), Cave, CaveSize) == 0, "the cave in memory is the cave");
	{
		alignas(16) uint8_t unit[0x200] = {};
		const uint32_t type = 1;
		const uint32_t cls = 561;
		std::memcpy(unit, &type, 4);
		std::memcpy(unit + 4, &cls, 4);
		Check(reinterpret_cast<CaveFn>(page)(unit) == 4, "the installed cave answers 4 for class 561");
	}
	for (int i = 0; i < 3; ++i) {
		if (Sites[i].rva == 0x36c244) {
			continue;  // the call is inside this site
		}
		Check(std::memcmp(image.data() + Sites[i].rva, Sites[i].bytes, Sites[i].size) == 0, "a site other than the call is untouched");
	}
	Check(std::memcmp(image.data() + 0x36c244, Sites[1].bytes, 3) == 0 && std::memcmp(image.data() + 0x36c24c, Sites[1].bytes + 8, 6) == 0,
	      "the instructions around the call are untouched");

	// Fail closed: a differing byte writes nothing.
	Reset();
	image[0x3473d0] ^= 0x10;
	g_patchCalls = 0;
	InstallHireGear(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::strstr(report, "0x3473d0") != nullptr, "other bytes: FAILED, names the site");
	Check(g_patchCalls == 0, "other bytes: nothing is written");

	// The write is refused: the part fails and the cave is freed.
	Reset();
	g_patchRefuses = true;
	g_patchCalls = 0;
	const std::vector<uint8_t> before = image;
	InstallHireGear(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "write refused: the part reports FAILED");
	Check(g_patchCalls == 1 && image == before, "write refused: the exe is unchanged");
	{
		MEMORY_BASIC_INFORMATION m {};
		Check(g_askedCave != 0 && VirtualQuery(reinterpret_cast<void*>(g_askedCave), &m, sizeof(m)) != 0 && m.State == MEM_FREE,
		      "write refused: the cave page is freed");
	}
	g_patchRefuses = false;

	// No PE header: no cave can be placed, nothing is written.
	Reset();
	std::memset(image.data(), 0, 0x100);
	g_patchCalls = 0;
	InstallHireGear(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0 && g_patchCalls == 0, "no PE header: FAILED, nothing written");

	api.patchBytes = nullptr;
	Reset();
	InstallHireGear(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "no patch API: FAILED");

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
