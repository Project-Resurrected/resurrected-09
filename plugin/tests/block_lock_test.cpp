// block_lock: the fail-closed byte check, the bytes the part writes (detour entry, cave, NOP) and 1.09d's mode refusals.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace block_lock {
constexpr uint64_t ReadyRva = 0x44ae4c, KeyframeRva = 0x44ae54, CooldownRva = 0x44ae9f, HookRva = 0x44ae49;
constexpr uint64_t ResumeRva = 0x44ae5a, RefuseRva = 0x44b27d;
constexpr size_t HookSize = 17;
constexpr size_t CaveBytes = 51;
extern const uint8_t ReadyJump[6];
extern const uint8_t KeyframeJump[6];
extern const uint8_t CooldownJump[6];
extern const uint8_t HookRange[HookSize];
extern const uint8_t Nop6[6];
auto Refuses(int32_t mode, int32_t classId, bool hasSkill, int32_t skillId) noexcept -> bool;
auto CurrentSkillId(const uint8_t* unit, bool& hasSkill) noexcept -> int32_t;
void BuildEntry(uint8_t (&out)[HookSize], const void* cave) noexcept;
void BuildCave(uint8_t (&out)[CaveBytes], uint64_t hook, uint64_t resume, uint64_t refuse) noexcept;
auto SitesMatch(const uint8_t* image) noexcept -> bool;
auto PatchNops(uint8_t* image, char* detail, size_t size) noexcept -> bool;
}  // namespace block_lock

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

bool Same(const uint8_t* a, const uint8_t* b, size_t n) {
	return std::memcmp(a, b, n) == 0;
}

}  // namespace

int main() {
	using namespace block_lock;

	// The expected bytes of build 93847, as in the dump: three 6-byte near jumps to 0x44b27d and the 17-byte range
	const uint8_t readyWant[6] = {0x0f, 0x84, 0x2b, 0x04, 0x00, 0x00};     // 0x44ae4c je 0x44b27d
	const uint8_t keyframeWant[6] = {0x0f, 0x85, 0x23, 0x04, 0x00, 0x00};  // 0x44ae54 jne 0x44b27d
	const uint8_t cooldownWant[6] = {0x0f, 0x8e, 0xd8, 0x03, 0x00, 0x00};  // 0x44ae9f jle 0x44b27d
	Check(Same(ReadyJump, readyWant, 6) && Same(KeyframeJump, keyframeWant, 6) && Same(CooldownJump, cooldownWant, 6),
	      "the expected jumps are the dump's");
	Check(0x44ae4c + 6 + 0x42b == RefuseRva && 0x44ae54 + 6 + 0x423 == RefuseRva && 0x44ae9f + 6 + 0x3d8 == RefuseRva,
	      "all three jumps go to the exit 0x44b27d");
	const uint8_t rangeWant[17] = {0x40, 0x84, 0xf6, 0x0f, 0x84, 0x2b, 0x04, 0x00, 0x00,
	                               0x84, 0xc0, 0x0f, 0x85, 0x23, 0x04, 0x00, 0x00};
	Check(Same(HookRange, rangeWant, 17), "the 17 bytes 0x44ae49..0x44ae5a are test sil,sil / je / test al,al / jne");
	Check(HookRva + HookSize == ResumeRva && ReadyRva == HookRva + 3 && KeyframeRva == HookRva + 11,
	      "the range covers the ready and keyframe jumps and ends at the resume point");
	const uint8_t nopWant[6] = {0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00};
	Check(Same(Nop6, nopWant, 6), "the NOP is the 6-byte 66 0f 1f 44 00 00");

	// The fail-closed check: an image with every site as shipped matches; one flipped byte in any site does not
	std::vector<uint8_t> image(0x450000, 0xcc);
	std::memcpy(&image[HookRva], HookRange, sizeof(HookRange));
	std::memcpy(&image[CooldownRva], CooldownJump, 6);
	Check(SitesMatch(image.data()), "the shipped bytes match");
	bool all = true;
	const struct { uint64_t rva; size_t n; } sites[] = {{ReadyRva, 6}, {KeyframeRva, 6}, {CooldownRva, 6}, {HookRva, 17}};
	for (const auto& site : sites) {
		for (size_t b = 0; b < site.n; ++b) {
			image[site.rva + b] ^= 0xff;
			all = all && !SitesMatch(image.data());
			image[site.rva + b] ^= 0xff;
		}
	}
	Check(all, "one changed byte at any site fails the check");
	Check(SitesMatch(image.data()), "and the image is unchanged after those probes");

	// What the part writes: the detour entry (jmp [rip+0], the cave's address, a 3-byte NOP)
	uint8_t entry[HookSize];
	const uint64_t caveAddress = 0x00007ff612345678ull;
	BuildEntry(entry, reinterpret_cast<const void*>(caveAddress));
	const uint8_t entryWant[17] = {0xff, 0x25, 0x00, 0x00, 0x00, 0x00,                          // jmp [rip+0]
	                               0x78, 0x56, 0x34, 0x12, 0xf6, 0x7f, 0x00, 0x00,              // the cave's address
	                               0x0f, 0x1f, 0x00};                                           // nop dword [rax]
	Check(Same(entry, entryWant, 17), "the detour is jmp [rip+0] / the cave address / nop3, 17 bytes");

	// The cave: call the hook with rdi as rcx, refuse -> 0x44b27d, otherwise -> 0x44ae5a, at image 0x140000000
	uint8_t cave[CaveBytes];
	const uint64_t base = 0x140000000ull;
	BuildCave(cave, 0x1111222233334444ull, base + ResumeRva, base + RefuseRva);
	const uint8_t caveWant[CaveBytes] = {
	    0x48, 0x83, 0xec, 0x20,                                      // sub rsp,0x20
	    0x48, 0x89, 0xf9,                                            // mov rcx,rdi
	    0x48, 0xb8, 0x44, 0x44, 0x33, 0x33, 0x22, 0x22, 0x11, 0x11,  // mov rax,hook
	    0xff, 0xd0,                                                  // call rax
	    0x48, 0x83, 0xc4, 0x20,                                      // add rsp,0x20
	    0x84, 0xc0,                                                  // test al,al
	    0x75, 0x0c,                                                  // jnz refuse (+12)
	    0x48, 0xb8, 0x5a, 0xae, 0x44, 0x40, 0x01, 0x00, 0x00, 0x00,  // mov rax,0x140000000 + 0x44ae5a
	    0xff, 0xe0,                                                  // jmp rax
	    0x48, 0xb8, 0x7d, 0xb2, 0x44, 0x40, 0x01, 0x00, 0x00, 0x00,  // mov rax,0x140000000 + 0x44b27d
	    0xff, 0xe0,                                                  // jmp rax
	};
	Check(Same(cave, caveWant, sizeof(caveWant)), "the cave is the expected 51 bytes");
	Check(25 + 2 + cave[26] == 39, "the jnz lands on the refuse jump at +39");

	// 1.09d's gate: kick, sequence (except 41, 230, 266, or no skill), skill-1 Amazon, skill-3 Druid
	Check(Refuses(0xc, 3, true, 5) && Refuses(0xc, 0, false, -1), "kick (0xc): refused for every class and skill");
	Check(Refuses(0x12, 0, true, 10) && Refuses(0x12, 3, true, 19), "sequence (0x12): refused (Jab 10, Impale 19)");
	Check(!Refuses(0x12, 1, true, 41) && !Refuses(0x12, 1, true, 230) && !Refuses(0x12, 1, true, 266),
	      "sequence: Inferno 41, Arctic Blast 230 and Blade Fury 266 may be cut short");
	Check(Refuses(0x12, 1, false, -1), "sequence with no current skill: refused");
	Check(Refuses(0x12, 1, true, 40) && Refuses(0x12, 1, true, 267), "sequence: the ids next to the three are refused");
	Check(Refuses(0xd, 0, true, 24) && !Refuses(0xd, 2, true, 24) && !Refuses(0xd, 5, true, 24),
	      "skill-1 (0xd): refused for an Amazon (0) only");
	Check(Refuses(0xf, 5, true, 24) && !Refuses(0xf, 0, true, 24) && !Refuses(0xf, 3, true, 24),
	      "skill-3 (0xf): refused for a Druid (5) only");
	bool others = true;
	for (int32_t mode : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0xe, 0x10, 0x11, 0x13, 0x14}) {
		others = others && !Refuses(mode, 0, true, 10) && !Refuses(mode, 5, true, 10);
	}
	Check(others, "every other mode is left to D2R (7, 8, 10, 11 can be cut short)");

	// The skill id is (int16)[[[unit+0x100]+0x18]], as D2R's 0x34ba40 -> 0x33e090 -> 0x33e080; fake layout with decoys at
	// the shallower levels
	{
		alignas(8) uint8_t unit[0x108] = {};
		alignas(8) uint8_t list[0x20] = {};
		alignas(8) uint8_t skill[0x10] = {};
		alignas(8) uint8_t data[8] = {};
		const uint8_t* none = nullptr;
		const int16_t id = 266;
		std::memcpy(data, &id, sizeof(id));
		const uint8_t* p = data;
		std::memcpy(skill, &p, sizeof(p));
		p = skill;
		std::memcpy(list + 0x18, &p, sizeof(p));
		const uint16_t decoy = 0x7777;
		std::memcpy(list, &decoy, sizeof(decoy));
		std::memcpy(list + 8, &decoy, sizeof(decoy));
		p = list;
		std::memcpy(unit + 0x100, &p, sizeof(p));
		bool has = false;
		Check(CurrentSkillId(unit, has) == 266 && has, "skill id is read through three levels (unit+0x100, +0x18, then the word)");
		const int16_t neg = -9664;
		std::memcpy(data, &neg, sizeof(neg));
		Check(CurrentSkillId(unit, has) == -9664 && has, "the id is a signed word");
		std::memcpy(list + 0x18, &none, sizeof(none));
		Check(CurrentSkillId(unit, has) == -1 && !has, "null current skill at list+0x18: no skill");
		p = skill;
		std::memcpy(list + 0x18, &p, sizeof(p));
		std::memcpy(skill, &none, sizeof(none));
		Check(CurrentSkillId(unit, has) == -1 && !has, "null skill data pointer: no skill");
		std::memcpy(unit + 0x100, &none, sizeof(none));
		Check(CurrentSkillId(unit, has) == -1 && !has, "null skill list at unit+0x100: no skill");
		Check(CurrentSkillId(nullptr, has) == -1 && !has, "null unit: no skill");
	}

	// PatchNops (the `blplain` variant): the three jumps become the 6-byte NOP, nothing around them changes, and the page's
	// protection is back as it was. A VirtualAlloc'd image stands in for the game's.
	{
		const size_t imageSize = 0x450000;
		auto* img = static_cast<uint8_t*>(VirtualAlloc(nullptr, imageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
		Check(img != nullptr, "an image buffer for PatchNops");
		if (img != nullptr) {
			std::memset(img, 0xcc, imageSize);
			std::memcpy(img + HookRva, HookRange, sizeof(HookRange));
			std::memcpy(img + CooldownRva, CooldownJump, 6);
			std::vector<uint8_t> before(img, img + imageSize);
			char detail[160] = "";
			const bool ok = PatchNops(img, detail, sizeof(detail));
			Check(ok, "PatchNops succeeds on a shipped image");
			Check(Same(img + ReadyRva, Nop6, 6) && Same(img + KeyframeRva, Nop6, 6) && Same(img + CooldownRva, Nop6, 6),
			      "PatchNops writes the 6-byte NOP at the ready, keyframe and cooldown jumps");
			bool rest = true;
			for (size_t i = 0; i < imageSize; ++i) {
				const bool site = (i >= ReadyRva && i < ReadyRva + 6) || (i >= KeyframeRva && i < KeyframeRva + 6) ||
				                  (i >= CooldownRva && i < CooldownRva + 6);
				rest = rest && (site || img[i] == before[i]);
			}
			Check(rest, "PatchNops changes no other byte (the bytes between the jumps stay)");
			MEMORY_BASIC_INFORMATION mbi{};
			VirtualQuery(img + ReadyRva, &mbi, sizeof(mbi));
			Check(mbi.Protect == PAGE_READWRITE, "PatchNops restores the page's protection");
			VirtualFree(img, 0, MEM_RELEASE);
			char bad[160] = "";
			Check(!PatchNops(img, bad, sizeof(bad)) && std::strstr(bad, "VirtualProtect failed") != nullptr,
			      "PatchNops reports a failed VirtualProtect and returns false (a freed image)");
		}
	}

	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
