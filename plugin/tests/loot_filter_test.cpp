// loot_filter: the fail-closed image checks for the Loot Filter Screen hotkey slot (#134).
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace loot_filter {
struct Word {
	uint64_t rva;
	uint64_t target;
	const char* what;
};
extern const Word Words[6];
extern const uint8_t HandlerBytes[46];
extern const char Name[21];
constexpr uint64_t TableRva = 0x22a7930;
constexpr uint64_t Stride = 0x18;
constexpr uint32_t Action = 0x44;
constexpr uint64_t SlotRva = TableRva + Action * Stride;
constexpr uint64_t HandlerRva = 0x11c470;
constexpr uint64_t NameRva = 0x1fdae90;
auto ImageMatches(const uint8_t* image, int* bad) noexcept -> bool;
auto CheckName(int bad) noexcept -> const char*;
}  // namespace loot_filter

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

// A fake image with everything the part reads set as in D2R 3.3 build 93847.
auto MakeImage() -> std::vector<uint8_t> {
	using namespace loot_filter;
	std::vector<uint8_t> image(0x22a8100, 0);
	const uint64_t base = reinterpret_cast<uint64_t>(image.data());
	for (const Word& w : Words) {
		const uint64_t value = w.target == 0 ? 0 : base + w.target;
		std::memcpy(image.data() + w.rva, &value, sizeof(value));
	}
	std::memcpy(image.data() + HandlerRva, HandlerBytes, sizeof(HandlerBytes));
	std::memcpy(image.data() + NameRva, Name, sizeof(Name));
	return image;
}

}  // namespace

int main() {
	using namespace loot_filter;
	// The action id 0x44 and the 24-byte entries put its slot at 0x22a7f90, the address read in the dump.
	Check(SlotRva == 0x22a7f90, "action 0x44 key-down slot is 0x22a7f90");
	Check(Words[4].rva == SlotRva && Words[4].target == HandlerRva, "the slot is checked against the original handler");
	Check(Words[5].rva == SlotRva + 8 && Words[5].target == 0, "the key-up word of the action is checked to be empty");
	Check(Words[2].rva == TableRva + 0x43 * Stride, "the neighbour entry 0x43 pins the stride");
	Check(sizeof(HandlerBytes) == 46 && HandlerBytes[0] == 0x48 && HandlerBytes[45] == 0xc3, "the handler is whole, ends in ret");
	Check(std::strcmp(Name, "LootFilterOpenHotkey") == 0, "the config name of action 0x44");

	std::vector<uint8_t> image = MakeImage();
	int bad = -1;
	Check(ImageMatches(image.data(), &bad), "the expected image matches");

	for (int i = 0; i < 6; ++i) {
		std::vector<uint8_t> other = MakeImage();
		other[Words[i].rva] ^= 0x10;  // the word holds something else
		bad = -1;
		char what[160];
		std::snprintf(what, sizeof(what), "a different word fails closed (%s)", Words[i].what);
		Check(!ImageMatches(other.data(), &bad) && bad == i && CheckName(bad) == Words[i].what, what);
	}
	{
		std::vector<uint8_t> other = MakeImage();
		other[HandlerRva + 20] ^= 1;  // a byte inside the call displacement
		bad = -1;
		Check(!ImageMatches(other.data(), &bad) && bad == 6, "a changed handler byte fails closed");
	}
	{
		std::vector<uint8_t> other = MakeImage();
		other[HandlerRva + 45] = 0xcc;  // the last byte
		bad = -1;
		Check(!ImageMatches(other.data(), &bad) && bad == 6, "the last handler byte is checked");
	}
	{
		std::vector<uint8_t> other = MakeImage();
		other[NameRva] = 'X';
		bad = -1;
		Check(!ImageMatches(other.data(), &bad) && bad == 7, "a different action name fails closed");
	}
	{
		// the slot already patched (by another plugin or a second install): not the original, so refuse
		std::vector<uint8_t> other = MakeImage();
		const uint64_t other_fn = 0x1234;
		std::memcpy(other.data() + SlotRva, &other_fn, sizeof(other_fn));
		bad = -1;
		Check(!ImageMatches(other.data(), &bad) && bad == 4, "an already replaced slot is refused");
	}
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
