// itemreq: a crafted item's level requirement has no cap, as in 1.09d (#45). Design and every address:
// docs/research/itemgen-caps-45.md (PR #182), with the clip thresholds of its review (see below).
//
// 1.09d's requirement function (D2Common 0x6fd8b910) returns the maximum of its components with no clamp, so a crafted item
// (quality 8) needs `max(affix level requirement) + 10 + 3 per affix`, which can pass 99. D2R 3.3's counterpart is D2RCore
// 0x3d4170 (reached from the exe stub 0x376de0 through the slot 0x143e2a3c0 = D2RCore 0x833220, a jmp to 0x3d4170). Its crafted
// branch (0x3d4582) asks the experience.txt MaxLvl getter (slot D2RCore 0x701c80, exe 0x300c70; the merged MaxLvl is 99 in
// every class column) and keeps the lower of that minus 1 and the computed value:
//   0x3d459f  dec ecx          ; MaxLvl - 1 = 98
//   0x3d45a1  add ebx, r14d    ; ebx = affixMax + 10 + 3n
//   0x3d45a4  cmp ecx, ebx
//   0x3d45a6  cmovl ebx, ecx   ; ebx = min(98, ebx)
// The patch turns the cmovl into a 3-byte nop (0f 1f 00), so ebx keeps affixMax + 10 + 3n. Nothing else changes: the getter
// call, the dec and the add run as before, and the value flows on to the same epilogue (0x3d45a9 mov r14d, ebx).
//
// Which crafted items change: the cap is 98, so a crafted item clips when affixMax + 10 + 3n is above 98, that is, when its
// top affix level requirement is above 88 - 3n: 86 or more for n = 1, 83 for n = 2, 80 for n = 3 and 77 for n = 4 (the review of
// #182 corrected the doc's n = 4 only). Magic and rare items are not capped in either build and are not touched.
//
// Fail closed: the stamp of D2RCore.dll and the bytes around the patch (the whole crafted branch from the quality test to the
// jump out, 0x3d4582..0x3d45b1) are checked before any byte is written. A page written once, restored afterwards.
//
// Test word in 09-rules-off.txt: none here; the part is left out with the word `itemreq` itself, which gives the baseline
// (D2R as shipped) for the game check. The trace is the `itemreqlog` part (item_req_trace.cpp).
#include <D2RLPlugin/api.h>

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace item_req_cap {

// D2RCore.dll, D2RLoader's own DLL (its PE TimeDateStamp follows the loader release: 1.3.1 is 0x6ab37824)
constexpr uint32_t CoreStamp = 0x6ab37824;
constexpr uint64_t BranchRva = 0x3d4582;  // cmp r8d, 8 : the crafted branch starts here
constexpr uint64_t PatchRva = 0x3d45a6;   // the cmovl
constexpr size_t BranchSize = 0x3d45b1 - 0x3d4582;

// 0x3d4582..0x3d45b1 as D2RCore 1.3.1 has it:
//   cmp r8d,8 / jne 0x3d45b1 / movzx ecx,byte [rsi+0x1bd] / xor edx,edx / mov r15,rax / call [rip+0x32d6e6] (the MaxLvl getter)
//   / mov ecx,eax / mov rax,r15 / dec ecx / add ebx,r14d / cmp ecx,ebx / cmovl ebx,ecx / mov r14d,ebx / jmp 0x3d467a
extern const uint8_t Expected[BranchSize];
extern const uint8_t Cmovl[3];
extern const uint8_t Nop3[3];

const uint8_t Expected[BranchSize] = {
	0x41, 0x83, 0xf8, 0x08, 0x75, 0x29, 0x0f, 0xb6, 0x8e, 0xbd, 0x01, 0x00, 0x00, 0x31, 0xd2, 0x49, 0x89, 0xc7, 0xff, 0x15,
	0xe6, 0xd6, 0x32, 0x00, 0x89, 0xc1, 0x4c, 0x89, 0xf8, 0xff, 0xc9, 0x44, 0x01, 0xf3, 0x39, 0xd9, 0x0f, 0x4c, 0xd9, 0x41,
	0x89, 0xde, 0xe9, 0xc9, 0x00, 0x00, 0x00};
const uint8_t Cmovl[3] = {0x0f, 0x4c, 0xd9};  // cmovl ebx, ecx
const uint8_t Nop3[3] = {0x0f, 0x1f, 0x00};    // nop dword [rax]

// True when `core` (the loaded D2RCore.dll image) holds the crafted branch exactly as expected.
auto Matches(const uint8_t* core) noexcept -> bool {
	return std::memcmp(core + BranchRva, Expected, BranchSize) == 0 && std::memcmp(core + PatchRva, Cmovl, sizeof(Cmovl)) == 0;
}

// Writes the nop over the cmovl; the caller made the page writable and has run Matches.
void Apply(uint8_t* core) noexcept {
	std::memcpy(core + PatchRva, Nop3, sizeof(Nop3));
}

}  // namespace item_req_cap

void InstallItemReqCap(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace item_req_cap;
	(void)context;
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
		std::snprintf(report, size, "failed: bytes differ in D2RCore.dll at +0x%llx, left unpatched", static_cast<unsigned long long>(BranchRva));
		return;
	}
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(core + PatchRva, sizeof(Nop3), PAGE_EXECUTE_READWRITE, &old)) {
		std::snprintf(report, size, "failed: VirtualProtect failed (%lu), left unpatched", GetLastError());
		return;
	}
	Apply(core);
	VirtualProtect(core + PatchRva, sizeof(Nop3), old, &ignored);
	FlushInstructionCache(GetCurrentProcess(), core + PatchRva, sizeof(Nop3));
	std::snprintf(report, size, "on: crafted level requirement uncapped, as 1.09d (D2RCore 0x%llx: cmovl -> nop, was min(98, affixMax + 10 + 3n))",
	              static_cast<unsigned long long>(PatchRva));
}
