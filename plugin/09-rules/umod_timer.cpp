// umodtimer: unique monster mods trigger each other's timer effects, as in 1.09d (#40). Design and every address:
// docs/research/umod-trigger-40.md (PR #171).
//
// 1.09d's type-7 "unique mod timer" event runs slot 2 of every mod the monster has, so Lightning Enchanted's hit-recovery
// timer also sets off Fire Enchanted's explosion, and two death mods each run both effects. D2R 3.3 passes the starting
// mod's id with the timer and the dispatcher 0x49d240 runs only that mod's slot 2 (the explicit branch at 0x49d2a2).
//
// The dispatcher sends event 2 (the timer) down that branch with `cmp edi,2 / jnz 0x49d3a4` at 0x49d299. The 6-byte jnz
// at 0x49d29c becomes `jmp cave / nop`; the 89-byte cave keeps the flags of the compare and then:
//   - event other than 2: jumps to 0x49d3a4, the existing loop over the 9 mod bytes, unchanged;
//   - the timer's own mod id is 40 or more: jumps to 0x49d2a2, the explicit branch, unchanged. Mods 41 (re-arms its own
//     timer every 75 frames), 42 and 43 keep their own timers and never run on someone else's;
//   - below 40: its own loop over the mod bytes calling slot 2 of every mod below 40 (the table at 0x2396210, 6 qwords
//     per id, slot 2 at +0x10), with the arguments of the original loop (game, unit, mod id, unique flag).
// Mod id 0 (a type-7 timer scheduled with no mod, which 1.09d's timer never carries): below 40, so it takes the cave and runs
// every mod below 40, as 1.09d's dispatcher does; D2R as shipped sent it to the explicit branch's range check, where it did
// nothing. No scheduler of such a timer is known (research doc, "What stays not settled", item 6).
// Mods 20 (scarab), 21 (killself) and 32 to 34 therefore chain like 1.09d, as the 1.09d dispatcher 0x6fc63c60 does.
//
// Install order: allocate the cave within 2 GB of the exe (rel32 both ways), write it, make it executable, register its
// unwind data (chained to the dispatcher's, so a stack walk from a slot-2 handler goes through), and only then write the
// jump. If the jump is refused the cave is freed. Fail closed: all six code sites and the table are byte-checked first.
//
// Test words in 09-rules-off.txt (the game check turns them on):
//   umodtrace    logs every timer event the dispatcher gets (its mod id) and every slot-2 call of mods 9, 10, 17, 18, 20, 21,
//                31 to 34 (by wrapping their table entries), and adds the console command `umod-force <id>[,<id>...]`: the
//                next monster that gets a mod (a unique from `cheat monster player unique:<row>`) also gets those mods, so a
//                known pair like Fire + Lightning does not wait on the random roll. `umod-force 0` disarms it.
//   umodbaseline with umodtrace: the cave is not installed, D2R 3.3 as shipped is traced, to compare.
#include <D2RLPlugin/api.h>

#include "log.h"
#include "off_switch.h"
#include "trace_hooks.h"

#define NOMINMAX
#include <windows.h>

#include <array>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>

namespace umod_timer {

constexpr uint64_t JumpRva = 0x49d29c;  // the jnz that becomes the jump to the cave
constexpr uint64_t TableRva = 0x2396210;  // handler table: 6 qwords per mod id
constexpr uint64_t TableStride = 0x30;
constexpr uint64_t Slot2Offset = 0x10;
constexpr uint32_t FirstSelfScheduledMod = 40;  // the one named constant of the filter (bytes 0x0e and 0x28 of the cave)
constexpr size_t CaveSize = 89;

struct Site {
	uint64_t rva;
	const uint8_t* bytes;
	size_t size;
	const char* what;
};

extern const uint8_t SaveAndCompare[9];
extern const uint8_t CompareAndJump[9];
extern const uint8_t ExplicitBranch[7];
extern const uint8_t LoopEntry[8];
extern const uint8_t LoopBody[46];
extern const uint8_t CommonExit[5];
extern const Site Sites[6];
extern const uint8_t JumpBytes[6];

const uint8_t SaveAndCompare[9] = {0x48, 0x89, 0x5c, 0x24, 0x60, 0x83, 0xff, 0x02, 0x0f};  // mov [rsp+0x60],rbx / cmp edi,2
const uint8_t CompareAndJump[9] = {0x83, 0xff, 0x02, 0x0f, 0x85, 0x02, 0x01, 0x00, 0x00};  // cmp edi,2 / jnz 0x49d3a4
const uint8_t ExplicitBranch[7] = {0x8b, 0xbc, 0x24, 0x80, 0x00, 0x00, 0x00};  // mov edi,[rsp+0x80]: the timer's mod id
const uint8_t LoopEntry[8] = {0x33, 0xdb, 0x83, 0xff, 0x05, 0x74, 0x44, 0x4c};  // xor ebx,ebx / cmp edi,5 / je / ...
const uint8_t LoopBody[46] = {0x44, 0x0f, 0xb6, 0x04, 0x33, 0x4b, 0x8d, 0x0c, 0x40, 0x49, 0x8d, 0x04, 0x4e, 0x4c, 0x8b, 0x14,
                              0xc7, 0x4d, 0x85, 0xd2, 0x74, 0x0e, 0x48, 0x8b, 0x54, 0x24, 0x68, 0x45, 0x8b, 0xcf, 0x48, 0x8b,
                              0xcd, 0x41, 0xff, 0xd2, 0x48, 0xff, 0xc3, 0x48, 0x83, 0xfb, 0x09, 0x7c, 0xd3, 0xeb};
const uint8_t CommonExit[5] = {0x48, 0x8b, 0x5c, 0x24, 0x60};  // mov rbx,[rsp+0x60]
const Site Sites[6] = {
	{0x49d294, SaveAndCompare, sizeof(SaveAndCompare), "rbx saved, cmp edi,2"},
	{0x49d299, CompareAndJump, sizeof(CompareAndJump), "the compare and the jnz being replaced"},
	{0x49d2a2, ExplicitBranch, sizeof(ExplicitBranch), "the explicit branch"},
	{0x49d3a4, LoopEntry, sizeof(LoopEntry), "the loop branch entry"},
	{0x49d3c0, LoopBody, sizeof(LoopBody), "the original loop body"},
	{0x49d42a, CommonExit, sizeof(CommonExit), "the common exit"},
};
const uint8_t JumpBytes[6] = {0x0f, 0x85, 0x02, 0x01, 0x00, 0x00};  // the jnz at JumpRva

// Table words that pin the layout the cave indexes: slot 2 of mod 9 (fire) and of mod 41 (always_run_ai).
struct Word {
	uint32_t id;
	uint64_t target;
};
extern const Word Words[2];
const Word Words[2] = {{9, 0x49f650}, {41, 0x49d450}};

// Which check failed: the index into Sites, 6 + i for table word i; -1 when all hold. `image` is the loaded exe.
auto ImageMatches(const uint8_t* image, int* bad) noexcept -> bool {
	for (int i = 0; i < 6; ++i) {
		if (std::memcmp(image + Sites[i].rva, Sites[i].bytes, Sites[i].size) != 0) {
			*bad = i;
			return false;
		}
	}
	for (int i = 0; i < 2; ++i) {
		uint64_t have = 0;
		std::memcpy(&have, image + TableRva + Words[i].id * TableStride + Slot2Offset, sizeof(have));
		if (have != reinterpret_cast<uint64_t>(image) + Words[i].target) {
			*bad = 6 + i;
			return false;
		}
	}
	return true;
}

auto CheckName(int bad) noexcept -> const char* {
	return bad >= 0 && bad < 6 ? Sites[bad].what : "the slot 2 handler table";
}

auto CheckRva(int bad) noexcept -> uint64_t {
	return bad >= 0 && bad < 6 ? Sites[bad].rva : TableRva + Words[bad - 6].id * TableStride + Slot2Offset;
}

// A rel32 from the end of an instruction at `next` to `target`, false when it does not fit.
auto Rel32(uint64_t next, uint64_t target, int32_t* out) noexcept -> bool {
	const int64_t delta = static_cast<int64_t>(target) - static_cast<int64_t>(next);
	if (delta < INT32_MIN || delta > INT32_MAX) {
		return false;
	}
	*out = static_cast<int32_t>(delta);
	return true;
}

// The cave of the research doc, for a cave at address `cave` and the exe at `image`. False when a rel32 does not fit.
auto BuildCave(uint8_t (&out)[CaveSize], uint64_t cave, uint64_t image) noexcept -> bool {
	static const uint8_t Template[CaveSize] = {
		0x0f, 0x85, 0, 0, 0, 0,                                                 // +00 jne  loop branch (rel32)
		0x83, 0xbc, 0x24, 0x80, 0x00, 0x00, 0x00, FirstSelfScheduledMod,        // +06 cmp  dword [rsp+0x80], 40
		0x0f, 0x83, 0, 0, 0, 0,                                                 // +0e jae  explicit branch (rel32)
		0x31, 0xdb,                                                             // +14 xor  ebx, ebx
		0x48, 0xbf, 0x10, 0x62, 0x39, 0x42, 0x01, 0x00, 0x00, 0x00,             // +16 mov  rdi, table (imm64, filled in)
		0x44, 0x0f, 0xb6, 0x04, 0x33,                                           // +20 movzx r8d, byte [rbx+rsi]
		0x41, 0x83, 0xf8, FirstSelfScheduledMod,                                // +25 cmp  r8d, 40
		0x73, 0x1f,                                                             // +29 jae  +4a
		0x4b, 0x8d, 0x0c, 0x40,                                                 // +2b lea  rcx, [r8+r8*2]
		0x48, 0x01, 0xc9,                                                       // +2f add  rcx, rcx
		0x4c, 0x8b, 0x54, 0xcf, 0x10,                                           // +32 mov  r10, [rdi+rcx*8+0x10]
		0x4d, 0x85, 0xd2,                                                       // +37 test r10, r10
		0x74, 0x0e,                                                             // +3a je   +4a
		0x48, 0x8b, 0x54, 0x24, 0x68,                                           // +3c mov  rdx, [rsp+0x68]
		0x45, 0x89, 0xf9,                                                       // +41 mov  r9d, r15d
		0x48, 0x89, 0xe9,                                                       // +44 mov  rcx, rbp
		0x41, 0xff, 0xd2,                                                       // +47 call r10
		0x48, 0xff, 0xc3,                                                       // +4a inc  rbx
		0x48, 0x83, 0xfb, 0x09,                                                 // +4d cmp  rbx, 9
		0x0f, 0x8d, 0, 0, 0, 0,                                                 // +51 jge  common exit (rel32)
		0xeb, 0xc7,                                                             // +57 jmp  +20 (short, back to the loop)
	};
	std::memcpy(out, Template, CaveSize);
	int32_t rel = 0;
	if (!Rel32(cave + 0x06, image + Sites[3].rva, &rel)) {
		return false;
	}
	std::memcpy(out + 0x02, &rel, sizeof(rel));
	if (!Rel32(cave + 0x14, image + Sites[2].rva, &rel)) {
		return false;
	}
	std::memcpy(out + 0x10, &rel, sizeof(rel));
	if (!Rel32(cave + 0x57, image + Sites[5].rva, &rel)) {
		return false;
	}
	std::memcpy(out + 0x53, &rel, sizeof(rel));
	const uint64_t table = image + TableRva;
	std::memcpy(out + 0x18, &table, sizeof(table));
	return true;
}

// The 6 bytes written at JumpRva: jmp cave / nop. False when the cave is out of rel32 reach.
auto BuildJump(uint8_t (&out)[6], uint64_t cave, uint64_t image) noexcept -> bool {
	int32_t rel = 0;
	if (!Rel32(image + JumpRva + 5, cave, &rel)) {
		return false;
	}
	out[0] = 0xe9;
	std::memcpy(out + 1, &rel, sizeof(rel));
	out[5] = 0x90;
	return true;
}

// One page: the cave, then its unwind data (chained to the dispatcher's), then the one-entry function table.
constexpr size_t PageSize = 0x1000;
constexpr size_t UnwindAt = 0x60;  // UNWIND_INFO header (4 bytes), then the chained RUNTIME_FUNCTION (12 bytes)
constexpr size_t TableAt = 0x70;  // the cave's own RUNTIME_FUNCTION

// Allocates the page within rel32 reach of the whole image (both the jump to the cave and its jumps back): probes upward
// from the end of the image in 64 KB steps. Null when none is free or the image header is not a PE's.
auto AllocateNear(uintptr_t image) noexcept -> uint8_t* {
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) {
		return nullptr;
	}
	const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + static_cast<uint32_t>(dos->e_lfanew));
	if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.SizeOfImage == 0) {
		return nullptr;
	}
	constexpr uint64_t Step = 0x10000;
	constexpr uint64_t Reach = 0x7ff00000;  // keeps every rel32 inside +-2 GB with room for the image itself
	const uint64_t first = (image + nt->OptionalHeader.SizeOfImage + Step - 1) & ~(Step - 1);
	for (uint64_t at = first; at - image < Reach; at += Step) {
		void* page = VirtualAlloc(reinterpret_cast<void*>(at), PageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		if (page != nullptr) {
			return static_cast<uint8_t*>(page);
		}
	}
	return nullptr;
}

}  // namespace umod_timer

namespace {

// --- umodtrace --------------------------------------------------------------------------------------------------------

constexpr uint32_t TraceIds[] = {9, 10, 17, 18, 20, 21, 31, 32, 33, 34};
using SlotFn = void (*)(void* game, void* unit, uint64_t mod, uint64_t unique) noexcept;
using DispatchFn = uint64_t (*)(void* game, void* unit, void* r8, int32_t event, int32_t mod) noexcept;
SlotFn g_originalSlot[64] = {};
DispatchFn g_originalDispatch = nullptr;
volatile LONG g_timers = 0;
using GetModsFn = const uint8_t* (*)(void* unit) noexcept;  // 0x38e310: a monster's 9 mod bytes
GetModsFn g_getMods = nullptr;

// umod-force: D2R's add-mod function 0x4995e0(game, unit, id, unique flag) appends the id to the unit's 9 mod bytes and runs
// the mod's set-up handler.
using AddModFn = void (*)(void* game, void* unit, int32_t id, int32_t flag) noexcept;
AddModFn g_originalAddMod = nullptr;
int32_t g_forceIds[8] = {};
volatile LONG g_forceCount = 0;
volatile LONG g_armed = 0;

void HookedAddMod(void* game, void* unit, int32_t id, int32_t flag) noexcept {
	g_originalAddMod(game, unit, id, flag);
	if (g_armed != 0) {
		plog::Info("umodtrace: add-mod id=%d unit=%p flag=%d (armed)", id, unit, flag);
	}
}

// The unique creator 0x499880(game, room, 0, row, roll, x, y, 0, 0) returns the new unit: `umod-force` gives that unit the mods.
using CreateFn = void* (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t) noexcept;
CreateFn g_originalCreate = nullptr;

void* HookedCreate(uint64_t game, uint64_t room, uint64_t a3, uint64_t row, uint64_t roll, uint64_t x, uint64_t y, uint64_t a8,
                   uint64_t a9) noexcept {
	void* unit = g_originalCreate(game, room, a3, row, roll, x, y, a8, a9);
	if (InterlockedCompareExchange(&g_armed, 0, 1) == 1) {
		if (unit != nullptr) {
			for (LONG i = 0; i < g_forceCount; ++i) {
				g_originalAddMod(reinterpret_cast<void*>(game), unit, g_forceIds[i], 1);
			}
			plog::Info("umodtrace: forced %ld mod(s) on unit=%p", static_cast<long>(g_forceCount), unit);
			if (g_afterUniqueCreated != nullptr) {
				g_afterUniqueCreated(reinterpret_cast<void*>(game), unit);
			}
		} else {
			plog::Info("umodtrace: the unique creator returned no unit");
		}
	}
	return unit;
}

auto ForceCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	(void)userData;
	if (command == nullptr || command->args == nullptr) {
		return D2RL::ConsoleCommandResult::InvalidArguments;
	}
	int32_t ids[8] = {};
	LONG n = 0;
	const char* p = command->args;
	while (*p != '\0' && n < 8) {
		char* end = nullptr;
		const long v = std::strtol(p, &end, 10);
		if (end == p) {
			++p;
			continue;
		}
		if (v > 0 && v < 45) {
			ids[n++] = static_cast<int32_t>(v);
		}
		p = end;
	}
	InterlockedExchange(&g_armed, 0);
	std::memcpy(g_forceIds, ids, sizeof(ids));
	InterlockedExchange(&g_forceCount, n);
	InterlockedExchange(&g_armed, n > 0 ? 1 : 0);
	plog::Info("umodtrace: umod-force %s (%ld mod(s))", n > 0 ? "armed" : "disarmed", static_cast<long>(n));
	return D2RL::ConsoleCommandResult::Handled;
}

template <uint32_t Id>
void TraceSlot(void* game, void* unit, uint64_t mod, uint64_t unique) noexcept {
	plog::Info("umodtrace: slot2 id=%u unit=%p", Id, unit);
	g_originalSlot[Id](game, unit, mod, unique);
}

template <size_t... I>
constexpr auto SlotWrappers(std::index_sequence<I...>) noexcept -> std::array<SlotFn, sizeof...(I)> {
	return {&TraceSlot<TraceIds[I]>...};
}

// The dispatcher 0x49d240(game, unit, r8, event, mod id): event 2 is the timer.
auto TraceDispatch(void* game, void* unit, void* r8, int32_t event, int32_t mod) noexcept -> uint64_t {
	if (event == 2) {
		const uint8_t* m = g_getMods != nullptr && unit != nullptr ? g_getMods(unit) : nullptr;  // the unit's 9 mod bytes
		char mods[40] = "?";
		if (m != nullptr) {
			std::snprintf(mods, sizeof(mods), "%u,%u,%u,%u,%u,%u,%u,%u,%u", m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8]);
		}
		plog::Info("umodtrace: timer id=%d unit=%p mods=%s (%ld)", mod, unit, mods, static_cast<long>(InterlockedIncrement(&g_timers)));
	}
	return g_originalDispatch(game, unit, r8, event, mod);
}

// mov [rsp+0x18],rbp / mov [rsp+0x20],rsi / mov [rsp+0x10],rdx: the first 15 bytes of the dispatcher
constexpr uint8_t DispatchEntry[] = {0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x10};
constexpr uint64_t DispatchRva = 0x49d240;
// mov [rsp+0x18],rbx / push rbp / push rsi / push r14 / sub rsp,0x20 / movsxd rbp,r8d: the add-mod function's entry
constexpr uint8_t AddModEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x55, 0x56, 0x41, 0x56, 0x48, 0x83, 0xec, 0x20, 0x49, 0x63, 0xe8};
constexpr uint64_t AddModRva = 0x4995e0;
// mov [rsp+0x10],rdx / push rbp / push r12 / push r13 / push r15 / lea rbp,[rsp-0x17]: the unique creator's entry
constexpr uint8_t CreateEntry[] = {0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x57, 0x48, 0x8d, 0x6c, 0x24, 0xe9};
constexpr uint64_t CreateRva = 0x499880;

void InstallTrace(const D2RL::PluginContext* context) noexcept {
	const auto* image = reinterpret_cast<const uint8_t*>(context->exeBase);
	static const auto Wrappers = SlotWrappers(std::make_index_sequence<sizeof(TraceIds) / sizeof(TraceIds[0])>());
	int wrapped = 0;
	g_getMods = reinterpret_cast<GetModsFn>(const_cast<uint8_t*>(image) + 0x38e310);
	for (size_t i = 0; i < Wrappers.size(); ++i) {
		const uint32_t id = TraceIds[i];
		const uint64_t rva = umod_timer::TableRva + id * umod_timer::TableStride + umod_timer::Slot2Offset;
		uint64_t original = 0;
		std::memcpy(&original, image + rva, sizeof(original));
		if (original == 0) {
			continue;
		}
		g_originalSlot[id] = reinterpret_cast<SlotFn>(original);
		if (context->PatchWriteU64(rva, &original, sizeof(original), reinterpret_cast<uint64_t>(Wrappers[i]))) {
			++wrapped;
		} else {
			g_originalSlot[id] = nullptr;
		}
	}
	const bool hooked = context->InstallInlineHook(DispatchRva, DispatchEntry, sizeof(DispatchEntry), TraceDispatch, &g_originalDispatch);
	const bool addHooked = context->InstallInlineHook(AddModRva, AddModEntry, sizeof(AddModEntry), HookedAddMod, &g_originalAddMod);
	const bool createHooked = context->InstallInlineHook(CreateRva, CreateEntry, sizeof(CreateEntry), HookedCreate, &g_originalCreate);
	const bool registered = addHooked && createHooked && context->RegisterConsoleCommand("umod-force", ForceCommand, "Test only: umod-force <id>[,<id>...] gives the next unique the creator makes these mods too (umodtrace).");
	plog::Info("umodtrace: %d slot 2 entries wrapped, dispatcher hook %s, add-mod hook %s, creator hook %s, umod-force %s", wrapped,
	           hooked ? "in" : "FAILED", addHooked ? "in" : "FAILED", createHooked ? "in" : "FAILED", registered ? "registered" : "FAILED");
}

}  // namespace

void InstallUmodTimer(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace umod_timer;
	const uintptr_t exe = context->exeBase;
	const auto* image = reinterpret_cast<const uint8_t*>(exe);
	if (image == nullptr) {
		std::snprintf(report, size, "FAILED: no exe image, nothing changed");
		return;
	}
	int bad = -1;
	if (!ImageMatches(image, &bad)) {
		std::snprintf(report, size, "FAILED: bytes differ at exe+0x%llx (%s), left unpatched",
		              static_cast<unsigned long long>(CheckRva(bad)), CheckName(bad));
		return;
	}
	if (off_switch::Off("umodbaseline")) {  // test only: D2R as shipped, traced
		const bool traced = off_switch::Off("umodtrace");
		if (traced) {
			InstallTrace(context);
		}
		std::snprintf(report, size, "off: umodbaseline, the cave is not installed%s", traced ? ", tracing timers" : "");
		return;
	}
	uint8_t* page = AllocateNear(exe);
	if (page == nullptr) {
		std::snprintf(report, size, "FAILED: no memory within 2 GB of the exe for the cave, left unpatched");
		return;
	}
	const auto release = [&](RUNTIME_FUNCTION* table) {
		if (table != nullptr) {
			RtlDeleteFunctionTable(table);
		}
		VirtualFree(page, 0, MEM_RELEASE);
	};
	uint8_t cave[CaveSize];
	uint8_t jump[6];
	if (!BuildCave(cave, reinterpret_cast<uint64_t>(page), exe) || !BuildJump(jump, reinterpret_cast<uint64_t>(page), exe)) {
		release(nullptr);
		std::snprintf(report, size, "FAILED: the cave at %p is out of rel32 reach of the exe, left unpatched", static_cast<void*>(page));
		return;
	}
	std::memcpy(page, cave, CaveSize);

	// Unwind data chained to the dispatcher's, when the exe has any for it: UNW_FLAG_CHAININFO, no prolog, no codes
	RUNTIME_FUNCTION* table = nullptr;
	DWORD64 unwindBase = 0;
	const RUNTIME_FUNCTION* parent = RtlLookupFunctionEntry(exe + JumpRva, &unwindBase, nullptr);
	if (parent != nullptr && unwindBase == exe) {
		const uint8_t header[4] = {static_cast<uint8_t>(1 | (UNW_FLAG_CHAININFO << 3)), 0, 0, 0};
		std::memcpy(page + UnwindAt, header, sizeof(header));
		std::memcpy(page + UnwindAt + 4, parent, sizeof(RUNTIME_FUNCTION));
		table = reinterpret_cast<RUNTIME_FUNCTION*>(page + TableAt);
		table->BeginAddress = static_cast<DWORD>(reinterpret_cast<uint64_t>(page) - exe);
		table->EndAddress = table->BeginAddress + static_cast<DWORD>(CaveSize);
		table->UnwindData = static_cast<DWORD>(reinterpret_cast<uint64_t>(page) + UnwindAt - exe);
	}
	DWORD old = 0;
	if (!VirtualProtect(page, PageSize, PAGE_EXECUTE_READ, &old)) {
		release(nullptr);
		std::snprintf(report, size, "FAILED: VirtualProtect on the cave failed (%lu), left unpatched", GetLastError());
		return;
	}
	FlushInstructionCache(GetCurrentProcess(), page, CaveSize);
	if (table != nullptr && !RtlAddFunctionTable(table, 1, exe)) {
		plog::Warn("umodtimer: could not register the cave's unwind data");
		table = nullptr;
	}
	if (!context->PatchBytes(JumpRva, JumpBytes, sizeof(JumpBytes), jump, sizeof(jump))) {
		release(table);
		std::snprintf(report, size, "FAILED: could not write the jump at exe+0x%llx, cave freed, left unpatched",
		              static_cast<unsigned long long>(JumpRva));
		return;
	}
	const bool trace = off_switch::Off("umodtrace");
	if (trace) {
		InstallTrace(context);
	}
	std::snprintf(report, size, "on: unique mod timers chain as 1.09d (cave %p, jump at exe+0x%llx, mods %u and up keep their own timers, unwind %s)%s",
	              static_cast<void*>(page), static_cast<unsigned long long>(JumpRva), FirstSelfScheduledMod,
	              table != nullptr ? "registered" : "none", trace ? ", tracing timers" : "");
}
