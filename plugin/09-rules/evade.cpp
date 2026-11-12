// evade: Evade plays its animation, and a walking or running player may start it, as in 1.09d (#37, D9).
//
// 1.09d D2Game 0x6fcafa40 (the reaction function) starts the mode-0xd animation for flags 0x80, 0x100 and 0x200 (Dodge,
// Avoid, Evade) alike, and its request gate 0x6fc74c90 lets a passive-skill start through in any current mode.
//
// D2R 0x44a9b0 (the reaction function), flags 0x380 branch: 0x44b128 / 0x44b136 / 0x44b13d pick the state (0x41 dodge,
// 0x42 avoid, 0x44 evade) and 0x44b142 `xor sil,sil` clears the start flag for Evade only, so the mode-0xd start at 0x44b22a
// is skipped whatever the skill row says. Site 1 turns that `xor` into a 3-byte nop; SIL keeps the value built at 0x44b10c.
//
// D2R 0x42bfb0 (the start wrapper): for a current mode of 2, 3 or 6 (walk, run, the third walking mode) the jump table
// sends the request to 0x42c061, which refuses when the request carries a passive skill (`test rdi,rdi` skill, `dl` its
// passive bit). 1.09d allows it, and Evade works while moving. Site 2 turns `test rdi,rdi` into `cmp ebx,0xd`: a requested
// mode 0xd (the Dodge, Avoid, Evade animation) is allowed; every other request gets the old answer (`dl` is 0 whenever rdi
// is 0, so the following `test dl,dl` stands in for the removed null test).
//
// Both sites are byte-checked together with the bytes around them, all or none.
#include <D2RLPlugin/api.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace evade {

struct Site {
	uint64_t rva;
	size_t size;
	uint8_t expected[9];
	uint8_t patched[9];
};

extern const Site Sites[];  // external linkage: the unit test reads the table
const Site Sites[] = {
	// mov edx,0x44 / xor sil,sil  ->  mov edx,0x44 / nop dword [rax]
	{0x44b13d, 8, {0xba, 0x44, 0x00, 0x00, 0x00, 0x40, 0x32, 0xf6, 0x00}, {0xba, 0x44, 0x00, 0x00, 0x00, 0x0f, 0x1f, 0x00, 0x00}},
	// test rdi,rdi / je +4 / test dl,dl / jne 0x42c09b  ->  cmp ebx,0xd / je +4 / test dl,dl / jne 0x42c09b
	{0x42c061, 9, {0x48, 0x85, 0xff, 0x74, 0x04, 0x84, 0xd2, 0x75, 0x31}, {0x83, 0xfb, 0x0d, 0x74, 0x04, 0x84, 0xd2, 0x75, 0x31}},
};

}  // namespace evade

void InstallEvade(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	int done = 0;
	for (; done < 2; ++done) {
		const auto& s = evade::Sites[done];
		if (!context->PatchBytes(s.rva, s.expected, static_cast<uint32_t>(s.size), s.patched, static_cast<uint32_t>(s.size))) {
			break;
		}
	}
	if (done == 2) {
		std::snprintf(report, size, "on: Evade plays its animation (0x44b142 nop) and a moving player may start it (0x42c061)");
		return;
	}
	for (int i = 0; i < done; ++i) {
		const auto& s = evade::Sites[i];
		(void)context->PatchBytes(s.rva, s.patched, static_cast<uint32_t>(s.size), s.expected, static_cast<uint32_t>(s.size));
	}
	std::snprintf(report, size, "failed: bytes differ at site %d of 2 (0x%llx), nothing changed", done + 1,
	              static_cast<unsigned long long>(evade::Sites[done].rva));
}
