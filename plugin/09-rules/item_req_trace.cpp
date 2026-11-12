// itemreqlog: a trace of the item level requirement function, for the game check of the crafted cap (#45). It changes nothing.
//
// D2RCore 0x3d4170 (item unit in rcx, player in rdx, returns the requirement in eax) is what the exe stub 0x376de0 reaches. It
// returns 0 for anything that is not an item (rcx's type is not 4). The hook logs each distinct (item, result) pair once:
//   itemreq: item <ptr> class <txt record> quality <q> level requirement <n>
// The quality is the first dword of the item data (item+0x10), 8 for a crafted item; <n> is the value the game would use.
//
// Opt-in: the word "itemreqtrace" in 09-rules-off.txt (not an off-switch: it turns the trace on; the part is `itemreqlog`).
// Independent of the `itemreq` part, so the same trace runs with the cap on (patched) and off (D2R as shipped, the baseline).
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
constexpr size_t Seen = 1024;

using ReqFn = uint64_t (*)(void* item, void* player, uint64_t r8, uint64_t r9) noexcept;
ReqFn g_original = nullptr;
std::atomic<uint32_t> g_lines {0};
std::atomic<uint64_t> g_seen[Seen];

// A readable dword at p, or the fallback; the item pointer comes from the game, but the read is cheap to guard.
auto ReadU32(const void* p, uint32_t fallback) noexcept -> uint32_t {
	uint32_t v = fallback;
	SIZE_T got = 0;
	if (ReadProcessMemory(GetCurrentProcess(), p, &v, sizeof(v), &got) == 0 || got != sizeof(v)) {
		return fallback;
	}
	return v;
}

uint64_t Hooked(void* item, void* player, uint64_t r8, uint64_t r9) noexcept {
	const uint64_t result = g_original(item, player, r8, r9);
	const uint32_t value = static_cast<uint32_t>(result);
	if (item != nullptr && ReadU32(item, 0) == 4 && g_lines.load() < MaxLines) {
		const uint64_t key = ((reinterpret_cast<uint64_t>(item) << 8) ^ value) | 1;
		const uint64_t mixed = (reinterpret_cast<uint64_t>(item) >> 4) * 0x9e3779b97f4a7c15ull;  // the pointers differ in their middle bits
		std::atomic<uint64_t>& slot = g_seen[(mixed >> 40) % Seen];
		if (slot.exchange(key) != key) {
			const uint8_t* data = nullptr;
			std::memcpy(&data, static_cast<const uint8_t*>(item) + 0x10, sizeof(data));
			const uint32_t quality = data != nullptr ? ReadU32(data, 0xff) : 0xff;
			++g_lines;
			plog::Info("itemreq: item %p class %u quality %u level requirement %d", item, ReadU32(static_cast<const uint8_t*>(item) + 4, 0),
			           quality, static_cast<int>(value));
		}
	}
	return result;
}

}  // namespace

void InstallItemReqLog(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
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
	jump(core + EntryRva, reinterpret_cast<const void*>(&Hooked));
	std::memset(core + EntryRva + 14, 0x90, Stolen - 14);
	VirtualProtect(core + EntryRva, Stolen, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), core + EntryRva, Stolen);
	std::snprintf(report, size, "on: tracing item level requirements (D2RCore 0x%llx)", static_cast<unsigned long long>(EntryRva));
}
