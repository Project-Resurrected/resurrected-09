// expansion_only: the save check is run as code in a page laid out like D2R's function; the byte patches and signatures are consistent.
#include "own_sigs.h"

#define NOMINMAX
#include <windows.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

namespace expansion_only {
struct Patch {
	sigscan::Entry* entry;
	uint32_t offset;
	std::span<const uint8_t> expected;
	std::span<const uint8_t> bytes;
};
extern const std::array<Patch, 2> LoadPatches;
extern const std::array<Patch, 1> TouchPatches;
extern const std::array<Patch, 4> PlayPatches;
extern const std::array<Patch, 2> ConvertPatches;
extern const std::array<Patch, 4> CreatePatches;
}  // namespace expansion_only

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

constexpr int Loaded = 100;

// Offsets from the patched block (0x41dfa9): D2R's own code around it, each replaced by "return this"
constexpr size_t BadHeader = 0x2a, Load = 0x73, Result = 0x97, Entry = 0x100, HeaderEntry = 0x180;

using ReadFn = int (*)(const uint8_t* save, uint64_t size, uint32_t version);

auto BuildPage() -> uint8_t* {
	auto* page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (page == nullptr) {
		return nullptr;
	}
	std::memset(page, 0xcc, 0x1000);
	for (const auto& p : expansion_only::LoadPatches) {
		std::memcpy(page + p.offset, p.bytes.data(), p.bytes.size());
	}
	const uint8_t leave[] = {0x48, 0x81, 0xc4, 0x90, 0x00, 0x00, 0x00, 0x5b, 0xc3};  // add rsp, 0x90 / pop rbx / ret
	const auto Return = [&](size_t at, uint8_t value) {
		page[at] = 0xb8;  // mov eax, value
		page[at + 1] = value;
		page[at + 2] = page[at + 3] = page[at + 4] = 0;
		std::memcpy(page + at + 5, leave, sizeof(leave));
	};
	Return(BadHeader, 9);
	Return(Load, Loaded);
	std::memcpy(page + Result, leave, sizeof(leave));  // eax is the error
	// push rbx / sub rsp, 0x90 / mov rbx, rcx / mov r9, rdx / mov [rsp+0x8c], r8d / or al, 1 ("above") / jmp rel32
	const uint8_t enter[] = {0x53, 0x48, 0x81, 0xec, 0x90, 0x00, 0x00, 0x00, 0x48, 0x89, 0xcb, 0x49, 0x89, 0xd1,
	                         0x44, 0x89, 0x84, 0x24, 0x8c, 0x00, 0x00, 0x00, 0x0c, 0x01, 0xe9};
	for (const auto& [at, target] : {std::pair {Entry, size_t {expansion_only::LoadPatches[1].offset}}, std::pair {HeaderEntry, size_t {0}}}) {
		std::memcpy(page + at, enter, sizeof(enter));
		const auto rel = static_cast<int32_t>(static_cast<int64_t>(target) - static_cast<int64_t>(at + sizeof(enter) + 4));
		std::memcpy(page + at + sizeof(enter), &rel, sizeof(rel));
	}
	DWORD old = 0;
	return VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old) ? page : nullptr;
}

void CheckLoad() {
	uint8_t* page = BuildPage();
	Check(page != nullptr, "the test page is built");
	if (page == nullptr) {
		return;
	}
	const auto read = reinterpret_cast<ReadFn>(page + Entry);
	const auto badHeader = reinterpret_cast<ReadFn>(page + HeaderEntry);
	uint8_t save[0x200] = {};
	for (const uint32_t version : {0x68u, 0x69u, 0x44520005u, 0x44520006u}) {
		for (int mode = 0; mode < 256; ++mode) {
			save[0xf8] = static_cast<uint8_t>(mode);
			const int got = read(save, sizeof(save), version);
			if (got != (mode == 2 ? Loaded : 1)) {
				std::printf("version %#x, byte %d: %d\n", version, mode, got);
				Check(false, "only version byte 2 may be loaded");
			}
		}
	}
	save[0xf8] = 1;
	Check(read(save, sizeof(save), 0x67) == Loaded, "an older format, whose version is elsewhere, goes to D2R's reader");
	save[0xf8] = 2;
	Check(read(save, 0xf9, 0x69) == Loaded, "the version byte is the save's last one: read");
	Check(read(save, 0xf8, 0x69) == 1, "a save cut before the version byte: refused");
	Check(badHeader(save, sizeof(save), 0x69) == 9, "a bad header still gives D2R's bad header error");
}

// Runs a block that measures a name, or skips to `skip` for another version than 2. Returns the length, -1 for skipped, -2 for
// skipped with [rbp+0x128] (a save file is held) still set.
using NameFn = int (*)(const uint8_t* record);

auto BuildNamePage(std::span<const uint8_t> code, size_t skip, std::span<const uint8_t> setup, uint8_t lengthAt) -> NameFn {
	constexpr size_t At = 0x100;
	auto* page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (page == nullptr) {
		return nullptr;
	}
	std::memset(page, 0xcc, 0x1000);
	const uint8_t leave[] = {0x48, 0x81, 0xc4, 0x00, 0x04, 0x00, 0x00, 0x41, 0x5e, 0x41, 0x5c, 0x5f, 0x5b, 0x5d, 0xc3};
	// push rbp, rbx, rdi, r12, r14 / sub rsp, 0x400 / mov rbp, rsp / xor r12d, r12d / xor r14d, r14d / mov [rbp+0x128], r12b
	const uint8_t enter[] = {0x55, 0x53, 0x57, 0x41, 0x54, 0x41, 0x56, 0x48, 0x81, 0xec, 0x00, 0x04, 0x00, 0x00,
	                         0x48, 0x89, 0xe5, 0x45, 0x31, 0xe4, 0x45, 0x31, 0xf6, 0x44, 0x88, 0xa5, 0x28, 0x01, 0x00, 0x00};
	std::memcpy(page, enter, sizeof(enter));
	std::memcpy(page + sizeof(enter), setup.data(), setup.size());
	const size_t jump = sizeof(enter) + setup.size();
	page[jump] = 0xe9;
	const auto rel = static_cast<int32_t>(At - (jump + 5));
	std::memcpy(page + jump + 1, &rel, sizeof(rel));
	std::memcpy(page + At, code.data(), code.size());
	const uint8_t length[] = {0x8b, 0x44, 0x24, lengthAt};  // mov eax, [rsp+lengthAt]
	std::memcpy(page + At + code.size(), length, sizeof(length));
	std::memcpy(page + At + code.size() + sizeof(length), leave, sizeof(leave));
	const uint8_t skipped[] = {0x0f, 0xb6, 0x85, 0x28, 0x01, 0x00, 0x00, 0xf7, 0xd0};  // movzx eax, byte [rbp+0x128] / not eax
	std::memcpy(page + At + skip, skipped, sizeof(skipped));
	std::memcpy(page + At + skip + sizeof(skipped), leave, sizeof(leave));
	DWORD old = 0;
	return VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old) ? reinterpret_cast<NameFn>(page) : nullptr;
}

void CheckNames(NameFn run, const char* what) {
	Check(run != nullptr, what);
	if (run == nullptr) {
		return;
	}
	uint8_t record[0x200] = {};
	bool right = true;
	for (const char* name : {"", "ab", "fifteenletters_"}) {
		std::strcpy(reinterpret_cast<char*>(record + 0x10), name);
		for (int version = 0; version < 256; ++version) {
			record[0x124] = static_cast<uint8_t>(version);
			right = right && run(record) == (version == 2 ? static_cast<int>(std::strlen(name)) : -1);
		}
	}
	Check(right, "version 2 has its name measured, every other one skips on with no save file held");
}

void CheckNameBlocks() {
	const uint8_t button[] = {0x48, 0x89, 0xca, 0xc6, 0x85, 0x28, 0x01, 0x00, 0x00, 0x01};  // mov rdx, rcx / mov byte [rbp+0x128], 1
	CheckNames(BuildNamePage(expansion_only::TouchPatches[0].bytes, 0x60f89e - 0x60ef20, button, 0x58), "the Play button's block");
	// lea rdi, [rcx+0x10] / mov al, [rcx+0x124] / mov [rbp+0x298], al
	const uint8_t play[] = {0x48, 0x8d, 0x79, 0x10, 0x8a, 0x81, 0x24, 0x01, 0x00, 0x00, 0x88, 0x85, 0x98, 0x02, 0x00, 0x00};
	CheckNames(BuildNamePage(expansion_only::PlayPatches[3].bytes, 0x5ffb10 - 0x5ffad6, play, 0x40), "the play entry's block");
}

void CheckPatches(std::span<const expansion_only::Patch> patches, const char* word) {
	const auto uses = own_sigs::UsesOf(word);
	Check(!uses.empty(), word);
	for (const auto& p : patches) {
		Check(!p.expected.empty() && p.expected.size() == p.bytes.size(), p.entry->name);
		bool listed = false;
		for (const sigscan::Entry* e : uses) {
			listed = listed || e == p.entry;
		}
		Check(listed, "the entry is in the part's uses");
		// What the pattern fixes must be what the patch expects there
		uint8_t bytes[sigscan::MaxPattern];
		bool fixed[sigscan::MaxPattern];
		const int n = sigscan::Parse(p.entry->pattern, bytes, fixed);
		Check(n > 0, "the pattern parses");
		bool same = true;
		for (size_t i = 0; i < p.expected.size(); ++i) {
			const int at = p.entry->at + static_cast<int>(p.offset + i);
			same = same && (at < 0 || at >= n || !fixed[at] || bytes[at] == p.expected[i]);
		}
		Check(same, "the pattern and the expected bytes agree");
	}
}

}  // namespace

int main() {
	CheckLoad();
	CheckNameBlocks();
	CheckPatches(expansion_only::TouchPatches, "exptouch");
	CheckPatches(expansion_only::LoadPatches, "expload");
	CheckPatches(expansion_only::PlayPatches, "expplay");
	CheckPatches(expansion_only::ConvertPatches, "expconvert");
	CheckPatches(expansion_only::CreatePatches, "expcreate");
	return g_failures == 0 ? 0 : 1;
}
