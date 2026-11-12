// hiregear: a mercenary wears class-restricted gear as in 1.09d (#42). Design and every address: docs/research/hirelings-42.md.
//
// 1.09d's gear check (D2Common 0x4b6a7..0x4b70e): the item type's class byte is 0xff (none) or 7 for any wearer; otherwise a
// monster wearer passes only when it is the Act 5 Barbarian (monster class 560 or 561) and the item is a Barbarian item
// (class 4). So no other mercenary wears a class-restricted item: not the Rogue (Amazon items), not the Act 2 Desert
// Mercenary (Paladin items), not the Act 3 Eastern Sorceror (Sorceress items).
//
// D2R's check 0x36bc50 reads the same item class (`byte [typeRow+0x20]`, 8 or more passes) and, for a monster wearer, compares
// it with the hireling row's `equivalentcharclass` through 0x3473d0 (8 when the unit is no hireling or the column is empty):
// `call 0x3473d0 / cmp ebx,eax / sete sil` at 0x36c244. The Rogue's column is `ama` (it also gives her the +Amazon skill
// bonus, so the data stays), which lets her wear Amazon-only items.
//
// The call at 0x36c247 (`e8 84 b1 fd ff`, the one call 0x3473d0 gets in this check) becomes a call to a 25-byte cave that
// returns 4 (Barbarian) for monster class 560 or 561 (the unit's class is the dword at +4) and 8 for every other unit.
// 0x3473d0 itself is not touched, the skill-level code at 0x3401d6 calls it too. The cave is a leaf (rax only), so it needs
// no unwind data.
//
// Install order: byte-check the three sites (the check's prologue, the compare around the call, 0x3473d0's entry), allocate
// the page within 2 GB of the exe, write the cave, make it executable, and only then write the call. Fail closed on any
// mismatch.
//
// Test words in 09-rules-off.txt (the game check turns them on): hiretrace registers the console command `hiregear-probe <class>`,
// which calls whatever the call site calls now, with a fake monster unit of that class, and logs the result; hirebaseline with
// hiretrace leaves the cave out, to probe D2R as shipped.
//
// hiretrace also registers `hirearm-probe <class>` (changes nothing, any part state): the weapon half of the equip test, on the
// game's own functions. For a fake monster unit of that class it asks 0x3aeb70 for the monstats right and left arm item types
// (what the slot chooser 0x36e360 reads), then for every item in the local player's inventory it asks the type test 0x373890
// (item, type), the call the chooser makes at 0x36e572 and 0x36e592, for each of the two types, and logs the item's class and the
// two answers. It reads the merged itemtypes Equiv closure the way the equip path does (#42: the Act 2 mercenary's `sppl`).
// `hirearm-probe <class> <type> <type> ...` (up to four more itemtypes record numbers) adds a third answer, `body`: 1 when the type
// test passes for any of those types. The item placement checks 0x472b10 and 0x159e60 pass body armor and helms that way (the game
// check names `tors` and `helm`).
#include <D2RLPlugin/api.h>

#include "log.h"
#include "near_alloc.h"
#include "off_switch.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace hire_gear {

constexpr uint64_t CallRva = 0x36c247;  // call 0x3473d0
constexpr uint64_t ClassFunction = 0x3473d0;
constexpr size_t CaveSize = 25;

struct Site {
	uint64_t rva;
	const uint8_t* bytes;
	size_t size;
	const char* what;
};

extern const uint8_t CheckEntry[19];
extern const uint8_t CompareSite[14];
extern const uint8_t ClassEntry[12];
extern const uint8_t CallBytes[5];
extern const uint8_t Cave[CaveSize];
extern const Site Sites[3];

// 0x36bc50: mov [rsp+0x20],r9 / mov [rsp+0x18],r8d / push rbp / push rsi / push rdi / sub rsp,0x60 / xor esi,esi
const uint8_t CheckEntry[19] = {0x4c, 0x89, 0x4c, 0x24, 0x20, 0x44, 0x89, 0x44, 0x24, 0x18, 0x55, 0x56, 0x57, 0x48, 0x83, 0xec, 0x60, 0x33, 0xf6};
// 0x36c244: mov rcx,rbp / call 0x3473d0 / cmp ebx,eax / sete sil
const uint8_t CompareSite[14] = {0x48, 0x8b, 0xcd, 0xe8, 0x84, 0xb1, 0xfd, 0xff, 0x3b, 0xd8, 0x40, 0x0f, 0x94, 0xc6};
// 0x3473d0: sub rsp,0x28 / mov rax,rcx / test rcx,rcx / jne +0x1d
const uint8_t ClassEntry[12] = {0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0xc1, 0x48, 0x85, 0xc9, 0x75, 0x1d};
const uint8_t CallBytes[5] = {0xe8, 0x84, 0xb1, 0xfd, 0xff};  // the call being replaced
// rcx = the unit (rbp at the call). eax = (class - 560 <= 1 unsigned) ? 4 : 8
const uint8_t Cave[CaveSize] = {
	0x8b, 0x41, 0x04,                    // +00 mov eax,[rcx+4]   the monster class
	0x2d, 0x30, 0x02, 0x00, 0x00,        // +03 sub eax,560
	0x83, 0xf8, 0x01,                    // +08 cmp eax,1
	0x77, 0x06,                          // +0b ja +13
	0xb8, 0x04, 0x00, 0x00, 0x00,        // +0d mov eax,4         Barbarian
	0xc3,                                // +12 ret
	0xb8, 0x08, 0x00, 0x00, 0x00,        // +13 mov eax,8         no class
	0xc3,                                // +18 ret
};
const Site Sites[3] = {
	{0x36bc50, CheckEntry, sizeof(CheckEntry), "the gear check's entry"},
	{0x36c244, CompareSite, sizeof(CompareSite), "the class compare around the call"},
	{ClassFunction, ClassEntry, sizeof(ClassEntry), "the class getter's entry"},
};

// Which site differs, -1 when all three match. `image` is the loaded exe.
auto ImageMatches(const uint8_t* image) noexcept -> int {
	for (int i = 0; i < 3; ++i) {
		if (std::memcmp(image + Sites[i].rva, Sites[i].bytes, Sites[i].size) != 0) {
			return i;
		}
	}
	return -1;
}

// The 5 bytes written at CallRva: call cave. False when the cave is out of rel32 reach.
auto BuildCall(uint8_t (&out)[5], uint64_t cave, uint64_t image) noexcept -> bool {
	const int64_t delta = static_cast<int64_t>(cave) - static_cast<int64_t>(image + CallRva + 5);
	if (delta < INT32_MIN || delta > INT32_MAX) {
		return false;
	}
	const auto rel = static_cast<int32_t>(delta);
	out[0] = 0xe8;
	std::memcpy(out + 1, &rel, sizeof(rel));
	return true;
}

}  // namespace hire_gear

namespace {

using ClassFn = uint32_t (*)(void* unit) noexcept;

// Calls the class getter on the fake unit; false when it faults (0x3473d0 on a hireling-flagged unit reads the hireling table
// chosen by the byte at +0x1bd, which a fake unit must name rightly).
auto TryCall(uint64_t target, void* unit, uint32_t& answer) noexcept -> bool {
	__try {
		answer = reinterpret_cast<ClassFn>(target)(unit);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

// Test only: `hiregear-probe <class>` calls the function the call site calls now with a fake monster unit of that class
// (type 1 at +0, the class at +4, flag 0x200 at +0x124 as a hireling has it) and logs what it returns: 4 for 560 and 561 and 8
// otherwise when the cave is in; on D2R as shipped 0x3473d0 answers the hireling row's equivalentcharclass (4 for 560 and 561,
// 0 for the Rogue 271, 8 for a class with an empty column or no row). Without the flag it answers 8 for every class, which
// hides the Rogue's difference.
auto ProbeCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	const auto* image = static_cast<const uint8_t*>(userData);
	if (command == nullptr || command->args == nullptr || image == nullptr) {
		return D2RL::ConsoleCommandResult::Failed;
	}
	char* end = nullptr;
	const long cls = std::strtol(command->args, &end, 10);
	if (end == command->args || cls < 0 || cls > 0xffff) {
		return D2RL::ConsoleCommandResult::InvalidArguments;
	}
	int32_t rel = 0;
	std::memcpy(&rel, image + hire_gear::CallRva + 1, sizeof(rel));
	const uint64_t target = reinterpret_cast<uint64_t>(image) + hire_gear::CallRva + 5 + static_cast<int64_t>(rel);
	alignas(16) uint8_t unit[0x200] = {};
	const uint32_t type = 1;
	const auto id = static_cast<uint32_t>(cls);
	std::memcpy(unit, &type, sizeof(type));
	std::memcpy(unit + 4, &id, sizeof(id));
	const uint32_t hirelingFlag = 0x200;
	std::memcpy(unit + 0x124, &hirelingFlag, sizeof(hirelingFlag));
	// 0x3473d0 (flag set) passes the byte at +0x1bd and (byte != 1) to the row finder 0x396730, the game's table selector; the
	// byte 0 of an untouched fake unit faulted there (null table). 1 selects the Version 0 rows (the Act 5 Barbarian 560 has none), any other
	// byte the Version 100 rows an Expansion game reads, so try 2 first, then 1 and 0.
	uint32_t got = 0;
	int used = -1;
	for (const uint8_t selector : {uint8_t{2}, uint8_t{1}, uint8_t{0}}) {
		unit[0x1bd] = selector;
		if (TryCall(target, unit, got)) {
			used = selector;
			break;
		}
	}
	if (used < 0) {
		plog::Info("hiregear: probe class %ld faulted for every selector byte", cls);
		return D2RL::ConsoleCommandResult::Failed;
	}
	plog::Info("hiregear: probe class %ld -> %u (target %s)", cls, got,
	           target == reinterpret_cast<uint64_t>(image) + hire_gear::ClassFunction ? "0x3473d0, D2R's" : "the cave");
	plog::Info("hiregear: probe class %ld selector byte %d", cls, used);
	return D2RL::ConsoleCommandResult::Handled;
}

// ---- hirearm-probe ----------------------------------------------------------------------------------------------------------

constexpr uint64_t ArmTypesRva = 0x3aeb70;  // (monster unit, int* right, int* left): monstats rightArmItemType / leftArmItemType
constexpr uint64_t TypeTestRva = 0x373890;  // (item, type): the item's type is `type` or has it among its Equiv ancestors
constexpr uint64_t InventoryRva = 0x34a360;
constexpr uint64_t FirstItemRva = 0x388c10;
constexpr uint64_t NextItemRva = 0x38aba0;
constexpr uint64_t SlotRva = 0x8b2d0;
constexpr uint64_t PlayerRva = 0x9a480;
const uint8_t ArmTypesEntry[16] = {0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7c, 0x24, 0x18, 0x41, 0x56, 0x48, 0x83, 0xec, 0x20};
const uint8_t TypeTestEntry[16] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57};
constexpr size_t MaxArmItems = 256;

using ArmTypesFn = void (*)(void* unit, int32_t* right, int32_t* left) noexcept;
using TypeTestFn = uint64_t (*)(void* item, int32_t type) noexcept;
using InventoryFn = void* (*)(void* unit, const char* file, uint64_t line) noexcept;
using ItemFn = void* (*)(void* it) noexcept;
using SlotFn = uint32_t (*)() noexcept;
using PlayerFn = void* (*)(uint32_t slot) noexcept;

auto TryArmTypes(uint64_t target, void* unit, int32_t& right, int32_t& left) noexcept -> bool {
	__try {
		reinterpret_cast<ArmTypesFn>(target)(unit, &right, &left);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

auto TryTypeTest(uint64_t target, void* item, int32_t type, uint64_t& answer) noexcept -> bool {
	__try {
		answer = reinterpret_cast<TypeTestFn>(target)(item, type);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

// `hirearm-probe <class>`: the log lines are
//   hirearm: class <c> right <r> left <l>                  the arm types (-1: none), itemtypes record numbers
//   hirearm: item class <i> right <0|1> left <0|1> body <0|1>   one per inventory item (body only with extra types)
//   hirearm: class <c> probed <n> items
auto ArmProbeCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	const auto* image = static_cast<const uint8_t*>(userData);
	if (command == nullptr || command->args == nullptr || image == nullptr) {
		return D2RL::ConsoleCommandResult::Failed;
	}
	char* end = nullptr;
	const long cls = std::strtol(command->args, &end, 10);
	if (end == command->args || cls < 0 || cls > 0xffff) {
		return D2RL::ConsoleCommandResult::InvalidArguments;
	}
	int32_t extra[4] = {};
	size_t extras = 0;
	const char* at = end;
	for (; extras < 4;) {
		char* next = nullptr;
		const long v = std::strtol(at, &next, 10);
		if (next == at) {
			break;
		}
		if (v < 0 || v > 0xffff) {
			return D2RL::ConsoleCommandResult::InvalidArguments;
		}
		extra[extras++] = static_cast<int32_t>(v);
		at = next;
	}
	if (extras == 4) {  // a fifth type would be dropped silently: refuse it
		char* more = nullptr;
		(void)std::strtol(at, &more, 10);
		if (more != at) {
			return D2RL::ConsoleCommandResult::InvalidArguments;
		}
	}
	if (std::memcmp(image + ArmTypesRva, ArmTypesEntry, sizeof(ArmTypesEntry)) != 0 ||
	    std::memcmp(image + TypeTestRva, TypeTestEntry, sizeof(TypeTestEntry)) != 0) {
		plog::Info("hirearm: the arm type reader or the type test is not the build this was made for");
		return D2RL::ConsoleCommandResult::Failed;
	}
	const uint64_t base = reinterpret_cast<uint64_t>(image);
	void* player = reinterpret_cast<PlayerFn>(base + PlayerRva)(reinterpret_cast<SlotFn>(base + SlotRva)());
	if (player == nullptr) {
		plog::Info("hirearm: no local player");
		return D2RL::ConsoleCommandResult::Failed;
	}
	// the fake monster: type 1 at +0, the class at +4, the data tables selector (+0x1bd) of the player, as the unit's own game has it
	alignas(16) uint8_t unit[0x200] = {};
	const uint32_t type = 1;
	const auto id = static_cast<uint32_t>(cls);
	std::memcpy(unit, &type, sizeof(type));
	std::memcpy(unit + 4, &id, sizeof(id));
	unit[0x1bd] = static_cast<const uint8_t*>(player)[0x1bd];
	int32_t right = -2;
	int32_t left = -2;
	if (!TryArmTypes(base + ArmTypesRva, unit, right, left)) {
		plog::Info("hirearm: class %ld faulted in the arm type reader", cls);
		return D2RL::ConsoleCommandResult::Failed;
	}
	plog::Info("hirearm: class %ld right %d left %d", cls, right, left);
	void* inventory = reinterpret_cast<InventoryFn>(base + InventoryRva)(player, "hirearm-probe", 0);
	if (inventory == nullptr) {
		plog::Info("hirearm: the player has no inventory");
		return D2RL::ConsoleCommandResult::Failed;
	}
	static void* items[MaxArmItems];
	size_t count = 0;
	for (void* it = reinterpret_cast<ItemFn>(base + FirstItemRva)(inventory); it != nullptr && count < MaxArmItems;
	     it = reinterpret_cast<ItemFn>(base + NextItemRva)(it)) {
		items[count++] = it;
	}
	size_t probed = 0;
	for (size_t k = 0; k < count; ++k) {
		const auto* item = static_cast<const uint8_t*>(items[k]);
		uint32_t unitType = 0;
		std::memcpy(&unitType, item, sizeof(unitType));
		if (unitType != 4) {
			continue;
		}
		uint32_t itemClass = 0;
		std::memcpy(&itemClass, item + 4, sizeof(itemClass));
		uint64_t onRight = 0;
		uint64_t onLeft = 0;
		if (!TryTypeTest(base + TypeTestRva, items[k], right, onRight) || !TryTypeTest(base + TypeTestRva, items[k], left, onLeft)) {
			plog::Info("hirearm: item class %u faulted in the type test", itemClass);
			return D2RL::ConsoleCommandResult::Failed;
		}
		if (extras == 0) {
			plog::Info("hirearm: item class %u right %d left %d", itemClass, onRight != 0 ? 1 : 0, onLeft != 0 ? 1 : 0);
		} else {
			int body = 0;
			for (size_t e = 0; e < extras; ++e) {
				uint64_t answer = 0;
				if (!TryTypeTest(base + TypeTestRva, items[k], extra[e], answer)) {
					plog::Info("hirearm: item class %u faulted in the type test", itemClass);
					return D2RL::ConsoleCommandResult::Failed;
				}
				body |= answer != 0 ? 1 : 0;
			}
			plog::Info("hirearm: item class %u right %d left %d body %d", itemClass, onRight != 0 ? 1 : 0, onLeft != 0 ? 1 : 0, body);
		}
		++probed;
	}
	plog::Info("hirearm: class %ld probed %zu items", cls, probed);
	return D2RL::ConsoleCommandResult::Handled;
}

}  // namespace

void InstallHireGear(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace hire_gear;
	const uintptr_t exe = context->exeBase;
	const auto* image = reinterpret_cast<const uint8_t*>(exe);
	if (image == nullptr) {
		std::snprintf(report, size, "FAILED: no exe image, nothing changed");
		return;
	}
	const int bad = ImageMatches(image);
	if (bad >= 0) {
		std::snprintf(report, size, "FAILED: bytes differ at exe+0x%llx (%s), left unpatched",
		              static_cast<unsigned long long>(Sites[bad].rva), Sites[bad].what);
		return;
	}
	const bool trace = off_switch::Off("hiretrace");
	if (off_switch::Off("hirebaseline")) {  // test only: D2R as shipped, probed
		const bool probed = trace && context->RegisterConsoleCommand("hiregear-probe", ProbeCommand,
		                                                             "Test only: hiregear-probe <class> asks the class check about a fake monster (hiretrace).",
		                                                             const_cast<uint8_t*>(image));
		const bool arm = trace && context->RegisterConsoleCommand("hirearm-probe", ArmProbeCommand,
		                                                          "Test only: hirearm-probe <class> asks the equip type test about the inventory (hiretrace).",
		                                                          const_cast<uint8_t*>(image));
		std::snprintf(report, size, "off: hirebaseline, the cave is not installed%s%s", probed ? ", hiregear-probe registered" : "",
		              arm ? ", hirearm-probe registered" : "");
		return;
	}
	uint8_t* page = near_alloc::Allocate(exe);
	if (page == nullptr) {
		std::snprintf(report, size, "FAILED: no memory within 2 GB of the exe for the cave, left unpatched");
		return;
	}
	uint8_t call[5];
	if (!BuildCall(call, reinterpret_cast<uint64_t>(page), exe)) {
		VirtualFree(page, 0, MEM_RELEASE);
		std::snprintf(report, size, "FAILED: the cave at %p is out of rel32 reach of the exe, left unpatched", static_cast<void*>(page));
		return;
	}
	std::memcpy(page, Cave, CaveSize);
	DWORD old = 0;
	if (!VirtualProtect(page, near_alloc::PageSize, PAGE_EXECUTE_READ, &old)) {
		VirtualFree(page, 0, MEM_RELEASE);
		std::snprintf(report, size, "FAILED: VirtualProtect on the cave failed (%lu), left unpatched", GetLastError());
		return;
	}
	FlushInstructionCache(GetCurrentProcess(), page, CaveSize);
	if (!context->PatchBytes(CallRva, CallBytes, sizeof(CallBytes), call, sizeof(call))) {
		VirtualFree(page, 0, MEM_RELEASE);
		std::snprintf(report, size, "FAILED: could not write the call at exe+0x%llx, cave freed, left unpatched",
		              static_cast<unsigned long long>(CallRva));
		return;
	}
	bool probe = false;
	if (trace) {
		probe = context->RegisterConsoleCommand("hiregear-probe", ProbeCommand,
		                                        "Test only: hiregear-probe <class> asks the class check about a fake monster (hiretrace).",
		                                        const_cast<uint8_t*>(image));
	}
	const bool arm = trace && context->RegisterConsoleCommand("hirearm-probe", ArmProbeCommand,
	                                                          "Test only: hirearm-probe <class> asks the equip type test about the inventory (hiretrace).",
	                                                          const_cast<uint8_t*>(image));
	std::snprintf(report, size, "on: only the Act 5 Barbarian mercenary wears class-restricted gear (call at exe+0x%llx, cave %p)%s%s",
	              static_cast<unsigned long long>(CallRva), static_cast<void*>(page),
	              trace ? (probe ? ", hiregear-probe registered" : ", hiregear-probe FAILED to register") : "",
	              trace ? (arm ? ", hirearm-probe registered" : ", hirearm-probe FAILED to register") : "");
}
