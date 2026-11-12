// lootfilter: the "Loot Filter Screen" hotkey does nothing (#134). D2R's built-in Loot Filter is cut (#128 removed the
// pause-menu button); Options > Controls still lists the action "Loot Filter Screen", unbound by default, and a player
// who binds it would open the panel, which is modal. Layout edits cannot take it out (a hidden panel keeps catching input),
// so the part swallows the open action itself.
//
// D2R 3.3 (build 93847), read in Ghidra (private copy of the dump):
//  - the key action ids are 0..0x44; 0x14d6860 maps an id to its config name and 0x44 is "LootFilterOpenHotkey"
//    (string at 0x1fdae90), 0x43 "CfgShowItemsUnfiltered";
//  - the actions' handlers are a table of 24-byte entries at 0x22a7930 (.data): +0 the handler for the key going down,
//    +8 the one for the key coming up (0 for most), +0x10 flags. 0x11ebe0 reads +0x10..; on a key release it calls +8,
//    and the key-down path (0x11ff30) calls +0. Entry 0 (Character) is 0x1196f0, entry 1 (Inventory) 0x119700, entry
//    0x43 has 0x11c450 (down) and 0x11c460 (up), and entry 0x44, at 0x22a7f90, holds 0x11c470 with +8 = 0;
//  - 0x11c470 is the whole handler: when the game state byte test 0x8d3e0 is true and panel 9 (the pause menu) is not
//    open, it calls the panel opener 0xcde00 with panel id 0x1f. Panel 0x1f is "LootFilterOptionsPanel" (the layout name
//    for the id comes from 0xc7aa0). The pause menu's old OpenLootFilter message reached the same panel through
//    0x149db20 -> 0xcd7c0(0x1f), which patches/128 already cut;
//  - nothing else points at 0x11c470.
// The part writes the entry's +0 slot with a function that does nothing. Every other action keeps its handler, so no
// other UI changes, and the panel never opens, so there is no modal to trap input. Esc and the pause menu are untouched.
//
// Fail closed: the slot must hold the original handler, the handler must be byte-for-byte what was read (46 bytes),
// the name string must read LootFilterOpenHotkey, and four other table words must hold what was read (that
// pins the table base and the 24-byte stride). If anything differs the part is FAILED and writes nothing.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace loot_filter {

constexpr uint64_t TableRva = 0x22a7930;  // the action handler table
constexpr uint64_t Stride = 0x18;
constexpr uint32_t Action = 0x44;  // "Loot Filter Screen"
constexpr uint64_t SlotRva = TableRva + Action * Stride;  // 0x22a7f90: the key-down handler of the action
constexpr uint64_t ReleaseRva = SlotRva + 8;  // 0 in the image: nothing to do on key up
constexpr uint64_t HandlerRva = 0x11c470;  // the original handler

// The original handler, whole: sub rsp,0x28 / call 0x8d3e0 / test al,al / jz end / mov ecx,9 / call 0xce500 / test al,al
// / jnz end / xor edx,edx / lea ecx,[rdx+0x1f] / add rsp,0x28 / jmp 0xcde00 / end: add rsp,0x28 / ret.
extern const uint8_t HandlerBytes[46];
const uint8_t HandlerBytes[46] = {0x48, 0x83, 0xec, 0x28, 0xe8, 0x67, 0x0f, 0xf7, 0xff, 0x84, 0xc0, 0x74, 0x1c, 0xb9, 0x09, 0x00,
                                  0x00, 0x00, 0xe8, 0x79, 0x20, 0xfb, 0xff, 0x84, 0xc0, 0x75, 0x0e, 0x33, 0xd2, 0x8d, 0x4a, 0x1f,
                                  0x48, 0x83, 0xc4, 0x28, 0xe9, 0x67, 0x19, 0xfb, 0xff, 0x48, 0x83, 0xc4, 0x28, 0xc3};

constexpr uint64_t NameRva = 0x1fdae90;  // "LootFilterOpenHotkey", the config name of action 0x44
extern const char Name[21];
const char Name[21] = "LootFilterOpenHotkey";

// A table word that must hold `image + target` (or 0 when target is 0).
struct Word {
	uint64_t rva;
	uint64_t target;
	const char* what;
};
extern const Word Words[6];
const Word Words[6] = {
	{TableRva + 0 * Stride, 0x1196f0, "action 0 (Character) key-down handler"},
	{TableRva + 1 * Stride, 0x119700, "action 1 (Inventory) key-down handler"},
	{TableRva + 0x43 * Stride, 0x11c450, "action 0x43 (Show Items Unfiltered) key-down handler"},
	{TableRva + 0x43 * Stride + 8, 0x11c460, "action 0x43 key-up handler"},
	{SlotRva, HandlerRva, "action 0x44 (Loot Filter Screen) key-down handler"},
	{ReleaseRva, 0, "action 0x44 key-up handler (empty)"},
};

// Which check failed: its index, or -1 when all hold. `image` is the loaded game image.
auto ImageMatches(const uint8_t* image, int* bad) noexcept -> bool {
	for (int i = 0; i < 6; ++i) {
		uint64_t have = 0;
		std::memcpy(&have, image + Words[i].rva, sizeof(have));
		const uint64_t want = Words[i].target == 0 ? 0 : reinterpret_cast<uint64_t>(image) + Words[i].target;
		if (have != want) {
			*bad = i;
			return false;
		}
	}
	if (std::memcmp(image + HandlerRva, HandlerBytes, sizeof(HandlerBytes)) != 0) {
		*bad = 6;
		return false;
	}
	if (std::memcmp(image + NameRva, Name, sizeof(Name)) != 0) {
		*bad = 7;
		return false;
	}
	return true;
}

// What check number `bad` is, for the status line.
auto CheckName(int bad) noexcept -> const char* {
	if (bad >= 0 && bad < 6) {
		return Words[bad].what;
	}
	return bad == 6 ? "the original handler's bytes" : "the config name of action 0x44";
}

}  // namespace loot_filter

namespace {

volatile LONG g_swallowed = 0;

// The new key-down handler of "Loot Filter Screen": nothing opens. Same shape as the original (no arguments, no result).
void Swallow() noexcept {
	const LONG n = InterlockedIncrement(&g_swallowed);
	plog::Info("lootfilter: Loot Filter Screen hotkey swallowed (%ld)", static_cast<long>(n));
}

}  // namespace

void InstallLootFilter(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	const auto* image = reinterpret_cast<const uint8_t*>(d2r::imageBase);
	int bad = 0;
	if (image == nullptr || !loot_filter::ImageMatches(image, &bad)) {
		std::snprintf(report, size, "FAILED: bytes differ (%s), nothing changed", image == nullptr ? "no image" : loot_filter::CheckName(bad));
		return;
	}
	const uint64_t original = d2r::imageBase + loot_filter::HandlerRva;
	if (!context->PatchWriteU64(loot_filter::SlotRva, &original, sizeof(original), reinterpret_cast<uint64_t>(&Swallow))) {
		std::snprintf(report, size, "FAILED: could not write the slot at 0x%llx, nothing changed",
		              static_cast<unsigned long long>(loot_filter::SlotRva));
		return;
	}
	std::snprintf(report, size, "on: the Loot Filter Screen hotkey does nothing (action 0x%x, handler slot 0x%llx)", loot_filter::Action,
	              static_cast<unsigned long long>(loot_filter::SlotRva));
}
