// wereform: a werewolf's and a werebear's attack speed as 1.09d computes it (#31). Design and every address: docs/research/
// wereform-frames-31.md (PR #191) and the "Corrected build plan" comment on issue #31.
//
// D2R's rate function (0x350b40) has a were-form block at 0x3514c3, entered when the unit is a player (type 0), is in a state with
// `meleeonly` (mask 0x27: only `wolf` and `bear` in the merged states.txt) and unit[0x128] & 8. Two things differ from 1.09d there:
//   1. the rate cap: R is clamped to 15..250 for such a unit (`mov edx,0xfa` at 0x351465, the immediate at 0x351466); 1.09d clamps
//      every unit to 15..175. The byte becomes 0xaf (175).
//   2. the speed: 1.09d's weapon-frames function N = (DF<<8) / (((100 + stat93 + stat0x44) * DS) / 100) (19 with empty hands) counts a
//      weapon's IAS and speed a second time, linearly and outside the clamp, and the form's speed is ((W<<8) / N) * R / 100.
//      D2R gives the form `Q = R * DS / 100` and `W * Q / DF` (+1), the weapon counted once, in R, and the Druid's own empty-hand record
//      (16 frames) where 1.09d uses 19.
// W is the form record's attack frames (wolf/bear, mode 4, [rdi+8]), DF and DS the Druid record's frames and speed ([rax+8], [rax+0xc]),
// R the clamped rate (r15d before `imul r15d,[rax+0xc]` at 0x351535). The 102 bytes 0x351531..0x351596 (the ratio override, the +1
// correction and the assert that no longer holds) become `jmp cave / nops`. The cave (31 bytes) passes the unit, the form record, the
// Druid record and R to Hook(), moves the result into edi and jumps to 0x351597 (`mov ebx,0x7fff`, the clamp of the stored speed).
// Nothing past 0x351597 reads a register the removed code set, apart from edi, r14 (0) and rsi.
//
// The swing weapon is what 1.09d's 10434(unit, 0) returns for a Druid: the first of the right hand (inventory slot 5) and then the
// left (slot 6) that is usable (0x36ad20: not flagged NOEQUIP) and of item type 45 (`weap`; 0x373890(item, 0x2d): a shield is not).
// Its stat 93 holds all of swing1, swing2 and swing3 in the merge; stat 0x44 is -(weapons.txt speed). With no weapon N is 19.
// GetStat is the same call the rate function makes for the unit (0x2f5020).
//
// Guarded case: a weapon whose denominator or N comes out as zero or negative would divide by zero (1.09d would fault); there Hook()
// returns D2R's own value for the swing.
//
// Open item: 1.09d's numerator is unit[0x54], which may be the previous mode's frames on the first swing out of another mode; Hook()
// logs the stored value (prevrate) under wftrace; D2R's own [unit+0x54] is its previous rate, so that cannot settle the item. W stays the numerator here.
//
// Install order: allocate the cave near the exe, write it, make it executable, register its unwind data (chained to the function's),
// write the jump, then the cap byte (if that is refused the jump is put back and the cave freed). Fail closed: the sites below and
// the entries of the five functions the cave's Hook calls are byte-checked first, and PatchBytes checks the bytes it replaces again.
//
// Test words in 09-rules-off.txt (the game check turns them on):
//   wftrace      logs every were-form speed (unit, mode, W, DF, DS, R, the weapon's stats, N, the result, D2R's own value, the speed the
//                unit held before)
//   wfbaseline   with wftrace: the cave runs but returns D2R's own value, and the cap byte is left at 0xfa: D2R as shipped, to compare
#include <D2RLPlugin/api.h>

#include "log.h"
#include "near_alloc.h"
#include "off_switch.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace wereform {

constexpr uint64_t CapRva = 0x351466;        // the immediate of `mov edx,0xfa`
constexpr uint64_t SiteRva = 0x351531;       // the ratio block replaced
constexpr uint64_t BackRva = 0x351597;       // `mov ebx,0x7fff`
constexpr uint64_t InventoryRva = 0x34a360;  // inventory of a unit (unit, source file, line)
constexpr uint64_t SlotRva = 0x3885e0;       // item in a body slot (inventory, slot)
constexpr uint64_t UsableRva = 0x36ad20;     // item is non-null and not NOEQUIP
constexpr uint64_t TypeRva = 0x373890;       // item is of type (item, type)
constexpr uint64_t GetStatRva = 0x2f5020;    // GetStat(unit, stat, layer)
constexpr uint64_t FileLeaRva = 0x350b82;    // `lea r13,[rip+rel]`: the source-file string the function passes to the inventory getter
constexpr uint64_t FileLeaNext = 0x350b89;
constexpr size_t CaveSize = 31;
constexpr size_t SiteSize = 102;
constexpr uint8_t CapOld = 0xfa;
constexpr uint8_t CapNew = 0xaf;
constexpr int32_t FasterAttack = 93;
constexpr int32_t AttackRate = 0x44;
constexpr int32_t WeaponType = 0x2d;     // item type 45: weap
constexpr int32_t EmptyHandFrames = 19;  // 1.09d's constant with no weapon (D2R's DZA1HTH has 16)
constexpr int32_t RightHand = 5;
constexpr int32_t LeftHand = 6;

struct Site {
	uint64_t rva;
	const uint8_t* bytes;
	size_t size;
	const char* what;
};

extern const uint8_t CapCode[13];
extern const uint8_t Gate[156];
extern const uint8_t Block[SiteSize];
extern const uint8_t ReturnPoint[5];
extern const uint8_t FileLea[7];
extern const uint8_t InventoryEntry[16];
extern const uint8_t SlotEntry[16];
extern const uint8_t UsableEntry[12];
extern const uint8_t TypeEntry[16];
extern const uint8_t GetStatThunk[2];
extern const uint8_t CapByte[1];
extern const uint8_t CapPatched[1];
extern const Site Sites[10];

// mov eax,0xaf / mov edx,0xfa / cmovne eax,edx: the cap 175, or 250 for a were-form
const uint8_t CapCode[13] = {
	0xb8, 0xaf, 0x00, 0x00, 0x00, 0xba, 0xfa, 0x00, 0x00, 0x00, 0x0f, 0x45, 0xc2,
};
// cmp [rsi],r14d / jne / mov edx,0x27 / call meleeonly / call 0x336090 (the form flag) / the record fetches for mode 4 and mode 7
const uint8_t Gate[156] = {
	0x44, 0x39, 0x36, 0x0f, 0x85, 0xf9, 0x00, 0x00, 0x00, 0xba, 0x27, 0x00, 0x00, 0x00, 0x48,
	0x8b, 0xce, 0xe8, 0xd5, 0x4d, 0xfe, 0xff, 0x85, 0xc0, 0x0f, 0x84, 0xe4, 0x00, 0x00, 0x00,
	0x48, 0x8b, 0xce, 0xe8, 0xd5, 0x4b, 0xfe, 0xff, 0x85, 0xc0, 0x0f, 0x84, 0xd4, 0x00, 0x00,
	0x00, 0x0f, 0xb6, 0x9e, 0xbd, 0x01, 0x00, 0x00, 0x41, 0xb8, 0x8e, 0x0f, 0x00, 0x00, 0x49,
	0x8b, 0xd5, 0x48, 0x8b, 0xce, 0xe8, 0x85, 0x8e, 0xff, 0xff, 0x44, 0x8b, 0x4d, 0x30, 0x41,
	0xb8, 0x04, 0x00, 0x00, 0x00, 0x8b, 0x55, 0xcc, 0x48, 0x8b, 0xce, 0x88, 0x5c, 0x24, 0x28,
	0x48, 0x89, 0x44, 0x24, 0x20, 0xe8, 0xb7, 0x24, 0x09, 0x00, 0x0f, 0xb6, 0x9e, 0xbd, 0x01,
	0x00, 0x00, 0x41, 0xb8, 0x90, 0x0f, 0x00, 0x00, 0x49, 0x8b, 0xd5, 0x48, 0x8b, 0xce, 0x48,
	0x8b, 0xf8, 0xe8, 0x4c, 0x8e, 0xff, 0xff, 0x44, 0x8b, 0x0e, 0x41, 0xb8, 0x07, 0x00, 0x00,
	0x00, 0x8b, 0x56, 0x04, 0x48, 0x8b, 0xce, 0x88, 0x5c, 0x24, 0x28, 0x48, 0x89, 0x44, 0x24,
	0x20, 0xe8, 0x7f, 0x24, 0x09, 0x00,
};
// mov r10d,[rdi+8] / imul r15d,[rax+0xc] / ... the ratio override, the +1 correction and the assert, up to 0x351596
const uint8_t Block[SiteSize] = {
	0x44, 0x8b, 0x57, 0x08, 0x44, 0x0f, 0xaf, 0x78, 0x0c, 0x44, 0x8b, 0x40, 0x08, 0xb8, 0x1f,
	0x85, 0xeb, 0x51, 0x41, 0xf7, 0xe7, 0x41, 0x8b, 0xc2, 0x41, 0xc1, 0xe2, 0x08, 0x44, 0x8b,
	0xca, 0x33, 0xd2, 0x41, 0xc1, 0xe9, 0x05, 0x41, 0x0f, 0xaf, 0xc1, 0x41, 0xf7, 0xf0, 0x33,
	0xd2, 0x41, 0xc1, 0xe0, 0x08, 0x8b, 0xf8, 0x41, 0x8b, 0xc0, 0x41, 0xf7, 0xf1, 0x33, 0xd2,
	0x8b, 0xc8, 0x41, 0x8b, 0xc2, 0xf7, 0xf7, 0x3b, 0xc8, 0x7d, 0x02, 0xff, 0xc7, 0x33, 0xd2,
	0x41, 0x8b, 0xc2, 0xf7, 0xf7, 0x3b, 0xc8, 0x74, 0x12, 0x48, 0x8d, 0x4d, 0x18, 0x44, 0x88,
	0x75, 0x18, 0xe8, 0x4e, 0x4f, 0xff, 0xff, 0x84, 0xc0, 0x74, 0x01, 0xcc,
};
const uint8_t ReturnPoint[5] = {0xbb, 0xff, 0x7f, 0x00, 0x00};  // mov ebx,0x7fff
const uint8_t FileLea[7] = {0x4c, 0x8d, 0x2d, 0x37, 0xfc, 0x9a, 0x01};  // lea r13,[rip+0x19afc37]
const uint8_t InventoryEntry[16] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xf1, 0x48, 0x85, 0xc9};
const uint8_t SlotEntry[16] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83};
const uint8_t UsableEntry[12] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0x48, 0x85, 0xc9};
const uint8_t TypeEntry[16] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57};
const uint8_t GetStatThunk[2] = {0xff, 0x25};  // jmp [rip+rel32]
const uint8_t CapByte[1] = {CapOld};
const uint8_t CapPatched[1] = {CapNew};

const Site Sites[10] = {
	{0x351460, CapCode, sizeof(CapCode), "the were-form cap"},
	{0x351495, Gate, sizeof(Gate), "the were-form gate and the two record fetches"},
	{SiteRva, Block, sizeof(Block), "the ratio block being replaced"},
	{BackRva, ReturnPoint, sizeof(ReturnPoint), "the return point"},
	{FileLeaRva, FileLea, sizeof(FileLea), "the source-file string"},
	{InventoryRva, InventoryEntry, sizeof(InventoryEntry), "the inventory getter"},
	{SlotRva, SlotEntry, sizeof(SlotEntry), "the body-slot getter"},
	{UsableRva, UsableEntry, sizeof(UsableEntry), "the usable-item test"},
	{TypeRva, TypeEntry, sizeof(TypeEntry), "the item-type test"},
	{GetStatRva, GetStatThunk, sizeof(GetStatThunk), "the GetStat thunk"},
};

// Which check failed: the index into Sites; -1 when all hold. `image` is the loaded exe.
auto ImageMatches(const uint8_t* image, int* bad) noexcept -> bool {
	for (int i = 0; i < 10; ++i) {
		if (std::memcmp(image + Sites[i].rva, Sites[i].bytes, Sites[i].size) != 0) {
			*bad = i;
			return false;
		}
	}
	return true;
}

// --- the rule ---------------------------------------------------------------------------------------------------------

// 1.09d's weapon attack frames N: (DF << 8) / (((100 + s93 + s44) * DS) / 100), signed integer division at each step; 19 with no
// weapon. 0 when the divisions would fault or give a non-positive N.
auto WeaponFrames(int32_t df, int32_t ds, bool hasWeapon, int32_t s93, int32_t s44) noexcept -> int32_t {
	if (!hasWeapon) {
		return EmptyHandFrames;
	}
	const int32_t denom = ((100 + s93 + s44) * ds) / 100;
	if (denom == 0) {
		return 0;
	}
	const int32_t n = (df << 8) / denom;
	return n > 0 ? n : 0;
}

// D2R's own value: Q = R * DS / 100, speed = W * Q / DF, plus one when (DF << 8) / Q is below (W << 8) / speed (0x351531..0x351578).
auto D2rSpeed(uint32_t w, uint32_t df, uint32_t ds, uint32_t r) noexcept -> uint32_t {
	const uint32_t q = r * ds / 100;
	if (q == 0 || df == 0) {
		return 0;
	}
	uint32_t speed = w * q / df;
	if (speed != 0 && (df << 8) / q < (w << 8) / speed) {
		++speed;
	}
	return speed;
}

// The form's speed as 1.09d: ((W << 8) / N) * R / 100, unsigned. D2R's value when N cannot be worked out.
auto ClassicSpeed(uint32_t w, uint32_t df, uint32_t ds, uint32_t r, bool hasWeapon, int32_t s93, int32_t s44) noexcept -> uint32_t {
	const int32_t n = WeaponFrames(static_cast<int32_t>(df), static_cast<int32_t>(ds), hasWeapon, s93, s44);
	if (n <= 0) {
		return D2rSpeed(w, df, ds, r);
	}
	return ((w << 8) / static_cast<uint32_t>(n)) * r / 100;
}

// --- the cave -----------------------------------------------------------------------------------------------------------

auto Rel32(uint64_t next, uint64_t target, int32_t* out) noexcept -> bool {
	const int64_t delta = static_cast<int64_t>(target) - static_cast<int64_t>(next);
	if (delta < INT32_MIN || delta > INT32_MAX) {
		return false;
	}
	*out = static_cast<int32_t>(delta);
	return true;
}

// The cave for a cave at address `cave`, the exe at `image` and the function `fn` (Hook below). False when the rel32 does not fit.
auto BuildCave(uint8_t (&out)[CaveSize], uint64_t cave, uint64_t image, uint64_t fn) noexcept -> bool {
	static const uint8_t Template[CaveSize] = {
		0x48, 0x89, 0xf1,                     // +00 mov rcx, rsi      the unit
		0x48, 0x89, 0xfa,                     // +03 mov rdx, rdi      the form's record
		0x49, 0x89, 0xc0,                     // +06 mov r8, rax       the Druid's record
		0x45, 0x89, 0xf9,                     // +09 mov r9d, r15d     R
		0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0,   // +0c mov rax, fn (imm64, filled in)
		0xff, 0xd0,                           // +16 call rax
		0x89, 0xc7,                           // +18 mov edi, eax
		0xe9, 0, 0, 0, 0,                     // +1a jmp BackRva (rel32)
	};
	std::memcpy(out, Template, CaveSize);
	std::memcpy(out + 0x0e, &fn, sizeof(fn));
	int32_t rel = 0;
	if (!Rel32(cave + CaveSize, image + BackRva, &rel)) {
		return false;
	}
	std::memcpy(out + 0x1b, &rel, sizeof(rel));
	return true;
}

// The 102 bytes written at SiteRva: jmp cave, then nops that are never run. False when the cave is out of rel32 reach.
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

constexpr size_t PageSize = near_alloc::PageSize;
constexpr size_t UnwindAt = 0x60;  // UNWIND_INFO header (4 bytes), then the chained RUNTIME_FUNCTION (12 bytes)
constexpr size_t TableAt = 0x70;   // the cave's own RUNTIME_FUNCTION

// --- the hook ---------------------------------------------------------------------------------------------------------

using GetStatFn = int32_t (*)(void* unit, int32_t stat, int32_t layer) noexcept;
using InventoryFn = void* (*)(void* unit, const void* file, int32_t line) noexcept;
using SlotFn = void* (*)(void* inventory, int32_t slot) noexcept;
using UsableFn = int32_t (*)(void* item) noexcept;
using TypeFn = int32_t (*)(void* item, int32_t type) noexcept;
GetStatFn g_getStat = nullptr;
InventoryFn g_inventory = nullptr;
SlotFn g_slot = nullptr;
UsableFn g_usable = nullptr;
TypeFn g_type = nullptr;
const void* g_file = nullptr;  // the source-file string the inventory getter is given (assertions only)
volatile LONG g_baseline = 0;  // wfbaseline
bool g_trace = false;          // wftrace

// The Druid's swing weapon as 1.09d's 10434(unit, 0): the first of the right and left hand that is usable and a weapon. Null for none.
auto SwingWeapon(void* unit) noexcept -> void* {
	void* inventory = g_inventory(unit, g_file, 0);
	if (inventory == nullptr) {
		return nullptr;
	}
	for (const int32_t slot : {RightHand, LeftHand}) {
		void* item = g_slot(inventory, slot);
		if (item != nullptr && g_usable(item) != 0 && g_type(item, WeaponType) != 0) {
			return item;
		}
	}
	return nullptr;
}

// Called by the cave with the unit, the form's record, the Druid's record and R. Returns the speed for edi.
auto Hook(void* unit, const void* form, const void* druid, int32_t rate) noexcept -> int32_t {
	const auto word = [](const void* p, uint64_t off) { return *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(p) + off); };
	const uint32_t w = word(form, 8);
	const uint32_t df = word(druid, 8);
	const uint32_t ds = word(druid, 0xc);
	const uint32_t r = static_cast<uint32_t>(rate);
	const uint32_t own = D2rSpeed(w, df, ds, r);
	void* weapon = SwingWeapon(unit);
	const int32_t s93 = weapon != nullptr ? g_getStat(weapon, FasterAttack, 0) : 0;
	const int32_t s44 = weapon != nullptr ? g_getStat(weapon, AttackRate, 0) : 0;
	const uint32_t out = g_baseline != 0 ? own : ClassicSpeed(w, df, ds, r, weapon != nullptr, s93, s44);
	if (g_trace) {
		plog::Info("wereform: unit=%p mode=%d W=%u DF=%u DS=%u R=%u weapon=%d s93=%d s44=%d N=%d out=%u d2r=%u prevrate=%d%s", unit,
		           static_cast<int32_t>(word(unit, 0xc)), w, df, ds, r, weapon != nullptr ? 1 : 0, s93, s44,
		           WeaponFrames(static_cast<int32_t>(df), static_cast<int32_t>(ds), weapon != nullptr, s93, s44), out, own,
		           static_cast<int32_t>(word(unit, 0x54)), g_baseline != 0 ? " baseline" : "");
	}
	return static_cast<int32_t>(out);
}

}  // namespace wereform

void InstallWereform(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace wereform;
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
	g_inventory = reinterpret_cast<InventoryFn>(exe + InventoryRva);
	g_slot = reinterpret_cast<SlotFn>(exe + SlotRva);
	g_usable = reinterpret_cast<UsableFn>(exe + UsableRva);
	g_type = reinterpret_cast<TypeFn>(exe + TypeRva);
	int32_t fileRel = 0;
	std::memcpy(&fileRel, image + FileLeaRva + 3, sizeof(fileRel));
	g_file = image + FileLeaNext + fileRel;
	g_trace = off_switch::Off("wftrace");
	g_baseline = off_switch::Off("wfbaseline") ? 1 : 0;
	uint8_t* page = near_alloc::Allocate(exe);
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
		plog::Warn("wereform: could not register the cave's unwind data");
		table = nullptr;
	}
	if (!context->PatchBytes(SiteRva, Block, sizeof(Block), jump, sizeof(jump))) {
		release(table);
		std::snprintf(report, size, "FAILED: could not write the jump at exe+0x%llx, cave freed, left unpatched",
		              static_cast<unsigned long long>(SiteRva));
		return;
	}
	bool capped = false;
	if (g_baseline == 0) {
		if (!context->PatchBytes(CapRva, CapByte, sizeof(CapByte), CapPatched, sizeof(CapPatched))) {
			if (context->PatchBytes(SiteRva, jump, sizeof(jump), Block, sizeof(Block))) {
				release(table);
				std::snprintf(report, size, "FAILED: could not lower the were-form cap at exe+0x%llx, jump put back, cave freed, left unpatched",
				              static_cast<unsigned long long>(CapRva));
			} else {
				std::snprintf(report, size, "FAILED: could not lower the were-form cap at exe+0x%llx and could not put the jump back; the cave stays",
				              static_cast<unsigned long long>(CapRva));
			}
			return;
		}
		capped = true;
	}
	std::snprintf(report, size, "on: a were-form's speed is ((W<<8)/N)*R/100 as 1.09d, cap 175%s (cave %p, jump at exe+0x%llx, cap byte at exe+0x%llx %s, unwind %s)%s",
	              g_baseline != 0 ? " [wfbaseline: D2R's own value and cap 250, for comparison]" : "", static_cast<void*>(page),
	              static_cast<unsigned long long>(SiteRva), static_cast<unsigned long long>(CapRva), capped ? "0xaf" : "left at 0xfa",
	              table != nullptr ? "registered" : "none", g_trace ? ", tracing" : "");
}
