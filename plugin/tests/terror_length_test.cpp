// terror_length: the thunk is run as code (the skill id is the 8th argument, at [rsp+0x40] on entry), and its signature entries.
#include "near_alloc.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace terror_length {
void BuildThunk(uint8_t (&out)[24], uint64_t target) noexcept;
}  // namespace terror_length

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

int g_record = 0;

auto Record(uint8_t dataFlag, uint8_t difficulty) noexcept -> void* {
	return dataFlag == 3 && difficulty == 2 ? &g_record : nullptr;
}

using ThunkFn = void* (*)(uint8_t dataFlag, uint8_t difficulty, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, int32_t skill);

}  // namespace

int main() {
	uint8_t code[24];
	terror_length::BuildThunk(code, reinterpret_cast<uint64_t>(&Record));
	void* page = VirtualAlloc(nullptr, sizeof(code), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	DWORD old = 0;
	if (page == nullptr) {
		return 1;
	}
	std::memcpy(page, code, sizeof(code));
	if (!VirtualProtect(page, sizeof(code), PAGE_EXECUTE_READ, &old)) {
		return 1;
	}
	const auto thunk = reinterpret_cast<ThunkFn>(page);
	Check(thunk(3, 2, 0, 0, 0, 0, 0, 77) == nullptr, "Terror gets no difficulty record: its length is not divided");
	for (const int32_t skill : {66, 71, 76, 78, 82, 91, 309, 310, 77 + 256}) {
		Check(thunk(3, 2, 0, 0, 0, 0, 0, skill) == &g_record, "another skill of srvdo 30 gets the record, its arguments passed on");
	}

	const auto uses = own_sigs::UsesOf("terrorlen");
	Check(uses.size() == 2, "the part gates on its call site and the difficulty record");
	for (const sigscan::Entry* entry : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		Check(sigscan::Parse(entry->pattern, bytes, fixedByte) > 0, entry->name);
	}
	return g_failures == 0 ? 0 : 1;
}
