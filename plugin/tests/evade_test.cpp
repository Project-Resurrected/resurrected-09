// evade::Sites: the two byte patches of the Evade part (#37, D9), with the expected bytes spelled out.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace evade {
struct Site {
	uint64_t rva;
	size_t size;
	uint8_t expected[9];
	uint8_t patched[9];
};
extern const Site Sites[];
}  // namespace evade

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

bool Is(const uint8_t* got, size_t n, const char* bytes) {  // bytes: hex pairs
	for (size_t i = 0; i < n; ++i) {
		unsigned v = 0;
		if (std::sscanf(bytes + i * 2, "%2x", &v) != 1 || got[i] != v) {
			return false;
		}
	}
	return bytes[n * 2] == '\0';
}

}  // namespace

int main() {
	const auto& xorSil = evade::Sites[0];
	const auto& passive = evade::Sites[1];
	Check(xorSil.rva == 0x44b13d && xorSil.size == 8, "site 1 is the 8 bytes from 0x44b13d (mov edx,0x44 + xor sil,sil at 0x44b142)");
	Check(Is(xorSil.expected, 8, "ba44000000" "4032f6"), "site 1 expects mov edx,0x44 / xor sil,sil");
	Check(Is(xorSil.patched, 8, "ba44000000" "0f1f00"), "site 1 writes mov edx,0x44 / nop dword [rax]");
	Check(passive.rva == 0x42c061 && passive.size == 9, "site 2 is the 9 bytes at 0x42c061");
	Check(Is(passive.expected, 9, "4885ff740484d27531"), "site 2 expects test rdi,rdi / je +4 / test dl,dl / jne +0x31");
	Check(Is(passive.patched, 9, "83fb0d740484d27531"), "site 2 writes cmp ebx,0xd and keeps the rest");
	Check(std::memcmp(xorSil.expected, xorSil.patched, 5) == 0, "site 1 keeps the mov edx");
	Check(std::memcmp(passive.expected + 3, passive.patched + 3, 6) == 0, "site 2 changes only the first 3 bytes");
	// the je +4 lands on 0x42c06a (xor eax,eax: allowed), the jne +0x31 on 0x42c09b (mov eax,1: refused)
	Check(0x42c061 + 3 + 2 + passive.expected[4] == 0x42c06a, "the null-skip lands on the allow label 0x42c06a");
	Check(0x42c061 + 7 + 2 + passive.expected[8] == 0x42c09b, "the passive refusal lands on 0x42c09b");
	return g_failures == 0 ? 0 : 1;
}
