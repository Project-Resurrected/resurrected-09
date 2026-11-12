// open_wounds: open wounds as 1.09d has it (#27).
//
// 1.09d D2Game 0x6fce43e0 (the hit event of item stat 135): rand(100) < the attacker's chance; the target gets a timed
// life regen (stat 74) of -(9 * clvl + 40) with state 62 (clvl is the attacker's level, at least 1), 100 frames,
// halved when the target is a player or a monster whose spawn record *(unit+0x70)+8 has field +0xc or +0x10 set (the
// 0x6fc617d0 / 0x6fc61810 test crushing blow uses too: champions, gold uniques, super uniques, promoted monsters, act
// and quest bosses; minions are not in it). No melee or ranged distinction.
//
// D2R 3.3 (build 93847) event 15 is D2R 0x584170 (#21 Finding 7, found by pd2-resurrected): same roll (the attacker's
// seed, rand(100) < chance), same timed stat and state, but
//  - the amount is a five-segment level curve: 40 at level 1, 9 * clvl + 31 up to 15, 18 * clvl - 104 up to 30,
//    27 * clvl - 374 up to 45, 36 * clvl - 779 up to 60, 45 * clvl - 1319 above;
//  - a player target takes it / 8 for a melee hit (event argument 6) and / 4 otherwise, not / 2;
//  - a monster is halved only when 0x38e870(monster, 0xc) holds (champion 4 or gold unique 8), not for a super unique or
//    an act boss;
//  - the timed stat lasts 200 frames, not 100.
// In this install that function is dead code: D2RLoader's D2RCore.dll (FileVersion 1.3.1-beta) dispatches the item events
// itself and runs its own copy of the body, D2RCore 0x3ce6c0 (the table slot at D2R 0x238e638 still points at 0x584170, and
// a hook there never fired in game). The copy is the same code: the curve at 0x3ce753..0x3ce7ad, the player divisor at
// 0x3ce7b8 (ecx == 6 ? 8 : 4), the monster test at 0x3ce7ce (0x38e870 with mask 0xc through D2RCore's import slot), then
// "neg ebx" at 0x3ce7ea, the timed stat block (0x3ce7ec..0x3ce816: the movaps at 0x3ce7f6 loads {0, 1, 200, 74} from
// .rdata 0x630160, the amount and state 62 follow) and the apply, the call at 0x3ce83f to 0x3e7650. A hook at the entry
// would have to copy the rip-relative stack cookie load behind its first 8 bytes, and the amount is made inside the body
// anyway.
//
// Both builds run at 25 frames a second and D2RCore adds the block's duration to the game's frame counter (0x3e77dc..
// 0x3e77e7), so D2R's 200 is 8 s and 1.09d's 100 is 4 s: kept, every wound would drain twice the life.
//
// So this part rewrites 0x3ce753..0x3ce7ea, the curve, the player divisor and the monster test, as one 50-byte run: the
// call into OpenWoundsAmount(level, target), then "neg ebx" and the stores of the timed stat block re-emitted from
// 0x3ce7ea..0x3ce801 (the movaps with its rip displacement moved, the same .rdata block), a store of 100 over the block's
// duration (+0x38), and a jump to 0x3ce802. The code at 0x3ce7ea..0x3ce801 stays as it was, unreachable. Everything else
// stays D2RCore's (the roll, the chance stat, state 62, the apply and its packet). The call goes through an 8-byte pointer
// slot in the int3 padding behind the function (0x3ce878), so no code cave near D2RCore is needed, and .rdata is not
// written.
//
// Boss is the set crushing blow's follow-up (#117) names: the monstats boss flag (record +0x3c & 0x40, D2R 0x3aeff0), or
// monster type flag 2 / 4 / 8 (Super Unique, Champion, Unique; D2R 0x38e870 returns a bool). Whether the boss flag covers
// exactly 1.09d's act and quest bosses is #117's open item. Pets and hirelings take the full amount, as in 1.09d.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace open_wounds {

// 1.09d's life regen amount (positive: the stat gets its negative): 9 * clvl + 40 for clvl at least 1, halved (rounding
// toward zero) for a player and for a boss monster. targetType is the unit type (0 player, 1 monster).
auto Amount(int32_t level, int targetType, bool boss) noexcept -> int32_t {
	const int32_t clvl = level > 1 ? level : 1;
	int32_t amount = clvl * 9 + 40;
	if (targetType == 0 || (targetType == 1 && boss)) {
		amount /= 2;
	}
	return amount;
}

// D2RCore addresses (RVAs) of the build whose stamp PatchBody checks
constexpr uint64_t BodyRva = 0x3ce6c0;    // the event body: push rsi / rdi / rbp / rbx, sub rsp,0x68
constexpr uint64_t CurveRva = 0x3ce753;   // "mov ebx,0x28" after the level read; the curve, the divisors and the boss test follow
constexpr uint64_t NegRva = 0x3ce7ea;     // "neg ebx": the first instruction kept (as dead code) behind the replaced range
constexpr uint64_t ResumeRva = 0x3ce802;  // "mov [rsp+0x40],ebx": the stat block's amount, after its first 16 bytes are stored
constexpr uint64_t BlockRva = 0x630160;   // .rdata: the stat block's first 16 bytes {0, 1, 200, 74}
constexpr uint64_t SlotRva = 0x3ce878;    // 8 bytes of int3 padding after the function behind
constexpr size_t PatchSize = 50;
constexpr int Frames = 100;               // the wound's duration in game frames (1.09d)
static_assert(CurveRva + PatchSize <= NegRva, "the patch must fit in the range it replaces");

// Fills out with the replacement for 0x3ce753..0x3ce7ea (eax = the level, rdi = the target, rsi = the attacker, all live
// there). Instructions, with their offsets:
//   +0  mov ecx,eax / +2 mov rdx,rdi / +5 call [rip+slot] / +11 mov ebx,eax    the amount from OpenWoundsAmount
//   +13 neg ebx / +15 mov [rsp+0x20],rsi / +20 mov [rsp+0x28],rdi               0x3ce7ea..0x3ce7f5 as they were
//   +25 movaps xmm0,[rip+block] / +32 movups [rsp+0x30],xmm0                    0x3ce7f6..0x3ce801, the displacement moved
//   +37 mov dword [rsp+0x38],100 / +45 jmp 0x3ce802                             the duration, then back into the body
void BuildPatch(uint8_t (&out)[PatchSize]) noexcept {
	const uint8_t code[PatchSize] = {
	    0x89, 0xc1,                          // mov ecx,eax
	    0x48, 0x89, 0xfa,                    // mov rdx,rdi
	    0xff, 0x15, 0,    0,    0,    0,     // call [rip+disp32]
	    0x89, 0xc3,                          // mov ebx,eax
	    0xf7, 0xdb,                          // neg ebx
	    0x48, 0x89, 0x74, 0x24, 0x20,        // mov [rsp+0x20],rsi
	    0x48, 0x89, 0x7c, 0x24, 0x28,        // mov [rsp+0x28],rdi
	    0x0f, 0x28, 0x05, 0,    0,    0,    0,  // movaps xmm0,[rip+disp32]
	    0x0f, 0x11, 0x44, 0x24, 0x30,        // movups [rsp+0x30],xmm0
	    0xc7, 0x44, 0x24, 0x38, Frames, 0,   0,    0,  // mov dword [rsp+0x38],Frames
	    0xe9, 0,    0,    0,    0,           // jmp rel32
	};
	std::memcpy(out, code, sizeof(code));
	const auto put = [&out](size_t at, uint64_t target, uint64_t next) {
		const int32_t disp = static_cast<int32_t>(static_cast<int64_t>(target) - static_cast<int64_t>(next));
		std::memcpy(out + at, &disp, sizeof(disp));
	};
	put(7, SlotRva, CurveRva + 11);
	put(28, BlockRva, CurveRva + 32);
	put(46, ResumeRva, CurveRva + PatchSize);
}

}  // namespace open_wounds

namespace {

using d2r::At;
using d2r::Unit;
using open_wounds::BlockRva;
using open_wounds::BodyRva;
using open_wounds::CurveRva;
using open_wounds::NegRva;
using open_wounds::PatchSize;
using open_wounds::SlotRva;

// D2RCore.dll, D2RLoader's own DLL (its PE TimeDateStamp follows the loader release: 1.3.1 is 0x6ab37824; a loader
// update turns the part off with "failed")
constexpr uint32_t CoreStamp = 0x6ab37824;
// D2RCore 0x3ce6c0..0x3ce880 as shipped in that build: the whole function (to the int3 after its last call) and the padding
// behind it, whose last 8 bytes are the slot. All of it is compared before anything is written.
constexpr uint8_t Original[0x3ce880 - BodyRva] = {
	0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x68, 0x48, 0x8b, 0x05, 0xb1, 0xce, 0x32, 0x00, 0x48,
	0x31, 0xe0, 0x48, 0x89, 0x44, 0x24, 0x60, 0x31, 0xdb, 0x4d, 0x85, 0xc0, 0x0f, 0x84, 0x67, 0x01,
	0x00, 0x00, 0x4c, 0x89, 0xcf, 0x4d, 0x85, 0xc9, 0x0f, 0x84, 0x5b, 0x01, 0x00, 0x00, 0x4c, 0x89,
	0xc6, 0x89, 0xd5, 0x4c, 0x8b, 0x84, 0x24, 0xb0, 0x00, 0x00, 0x00, 0x4c, 0x89, 0xc0, 0x48, 0xc1,
	0xe8, 0x20, 0x0f, 0xb7, 0xd0, 0x48, 0x89, 0xf1, 0xe8, 0xc3, 0xa4, 0x00, 0x00, 0x85, 0xc0, 0x0f,
	0x8e, 0x34, 0x01, 0x00, 0x00, 0x8b, 0x4e, 0x28, 0x8b, 0x56, 0x2c, 0x48, 0x69, 0xc9, 0xc5, 0x90,
	0xc6, 0x6a, 0x48, 0x01, 0xd1, 0x48, 0x89, 0x4e, 0x28, 0x89, 0xca, 0x48, 0x69, 0xd2, 0x1f, 0x85,
	0xeb, 0x51, 0x48, 0xc1, 0xea, 0x25, 0x6b, 0xd2, 0x64, 0x29, 0xd1, 0x39, 0xc1, 0x0f, 0x83, 0x06,
	0x01, 0x00, 0x00, 0x48, 0x89, 0xf1, 0xba, 0x0c, 0x00, 0x00, 0x00, 0x45, 0x31, 0xc0, 0xe8, 0x7d,
	0xa4, 0x00, 0x00, 0xbb, 0x28, 0x00, 0x00, 0x00, 0x83, 0xf8, 0x02, 0x89, 0xe9, 0x7c, 0x4e, 0x83,
	0xf8, 0x0f, 0x77, 0x08, 0x8d, 0x1c, 0xc0, 0x83, 0xc3, 0x1f, 0xeb, 0x41, 0x83, 0xf8, 0x1e, 0x77,
	0x0c, 0x8d, 0x04, 0xc0, 0x8d, 0x1c, 0x45, 0x98, 0xff, 0xff, 0xff, 0xeb, 0x30, 0x83, 0xf8, 0x2d,
	0x77, 0x0e, 0x8d, 0x04, 0xc0, 0x8d, 0x1c, 0x40, 0x81, 0xc3, 0x8a, 0xfe, 0xff, 0xff, 0xeb, 0x1d,
	0x83, 0xf8, 0x3c, 0x77, 0x0c, 0x8d, 0x04, 0xc0, 0x8d, 0x1c, 0x85, 0xf5, 0xfc, 0xff, 0xff, 0xeb,
	0x0c, 0x8d, 0x04, 0xc0, 0x8d, 0x1c, 0x80, 0x81, 0xc3, 0xd9, 0xfa, 0xff, 0xff, 0x8b, 0x07, 0x83,
	0xf8, 0x01, 0x74, 0x1a, 0x85, 0xc0, 0x75, 0x32, 0x31, 0xc0, 0x83, 0xf9, 0x06, 0x0f, 0x94, 0xc0,
	0x8d, 0x0c, 0x85, 0x04, 0x00, 0x00, 0x00, 0x89, 0xd8, 0x99, 0xf7, 0xf9, 0xeb, 0x1a, 0x48, 0x89,
	0xf9, 0x66, 0xba, 0x0c, 0x00, 0xff, 0x15, 0x1d, 0x98, 0x33, 0x00, 0x84, 0xc0, 0x74, 0x0b, 0x89,
	0xd8, 0xc1, 0xe8, 0x1f, 0x01, 0xd8, 0xd1, 0xf8, 0x89, 0xc3, 0xf7, 0xdb, 0x48, 0x89, 0x74, 0x24,
	0x20, 0x48, 0x89, 0x7c, 0x24, 0x28, 0x0f, 0x28, 0x05, 0x63, 0x19, 0x26, 0x00, 0x0f, 0x11, 0x44,
	0x24, 0x30, 0x89, 0x5c, 0x24, 0x40, 0xc7, 0x44, 0x24, 0x44, 0x3e, 0x00, 0x00, 0x00, 0x48, 0xc7,
	0x44, 0x24, 0x48, 0x00, 0x00, 0x00, 0x00, 0x48, 0x89, 0xf9, 0xff, 0x15, 0x30, 0x1d, 0x33, 0x00,
	0x48, 0x85, 0xc0, 0x74, 0x1f, 0x0f, 0xb6, 0x8e, 0xbd, 0x01, 0x00, 0x00, 0x88, 0x4c, 0x24, 0x50,
	0x48, 0x89, 0x44, 0x24, 0x58, 0x48, 0x8d, 0x4c, 0x24, 0x50, 0x48, 0x8d, 0x54, 0x24, 0x20, 0xe8,
	0x0c, 0x8e, 0x01, 0x00, 0xbb, 0x01, 0x00, 0x00, 0x00, 0x48, 0x8b, 0x44, 0x24, 0x60, 0x48, 0x31,
	0xe0, 0x48, 0x8b, 0x0d, 0x28, 0xcd, 0x32, 0x00, 0x48, 0x39, 0xc1, 0x75, 0x0b, 0x89, 0xd8, 0x48,
	0x83, 0xc4, 0x68, 0x5b, 0x5d, 0x5f, 0x5e, 0xc3, 0x48, 0x8b, 0x4c, 0x24, 0x60, 0x48, 0x31, 0xe1,
	0xe8, 0xbb, 0x8c, 0x16, 0x00, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc,
};
// The stat block constant {0, 1, 200, 74} the patch still reads (and overrides the duration of)
constexpr uint8_t Block[16] = {0, 0, 0, 0, 1, 0, 0, 0, 200, 0, 0, 0, 74, 0, 0, 0};
static_assert(sizeof(Original) == 0x1c0 && Original[SlotRva - BodyRva] == 0xcc && Original[sizeof(Original) - 1] == 0xcc,
              "Original ends with the slot's padding");

// D2R main module: the predicates the boss test uses
constexpr uint64_t MonsterFlag = 0x3aeff0;  // (statsRecord or 0, monster) -> monstats flag & mask
constexpr uint64_t MonsterType = 0x38e870;  // (monster, mask) -> bool: monster data flags & mask
constexpr uint16_t BossTypes = 0x2 | 0x4 | 0x8;  // Super Unique, Champion, Unique
constexpr int MonsterDataOffset = 0x10;     // unit -> monster data
constexpr int TypeFlagsOffset = 0x1a;       // monster data -> u16 type flags (what 0x38e870 tests)

using MonsterFlagFn = uint64_t (*)(const void* record, Unit* monster) noexcept;
using MonsterTypeFn = uint64_t (*)(Unit* monster, uint16_t mask) noexcept;

bool g_trace = false;  // "owtrace" in 09-rules-off.txt: log every wound (the game check turns it on)
std::atomic<uint32_t> g_calls {0};

auto IsBoss(Unit* monster) noexcept -> bool {
	return static_cast<int32_t>(d2r::Engine<MonsterFlagFn>(MonsterFlag)(nullptr, monster)) != 0 ||
	       (d2r::Engine<MonsterTypeFn>(MonsterType)(monster, BossTypes) & 0xff) != 0;
}

// The monster's type flags (trace only), 0 when it has no data
auto TypeFlags(Unit* monster) noexcept -> uint32_t {
	const auto* data = At<const uint8_t*>(monster, MonsterDataOffset);
	return data != nullptr ? At<uint16_t>(data, TypeFlagsOffset) : 0u;
}

// Called by the patched body (Windows x64 call: ecx = the attacker's level, rdx = the target); the value replaces what the
// curve and the divisors left in ebx.
auto OpenWoundsAmount(int32_t level, Unit* target) noexcept -> int32_t {
	const int targetType = target != nullptr ? At<int32_t>(target, d2r::rva::UnitType) : -1;
	const bool boss = targetType == 1 && IsBoss(target);
	const int32_t amount = open_wounds::Amount(level, targetType, boss);
	if (g_trace) {
		const uint32_t n = ++g_calls;
		plog::Info("openwounds: level %d target %d boss %d types %u amount %d (wound %u)", level, targetType, boss,
		           targetType == 1 ? TypeFlags(target) : 0u, -amount, n);
	}
	return amount;
}

// Patches the body in D2RCore.dll by hand (the plugin API hooks the game image only). All bytes are checked before any is
// written; fails closed. Runs at plugin load, before any game exists, so the writes need not be atomic.
auto PatchBody(char* detail, size_t size) noexcept -> bool {
	HMODULE core = GetModuleHandleW(L"D2RCore.dll");
	if (core == nullptr) {
		std::snprintf(detail, size, "D2RCore.dll is not loaded");
		return false;
	}
	auto* base = reinterpret_cast<uint8_t*>(core);
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
	const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || nt->Signature != IMAGE_NT_SIGNATURE ||
	    nt->FileHeader.TimeDateStamp != CoreStamp) {
		std::snprintf(detail, size, "D2RCore.dll is not the build this was made for (stamp 0x%08x)",
		              nt->Signature == IMAGE_NT_SIGNATURE ? static_cast<unsigned>(nt->FileHeader.TimeDateStamp) : 0u);
		return false;
	}
	uint8_t* curve = base + CurveRva;
	uint8_t* slot = base + SlotRva;
	if (std::memcmp(base + BodyRva, Original, sizeof(Original)) != 0 || std::memcmp(base + BlockRva, Block, sizeof(Block)) != 0) {
		std::snprintf(detail, size, "bytes differ in D2RCore.dll near +0x%llx, left unpatched",
		              static_cast<unsigned long long>(BodyRva));
		return false;
	}
	// Keep 09-rules mapped for as long as D2RCore calls into it
	HMODULE self = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
	                        reinterpret_cast<LPCWSTR>(&OpenWoundsAmount), &self)) {
		std::snprintf(detail, size, "could not pin 09-rules (%lu), left unpatched", GetLastError());
		return false;
	}
	uint8_t code[PatchSize];
	open_wounds::BuildPatch(code);
	// The curve through the slot: 0x3ce753..0x3ce880, on D2RCore's page 0x3ce000 with the slot
	const size_t span = static_cast<size_t>((slot + sizeof(void*)) - curve);
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(curve, span, PAGE_EXECUTE_READWRITE, &old)) {
		std::snprintf(detail, size, "VirtualProtect failed (%lu), left unpatched", GetLastError());
		return false;
	}
	const void* target = reinterpret_cast<const void*>(&OpenWoundsAmount);
	std::memcpy(slot, &target, sizeof(target));
	std::memset(curve, 0x90, NegRva - CurveRva);
	std::memcpy(curve, code, sizeof(code));
	VirtualProtect(curve, span, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), curve, span);
	return true;
}

}  // namespace

void InstallOpenWounds(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	g_trace = off_switch::Off("owtrace");
	char detail[160] = "";
	if (d2r::imageBase == 0) {
		std::snprintf(report, size, "failed: the game image is not the build this was made for");
		return;
	}
	if (!PatchBody(detail, sizeof(detail))) {
		std::snprintf(report, size, "failed: %s", detail);
		return;
	}
	std::snprintf(report, size, "on: 1.09d open wounds amount, halving and 100-frame duration (D2RCore 0x%llx)%s",
	              static_cast<unsigned long long>(BodyRva), g_trace ? ", tracing wounds" : "");
}
