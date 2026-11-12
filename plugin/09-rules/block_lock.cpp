// block_lock: a block as 1.09d has it, with no block lock (#36, research docs/research/block-lock-36.md).
//
// 1.09d starts a block whenever the hit roll gave "blocked": the only thing that holds a second block back is the mode gate
// (a unit in block or get-hit refuses a new request), so a unit blocks again as soon as the block animation has ended. The
// gate also refuses a requested block while the unit is in kick (mode 0xc), in a sequence (0x12) unless the skill is
// Inferno (41), Arctic Blast (230) or Blade Fury (266), in skill-1 (0xd) as an Amazon (class 0) and in skill-3 (0xf) as a
// Druid (class 5).
//
// D2R 3.3 (build 93847) adds three tests to the block branch of the hit reaction 0x44a9b0 (SUnitDmg.cpp, the player
// branch, flags & 0x8010):
//   0x44ae4c  je 0x44b27d   the "ready" test: not in a hit recovery, and 10 frames since the last one ended
//   0x44ae54  jne 0x44b27d  an action keyframe is still pending ("a block does not interrupt an attack or a cast")
//   0x44ae9f  jle 0x44b27d  frame - lastblockframe must be above 15 + trunc(rawFBR / 8): the block cooldown
// The cooldown and the ready test are the block lock. The keyframe test keeps a block from cutting an action short, which
// 1.09d does for the attack and cast modes (7, 8, 10, 11), so it goes too, and a hook takes its place: it refuses a block
// in exactly the modes 1.09d's gate refuses (above). D2R's takeover test 0x42d840 then decides the other modes with the
// skill's interrupt column, as in 1.09d.
//
// This part:
//  - NOPs 0x44ae9f (the 6-byte near jump becomes 66 0f 1f 44 00 00);
//  - overwrites the 17 bytes 0x44ae49..0x44ae5a ("test sil,sil / je / test al,al / jne") with an absolute jump to a code cave
//    (the ready test goes with it) and three NOP bytes. The cave calls BlockRefused(unit) and then either jumps to
//    0x44b27d (refuse: the exit of the hit function) or to 0x44ae5a (the 0x4000 test goes on, as in D2R). rax and rcx are
//    free on both exits; the call preserves the callee-saved registers and rsp is 16-byte aligned in the body.
// All 6+17+6 bytes are compared with the dump's before anything is written; any difference leaves the part off ("failed").
//
// Test only ("bltrace" in 09-rules-off.txt): hooks the entry of 0x44a9b0 and logs every hit whose flags have 0x8010 on a
// player: the game frame, the unit's mode and class, whether a block started (stat 0x5f, D2R's last block frame, changed)
// and the frame of that start, so the game check can read the gaps between block starts. The unit's mode after the original
// call (9 is a block that started: the direct evidence) and its current skill id are logged as well.
// Test words in the off-file (all need "bltrace" to log anything; they exist so the game checks can tell builds apart):
//   "blbase"   leaves the patches out (the D2R baseline); alone the part reports "off".
//   "blready"  NOPs only the cooldown jump: D2R's ready test and keyframe test stay (a build that kept the ready test).
//   "blplain"  NOPs all three jumps, with no mode hook (the plain-NOP control: kick and sequence skills get cut short).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace block_lock {

constexpr uint64_t ReadyRva = 0x44ae4c;     // je 0x44b27d
constexpr uint64_t KeyframeRva = 0x44ae54;  // jne 0x44b27d
constexpr uint64_t CooldownRva = 0x44ae9f;  // jle 0x44b27d
constexpr uint64_t HookRva = 0x44ae49;      // test sil,sil: the first of the 17 bytes the detour overwrites
constexpr uint64_t ResumeRva = 0x44ae5a;    // mov ecx,0x4000: the 0x4000 (no reaction) test goes on from here
constexpr uint64_t RefuseRva = 0x44b27d;    // the exit of the hit function: no block
constexpr size_t HookSize = 17;
constexpr size_t CaveSize = 64;

// The bytes of build 93847 (D2RLoader_6ab3782c_dump.exe) at the three jumps and at the 17-byte range
extern const uint8_t ReadyJump[6];
const uint8_t ReadyJump[6] = {0x0f, 0x84, 0x2b, 0x04, 0x00, 0x00};
extern const uint8_t KeyframeJump[6];
const uint8_t KeyframeJump[6] = {0x0f, 0x85, 0x23, 0x04, 0x00, 0x00};
extern const uint8_t CooldownJump[6];
const uint8_t CooldownJump[6] = {0x0f, 0x8e, 0xd8, 0x03, 0x00, 0x00};
extern const uint8_t HookRange[HookSize];
const uint8_t HookRange[HookSize] = {0x40, 0x84, 0xf6, 0x0f, 0x84, 0x2b, 0x04, 0x00, 0x00,
                                         0x84, 0xc0, 0x0f, 0x85, 0x23, 0x04, 0x00, 0x00};
extern const uint8_t Nop6[6];
const uint8_t Nop6[6] = {0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00};

constexpr int32_t ClassAmazon = 0;
constexpr int32_t ClassDruid = 5;
constexpr int32_t ModeKick = 0xc;
constexpr int32_t ModeSkill1 = 0xd;
constexpr int32_t ModeSkill3 = 0xf;
constexpr int32_t ModeSequence = 0x12;
constexpr int32_t SkillInferno = 41;
constexpr int32_t SkillArcticBlast = 230;
constexpr int32_t SkillBladeFury = 266;

// True when 1.09d's gate (FUN_6fc74c90) refuses a requested block for a unit in `mode`, of class `classId`, whose current
// skill is `skillId` (`hasSkill` false: it has none). Other modes are left to D2R (4, 9 and 0x13 reach 0x42d700, which
// refuses; the rest go to the takeover test).
auto Refuses(int32_t mode, int32_t classId, bool hasSkill, int32_t skillId) noexcept -> bool {
	switch (mode) {
	case ModeKick:
		return true;
	case ModeSequence:
		return !hasSkill || (skillId != SkillInferno && skillId != SkillArcticBlast && skillId != SkillBladeFury);
	case ModeSkill1:
		return classId == ClassAmazon;
	case ModeSkill3:
		return classId == ClassDruid;
	default:
		return false;
	}
}

// The unit's current skill id, read as D2R does (0x34ba40 -> 0x33e090 -> 0x33e080): (int16)[[[unit+0x100]+0x18]]. `hasSkill`
// is false (and -1 returned) when the unit, the skill list at +0x100, the current skill at list+0x18 or the skill's data
// pointer is null.
auto CurrentSkillId(const uint8_t* unit, bool& hasSkill) noexcept -> int32_t {
	hasSkill = false;
	const uint8_t* list = nullptr;
	const uint8_t* skill = nullptr;
	const uint8_t* data = nullptr;
	if (unit == nullptr) {
		return -1;
	}
	std::memcpy(&list, unit + 0x100, sizeof(list));
	if (list == nullptr) {
		return -1;
	}
	std::memcpy(&skill, list + 0x18, sizeof(skill));
	if (skill == nullptr) {
		return -1;
	}
	std::memcpy(&data, skill, sizeof(data));
	if (data == nullptr) {
		return -1;
	}
	int16_t id = 0;
	std::memcpy(&id, data, sizeof(id));
	hasSkill = true;
	return id;
}

// The 17 bytes for 0x44ae49: jmp [rip+0] / the cave's address / three NOP bytes.
void BuildEntry(uint8_t (&out)[HookSize], const void* cave) noexcept {
	const uint8_t head[6] = {0xff, 0x25, 0, 0, 0, 0};
	std::memcpy(out, head, sizeof(head));
	std::memcpy(out + 6, &cave, sizeof(cave));
	const uint8_t tail[3] = {0x0f, 0x1f, 0x00};  // nop dword [rax]
	std::memcpy(out + 14, tail, sizeof(tail));
}

// The cave (rdi = the unit): call hook(unit); refuse when it answers true. Windows x64: 0x20 bytes of shadow space keep rsp
// aligned (the hit function's body is 16-byte aligned: 4 pushes, the return address and sub rsp,0x88).
//   +0 sub rsp,0x20 / +4 mov rcx,rdi / +7 mov rax,hook (imm at +9) / +17 call rax / +19 add rsp,0x20 / +23 test al,al / +25 jnz +12
//   +27 mov rax,resume (imm at +29) / +37 jmp rax / +39 mov rax,refuse (imm at +41) / +49 jmp rax
constexpr size_t CaveBytes = 51;
void BuildCave(uint8_t (&out)[CaveBytes], uint64_t hook, uint64_t resume, uint64_t refuse) noexcept {
	const uint8_t code[CaveBytes] = {
	    0x48, 0x83, 0xec, 0x20,                                      // sub rsp,0x20
	    0x48, 0x89, 0xf9,                                            // mov rcx,rdi
	    0x48, 0xb8, 0,    0,    0,    0,    0,    0,    0,    0,     // mov rax,hook
	    0xff, 0xd0,                                                  // call rax
	    0x48, 0x83, 0xc4, 0x20,                                      // add rsp,0x20
	    0x84, 0xc0,                                                  // test al,al
	    0x75, 0x0c,                                                  // jnz refuse
	    0x48, 0xb8, 0,    0,    0,    0,    0,    0,    0,    0,     // mov rax,resume
	    0xff, 0xe0,                                                  // jmp rax
	    0x48, 0xb8, 0,    0,    0,    0,    0,    0,    0,    0,     // mov rax,refuse
	    0xff, 0xe0,                                                  // jmp rax
	};
	std::memcpy(out, code, sizeof(code));
	std::memcpy(out + 9, &hook, sizeof(hook));
	std::memcpy(out + 29, &resume, sizeof(resume));
	std::memcpy(out + 41, &refuse, sizeof(refuse));
}

// True when `image` holds the bytes the part expects at all three jumps and at the 17-byte range (image + rva).
auto SitesMatch(const uint8_t* image) noexcept -> bool {
	return std::memcmp(image + ReadyRva, ReadyJump, sizeof(ReadyJump)) == 0 &&
	       std::memcmp(image + KeyframeRva, KeyframeJump, sizeof(KeyframeJump)) == 0 &&
	       std::memcmp(image + CooldownRva, CooldownJump, sizeof(CooldownJump)) == 0 &&
	       std::memcmp(image + HookRva, HookRange, sizeof(HookRange)) == 0;
}

}  // namespace block_lock

namespace {

using d2r::At;
using d2r::Game;
using d2r::Unit;

constexpr int UnitClassOffset = 0x4;     // unit -> class id (accessor 0x349860)
constexpr int UnitModeOffset = 0xc;      // unit -> mode (accessor 0x34ab60)
constexpr int GameFrameOffset = 0x170;   // game -> frame counter
constexpr int DamageFlagsOffset = 4;     // damage struct -> hit flags (word)
constexpr int StatLastBlock = 0x5f;      // itemstatcost 95: D2R's last block frame
constexpr int StatBlockRate = 0x66;      // itemstatcost 102: item_fasterblockrate (raw)
constexpr uint16_t BlockFlags = 0x8010;

// Entry of D2R 0x44a9b0: push rbx / push rbp / push rdi / push r14 / sub rsp,0x88 (rcx = game, r8 = the defender, r9 = the damage)
constexpr uint64_t HitReaction = 0x44a9b0;
constexpr uint8_t HitEntry[] = {0x40, 0x53, 0x55, 0x57, 0x41, 0x56, 0x48, 0x81, 0xec, 0x88, 0x00, 0x00, 0x00};

bool g_trace = false;  // "bltrace" in 09-rules-off.txt: log every block roll on a player and every refusal
bool g_base = false;   // "blbase": leave the patches out
bool g_ready = false;  // "blready": NOP the cooldown jump only
bool g_plain = false;  // "blplain": NOP all three jumps, no hook

using HitFn = uint64_t (*)(Game* game, void* arg2, Unit* unit, uint8_t* damage) noexcept;
HitFn g_original = nullptr;

// Called by the cave on every hit that reaches the keyframe test: true means no block (the unit is in a mode 1.09d's gate
// refuses). Reads the unit with the accessors' own offsets; the current skill is [[[unit+0x100]+0x18]] (accessor 0x34ba40, then 0x33e080 for the id).
auto BlockLockRefused(Unit* unit) noexcept -> bool {
	if (unit == nullptr) {
		return false;
	}
	const int32_t mode = At<int32_t>(unit, UnitModeOffset);
	const int32_t classId = At<int32_t>(unit, UnitClassOffset);
	bool hasSkill = false;
	const int32_t skillId = block_lock::CurrentSkillId(reinterpret_cast<const uint8_t*>(unit), hasSkill);
	const bool refuse = block_lock::Refuses(mode, classId, hasSkill, skillId);
	if (g_trace && (refuse || mode != 1)) {
		plog::Info("blocklock: reach mode %d class %d skill %d refuse %d", mode, classId, skillId, refuse ? 1 : 0);
	}
	return refuse;
}

auto TracedHit(Game* game, void* arg2, Unit* unit, uint8_t* damage) noexcept -> uint64_t {
	// Proof that the entry hook fires: the first calls, and the first player hits whatever their flags (docs/research/block-lock-36.md, runtime step 1)
	static int calls = 0, playerHits = 0;
	++calls;
	if (unit != nullptr && damage != nullptr && At<int32_t>(unit, d2r::rva::UnitType) == 0 && playerHits < 40) {
		++playerHits;
		plog::Info("blocklock: hit frame %d call %d mode %d flags %x", At<int32_t>(game, GameFrameOffset), calls,
		           At<int32_t>(unit, UnitModeOffset), At<uint16_t>(damage, DamageFlagsOffset));
	} else if (calls <= 5 || calls % 500 == 0) {
		plog::Info("blocklock: call %d (not a player hit)", calls);
	}
	const bool player = unit != nullptr && damage != nullptr && At<int32_t>(unit, d2r::rva::UnitType) == 0 &&
	                    (At<uint16_t>(damage, DamageFlagsOffset) & BlockFlags) != 0;
	const int32_t before = player ? d2r::api.unitStat(unit, StatLastBlock, 0) : 0;
	const int32_t mode = player ? At<int32_t>(unit, UnitModeOffset) : 0;
	bool hadSkill = false;
	const int32_t skill = player ? block_lock::CurrentSkillId(reinterpret_cast<const uint8_t*>(unit), hadSkill) : -1;
	const uint64_t result = g_original(game, arg2, unit, damage);
	if (player) {
		const int32_t after = d2r::api.unitStat(unit, StatLastBlock, 0);
		plog::Info("blocklock: roll frame %d mode %d class %d flags %x started %d last %d fbr %d after %d skill %d",
		           At<int32_t>(game, GameFrameOffset), mode, At<int32_t>(unit, UnitClassOffset),
		           At<uint16_t>(damage, DamageFlagsOffset), after != before ? 1 : 0, after,
		           d2r::api.unitStat(unit, StatBlockRate, 0), At<int32_t>(unit, UnitModeOffset), skill);
	}
	return result;
}

// Writes the patches. All bytes were compared before this runs; the page is made writable for the span, as the other
// parts do. Runs at plugin load, before any game exists, so the writes need not be atomic.
auto Patch(uint8_t* image, char* detail, size_t size) noexcept -> bool {
	using namespace block_lock;
	HMODULE self = nullptr;  // keep 09-rules mapped for as long as the cave calls into it
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
	                        reinterpret_cast<LPCWSTR>(&BlockLockRefused), &self)) {
		std::snprintf(detail, size, "could not pin 09-rules (%lu), left unpatched", GetLastError());
		return false;
	}
	auto* cave = static_cast<uint8_t*>(VirtualAlloc(nullptr, CaveSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (cave == nullptr) {
		std::snprintf(detail, size, "no memory for the cave, left unpatched");
		return false;
	}
	uint8_t code[CaveBytes];
	BuildCave(code, reinterpret_cast<uint64_t>(&BlockLockRefused), reinterpret_cast<uint64_t>(image) + ResumeRva,
	          reinterpret_cast<uint64_t>(image) + RefuseRva);
	std::memcpy(cave, code, sizeof(code));
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(cave, CaveSize, PAGE_EXECUTE_READ, &ignored)) {
		std::snprintf(detail, size, "VirtualProtect failed on the cave (%lu), left unpatched", GetLastError());
		VirtualFree(cave, 0, MEM_RELEASE);
		return false;
	}
	// One span covers the range and the cooldown jump: 0x44ae49..0x44aea5
	uint8_t* first = image + HookRva;
	const size_t span = static_cast<size_t>(image + CooldownRva + sizeof(CooldownJump) - first);
	if (!VirtualProtect(first, span, PAGE_EXECUTE_READWRITE, &old)) {
		std::snprintf(detail, size, "VirtualProtect failed (%lu), left unpatched", GetLastError());
		VirtualFree(cave, 0, MEM_RELEASE);
		return false;
	}
	uint8_t entry[HookSize];
	BuildEntry(entry, cave);
	std::memcpy(first, entry, sizeof(entry));
	std::memcpy(image + CooldownRva, Nop6, sizeof(Nop6));
	VirtualProtect(first, span, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), first, span);
	return true;
}

// The test variants: NOP the cooldown jump (and the ready and keyframe jumps too when `all`) with no cave and no hook.
auto PatchNops(uint8_t* image, bool all, char* detail, size_t size) noexcept -> bool {
	using namespace block_lock;
	uint8_t* first = image + ReadyRva;
	const size_t span = static_cast<size_t>(image + CooldownRva + sizeof(CooldownJump) - first);
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(first, span, PAGE_EXECUTE_READWRITE, &old)) {
		std::snprintf(detail, size, "VirtualProtect failed (%lu), left unpatched", GetLastError());
		return false;
	}
	if (all) {
		std::memcpy(image + ReadyRva, Nop6, sizeof(Nop6));
		std::memcpy(image + KeyframeRva, Nop6, sizeof(Nop6));
	}
	std::memcpy(image + CooldownRva, Nop6, sizeof(Nop6));
	VirtualProtect(first, span, old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), first, span);
	return true;
}

}  // namespace

void InstallBlockLock(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("bltrace");
	g_base = off_switch::Off("blbase");
	g_ready = off_switch::Off("blready");
	g_plain = off_switch::Off("blplain");
	if (d2r::imageBase == 0) {
		std::snprintf(report, size, "failed: the game image is not the build this was made for");
		return;
	}
	auto* image = reinterpret_cast<uint8_t*>(d2r::imageBase);
	if (g_base && !g_trace) {
		std::snprintf(report, size, "off: D2R's block lock kept (blbase)");
		return;
	}
	if (!g_base) {
		if (!block_lock::SitesMatch(image)) {
			std::snprintf(report, size, "failed: bytes differ near 0x%llx, D2R's block lock stays",
			              static_cast<unsigned long long>(block_lock::HookRva));
			return;
		}
		char detail[160] = "";
		const bool ok = (g_ready || g_plain) ? PatchNops(image, g_plain, detail, sizeof(detail)) : Patch(image, detail, sizeof(detail));
		if (!ok) {
			std::snprintf(report, size, "failed: %s", detail);
			return;
		}
	}
	bool traced = false;
	if (g_trace) {
		traced = context->InstallInlineHook(HitReaction, HitEntry, sizeof(HitEntry), TracedHit, &g_original);
	}
	const char* state = "on: no block cooldown, no ready test, 1.09d's mode refusals in place of the keyframe test (0x44a9b0)";
	if (g_base) {
		state = "off: D2R's block lock kept (blbase)";
	} else if (g_ready) {
		state = "ready: test build, only the cooldown jump NOPed (blready)";
	} else if (g_plain) {
		state = "plain: test build, all three jumps NOPed, no mode hook (blplain)";
	}
	std::snprintf(report, size, "%s%s", state,
	              g_trace ? (traced ? ", tracing block rolls" : ", FAILED to trace (entry bytes differ)") : "");
}
