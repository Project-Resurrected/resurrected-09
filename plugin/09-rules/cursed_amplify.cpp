// cursed: the Cursed unique mod (id 7) curses on a hit as in 1.09d, 50% of the time, with Amplify Damage at level clvl/4 (#179).
// Parent #40, research docs/research/umod-trigger-40.md (PR #171), "Not part of the trigger question".
//
// 1.09d 0x6fc62270 (slot 3 of mod 7): `rand(100) >= 0x32` (50%), then Amplify Damage (skill 0x42) at level `clvl >> 2`, 1 when
// that is 0 (clvl is stat 0xc of the monster). D2R 3.3 sends slot 3 of mod 7 through the exe thunk 0x143e2b682 and the pointer
// 0x143e2ad28 to D2RCore 0x8208a0. There:
//   - the chance: `rand(100) < v`, where v is read from a per-difficulty game table (the getter in the D2RCore pointer slot 0x701e70,
//     exe 0x300a90, takes the game's difficulty byte at game+0x106; its row table sits at +0x1448 with a 32-byte stride, the value
//     at +0x1c) at row 0x22, or row 0x23 when the monster has flag 0x800 and the byte at D2RCore 0x6fd919 is 1 (0x8208d4..0x82090b);
//     monsters whose flags (monster data +0x1a) include 0x410 are skipped first;
//   - the level: clvl / 5 + 1 (a multiply by 0x6666666666666667 and shifts at 0x820985..0x8209a0), 1 at the least.
// The level is code, so a table cell cannot give 1.09d's level: a data route would fix the chance only and still need this patch.
// Both are patched in the code, in one part.
//
// Patch (two sites in the one function; everything else, the stat call, the duration call, the clamp to 1..40, the apply call,
// stays D2R's):
//   0x82096a  cmp eax,r14d / jge skip      ->  cmp eax,0x32 / jb skip      (curse when the roll is 50 or more, as 1.09d `cmp eax,0x32 / jb`)
//   0x820985..0x8209ab (38 bytes: the divide by 5, the +1 and the minimum of 1, ending before `movzx ecx,byte [rdi+0x106]`) ->
//             mov ebx,eax / sar ebx,2 / jne +5 / mov ebx,1 / 26 x nop     (ebx = clvl >> 2, 1 when 0, as 1.09d)
// The table value the chance came from is no longer used: the load into r14d stays and is harmless. The skip for flags 0x410 and
// the roll's place in the seed stream stay D2R's (one roll per hit, as 1.09d, from the monster's seed at unit+0x28).
//
// Fail closed: the stamp of D2RCore.dll (0x6ab37824) and all 403 bytes of the function 0x8208a0..0x820a33 are checked before any
// byte is written. A page written once, restored afterwards.
//
// Test words in 09-rules-off.txt (the game check turns them on; they need `umodtrace` of the umodtimer part for `umod-force`):
//   cursedtrace    logs each Cursed hit handler call, its roll and the Amplify Damage level handed to the apply function:
//                    cursedtrace: cast unit=<p> clvl=<n> roll=<0..99> curse=<0|1> level=<n> duration=<n>
//                    cursedtrace: skip unit=<p> clvl=<n>            (no roll was taken: the monster's flags skip it)
//                  by wrapping the table entry (exe 0x2396210 + 7*0x30 + 0x18) and the D2RCore pointer slot 0x708148 of the apply
//                  function (exe 0x4346f0), and adds the console command `curse-sample <n>`: the next unique `umod-force` gives mods
//                  to has the handler rolled n times at once (deterministic samples; real hits are logged the same way).
//   cursedbaseline with cursedtrace: the patch is not written, D2R as shipped is traced.
#include <D2RLPlugin/api.h>

#include "log.h"
#include "off_switch.h"
#include "trace_hooks.h"

#define NOMINMAX
#include <windows.h>
#include <intrin.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace cursed {

// D2RCore.dll, D2RLoader's own DLL (its PE TimeDateStamp follows the loader release: 1.3.1 is 0x6ab37824)
constexpr uint32_t CoreStamp = 0x6ab37824;
constexpr uint64_t FunctionRva = 0x8208a0;
constexpr size_t FunctionSize = 0x820a33 - 0x8208a0;
constexpr uint64_t CompareRva = 0x82096a;  // cmp eax,r14d / jge skip (3 + 6 bytes)
constexpr size_t CompareSize = 9;
constexpr uint64_t LevelRva = 0x820985;  // the level formula, 38 bytes
constexpr size_t LevelSize = 0x8209ab - 0x820985;

extern const uint8_t Expected[FunctionSize];
extern const uint8_t CompareOld[CompareSize];
extern const uint8_t CompareNew[CompareSize];
extern const uint8_t LevelNew[LevelSize];

// D2RCore 1.3.1 0x8208a0..0x820a33, as read from the file (the slot calls are rip-relative into the stamp's own data).
const uint8_t Expected[FunctionSize] = {
	0x55, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x40, 0x48, 0x8d, 0x6c, 0x24, 0x40, 0x48, 0xc7, 0x45, 0xf8, 0xfe,
	0xff, 0xff, 0xff, 0x48, 0x85, 0xc9, 0x0f, 0x84, 0x68, 0x01, 0x00, 0x00, 0x48, 0x89, 0xd6, 0x48, 0x85, 0xd2, 0x0f, 0x84,
	0x5c, 0x01, 0x00, 0x00, 0x48, 0x89, 0xcf, 0xbb, 0x22, 0x00, 0x00, 0x00, 0x83, 0x3e, 0x01, 0x75, 0x36, 0x48, 0x8b, 0x46,
	0x10, 0x48, 0x85, 0xc0, 0x74, 0x2d, 0x0f, 0xb7, 0x40, 0x1a, 0xa9, 0x10, 0x04, 0x00, 0x00, 0x0f, 0x85, 0x37, 0x01, 0x00,
	0x00, 0x0f, 0xb6, 0x0d, 0x21, 0xd0, 0xed, 0xff, 0x80, 0xf9, 0x01, 0x0f, 0x95, 0xc1, 0xa9, 0x00, 0x08, 0x00, 0x00, 0x0f,
	0x94, 0xc0, 0x08, 0xc8, 0x0f, 0xb6, 0xd8, 0x48, 0x83, 0xf3, 0x23, 0x0f, 0xb6, 0x8f, 0x06, 0x01, 0x00, 0x00, 0x8d, 0x41,
	0xfc, 0x45, 0x31, 0xf6, 0x3c, 0xfd, 0x72, 0x24, 0xff, 0x15, 0x4a, 0x15, 0xee, 0xff, 0x90, 0x48, 0x85, 0xc0, 0x74, 0x18,
	0x48, 0x39, 0x98, 0x50, 0x14, 0x00, 0x00, 0x76, 0x0f, 0x48, 0x8b, 0x80, 0x48, 0x14, 0x00, 0x00, 0xc1, 0xe3, 0x05, 0x44,
	0x8b, 0x74, 0x18, 0x1c, 0x8b, 0x46, 0x28, 0x8b, 0x4e, 0x2c, 0x48, 0x69, 0xc0, 0xc5, 0x90, 0xc6, 0x6a, 0x48, 0x01, 0xc8,
	0x48, 0x89, 0x46, 0x28, 0x89, 0xc1, 0x48, 0x69, 0xc9, 0x1f, 0x85, 0xeb, 0x51, 0x48, 0xc1, 0xe9, 0x25, 0x6b, 0xc9, 0x64,
	0x29, 0xc8, 0x44, 0x39, 0xf0, 0x0f, 0x8d, 0xb5, 0x00, 0x00, 0x00, 0x48, 0x89, 0xf1, 0xba, 0x0c, 0x00, 0x00, 0x00, 0x45,
	0x31, 0xc0, 0xff, 0x15, 0xfc, 0xe5, 0xed, 0xff, 0x90, 0x48, 0xb9, 0x67, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x48,
	0xf7, 0xe9, 0x48, 0x89, 0xd0, 0x48, 0xd1, 0xe8, 0x48, 0xc1, 0xea, 0x3f, 0x01, 0xd0, 0xff, 0xc0, 0x83, 0xf8, 0x02, 0xbb,
	0x01, 0x00, 0x00, 0x00, 0x0f, 0x4d, 0xd8, 0x0f, 0xb6, 0x8f, 0x06, 0x01, 0x00, 0x00, 0xba, 0x42, 0x00, 0x00, 0x00, 0xff,
	0x15, 0xdb, 0xe6, 0xee, 0xff, 0x90, 0x48, 0x85, 0xc0, 0x74, 0x65, 0x4c, 0x8b, 0x15, 0x36, 0xe8, 0xee, 0xff, 0x44, 0x8b,
	0x80, 0x84, 0x00, 0x00, 0x00, 0x0f, 0xb6, 0x8f, 0x06, 0x01, 0x00, 0x00, 0x89, 0x5c, 0x24, 0x20, 0x48, 0x89, 0xf2, 0x41,
	0xb9, 0x42, 0x00, 0x00, 0x00, 0x41, 0xff, 0xd2, 0x90, 0x83, 0xf8, 0x02, 0xb9, 0x01, 0x00, 0x00, 0x00, 0x0f, 0x4d, 0xc8,
	0x83, 0xf9, 0x28, 0xb8, 0x28, 0x00, 0x00, 0x00, 0x0f, 0x4c, 0xc1, 0x48, 0x8b, 0x0d, 0x5a, 0x77, 0xee, 0xff, 0x4c, 0x8b,
	0x15, 0x3b, 0x77, 0xee, 0xff, 0x48, 0x89, 0x4c, 0x24, 0x28, 0x89, 0x44, 0x24, 0x20, 0x48, 0x89, 0xf9, 0xba, 0x03, 0x00,
	0x00, 0x00, 0x49, 0x89, 0xf0, 0x41, 0x89, 0xd9, 0x41, 0xff, 0xd2, 0x90, 0x48, 0x83, 0xc4, 0x40, 0x5b, 0x5f, 0x5e, 0x41,
	0x5e, 0x5d, 0xc3,
};
const uint8_t CompareOld[CompareSize] = {0x44, 0x39, 0xf0, 0x0f, 0x8d, 0xb5, 0x00, 0x00, 0x00};  // cmp eax,r14d / jge +0xb5
const uint8_t CompareNew[CompareSize] = {0x83, 0xf8, 0x32, 0x0f, 0x82, 0xb5, 0x00, 0x00, 0x00};  // cmp eax,0x32 / jb +0xb5
const uint8_t LevelNew[LevelSize] = {
	0x89, 0xc3,                    // mov ebx, eax        (eax = the monster's level, from the stat call just before)
	0xc1, 0xfb, 0x02,              // sar ebx, 2
	0x75, 0x05,                    // jne +5
	0xbb, 0x01, 0x00, 0x00, 0x00,  // mov ebx, 1
	0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,  // 26 nops
	0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};

// True when `core` (the loaded D2RCore.dll image) holds the function exactly as expected.
auto Matches(const uint8_t* core) noexcept -> bool {
	return std::memcmp(core + FunctionRva, Expected, FunctionSize) == 0;
}

// Writes the two sites; the caller made the pages writable and has run Matches.
void Apply(uint8_t* core) noexcept {
	std::memcpy(core + CompareRva, CompareNew, CompareSize);
	std::memcpy(core + LevelRva, LevelNew, LevelSize);
}

// The roll the handler takes: the monster's seed (unit+0x28, a qword) is advanced to low dword * 0x6ac690c5 + high dword and the
// low dword of the new seed is taken modulo 100 (0x820944..0x820968). `after` is the seed after the roll.
auto RollOf(uint64_t after) noexcept -> uint32_t {
	return static_cast<uint32_t>(after) % 100u;
}

}  // namespace cursed

namespace {

using namespace cursed;

constexpr uint64_t TableRva = 0x2396210;  // the exe's handler table: 6 qwords per mod id
constexpr uint64_t Slot3Rva = TableRva + 7 * 0x30 + 0x18;
constexpr uint64_t ApplySlotRva = 0x708148;  // D2RCore pointer slot of the apply function, value = exe + ApplyRva
constexpr uint64_t ApplyRva = 0x4346f0;
constexpr uint64_t StatThunkRva = 0x2f5020;  // jmp [rip+x]: the unit stat getter the handler calls (unit, stat, layer)

using SlotFn = void (*)(void* game, void* unit, uint64_t mod, uint64_t unique) noexcept;
using ApplyFn = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t) noexcept;
using StatFn = int32_t (*)(void* unit, int32_t stat, int32_t layer) noexcept;
SlotFn g_originalSlot = nullptr;
ApplyFn g_originalApply = nullptr;
StatFn g_stat = nullptr;
uint8_t* g_core = nullptr;
volatile LONG g_sampleCount = 0;
volatile LONG g_lines = 0;
constexpr LONG MaxLines = 20000;

thread_local int32_t t_level = -1;  // the level the apply function was last given by the handler on this thread
thread_local int32_t t_duration = -1;

auto SeedOf(void* unit) noexcept -> uint64_t {
	uint64_t seed = 0;
	std::memcpy(&seed, static_cast<const uint8_t*>(unit) + 0x28, sizeof(seed));
	return seed;
}

// The apply function (game, mode 3, unit, level, duration, extra): noted when D2RCore's handler is the caller, passed on.
auto TraceApply(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) noexcept -> uint64_t {
	const auto from = reinterpret_cast<uintptr_t>(_ReturnAddress());
	const auto core = reinterpret_cast<uintptr_t>(g_core);
	if (g_core != nullptr && from >= core + FunctionRva && from < core + FunctionRva + FunctionSize) {
		t_level = static_cast<int32_t>(a4);
		t_duration = static_cast<int32_t>(a5);
	}
	return g_originalApply(a1, a2, a3, a4, a5, a6);
}

void TraceSlot3(void* game, void* unit, uint64_t mod, uint64_t unique) noexcept {
	const uint64_t before = unit != nullptr ? SeedOf(unit) : 0;
	t_level = -1;
	t_duration = -1;
	g_originalSlot(game, unit, mod, unique);
	if (unit == nullptr || InterlockedIncrement(&g_lines) > MaxLines) {
		return;
	}
	const int32_t clvl = g_stat != nullptr ? g_stat(unit, 0xc, 0) : -1;
	const uint64_t after = SeedOf(unit);
	if (after == before) {
		plog::Info("cursedtrace: skip unit=%p clvl=%d", unit, clvl);
		return;
	}
	plog::Info("cursedtrace: cast unit=%p clvl=%d roll=%u curse=%d level=%d duration=%d", unit, clvl, RollOf(after), t_level >= 0 ? 1 : 0, t_level,
	           t_duration);
}

// umodtrace's creator hook calls this on the game thread once the forced mods are on the new unique.
void AfterCreate(void* game, void* unit) noexcept {
	const LONG n = InterlockedExchange(&g_sampleCount, 0);
	if (n <= 0 || g_originalSlot == nullptr) {
		return;
	}
	for (LONG i = 0; i < n; ++i) {
		TraceSlot3(game, unit, 7, 1);
	}
	plog::Info("cursedtrace: sampled %ld", static_cast<long>(n));
}

auto SampleCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	(void)userData;
	if (command == nullptr || command->args == nullptr) {
		return D2RL::ConsoleCommandResult::InvalidArguments;
	}
	const long n = std::strtol(command->args, nullptr, 10);
	const bool ok = n > 0 && n <= 5000;
	InterlockedExchange(&g_sampleCount, ok ? static_cast<LONG>(n) : 0);
	plog::Info("cursedtrace: curse-sample %s (%ld roll(s) on the next forced unique)", ok ? "armed" : "disarmed", n);
	return D2RL::ConsoleCommandResult::Handled;
}

void InstallTrace(const D2RL::PluginContext* context, uint8_t* core) noexcept {
	const auto* image = reinterpret_cast<const uint8_t*>(context->exeBase);
	g_core = core;
	// the stat getter: an exe jump thunk (ff 25)
	if (image[StatThunkRva] == 0xff && image[StatThunkRva + 1] == 0x25) {
		g_stat = reinterpret_cast<StatFn>(const_cast<uint8_t*>(image) + StatThunkRva);
	}
	bool slotWrapped = false;
	uint64_t original = 0;
	std::memcpy(&original, image + Slot3Rva, sizeof(original));
	if (original != 0) {
		g_originalSlot = reinterpret_cast<SlotFn>(original);
		slotWrapped = context->PatchWriteU64(Slot3Rva, &original, sizeof(original), reinterpret_cast<uint64_t>(&TraceSlot3));
		if (!slotWrapped) {
			g_originalSlot = nullptr;
		}
	}
	bool applyWrapped = false;
	uint64_t have = 0;
	std::memcpy(&have, core + ApplySlotRva, sizeof(have));
	if (have == context->exeBase + ApplyRva) {
		DWORD old = 0, ignored = 0;
		if (VirtualProtect(core + ApplySlotRva, sizeof(have), PAGE_READWRITE, &old)) {
			g_originalApply = reinterpret_cast<ApplyFn>(have);
			const uint64_t wrapper = reinterpret_cast<uint64_t>(&TraceApply);
			std::memcpy(core + ApplySlotRva, &wrapper, sizeof(wrapper));
			VirtualProtect(core + ApplySlotRva, sizeof(have), old, &ignored);
			applyWrapped = true;
		}
	}
	g_afterUniqueCreated = &AfterCreate;
	const bool registered = context->RegisterConsoleCommand(
		"curse-sample", SampleCommand, "Test only: curse-sample <n> rolls the Cursed hit handler n times on the next unique umod-force makes (cursedtrace).");
	plog::Info("cursedtrace: slot 3 of mod 7 %s, apply slot %s, stat getter %s, curse-sample %s", slotWrapped ? "wrapped" : "FAILED",
	           applyWrapped ? "wrapped" : "FAILED", g_stat != nullptr ? "found" : "FAILED", registered ? "registered" : "FAILED");
}

}  // namespace

void InstallCursed(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	HMODULE module = GetModuleHandleW(L"D2RCore.dll");
	if (module == nullptr) {
		std::snprintf(report, size, "failed: D2RCore.dll is not loaded, left unpatched");
		return;
	}
	auto* core = reinterpret_cast<uint8_t*>(module);
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(core);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) {
		std::snprintf(report, size, "failed: D2RCore.dll has no PE header, left unpatched");
		return;
	}
	const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(core + static_cast<uint32_t>(dos->e_lfanew));
	if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != CoreStamp) {
		std::snprintf(report, size, "failed: D2RCore.dll is not the build this was made for (stamp 0x%08x), left unpatched",
		              nt->Signature == IMAGE_NT_SIGNATURE ? static_cast<unsigned>(nt->FileHeader.TimeDateStamp) : 0u);
		return;
	}
	if (!Matches(core)) {
		std::snprintf(report, size, "failed: bytes differ in D2RCore.dll at +0x%llx, left unpatched", static_cast<unsigned long long>(FunctionRva));
		return;
	}
	const bool trace = off_switch::Off("cursedtrace");
	if (trace) {
		InstallTrace(context, core);
	}
	if (off_switch::Off("cursedbaseline")) {  // test only: D2R as shipped, traced
		std::snprintf(report, size, "off: cursedbaseline, the patch is not written%s", trace ? ", tracing" : "");
		return;
	}
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(core + FunctionRva, FunctionSize, PAGE_EXECUTE_READWRITE, &old)) {
		std::snprintf(report, size, "failed: VirtualProtect failed (%lu), left unpatched", GetLastError());
		return;
	}
	Apply(core);
	VirtualProtect(core + FunctionRva, FunctionSize, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), core + FunctionRva, FunctionSize);
	std::snprintf(report, size, "on: Cursed curses at 50%% with Amplify Damage at level clvl/4, as 1.09d (D2RCore 0x%llx and 0x%llx; was a table chance and clvl/5+1)%s",
	              static_cast<unsigned long long>(CompareRva), static_cast<unsigned long long>(LevelRva), trace ? ", tracing" : "");
}
