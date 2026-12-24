// terrorlen: the Necromancer's Terror (skill 77) keeps its full length in Nightmare and Hell, as in 1.09d (#354).
//
// 1.09d gives each curse its own callback. Dim Vision's (D2Game 0x6fcea140) divides the length by the difficulty's
// AiCurseDivisor (1, 2, 4), Terror's (0x6fcea3e0) passes the length formula on undivided.
//
// D2R runs both through srvdo 30 (0x55c840): for the target states dimvision and terror it asks for the difficulty's record
// (the call at 0x55ca37) and divides the length by its AiCurseDivisor (+0x18); without a record it leaves the length alone. No
// cell reaches that: no skill calc code knows the difficulty, and the target state also picks the flee order.
//
// The part sends that one call through a thunk that answers "no record" for skill 77, so D2R's own null check keeps the length.
// Every other skill of srvdo 30 gets the record as before. Confuse (srvdo 61), Attract (59), Howl (22) and Grim Ward (75) are
// other functions.
#include <D2RLPlugin/api.h>

#include "near_alloc.h"
#include "own_sigs.h"
#include "signatures.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace terror_length {

constexpr size_t ThunkSize = 24;

// Runs in place of the call: the skill id is at the caller's [rsp+0x38], one return address further here.
// cmp dword [rsp+0x40],77 / jne +3 / xor eax,eax / ret / jmp [rip+0] / dq target: the tail jump keeps the caller's stack
void BuildThunk(uint8_t (&out)[ThunkSize], uint64_t target) noexcept {
	const uint8_t code[16] = {0x83, 0x7c, 0x24, 0x40, 0x4d, 0x75, 0x03, 0x31, 0xc0, 0xc3, 0xff, 0x25, 0, 0, 0, 0};
	std::memcpy(out, code, sizeof(code));
	std::memcpy(out + sizeof(code), &target, sizeof(target));
}

}  // namespace terror_length

namespace {

// From `test esi,esi` (the state is dimvision or terror) over the call and the division to where the skill id is read from
// [rsp+0x38], which the thunk relies on
sigscan::Entry g_call {"TerrorLengthDivisorCall", "terrorlen", sigscan::Kind::Code, 16, 0,
                       "85 f6 74 26 0f b6 54 24 30 0f b6 8f 06 01 00 00 e8 ?? ?? ?? ?? 48 85 c0 74 10 8b 48 18 85 c9 74 09 41 8b c6 "
                       "99 f7 f9 44 8b f0 0f 57 c0 48 89 7d 97 33 c0 4c 89 7d 9f 48 89 45 ff 49 8b cf 8b 44 24 38 89 45 af"};
sigscan::Entry* const g_ownEntries[] = {&g_call};
constexpr sigscan::CacheRow Cache93847[] = {{&g_call, 0x55ca37}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 1}};
sigscan::Entry* const g_uses[] = {&g_call, &d2r::sig::DifficultyRecord};
const own_sigs::Register g_register {"terrorlen", g_uses, g_ownEntries, Caches};

}  // namespace

void InstallTerrorLength(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const uint64_t site = context->exeBase + g_call.rva;
	const uint64_t record = context->exeBase + d2r::sig::DifficultyRecord.rva;
	uint8_t* page = near_alloc::Allocate(context->exeBase);
	if (page == nullptr) {
		std::snprintf(report, size, "FAILED: no memory within 2 GB of the exe for the thunk, left unpatched");
		return;
	}
	uint8_t thunk[terror_length::ThunkSize];
	terror_length::BuildThunk(thunk, record);
	std::memcpy(page, thunk, sizeof(thunk));
	uint8_t original[5] = {0xe8};
	uint8_t call[5] = {0xe8};
	const auto toRecord = static_cast<int32_t>(record - (site + 5));
	const auto toThunk = static_cast<int32_t>(reinterpret_cast<uint64_t>(page) - (site + 5));  // Allocate keeps it in reach
	std::memcpy(original + 1, &toRecord, sizeof(toRecord));
	std::memcpy(call + 1, &toThunk, sizeof(toThunk));
	DWORD old = 0;
	const bool ready = VirtualProtect(page, near_alloc::PageSize, PAGE_EXECUTE_READ, &old) != 0;
	FlushInstructionCache(GetCurrentProcess(), page, sizeof(thunk));
	if (!ready || !context->PatchBytes(g_call.rva, original, sizeof(original), call, sizeof(call))) {
		VirtualFree(page, 0, MEM_RELEASE);
		std::snprintf(report, size, "FAILED: %s, Terror stays shortened",
		              ready ? "bytes differ at the divisor call" : "VirtualProtect on the thunk failed");
		return;
	}
	std::snprintf(report, size, "on: Terror keeps its length in Nightmare and Hell (0x%llx)",
	              static_cast<unsigned long long>(g_call.rva));
}
