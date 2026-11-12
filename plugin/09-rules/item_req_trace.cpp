// itemreqlog: a trace of the item level requirement function, for the game check of the crafted cap (#45). It changes nothing.
//
// D2RCore 0x3d4170 (item unit in rcx, player in rdx, returns the requirement in eax) is what the exe stub 0x376de0 reaches. It
// returns 0 for anything that is not an item (rcx's type is not 4). The hook logs each distinct (item, result) pair once:
//   itemreq: item <ptr> class <txt record> quality <q> level requirement <n>
// The quality is the first dword of the item data (item+0x10), 8 for a crafted item; <n> is the value the game would use.
//
// Opt-in: the word "itemreqtrace" in 09-rules-off.txt (not an off-switch: it turns the trace on; the part is `itemreqlog`).
// Independent of the `itemreq` part, so the same trace runs with the cap on (patched) and off (D2R as shipped, the baseline).
//
// Also under the word, a test-only console command `itemreq-probe` (the game check's deterministic crafted item, the way PR #202's
// `hirelevel-probe` works): for every item in the local player's inventory it reads the quality and the six affix ids (item data
// -0x18, -0x14, -0x10, -0xc, -0x8, -0x4: the slots 0x3d4170 reads), works out n (affixes present) and top (the highest affix level
// requirement, the class level requirement for the wearer's class) from the affix records, sets the quality to 8 (crafted), calls
// 0x3d4170(item, player), puts the quality back and logs
//   itemreq-probe: item <ptr> quality <q> affixes <six ids> n <n> top <top> crafted <v>
// so the crafted branch runs on a real item without having to craft one. Patched, v == top + 10 + 3n; as shipped it is the lower
// of 98 and that. The inventory walk is the exe's own (0x34a360 unit -> inventory, 0x388c10 first item, 0x38aba0 next item).
#include <D2RLPlugin/api.h>

#include "log.h"
#include "off_switch.h"

#define NOMINMAX
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

constexpr uint32_t CoreStamp = 0x6ab37824;
constexpr uint64_t EntryRva = 0x3d4170;
// push r15 / r14 / r13 / r12 / rsi / rdi / rbp / rbx / sub rsp,0x48: 16 bytes, whole instructions, none position dependent
constexpr uint8_t Entry[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x48};
constexpr size_t Stolen = sizeof(Entry);
constexpr uint32_t MaxLines = 4000;
constexpr size_t Seen = 4096;  // open-addressing set of the (item, result) keys already logged

using ReqFn = uint64_t (*)(void* item, void* player, uint64_t r8, uint64_t r9) noexcept;
ReqFn g_original = nullptr;
std::atomic<uint32_t> g_lines {0};
std::atomic<bool> g_probing {false};  // set around the probe's call, so its forced quality 8 leaves no "itemreq:" line
std::atomic<uint64_t> g_seen[Seen];
uint8_t* g_core = nullptr;

// True the first time `key` is offered. The earlier one-cell-per-item table forgot a key whenever two results of the same item
// (the client asks with and without a player) alternated in one cell, and logged both again: about 400 repeats per item in run pr45.
// Here every key keeps its own cell (linear probing); a full table stops the trace, not the game.
auto FirstTime(uint64_t key) noexcept -> bool {
	if (key == 0) {
		key = 1;  // 0 is an empty cell; item pointers are 16-aligned and the key is (item << 8) | value, so only item 0 / value 0 gets here
	}
	size_t at = static_cast<size_t>(((key >> 4) * 0x9e3779b97f4a7c15ull) >> 40) % Seen;
	for (size_t tries = 0; tries < Seen; ++tries, at = (at + 1) % Seen) {
		uint64_t cell = g_seen[at].load();
		if (cell == key) {
			return false;
		}
		if (cell == 0) {
			if (g_seen[at].compare_exchange_strong(cell, key)) {
				return true;
			}
			if (cell == key) {
				return false;
			}
		}
	}
	return false;
}

// A readable dword at p, or the fallback; the item pointer comes from the game, but the read is cheap to guard.
auto ReadU32(const void* p, uint32_t fallback) noexcept -> uint32_t {
	uint32_t v = fallback;
	SIZE_T got = 0;
	if (ReadProcessMemory(GetCurrentProcess(), p, &v, sizeof(v), &got) == 0 || got != sizeof(v)) {
		return fallback;
	}
	return v;
}

auto ReadU8(const void* p, uint8_t fallback) noexcept -> uint8_t {
	uint8_t v = fallback;
	SIZE_T got = 0;
	if (ReadProcessMemory(GetCurrentProcess(), p, &v, sizeof(v), &got) == 0 || got != sizeof(v)) {
		return fallback;
	}
	return v;
}

auto ReadPtr(const void* p) noexcept -> const uint8_t* {
	const uint8_t* v = nullptr;
	SIZE_T got = 0;
	if (ReadProcessMemory(GetCurrentProcess(), p, &v, sizeof(v), &got) == 0 || got != sizeof(v)) {
		return nullptr;
	}
	return v;
}

uint64_t Hooked(void* item, void* player, uint64_t r8, uint64_t r9) noexcept {
	const uint64_t result = g_original(item, player, r8, r9);
	const uint32_t value = static_cast<uint32_t>(result);
	if (item != nullptr && ReadU32(item, 0) == 4 && g_lines.load() < MaxLines && !g_probing.load()) {  // the probe's own calls (quality forced to 8) log as itemreq-probe lines
		if (FirstTime((reinterpret_cast<uint64_t>(item) << 8) | value)) {
			const uint8_t* data = ReadPtr(static_cast<const uint8_t*>(item) + 0x10);
			const uint32_t quality = data != nullptr ? ReadU32(data, 0xff) : 0xff;
			++g_lines;
			plog::Info("itemreq: item %p class %u quality %u level requirement %d", item, ReadU32(static_cast<const uint8_t*>(item) + 4, 0),
			           quality, static_cast<int>(value));
		}
	}
	return result;
}

// ---- the probe ------------------------------------------------------------------------------------------------------------------

using InventoryFn = void* (*)(void* unit, const char* file, uint64_t line) noexcept;  // exe 0x34a360
using FirstItemFn = void* (*)(void* inventory) noexcept;                               // exe 0x388c10
using NextItemFn = void* (*)(void* item) noexcept;                                     // exe 0x38aba0
using SlotFn = uint32_t (*)() noexcept;                                                // exe 0x8b2d0
using PlayerFn = void* (*)(uint32_t slot) noexcept;                                    // exe 0x9a480
using TablesFn = uint8_t* (*)(uint64_t gameVersion, uint64_t unused) noexcept;         // the call at D2RCore 0x3d41ac, through the slot below

constexpr uint64_t TablesSlotRva = 0x701e70;  // 0x3d41b2 + 0x32dcbe: the slot that call reads
constexpr size_t MaxProbeItems = 256;
constexpr size_t AffixStride = 0x8c;

// Test only: `itemreq-probe` (no arguments).
auto ProbeCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	(void)command;
	auto* image = static_cast<uint8_t*>(userData);
	if (image == nullptr || g_core == nullptr) {
		return D2RL::ConsoleCommandResult::Failed;
	}
	void* player = reinterpret_cast<PlayerFn>(image + 0x9a480)(reinterpret_cast<SlotFn>(image + 0x8b2d0)());
	if (player == nullptr) {
		plog::Info("itemreq-probe: no local player");
		return D2RL::ConsoleCommandResult::Failed;
	}
	void* inventory = reinterpret_cast<InventoryFn>(image + 0x34a360)(player, "itemreq-probe", 0);
	if (inventory == nullptr) {
		plog::Info("itemreq-probe: the player has no inventory");
		return D2RL::ConsoleCommandResult::Failed;
	}
	const auto first = reinterpret_cast<FirstItemFn>(image + 0x388c10);
	const auto next = reinterpret_cast<NextItemFn>(image + 0x38aba0);
	const auto req = reinterpret_cast<ReqFn>(g_core + EntryRva);
	const auto tablesOf = reinterpret_cast<TablesFn>(ReadPtr(g_core + TablesSlotRva));
	if (tablesOf == nullptr) {
		plog::Info("itemreq-probe: the data tables slot is empty");
		return D2RL::ConsoleCommandResult::Failed;
	}
	const uint32_t wearerClass = ReadU32(static_cast<const uint8_t*>(player) + 4, 0xffffffff);
	static void* items[MaxProbeItems];
	size_t count = 0;
	for (void* it = first(inventory); it != nullptr && count < MaxProbeItems; it = next(it)) {
		items[count++] = it;
	}
	int probed = 0;
	for (size_t k = 0; k < count; ++k) {
		auto* item = static_cast<uint8_t*>(items[k]);
		if (ReadU32(item, 0) != 4) {
			continue;
		}
		auto* data = const_cast<uint8_t*>(ReadPtr(item + 0x10));
		if (data == nullptr) {
			continue;
		}
		const uint8_t* tables = tablesOf(ReadU8(item + 0x1bd, 0), 0);
		const uint8_t* tableBase = tables != nullptr ? ReadPtr(tables + 0x15e8) : nullptr;
		const uint32_t tableCount = tables != nullptr ? ReadU32(tables + 0x15f0, 0) : 0;
		uint32_t ids[6] = {};
		for (int s = 0; s < 6; ++s) {
			ids[s] = ReadU32(data - 0x18 + 4 * s, 0);
		}
		int n = 0, top = 0;
		for (const uint32_t id : ids) {
			if (id == 0 || id > tableCount || tableBase == nullptr) {
				continue;
			}
			const uint8_t* rec = tableBase + static_cast<size_t>(id - 1) * AffixStride;
			const uint8_t cls = ReadU8(rec + 0x67, 0xff);
			const int level = (cls != 0xff && cls == wearerClass) ? ReadU8(rec + 0x68, 0) : ReadU8(rec + 0x65, 0);
			top = level > top ? level : top;
			++n;
		}
		const uint32_t quality = ReadU32(data, 0xff);
		DWORD old = 0, ignored = 0;
		if (!VirtualProtect(data, 4, PAGE_READWRITE, &old)) {
			continue;
		}
		g_probing = true;  // before the quality write, so the whole window is covered
		const uint32_t crafted = 8;
		std::memcpy(data, &crafted, sizeof(crafted));
		const int v = static_cast<int>(static_cast<uint32_t>(req(item, player, 0, 0)));
		std::memcpy(data, &quality, sizeof(quality));
		VirtualProtect(data, 4, old, &ignored);
		g_probing = false;
		plog::Info("itemreq-probe: item %p quality %u affixes %u %u %u %u %u %u n %d top %d crafted %d", static_cast<void*>(item), quality,
		           ids[0], ids[1], ids[2], ids[3], ids[4], ids[5], n, top, v);
		++probed;
	}
	plog::Info("itemreq-probe: wearer class %u, %zu inventory items, %d probed", wearerClass, count, probed);
	return D2RL::ConsoleCommandResult::Handled;
}

}  // namespace

void InstallItemReqLog(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	if (!off_switch::Off("itemreqtrace")) {
		std::snprintf(report, size, "idle: the word itemreqtrace in the off-file turns the trace of item level requirements on");
		return;
	}
	HMODULE module = GetModuleHandleW(L"D2RCore.dll");
	if (module == nullptr) {
		std::snprintf(report, size, "failed: D2RCore.dll is not loaded");
		return;
	}
	auto* core = reinterpret_cast<uint8_t*>(module);
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(core);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) {
		std::snprintf(report, size, "failed: D2RCore.dll has no PE header");
		return;
	}
	const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(core + static_cast<uint32_t>(dos->e_lfanew));
	if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != CoreStamp ||
	    std::memcmp(core + EntryRva, Entry, Stolen) != 0) {
		std::snprintf(report, size, "failed: D2RCore.dll is not the build this was made for, left unhooked");
		return;
	}
	HMODULE self = nullptr;  // D2RCore jumps into 09-rules from now on: keep it mapped
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&Hooked), &self)) {
		std::snprintf(report, size, "failed: could not pin 09-rules (%lu)", GetLastError());
		return;
	}
	auto* trampoline = static_cast<uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (trampoline == nullptr) {
		std::snprintf(report, size, "failed: no memory for the trampoline");
		return;
	}
	// jmp [rip+0] / the 8-byte target
	const auto jump = [](uint8_t* at, const void* target) {
		const uint8_t op[6] = {0xff, 0x25, 0, 0, 0, 0};
		std::memcpy(at, op, sizeof(op));
		std::memcpy(at + 6, &target, sizeof(target));
	};
	std::memcpy(trampoline, core + EntryRva, Stolen);
	jump(trampoline + Stolen, core + EntryRva + Stolen);
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(trampoline, 64, PAGE_EXECUTE_READ, &ignored) ||
	    !VirtualProtect(core + EntryRva, Stolen, PAGE_EXECUTE_READWRITE, &old)) {
		VirtualFree(trampoline, 0, MEM_RELEASE);
		std::snprintf(report, size, "failed: VirtualProtect failed (%lu)", GetLastError());
		return;
	}
	g_original = reinterpret_cast<ReqFn>(trampoline);
	g_core = core;
	jump(core + EntryRva, reinterpret_cast<const void*>(&Hooked));
	std::memset(core + EntryRva + 14, 0x90, Stolen - 14);
	VirtualProtect(core + EntryRva, Stolen, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), core + EntryRva, Stolen);
	const bool probe = context->exeBase != 0 &&
	                   context->RegisterConsoleCommand("itemreq-probe", ProbeCommand, "Test only: itemreq-probe (itemreqtrace).",
	                                                   reinterpret_cast<void*>(context->exeBase));
	std::snprintf(report, size, "on: tracing item level requirements (D2RCore 0x%llx)%s", static_cast<unsigned long long>(EntryRva),
	              probe ? ", itemreq-probe registered" : ", itemreq-probe FAILED to register");
}
