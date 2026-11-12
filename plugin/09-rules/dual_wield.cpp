// dualwield: the dual-wield attack rate as 1.09d computes it (#30). Design and every address: docs/research/dual-wield-ias-30.md
// (PR #184) and the "Corrected build plan" comment on issue #30.
//
// Both builds have one function that sets a unit's animation rate (D2R 0x350b40) and both apply a dual-wield step to a
// Barbarian or Assassin holding two melee weapons. With A and B the stat 0x44 of the right and left weapon and s = A + B:
//   1.09d  rate = v_swing - A + trunc(s / 2)   for either hand (v_swing: the swinging hand's own full single-hand rate)
//   D2R    rate = trunc((v1 + v2) / 2)         for either hand (both hands' full rates, weapon IAS of both included)
// so D2R averages the two weapons' IAS, rounds differently, and gives the left hand the same rate as the right. D2R computes
// v1 (first hand, stored at [rbp-0x2c]) and v2 (second hand, [rbp-0x30]) itself; only the 14 bytes that average them are replaced:
//
//   0x3513ff  8b 45 d0 03 45 d4 99 2b c2 d1 f8 44 8b f8   mov eax,[rbp-0x30] / add eax,[rbp-0x2c] / cdq / sub eax,edx /
//                                                          sar eax,1 / mov r15d,eax
//
// become `jmp cave / 9 nops`. The cave (38 bytes) passes rsi (the unit), rdi (the first-hand item, inventory slot 5), rbx (the
// second-hand item, slot 6), &v2 (v1 follows it) and r15d (D2R's own rate before the step, in the 5th argument slot at [rsp+0x20],
// the function's outgoing-argument area) to Hook(), moves the result into r15d and jumps back to 0x35140d, the
// code that restores the current weapon and goes on to stat 213, the sequence step, the clamp and the scale. Rate() works out:
//   - the swinging hand: the item D2R's own restore picks (0x34b000, called at 0x34bf60), compared to the two hand items;
//   - A and B: GetStat(item, 0x44) of the first and the second hand item. Which hand is the right one (1.09d's slot 4) is the
//     "first" slot: D2R slots 5 and 6 are read as right and left, the game check proves it against the equipped weapons;
//   - the result v_swing - A + trunc(s / 2).
// Null guard: rdi and rbx are item pointers and either can be null on the monster path (the gate at 0x3513e2 lets a monster
// through with an empty hand). 1.09d skips the step unless both hands are valid melee weapons, which leaves the rate unchanged
// (r15d); here a null hand returns r15d. A swing item of null (weapsel 4, the kicks and dragon skills: D2R's getter returns null)
// is the first hand, as 1.09d's chooser defaults to the right hand; a non-null swing item that is neither hand keeps D2R's average. Whirlwind's estimator (0x568f40 and the helper 0x34a5c0) and the 250
// cap (0x351466, 0x34a5eb) are not touched: the estimator is a kept deviation (owner decision #53), the cap is #31's.
//
// The gate: D2R sends only skills whose skills.txt weapsel byte ([skill+0x208]) is above 1 to the dual-wield step
// (`cmp byte [rbx+0x208],1 / ja` at 0x35129c); 1.09d applies the step to every attack. The `ja` (77 1f at 0x3512a3) becomes
// `jmp` (eb 1f), so plain Attack, Bash, Concentrate and the rest go through it too. A unit holding one weapon still skips the
// step at 0x3513e2. dwbaseline (D2R's own value) therefore returns r15d for weapsel 0 and 1, the average above that.
//
// Install order: allocate the cave within 2 GB of the exe, write it, make it executable, register its unwind data (chained to
// the function's), then write the jump, and only then open the gate (if that is refused the jump is put back and the cave
// freed). Fail closed: the 14 bytes and the
// code around them (the slot fetch, both rate stores, the gate, the return point) and the two helpers' entries are byte-checked
// first, and PatchBytes checks the 14 again.
//
// Test words in 09-rules-off.txt (the game check turns them on):
//   dwtrace     logs every dual-wield rate (the unit, the swinging hand, the skill's weapsel, A, B, v1, v2, D2R's average, the
//               rate before the step (base), the result, the final
//               stored rate [unit+0x54]) and hooks the function's body for the last
//   dwbaseline  with dwtrace: the cave runs but returns D2R's own value (base for weapsel 0 and 1, the average above), to compare
#include <D2RLPlugin/api.h>

#include "log.h"
#include "off_switch.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace dual_wield {

constexpr uint64_t SiteRva = 0x3513ff;  // the 14 bytes that average the two hands
constexpr uint64_t BackRva = 0x35140d;  // the first instruction after them
constexpr uint64_t SwingRva = 0x34b000;  // D2R's "current weapon" getter: the item the unit swings with
constexpr uint64_t GetStatRva = 0x2f5020;  // GetStat(unit, stat, layer)
constexpr uint64_t GateRva = 0x35129c;  // cmp byte [rbx+0x208],1 / ja: the weapsel gate
constexpr uint64_t GateJaRva = 0x3512a3;  // its `ja 0x3512c4`: 77 1f, becomes jmp (eb 1f)
constexpr uint64_t WeapselOffset = 0x208;  // skills.txt weapsel byte in the skill record
constexpr uint64_t RateBodyRva = 0x350b49;  // after `test rcx,rcx / je`: the body of the rate function, for the trace
constexpr int32_t AttackRateStat = 0x44;
constexpr size_t CaveSize = 38;
constexpr size_t SiteSize = 14;

struct Site {
	uint64_t rva;
	const uint8_t* bytes;
	size_t size;
	const char* what;
};

extern const uint8_t SlotFetch[29];
extern const uint8_t FirstStore[9];
extern const uint8_t FirstAdd[7];
extern const uint8_t SecondStore[9];
extern const uint8_t SecondAdd[6];
extern const uint8_t Gate[29];
extern const uint8_t Average[SiteSize];
extern const uint8_t ReturnPoint[8];
extern const uint8_t SwingEntry[16];
extern const uint8_t GetStatThunk[2];
extern const uint8_t RateBody[9];
extern const uint8_t WeapselGate[9];
extern const uint8_t GateJa[2];
extern const uint8_t GateJmp[2];
extern const Site Sites[11];

// mov dl,5 / mov rcx,rax / mov rbx,rax / call / mov dl,6 / mov rcx,rbx / mov rdi,rax / call / mov rcx,rdi: rdi = slot 5, rbx = slot 6
const uint8_t SlotFetch[29] = {0xb2, 0x05, 0x48, 0x8b, 0xc8, 0x48, 0x8b, 0xd8, 0xe8, 0xfe, 0x72, 0x03, 0x00, 0xb2, 0x06,
                               0x48, 0x8b, 0xcb, 0x48, 0x8b, 0xf8, 0xe8, 0xf1, 0x72, 0x03, 0x00, 0x48, 0x8b, 0xcf};
const uint8_t FirstStore[9] = {0x33, 0xd2, 0x89, 0x45, 0xd4, 0x48, 0x8b, 0xce, 0xe8};  // v1 = stat 0x44 -> [rbp-0x2c]
const uint8_t FirstAdd[7] = {0x01, 0x45, 0xd4, 0x44, 0x38, 0x75, 0x18};  // [rbp-0x2c] += kind 0 / cmp [rbp+0x18],r14b
const uint8_t SecondStore[9] = {0x33, 0xd2, 0x89, 0x45, 0xd0, 0x48, 0x8b, 0xce, 0xe8};  // v2 -> [rbp-0x30]
const uint8_t SecondAdd[6] = {0x01, 0x45, 0xd0, 0x83, 0x3e, 0x01};  // [rbp-0x30] += kind 0 / cmp [rsi],1
// the gate: r13b (first hand valid), rdi null, al (monster); [rbp+0x18] (second hand valid), rbx null, al
const uint8_t Gate[29] = {0x45, 0x84, 0xed, 0x75, 0x09, 0x48, 0x85, 0xff, 0x75, 0x21, 0x84, 0xc0, 0x74, 0x1d, 0x44,
                          0x38, 0x75, 0x18, 0x75, 0x09, 0x48, 0x85, 0xdb, 0x75, 0x12, 0x84, 0xc0, 0x74, 0x0e};
const uint8_t Average[SiteSize] = {0x8b, 0x45, 0xd0, 0x03, 0x45, 0xd4, 0x99, 0x2b, 0xc2, 0xd1, 0xf8, 0x44, 0x8b, 0xf8};
const uint8_t ReturnPoint[8] = {0x48, 0x8b, 0xce, 0xe8, 0x4b, 0xab, 0xff, 0xff};  // mov rcx,rsi / call 0x34bf60
const uint8_t SwingEntry[16] = {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x38, 0x48, 0x8b, 0xf9};
const uint8_t GetStatThunk[2] = {0xff, 0x25};  // jmp [rip+rel32]
const uint8_t RateBody[9] = {0x55, 0x56, 0x48, 0x8b, 0xec, 0x48, 0x83, 0xec, 0x68};  // push rbp / push rsi / mov rbp,rsp / sub rsp,0x68
const uint8_t WeapselGate[9] = {0x80, 0xbb, 0x08, 0x02, 0x00, 0x00, 0x01, 0x77, 0x1f};  // cmp byte [rbx+0x208],1 / ja +0x1f
const uint8_t GateJa[2] = {0x77, 0x1f};
const uint8_t GateJmp[2] = {0xeb, 0x1f};
const Site Sites[11] = {
	{0x3512d5, SlotFetch, sizeof(SlotFetch), "the fetch of the two hand items"},
	{0x351373, FirstStore, sizeof(FirstStore), "the store of v1"},
	{0x351380, FirstAdd, sizeof(FirstAdd), "the add into v1"},
	{0x3513bb, SecondStore, sizeof(SecondStore), "the store of v2"},
	{0x3513c8, SecondAdd, sizeof(SecondAdd), "the add into v2"},
	{0x3513e2, Gate, sizeof(Gate), "the gate before the average"},
	{SiteRva, Average, sizeof(Average), "the average being replaced"},
	{BackRva, ReturnPoint, sizeof(ReturnPoint), "the return point"},
	{SwingRva, SwingEntry, sizeof(SwingEntry), "the current-weapon getter"},
	{GetStatRva, GetStatThunk, sizeof(GetStatThunk), "the GetStat thunk"},
	{GateRva, WeapselGate, sizeof(WeapselGate), "the weapsel gate"},
};

// Which check failed: the index into Sites; -1 when all hold. `image` is the loaded exe.
auto ImageMatches(const uint8_t* image, int* bad) noexcept -> bool {
	for (int i = 0; i < 11; ++i) {
		if (std::memcmp(image + Sites[i].rva, Sites[i].bytes, Sites[i].size) != 0) {
			*bad = i;
			return false;
		}
	}
	return true;
}

// --- the rule ---------------------------------------------------------------------------------------------------------

enum class Hand { None, First, Second };

// Halving toward zero, as the game's `cdq / sub eax,edx / sar eax,1`.
auto TruncHalf(int32_t n) noexcept -> int32_t {
	return (n - (n >> 31)) >> 1;
}

// D2R's own step: trunc((v1 + v2) / 2).
auto D2rAverage(int32_t v1, int32_t v2) noexcept -> int32_t {
	return TruncHalf(v1 + v2);
}

// 1.09d's step: v_swing - A + trunc((A + B) / 2). A is the right hand weapon's stat 0x44 whichever hand swings.
auto Classic(int32_t vSwing, int32_t a, int32_t b) noexcept -> int32_t {
	return vSwing - a + TruncHalf(a + b);
}

// The rate for one swing. A hand that is neither item (`Hand::None`) keeps D2R's average.
auto Rate(Hand swing, int32_t v1, int32_t v2, int32_t a, int32_t b) noexcept -> int32_t {
	if (swing == Hand::First) {
		return Classic(v1, a, b);
	}
	if (swing == Hand::Second) {
		return Classic(v2, a, b);
	}
	return D2rAverage(v1, v2);
}

// D2R's own value for dwbaseline: for a skill with weapsel 0 or 1 D2R skips the step, so the rate stays `base`; above that it
// averages. A weapsel that could not be read (-1) is taken to average.
auto D2rValue(int32_t weapsel, int32_t base, int32_t avg) noexcept -> int32_t {
	return weapsel >= 0 && weapsel <= 1 ? base : avg;
}

// --- the cave -----------------------------------------------------------------------------------------------------------

// A rel32 from the end of an instruction at `next` to `target`, false when it does not fit.
auto Rel32(uint64_t next, uint64_t target, int32_t* out) noexcept -> bool {
	const int64_t delta = static_cast<int64_t>(target) - static_cast<int64_t>(next);
	if (delta < INT32_MIN || delta > INT32_MAX) {
		return false;
	}
	*out = static_cast<int32_t>(delta);
	return true;
}

// The cave for a cave at address `cave`, the exe at `image` and the function `fn` (the hook below). False when the rel32 does not fit.
auto BuildCave(uint8_t (&out)[CaveSize], uint64_t cave, uint64_t image, uint64_t fn) noexcept -> bool {
	static const uint8_t Template[CaveSize] = {
		0x48, 0x89, 0xf1,                                            // +00 mov rcx, rsi        the unit
		0x48, 0x89, 0xfa,                                            // +03 mov rdx, rdi        the first-hand item
		0x49, 0x89, 0xd8,                                            // +06 mov r8, rbx         the second-hand item
		0x4c, 0x8d, 0x4d, 0xd0,                                      // +09 lea r9, [rbp-0x30]  &v2, v1 follows
		0x44, 0x89, 0x7c, 0x24, 0x20,                                // +0d mov [rsp+0x20], r15d  5th argument: the rate before the step
		0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0,                          // +12 mov rax, fn (imm64, filled in)
		0xff, 0xd0,                                                  // +1c call rax
		0x44, 0x8b, 0xf8,                                            // +1e mov r15d, eax
		0xe9, 0, 0, 0, 0,                                            // +21 jmp BackRva (rel32)
	};
	std::memcpy(out, Template, CaveSize);
	std::memcpy(out + 0x14, &fn, sizeof(fn));
	int32_t rel = 0;
	if (!Rel32(cave + CaveSize, image + BackRva, &rel)) {
		return false;
	}
	std::memcpy(out + 0x22, &rel, sizeof(rel));
	return true;
}

// The 14 bytes written at SiteRva: jmp cave, then nops that are never run. False when the cave is out of rel32 reach.
auto BuildJump(uint8_t (&out)[SiteSize], uint64_t cave, uint64_t image) noexcept -> bool {
	int32_t rel = 0;
	if (!Rel32(image + SiteRva + 5, cave, &rel)) {
		return false;
	}
	std::memset(out, 0x90, SiteSize);
	out[0] = 0xe9;
	std::memcpy(out + 1, &rel, sizeof(rel));
	return true;
}

// One page: the cave, then its unwind data (chained to the function's), then the one-entry function table.
constexpr size_t PageSize = 0x1000;
constexpr size_t UnwindAt = 0x60;  // UNWIND_INFO header (4 bytes), then the chained RUNTIME_FUNCTION (12 bytes)
constexpr size_t TableAt = 0x70;  // the cave's own RUNTIME_FUNCTION

// Allocates the page within rel32 reach of the whole image: probes upward from the end of the image in 64 KB steps.
// Null when none is free or the image header is not a PE's.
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

// --- the hook ---------------------------------------------------------------------------------------------------------

using GetStatFn = int32_t (*)(void* unit, int32_t stat, int32_t layer) noexcept;
using SwingFn = void* (*)(void* unit) noexcept;
GetStatFn g_getStat = nullptr;
SwingFn g_swing = nullptr;
uintptr_t g_exe = 0;  // trace diagnostics only
volatile LONG g_baseline = 0;  // dwbaseline, or `dw-baseline 1` under dwtrace: D2R's own average
bool g_trace = false;  // dwtrace
bool g_bodyHooked = false;
thread_local char t_line[300] = "";  // the trace line waiting for the final rate, when the body hook is in

using SkillFn = void (*)(void* unit, int32_t* weapsel, int32_t* id) noexcept;

// The used skill: unit+0x100 -> skill list, +0x18 -> the used skill, [0] -> its skills.txt record: weapsel is the byte at +0x208, the
// skill id (for the trace only) the word at +0. Both -1 when any link is null.
void UsedSkill(void* unit, int32_t* weapsel, int32_t* id) noexcept {
	const auto at = [](const void* p, uint64_t off) { return *reinterpret_cast<void* const*>(static_cast<const uint8_t*>(p) + off); };
	void* list = unit != nullptr ? at(unit, 0x100) : nullptr;
	void* skill = list != nullptr ? at(list, 0x18) : nullptr;
	void* record = skill != nullptr ? at(skill, 0) : nullptr;
	*weapsel = record != nullptr ? *(static_cast<const uint8_t*>(record) + WeapselOffset) : -1;
	*id = record != nullptr ? *reinterpret_cast<const uint16_t*>(record) : -1;
}
SkillFn g_skill = UsedSkill;

// The fields D2R's hand chooser reads for a weapsel 3 skill (dwtrace only): 0x34b000 sends weapsel 3 to 0x345060, which returns the
// second hand when the animation has passed its first action frame. 0x345060 reads unit+0x128 bit 26, unit+0x40 (the action-frame
// table), the current frame unit+0x4c (>> 8, parity picks the hand when bit 26 is set) and unit+0x5c (>> 8) against the next action
// frame (0x33ad00). Logged for mode 18 so the run shows the frame the rate function is called at: the hand is `first` when it is
// called at the start of the animation.
void LogHandFields(const void* unit, int32_t mode) noexcept {
	const auto* u = static_cast<const uint8_t*>(unit);
	const uint32_t flags = *reinterpret_cast<const uint32_t*>(u + 0x128);
	const void* table = *reinterpret_cast<void* const*>(u + 0x40);
	plog::Info("dualwield: hand: unit=%p mode=%d bit26=%u table=%s frame4c=%d total48=%d frame5c=%d", unit, mode, (flags >> 26) & 1u,
	           table != nullptr ? "set" : "null", *reinterpret_cast<const int32_t*>(u + 0x4c) >> 8, *reinterpret_cast<const int32_t*>(u + 0x48) >> 8,
	           *reinterpret_cast<const int32_t*>(u + 0x5c) >> 8);
}

// Called by the cave with the unit, the two hand items, &v2 (v1 follows it) and the rate before the step. Never null-dereferences an item.
auto Hook(void* unit, void* first, void* second, const int32_t* v, int32_t base) noexcept -> int32_t {
	const int32_t v2 = v[0];
	const int32_t v1 = v[1];
	const int32_t avg = D2rAverage(v1, v2);
	const bool baseline = g_baseline != 0;
	int32_t weapsel = -1;
	int32_t skillId = -1;
	if (unit != nullptr && g_skill != nullptr) {
		g_skill(unit, &weapsel, &skillId);
	}
	if (unit == nullptr || first == nullptr || second == nullptr || g_getStat == nullptr || g_swing == nullptr) {
		// the null guard: a monster with an empty hand. 1.09d skips the step, so the rate stays `base`; D2R's own value is base for
		// weapsel 0 and 1 and the average above (dwbaseline).
		if (g_trace && unit != nullptr) {
			plog::Info("dualwield: empty hand: unit=%p type=%d mode=%d first=%p second=%p base=%d", unit, *reinterpret_cast<const int32_t*>(unit),
			           *reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(unit) + 0xc), first, second, base);
		}
		return baseline ? D2rValue(weapsel, base, avg) : base;
	}
	const void* swinging = g_swing(unit);
	// null: weapsel 4 (the kicks, the dragon skills), where D2R's getter has no item and 1.09d takes the right hand
	const Hand swing = swinging == nullptr || swinging == first ? Hand::First : swinging == second ? Hand::Second : Hand::None;
	const int32_t a = g_getStat(first, AttackRateStat, 0);
	const int32_t b = g_getStat(second, AttackRateStat, 0);
	const int32_t out = baseline ? D2rValue(weapsel, base, avg) : Rate(swing, v1, v2, a, b);
	if (g_trace) {
		const int32_t type = *reinterpret_cast<const int32_t*>(unit);
		const int32_t mode = *reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(unit) + 0xc);
		std::snprintf(t_line, sizeof(t_line), "dualwield: unit=%p type=%d mode=%d swing=%s ws=%d sk=%d A=%d B=%d v1=%d v2=%d avg=%d base=%d out=%d%s", unit,
		              type, mode, swing == Hand::First ? "first" : swing == Hand::Second ? "second" : "none", weapsel, skillId, a, b, v1, v2, avg,
		              base, out, baseline ? " baseline" : "");
		if (!g_bodyHooked) {
			plog::Info("%s final=?", t_line);
			t_line[0] = '\0';
		}
		if (mode == 0x12) {
			LogHandFields(unit, mode);
		}
	}
	return out;
}

// The entries of the exe functions the trace calls (dwtrace only), byte-checked before the first call.
constexpr uint64_t InventoryRva = 0x34a360;  // the unit's inventory: (unit, file, line)
constexpr uint64_t SlotItemRva = 0x3885e0;  // (inventory, slot): the item the step reads as slot 5 or 6
constexpr uint64_t ItemUsableRva = 0x36ad20;  // 0 when the item is broken (flag 0x100) or its requirements are not met (0x4000)
constexpr uint64_t ItemTypeRva = 0x373890;  // (item, 0x2d): is it a weapon
constexpr uint64_t DualClassRva = 0x3484e0;
constexpr uint64_t StateTestRva = 0x336250;
constexpr uint64_t InventoryFileRva = 0x1d007c0;  // the assert file string the step passes to the inventory getter, with line 0xf4c
const uint8_t InventoryEntry[16] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xf1, 0x48, 0x85, 0xc9};
const uint8_t SlotItemEntry[16] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83};
const uint8_t ItemUsableEntry[16] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0x48, 0x85, 0xc9, 0x0f, 0x84, 0xc5, 0x00};
const uint8_t ItemTypeEntry[16] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57};
const uint8_t DualClassEntry[16] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0xe8, 0x22, 0x00, 0x00, 0x00, 0x85, 0xc0};
const uint8_t StateTestEntry[16] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0xe8, 0x82, 0x3e, 0x01, 0x00, 0x0f, 0xb6};
const Site TraceSites[6] = {
	{InventoryRva, InventoryEntry, sizeof(InventoryEntry), "the inventory getter"},
	{SlotItemRva, SlotItemEntry, sizeof(SlotItemEntry), "the slot item getter"},
	{ItemUsableRva, ItemUsableEntry, sizeof(ItemUsableEntry), "the item usable test"},
	{ItemTypeRva, ItemTypeEntry, sizeof(ItemTypeEntry), "the item type test"},
	{DualClassRva, DualClassEntry, sizeof(DualClassEntry), "the dual-wield class test"},
	{StateTestRva, StateTestEntry, sizeof(StateTestEntry), "the state test"},
};
bool g_traceCalls = false;  // the six entries above matched

// One line for the two hand slots as the step reads them (0x3885e0(inventory, 5 or 6)): the pointer, whether it passes the usable
// test (0x36ad20) and the weapon type test (0x373890(item, 0x2d)), the item flags [[item+0x10]+0x18], the GUID [item+8]; and the
// inventory's current-weapon GUID [inventory+0x38]. Slot 5 null: that GUID matches no hand. flags & 0x4000: requirements not met.
void LogSlots(void* unit) noexcept {
	const auto* exe = reinterpret_cast<const uint8_t*>(g_exe);
	void* inv = reinterpret_cast<void* (*)(void*, const void*, int32_t)>(g_exe + InventoryRva)(unit, exe + InventoryFileRva, 0xf4c);
	if (inv == nullptr) {
		plog::Info("dualwield: slots: unit=%p inv=null", unit);
		return;
	}
	const uint32_t current = *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(inv) + 0x38);
	char text[2][160];
	for (int32_t slot = 5; slot <= 6; ++slot) {
		void* item = reinterpret_cast<void* (*)(void*, uint8_t)>(g_exe + SlotItemRva)(inv, static_cast<uint8_t>(slot));
		if (item == nullptr) {
			std::snprintf(text[slot - 5], sizeof(text[0]), "s%d=null", slot);
			continue;
		}
		const int32_t usable = reinterpret_cast<int32_t (*)(const void*)>(g_exe + ItemUsableRva)(item);
		const int32_t weapon = reinterpret_cast<int32_t (*)(const void*, int32_t)>(g_exe + ItemTypeRva)(item, 0x2d);
		const void* data = *reinterpret_cast<void* const*>(static_cast<const uint8_t*>(item) + 0x10);
		const uint32_t flags = data != nullptr ? *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(data) + 0x18) : 0xffffffffu;
		const uint32_t guid = *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(item) + 8);
		std::snprintf(text[slot - 5], sizeof(text[0]), "s%d=%p ok=%d t2d=%d flags=%08x guid=%08x", slot, item, usable, weapon, flags, guid);
	}
	plog::Info("dualwield: slots: unit=%p inv=%p cur=%08x %s %s", unit, inv, current, text[0], text[1]);
}

using BodyFn = uint64_t (*)(void* unit, void* a2, uint64_t a3) noexcept;
BodyFn g_originalBody = nullptr;

// The rate function's body (after its null test): runs it, then logs the line the cave's hook prepared with the stored rate.
auto TraceBody(void* unit, void* a2, uint64_t a3) noexcept -> uint64_t {
	t_line[0] = '\0';
	const uint64_t r = g_originalBody(unit, a2, a3);
	if (t_line[0] != '\0') {
		plog::Info("%s final=%d", t_line, *reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(unit) + 0x54));
		t_line[0] = '\0';
	} else {
		// an attack-mode rate that did not reach the averaging step: tells why a swing has no dualwield line
		const int32_t type = *reinterpret_cast<const int32_t*>(unit);
		const int32_t mode = *reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(unit) + 0xc);
		if (type == 0 && (mode == 7 || mode == 8 || mode == 11 || mode == 12 || mode == 15 || mode == 0x12)) {
			int32_t ws = -1;
			int32_t sk = -1;
			if (g_skill != nullptr) {
				g_skill(unit, &ws, &sk);
			}
			// why: the conditions in front of the step (0x3484e0: dual-wield class and no shifted state; 0x336250: the state test), then
			// both hand slots as the step reads them. Only when the entries of the called functions passed their byte check.
			const int32_t final = *reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(unit) + 0x54);
			if (g_exe != 0 && g_traceCalls) {
				const int32_t canDual = reinterpret_cast<uint8_t (*)(void*)>(g_exe + DualClassRva)(unit);
				const int32_t stateHit = reinterpret_cast<int32_t (*)(void*)>(g_exe + StateTestRva)(unit);
				const void* item = g_swing != nullptr ? g_swing(unit) : nullptr;
				plog::Info("dualwield: no averaging step: unit=%p type=%d mode=%d ws=%d sk=%d dual=%d state=%d swing=%p final=%d", unit, type, mode, ws, sk,
				           canDual, stateHit, item, final);
				LogSlots(unit);
			} else {
				plog::Info("dualwield: no averaging step: unit=%p type=%d mode=%d ws=%d sk=%d final=%d", unit, type, mode, ws, sk, final);
			}
		}
	}
	return r;
}

// `dw-baseline 0|1` (dwtrace only): switches the cave between 1.09d's rule and D2R's own value while the game runs, so one
// session measures both with the same character and weapons.
auto BaselineCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	(void)userData;
	if (command == nullptr || command->args == nullptr) {
		return D2RL::ConsoleCommandResult::InvalidArguments;
	}
	InterlockedExchange(&g_baseline, std::strtol(command->args, nullptr, 10) != 0 ? 1 : 0);
	plog::Info("dualwield: dw-baseline %s", g_baseline != 0 ? "on (D2R's own value)" : "off (1.09d's rule)");
	return D2RL::ConsoleCommandResult::Handled;
}

}  // namespace dual_wield

void InstallDualWield(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace dual_wield;
	const uintptr_t exe = context->exeBase;
	const auto* image = reinterpret_cast<const uint8_t*>(exe);
	if (image == nullptr) {
		std::snprintf(report, size, "FAILED: no exe image, nothing changed");
		return;
	}
	int bad = -1;
	if (!ImageMatches(image, &bad)) {
		std::snprintf(report, size, "FAILED: bytes differ at exe+0x%llx (%s), left unpatched",
		              static_cast<unsigned long long>(Sites[bad].rva), Sites[bad].what);
		return;
	}
	g_getStat = reinterpret_cast<GetStatFn>(exe + GetStatRva);
	g_swing = reinterpret_cast<SwingFn>(exe + SwingRva);
	g_exe = exe;
	g_trace = off_switch::Off("dwtrace");
	g_baseline = off_switch::Off("dwbaseline") ? 1 : 0;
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
	uint8_t jump[SiteSize];
	if (!BuildCave(cave, reinterpret_cast<uint64_t>(page), exe, reinterpret_cast<uint64_t>(&Hook)) ||
	    !BuildJump(jump, reinterpret_cast<uint64_t>(page), exe)) {
		release(nullptr);
		std::snprintf(report, size, "FAILED: the cave at %p is out of rel32 reach of the exe, left unpatched", static_cast<void*>(page));
		return;
	}
	std::memcpy(page, cave, CaveSize);

	// Unwind data chained to the function's, when the exe has any for it: UNW_FLAG_CHAININFO, no prolog, no codes
	RUNTIME_FUNCTION* table = nullptr;
	DWORD64 unwindBase = 0;
	const RUNTIME_FUNCTION* parent = RtlLookupFunctionEntry(exe + SiteRva, &unwindBase, nullptr);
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
		plog::Warn("dualwield: could not register the cave's unwind data");
		table = nullptr;
	}
	if (!context->PatchBytes(SiteRva, Average, sizeof(Average), jump, sizeof(jump))) {
		release(table);
		std::snprintf(report, size, "FAILED: could not write the jump at exe+0x%llx, cave freed, left unpatched",
		              static_cast<unsigned long long>(SiteRva));
		return;
	}
	// open the gate last: with the jump in, every skill that reaches the step goes through the cave
	if (!context->PatchBytes(GateJaRva, GateJa, sizeof(GateJa), GateJmp, sizeof(GateJmp))) {
		if (context->PatchBytes(SiteRva, jump, sizeof(jump), Average, sizeof(Average))) {
			release(table);
			std::snprintf(report, size, "FAILED: could not open the weapsel gate at exe+0x%llx, jump put back, cave freed, left unpatched",
			              static_cast<unsigned long long>(GateJaRva));
		} else {
			std::snprintf(report, size, "FAILED: could not open the weapsel gate at exe+0x%llx and could not put the jump back; the cave stays",
			              static_cast<unsigned long long>(GateJaRva));
		}
		return;
	}
	if (g_trace) {
		g_traceCalls = true;
		for (const Site& site : TraceSites) {
			if (std::memcmp(image + site.rva, site.bytes, site.size) != 0) {
				g_traceCalls = false;
				plog::Warn("dualwield: trace: bytes differ at exe+0x%llx (%s), the miss trace calls nothing", static_cast<unsigned long long>(site.rva), site.what);
			}
		}
		g_bodyHooked = context->InstallInlineHook(RateBodyRva, RateBody, sizeof(RateBody), TraceBody, &g_originalBody);
		const bool command = context->RegisterConsoleCommand("dw-baseline", BaselineCommand, "Test only: dw-baseline 0|1 switches the dual-wield rate between 1.09d's rule (0) and D2R's own value (1) (dwtrace).");
		plog::Info("dualwield: trace on, body hook %s, dw-baseline %s", g_bodyHooked ? "in" : "FAILED (final rate not logged)", command ? "registered" : "FAILED");
	}
	std::snprintf(report, size, "on: the dual-wield rate is v_swing - A + trunc(s/2) as 1.09d for every attack%s (cave %p, jump at exe+0x%llx, gate opened at exe+0x%llx, unwind %s)%s",
	              g_baseline != 0 ? " [dwbaseline: D2R's own value, for comparison]" : "", static_cast<void*>(page),
	              static_cast<unsigned long long>(SiteRva), static_cast<unsigned long long>(GateJaRva), table != nullptr ? "registered" : "none", g_trace ? ", tracing" : "");
}
