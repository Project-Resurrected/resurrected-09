// InstallAncientsXp: patches only the expected bytes, fails closed on any other, and the patch is the 1.09d budget.
#include <D2RLPlugin/api.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

void InstallAncientsXp(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// A fake image window at rva 0x550cd0, standing in for the loader's PatchBytes (which compares, then writes).
constexpr uint64_t WindowRva = 0x550cd0;
uint8_t g_image[32];
int g_calls = 0;

bool __cdecl FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize,
                            const void* bytes, uint32_t size) noexcept {
	++g_calls;
	if (rva < WindowRva || rva + size > WindowRva + sizeof(g_image) || expectedSize != size) {
		return false;
	}
	uint8_t* at = g_image + (rva - WindowRva);
	if (std::memcmp(at, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(at, bytes, size);
	return true;
}

const uint8_t Original[] = {0x2b, 0xd8, 0x3b, 0xf3, 0x0f, 0x4e, 0xde, 0x85, 0xdb};  // from 0x550cd9

void Reset() {
	std::memset(g_image, 0xcc, sizeof(g_image));
	std::memcpy(g_image + 9, Original, sizeof(Original));
	g_calls = 0;
}

}  // namespace

int main() {
	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];

	Reset();
	InstallAncientsXp(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "expected bytes: the part reports on");
	// 0x550cdb is image + 0xb: CMP ESI,EBX / CMOVLE EBX,ESI became MOV EBX,ESI / NOP x3
	const uint8_t site[] = {0x8b, 0xde, 0x90, 0x90, 0x90};
	Check(std::memcmp(g_image + 0xb, site, sizeof(site)) == 0, "0x550cdb is MOV EBX,ESI; NOP x3");
	Check(std::memcmp(g_image + 9, Original, 2) == 0 && g_image[16] == 0x85 && g_image[17] == 0xdb,
	      "SUB EBX,EAX before and TEST EBX,EBX after are untouched");
	Check(g_image[8] == 0xcc && g_image[18] == 0xcc, "nothing outside the 9 bytes is written");

	Reset();
	g_image[0xb] = 0x3a;  // a different build: the compare byte differs
	uint8_t before[sizeof(g_image)];
	std::memcpy(before, g_image, sizeof(g_image));
	InstallAncientsXp(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "failed:", 7) == 0, "other bytes: the part reports failed");
	Check(std::memcmp(before, g_image, sizeof(g_image)) == 0, "other bytes: nothing is written");

	Reset();
	InstallAncientsXp(&ctx, report, sizeof(report));
	InstallAncientsXp(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "failed:", 7) == 0, "already patched: not patched twice, reports failed");

	api.patchBytes = nullptr;
	Reset();
	InstallAncientsXp(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "failed:", 7) == 0, "no patch API: reports failed");

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
