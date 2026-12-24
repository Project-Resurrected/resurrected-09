// unique_packs: mod 4 runs only with the unique flag, the follower class block keeps every leader's class but Radament's, and
// both parts write only over the bytes they expect (#354).
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void InstallMinionBonus(const D2RL::PluginContext* context, char* report, size_t size) noexcept;
void InstallFollowers(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace unique_packs {
extern const uint8_t ClassOriginal[15];
extern const uint8_t ClassPatched[15];
}  // namespace unique_packs

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// Runs the 15 bytes at 0x49eb4a with r13d = the leader's class and rax = its record, then D2R's code for "take minion1"
// (0x49eb90) and "keep the class" (0x49eb9b, 0x51 bytes on): the class the followers get.
auto FollowerClass(const uint8_t (&block)[15], int32_t leader, int16_t minion1) -> int32_t {
	static uint8_t* const page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	const uint8_t enter[] = {0x57, 0x41, 0x55, 0x44, 0x8b, 0xe9, 0x48, 0x8b, 0xc2};  // push rdi / push r13 / mov r13d,ecx / mov rax,rdx
	const uint8_t take[] = {0x0f, 0xbf, 0x47, 0x5a, 0x44, 0x8b, 0xe8};               // movsx eax,word [rdi+0x5a] / mov r13d,eax
	const uint8_t keep[] = {0x41, 0x8b, 0xc5, 0x41, 0x5d, 0x5f, 0xc3};               // mov eax,r13d / pop r13 / pop rdi / ret
	uint8_t* const start = page + sizeof(enter);
	std::memset(page, 0x90, 0x100);
	std::memcpy(page, enter, sizeof(enter));
	std::memcpy(start, block, sizeof(block));
	std::memcpy(start + (0x49eb90 - 0x49eb4a), take, sizeof(take));
	std::memcpy(start + (0x49eb9b - 0x49eb4a), keep, sizeof(keep));
	FlushInstructionCache(GetCurrentProcess(), page, 0x100);
	uint8_t record[0x5c] = {};
	std::memcpy(record + 0x5a, &minion1, sizeof(minion1));
	return reinterpret_cast<int32_t (*)(int32_t, const uint8_t*)>(page)(leader, record);
}

int g_calls = 0;

void Handler(void*, int32_t mod, int32_t unique) noexcept {
	g_calls += mod == 4 && unique == 1 ? 1 : 100;
}

std::vector<uint8_t> g_image(0x200);

auto Write(uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes, uint32_t size) noexcept -> bool {
	if (rva + size > g_image.size() || std::memcmp(g_image.data() + rva, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(g_image.data() + rva, bytes, size);
	return true;
}

auto FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                    uint32_t size) noexcept -> bool {
	return Write(rva, expected, expectedSize, bytes, size);
}

auto FakePatchWrite(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, uint64_t value,
                    uint32_t size) noexcept -> bool {
	return Write(rva, expected, expectedSize, &value, size);
}

}  // namespace

int main() {
	using namespace unique_packs;
	const auto now = [](int32_t leader, int16_t minion1) { return FollowerClass(ClassPatched, leader, minion1); };
	Check(FollowerClass(ClassOriginal, 58, 19) == 19 && FollowerClass(ClassOriginal, 5, -1) == 5, "D2R: minion1, else the leader's class");
	Check(now(58, 19) == 58, "Bishibosh leads Fallen Shamans");
	Check(now(103, 3) == 103 && now(281, 144) == 281 && now(312, 310) == 312 && now(481, 455) == 481 && now(62, 23) == 62,
	      "Ancient Kaa, Endugu, De Seis, Sharp Tooth Sayer and Colenzo lead their own class");
	Check(now(229, 3) == 3, "Radament keeps his skeletons");
	Check(now(5, -1) == 5 && now(20, 20) == 20, "a class without minion1, or with itself in it, as before");
	Check(now(229 + 256, 3) == 485, "the whole class number is compared");

	for (const char* word : {"minionbonus", "followers"}) {
		const auto uses = own_sigs::UsesOf(word);
		bool parsed = !uses.empty();
		for (const sigscan::Entry* e : uses) {
			uint8_t bytes[sigscan::MaxPattern];
			bool fixedByte[sigscan::MaxPattern];
			parsed = parsed && sigscan::Parse(e->pattern, bytes, fixedByte) > 0;
		}
		Check(parsed, "its entries are registered and parse");
	}

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	api.patchWrite = FakePatchWrite;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];

	const auto bonus = own_sigs::UsesOf("minionbonus");
	bonus[0]->rva = 0x100;
	bonus[1]->rva = 0x40;
	ctx.exeBase = reinterpret_cast<uint64_t>(&Handler) - 0x40;
	const uint64_t cell = 0x100 + 4 * 8;
	InstallMinionBonus(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "another handler in the cell: FAILED");
	const uint64_t handler = reinterpret_cast<uint64_t>(&Handler);
	std::memcpy(g_image.data() + cell, &handler, sizeof(handler));
	InstallMinionBonus(&ctx, report, sizeof(report));
	void (*patched)(void*, int32_t, int32_t) noexcept = nullptr;
	std::memcpy(&patched, g_image.data() + cell, sizeof(patched));
	Check(std::strncmp(report, "on:", 3) == 0 && patched != &Handler, "mod 4's handler in the cell: on");
	patched(nullptr, 4, 0);
	Check(g_calls == 0, "a follower (flag 0) gets no levels");
	patched(nullptr, 4, 1);
	Check(g_calls == 1, "a leader or champion (flag 1) gets D2R's");

	own_sigs::UsesOf("followers")[0]->rva = 0x20;
	InstallFollowers(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "other bytes: FAILED");
	std::memcpy(g_image.data() + 0x20, ClassOriginal, sizeof(ClassOriginal));
	InstallFollowers(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0 && std::memcmp(g_image.data() + 0x20, ClassPatched, sizeof(ClassPatched)) == 0,
	      "D2R's bytes: patched");
	return g_failures == 0 ? 0 : 1;
}
