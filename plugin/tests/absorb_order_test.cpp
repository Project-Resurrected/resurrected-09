// absorb_order: both sites run as machine code around a resist step, before and after the patches, and the install's checks.
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

void InstallAbsorbOrder(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace absorb_order {
auto HealLeft(int32_t heal, int64_t before, int64_t after) noexcept -> int32_t;
extern const uint8_t FirstExpected[5];
extern const uint8_t SecondExpected[57];
}  // namespace absorb_order

namespace {

using namespace absorb_order;

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// The piece of the image the two patches are in, at its own distances: page + (rva - Origin)
constexpr uint64_t Origin = 0x44d000, Raise = 0x44d570, Enter = 0x44e000, First = 0x44eb35, Second = 0x44ec71;
constexpr size_t Span = 0x2000;
uint8_t* g_page = nullptr;

constexpr size_t Fields[] = {0x18, 0x20, 0x2c, 0x30, 0x34, 0x38};  // physical, fire, lightning, magic, cold, poison
constexpr size_t Heal = 0x130, Total = 0x134;
constexpr uint64_t ShieldRva = 0x552060;

auto At(uint8_t* block, size_t offset) -> int32_t& { return *reinterpret_cast<int32_t*>(block + offset); }

int g_game = 0, g_attacker = 0, g_target = 0;
int32_t g_mana = 0;
int g_events[4] = {};
int g_eventCount = 0;
bool g_argsOk = true;

using EventFn = int32_t (*)(void*, int32_t, void*, void*, uint8_t*, uint64_t, uint64_t, uint64_t, void*) noexcept;

// D2R's Energy Shield event function at level 20: 63% of a field, 2 mana a point
int32_t EnergyShield(void* game, int32_t event, void* target, void* attacker, uint8_t* block, uint64_t skill, uint64_t level, uint64_t a8,
                     void* a9) noexcept {
	g_argsOk = g_argsOk && game == &g_game && event == 11 && target == &g_target && attacker == &g_attacker && skill == 58 && level == 20 &&
	           a8 == 8 && a9 == &g_mana;
	for (const size_t f : {0x18, 0x20, 0x2c, 0x30, 0x34}) {
		const int32_t taken = At(block, f) * 63 / 100;
		At(block, f) -= taken;
		g_mana += 2 * taken;
	}
	return 7;
}
EventFn g_shield = EnergyShield;  // the hook, once installed
bool g_boneArmor = false;         // Bone Armor (20 points of physical) in place of Energy Shield

void __cdecl OnEvent(void* game, int32_t event, void* target, void* attacker, uint8_t* block) noexcept {
	g_argsOk = g_argsOk && game == &g_game && target == &g_target && attacker == &g_attacker;
	g_events[g_eventCount++ & 3] = event;
	if (event == 11 && g_boneArmor) {
		At(block, 0x18) -= 20;
	} else if (event == 11) {
		g_argsOk = g_shield(game, event, target, attacker, block, 58, 20, 8, &g_mana) == 7 && g_argsOk;
	}
}

// The resist loop: 75% fire resist, then item absorb of fire (percent, then flat), which heals what it takes
int32_t g_percent = 0, g_flat = 0;
void __cdecl Resist(uint8_t* block) noexcept {
	int32_t& fire = At(block, 0x20);
	fire = fire * 25 / 100;
	for (const int32_t taken : {fire * g_percent / 100, g_flat}) {
		fire -= taken;
		At(block, Heal) += taken;
	}
}

void Put(uint64_t rva, std::initializer_list<uint8_t> bytes) { std::copy(bytes.begin(), bytes.end(), g_page + (rva - Origin)); }

void PutTarget(uint64_t rva, const void* target) { std::memcpy(g_page + (rva - Origin), &target, sizeof(target)); }

// void run(game, attacker, target, block): the registers of 0x44df10, the first call, Resist, the second site, return
void BuildPage() {
	std::memset(g_page, 0xcc, Span);
	Put(Raise, {0xff, 0x25, 0, 0, 0, 0});  // jmp [rip+0]
	PutTarget(Raise + 6, reinterpret_cast<const void*>(&OnEvent));
	Put(Enter, {0x56, 0x41, 0x55, 0x41, 0x57, 0x48, 0x83, 0xec, 0x40,  // push rsi, r13, r15 / sub rsp,0x40
	            0x48, 0x89, 0x4c, 0x24, 0x30, 0x49, 0x89, 0xd5, 0x4c, 0x89, 0xc6, 0x4d, 0x89, 0xcf,  // [rsp+0x30],rcx / r13,rdx / rsi,r8 / r15,r9
	            0xe9, 0x09, 0x0b, 0x00, 0x00});  // jmp 0x44eb25
	Put(0x44eb25, {0x48, 0x8b, 0x4c, 0x24, 0x30, 0x4d, 0x8b, 0xcd, 0x4c, 0x8b, 0xc6, 0x4c, 0x89, 0x7c, 0x24, 0x20});
	std::memcpy(g_page + (First - Origin), FirstExpected, sizeof(FirstExpected));
	Put(First + 5, {0xe8, 0x31, 0xea, 0xff, 0xff,  // call 0x44d570
	                0x4c, 0x89, 0xf9, 0x48, 0xb8});  // mov rcx,r15 / mov rax,Resist
	PutTarget(First + 15, reinterpret_cast<const void*>(&Resist));
	Put(First + 23, {0xff, 0xd0, 0xe9, 0x1e, 0x01, 0x00, 0x00});  // call rax / jmp 0x44ec71
	std::memcpy(g_page + (Second - Origin), SecondExpected, sizeof(SecondExpected));
	Put(Second + sizeof(SecondExpected), {0x48, 0x83, 0xc4, 0x40, 0x41, 0x5f, 0x41, 0x5d, 0x5e, 0xc3});
}

struct Result {
	int32_t mana, life, heal;
	bool sumOk;
};

// The damage by Fields' order
auto Run(const int32_t (&damage)[6]) -> Result {
	alignas(8) uint8_t block[0x180] = {};
	for (size_t i = 0; i < 6; ++i) {
		At(block, Fields[i]) = damage[i];
	}
	g_mana = 0;
	g_eventCount = 0;
	FlushInstructionCache(GetCurrentProcess(), g_page, Span);
	reinterpret_cast<void (*)(void*, void*, void*, uint8_t*)>(g_page + (Enter - Origin))(&g_game, &g_attacker, &g_target, block);
	int32_t sum = 0;
	for (const size_t f : Fields) {
		sum += At(block, f);
	}
	return {g_mana, At(block, Total), At(block, Heal), sum == At(block, Total)};
}

uint64_t g_refuse = 0;

bool __cdecl FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                            uint32_t size) noexcept {
	if (rva == g_refuse || rva < Origin || rva + size > Origin + Span || expectedSize != size ||
	    std::memcmp(g_page + (rva - Origin), expected, size) != 0) {
		return false;
	}
	std::memcpy(g_page + (rva - Origin), bytes, size);
	return true;
}

bool __cdecl FakeInstall(const D2RL::PluginContext*, const D2RL::InlineHookRegistration* hook) noexcept {
	if (hook->rva == g_refuse || hook->rva != ShieldRva) {
		return false;
	}
	*hook->original = reinterpret_cast<void*>(&EnergyShield);
	g_shield = reinterpret_cast<EventFn>(hook->target);
	return true;
}

}  // namespace

int main() {
	g_page = static_cast<uint8_t*>(VirtualAlloc(nullptr, Span, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	if (g_page == nullptr) {
		return 1;
	}
	const auto uses = own_sigs::UsesOf("absorborder");
	Check(uses.size() == 3, "the part gates on its two sites and the shield's event function");
	for (sigscan::Entry* entry : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		Check(sigscan::Parse(entry->pattern, bytes, fixedByte) > 0, entry->name);
	}
	uses[0]->rva = First;
	uses[1]->rva = Second;
	uses[2]->rva = ShieldRva;

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	api.installInlineHook = FakeInstall;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];

	BuildPage();
	Result r = Run({0, 400, 0, 0, 0, 0});
	Check(r.mana == 504 && r.life == 37, "model: D2R's code absorbs a 400 fire hit before 75% resist, 504 mana");
	Check(g_eventCount == 2 && g_events[0] == 11 && g_events[1] == 16, "model: D2R raises event 11, then 16");

	InstallAbsorbOrder(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0, "expected bytes: the part reports on");
	r = Run({0, 400, 0, 0, 0, 0});
	Check(r.mana == 126 && r.life == 37 && r.sumOk, "patched: 126 mana as in 1.09d, and the target loses what the shield left");
	Check(g_eventCount == 2 && g_events[0] == 16 && g_events[1] == 11, "patched: event 16, then 11");
	r = Run({1000, 0, 2000, 3000, 4000, 7});
	Check(r.life == 370 + 740 + 1110 + 1480 + 7 && r.sumOk, "patched: every damage type is in the sum");

	// 1.09d in 1/256 points: 400 fire, 100 after resist. The shield's 37% is what is left of the heal too.
	g_percent = 20;
	r = Run({0, 400 * 256, 0, 0, 0, 0});
	Check(r.heal == 20 * 256 * 37 / 100 && r.life / 256 == 29 && r.mana / 256 == 100, "patched: 20% absorb heals 7.4, as in 1.09d");
	g_flat = 15 * 256;
	r = Run({0, 400 * 256, 0, 0, 0, 0});
	Check(r.heal == 35 * 256 * 37 / 100 && r.life / 256 == 24, "patched: 20% and then 15 flat absorb heal 12.9");
	g_percent = 0;
	r = Run({0, 400 * 256, 0, 0, 0, 0});
	Check(r.heal == 15 * 256 * 37 / 100 && r.life / 256 == 31, "patched: 15 flat absorb heals 5.5");
	g_boneArmor = true;
	r = Run({100, 400 * 256, 0, 0, 0, 0});
	Check(r.heal == 15 * 256 && r.sumOk, "patched: Bone Armor leaves the heal alone");
	g_boneArmor = false;
	g_flat = 0;

	Check(HealLeft(1000, 300, 100) == 330, "the share is cut off to whole percents first: 33% of 1000");
	Check(HealLeft(7, 100, 37) == 2 && HealLeft(5000, 100, 0) == 0, "the heal is cut off; nothing is left when the shield takes all");
	Check(HealLeft(9, 100, 100) == 9 && HealLeft(9, 0, 0) == 9 && HealLeft(0, 100, 37) == 0, "nothing taken (no mana) or no damage: unchanged");
	Check(HealLeft(1 << 30, 1LL << 31, 1LL << 30) == 1 << 29, "a very big hit does not overflow");
	Check(g_argsOk, "every call gets the game, the target, the attacker and the block");

	BuildPage();
	uint8_t clean[Span];
	std::memcpy(clean, g_page, Span);
	g_refuse = ShieldRva;
	InstallAbsorbOrder(&ctx, report, sizeof(report));
	g_refuse = 0;
	Check(std::strncmp(report, "FAILED:", 7) == 0 && std::memcmp(clean, g_page, Span) == 0, "the hook refused: FAILED, both patches undone");

	for (const uint64_t site : {First, Second}) {
		BuildPage();
		g_page[site - Origin + 1] ^= 1;
		uint8_t before[Span];
		std::memcpy(before, g_page, Span);
		InstallAbsorbOrder(&ctx, report, sizeof(report));
		Check(std::strncmp(report, "FAILED:", 7) == 0 && std::memcmp(before, g_page, Span) == 0, "a changed byte at either site: FAILED, nothing changed");
		BuildPage();
		std::memcpy(before, g_page, Span);
		g_refuse = site;
		g_shield = EnergyShield;
		InstallAbsorbOrder(&ctx, report, sizeof(report));
		g_refuse = 0;
		Check(g_shield == EnergyShield, "no hook without both patches");
		Check(std::strncmp(report, "FAILED:", 7) == 0 && std::memcmp(before, g_page, Span) == 0, "a refused write at either site: FAILED, nothing changed");
	}
	return g_failures == 0 ? 0 : 1;
}
