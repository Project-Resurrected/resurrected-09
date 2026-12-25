// Expansion characters only (#389): 1.09d is Lord of Destruction, so no Classic (save byte 0xF8 = 1) or Reign of the Warlock (3)
// character is created, played or converted to. Four parts, byte patches only, so that one whose code is not found stays off alone:
//
//   expload    D2R's one reader of a save's bytes on the server side (0x41df40: single player, a TCP/IP host's own character and
//              every joining one) answers its own SYSERROR_BADCHARVERSION for another version. It comes before the player's unit
//              exists, and D2R saves only players with a unit, so nothing can be written back. The backstop: the player sees D2R's
//              own failed join. The check replaces the log call of the bad header branch, which still returns its error.
//   expplay    The front end's one way into a game with a character (0x5ffa80: Play, double click, Enter, controller, the
//              difficulty dialog, a TCP/IP game). D2R refuses a Reign of the Warlock character there when the DLC is not owned,
//              with a dialog; now it refuses every version but 2. The dialog's text is the string MissingEntitlement
//              (patches/389-expansion-only.json), which nothing else shows; D2R's second line "Reign of the Warlock" is left out.
//   expconvert ShowConvertCharacterModal does nothing (mouse and controller send the same message), and the converter that
//              rewrites the save file (0x61cbe0) returns "failed" for whatever else asks. The button is moved off the screen
//              by the layout patch.
//   expcreate  The version list gets the Expansion entry only and shows it, whatever the remembered or default version is (3
//              with the DLC); Create takes version 2 whatever the panel holds. Mouse, controller, offline and TCP/IP share it.
#include <D2RLPlugin/api.h>

#include "own_sigs.h"
#include "sig.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <span>

namespace expansion_only {

struct Patch {
	sigscan::Entry* entry;
	uint32_t offset;  // from the entry's address
	std::span<const uint8_t> expected;
	std::span<const uint8_t> bytes;
};

sigscan::Entry g_load {"ExpansionOnlyLoad", "expload", sigscan::Kind::Code, -13, 0,
                       "4c 8d 05 ?? ?? ?? ?? 48 89 44 24 20 ba 04 00 00 00 48 8d 0d ?? ?? ?? ?? e8 ?? ?? ?? ?? bb 09 00 00 00 eb 73 48 8b "
                       "03 48 8b c8 48 89 84 24 88 00 00 00 48 c1 e9 20 3d 55 aa 55 aa 75 b6 83 f9 5b 4c 8b c3 48 8b cd 48 8b d6 77 1b"};
sigscan::Entry g_version {"ExpansionOnlyPlay", "expplay", sigscan::Kind::Code, 0, 0,
                          "41 80 ff 03 0f 85 9d 04 00 00 e8 ?? ?? ?? ?? 84 c0 0f 85 90 04 00 00 0f 57 c0"};
sigscan::Entry g_text {"ExpansionOnlyPlayText", "expplay", sigscan::Kind::Code, 0, 0,
                       "33 d2 48 8d 8d 10 02 00 00 48 8b d8 e8 ?? ?? ?? ?? 45 33 c9 4c 8d 45 d0 48 8b d3 48 8b 08 e8"};
sigscan::Entry g_convertModal {"ExpansionOnlyConvertModal", "expconvert", sigscan::Kind::Code, 0, 0,
                               "48 8d 54 24 40 c6 86 00 02 00 00 01 48 8b ce c6 44 24 44 00 e8 ?? ?? ?? ?? 48 85 c0 0f 84 5c 16 00 00 0f b6 "
                               "80 24 01 00 00 3c 01"};
sigscan::Entry g_convertFile {"ExpansionOnlyConvertFile", "expconvert", sigscan::Kind::Code, 0, 0,
                              "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 40 48 8b f9 e8 ?? ?? ?? ?? 4c 8b cf 48 8d 54 24 20 45 33 c0 48 8b "
                              "c8 e8 ?? ?? ?? ?? e8 ?? ?? ?? ?? 48 8b 4c 24 20 48 8b d8 e8 ?? ?? ?? ?? 84 c0 75 65"};
sigscan::Entry g_list {"ExpansionOnlyVersionList", "expcreate", sigscan::Kind::Code, 2, 0,
                       "84 c0 75 1a e8 ?? ?? ?? ?? 84 c0 75 11 48 8d 97 d0 27 00 00 48 8d 4c 24 30 e8 ?? ?? ?? ?? e8 ?? ?? ?? ?? 84 c0 75 11 "
                       "48 8d 97 f8 27 00 00 48 8d 4c 24 30 e8 ?? ?? ?? ?? e8 ?? ?? ?? ?? 84 c0 74 11 48 8d 97 20 28 00 00"};
sigscan::Entry g_shown {"ExpansionOnlyVersionShown", "expcreate", sigscan::Kind::Code, 5, 0,
                        "48 8d 54 24 20 48 8d 0c 80 48 8b 84 cf a8 27 00 00 48 89 44 24 20 48 8b 84 cf b0 27 00 00"};
sigscan::Entry g_create {"ExpansionOnlyCreate", "expcreate", sigscan::Kind::Code, 7, 0,
                         "66 89 96 5c 06 00 00 41 0f b6 85 9c 01 00 00 88 86 cf 09 00 00 3c 01"};

// expload, over the bad header branch's 42 bytes (0x41dfa9). rbx = the save, r9 = its size, [rsp+0x8c] = its version word.
constexpr uint8_t LoadExpected[] = {0x48, 0x8d, 0x05, 0x68, 0xa8, 0x8f, 0x01, 0x41, 0xb9, 0xf4, 0x17, 0x00, 0x00, 0x4c,
                                    0x8d, 0x05, 0x63, 0x88, 0x8f, 0x01, 0x48, 0x89, 0x44, 0x24, 0x20, 0xba, 0x04, 0x00,
                                    0x00, 0x00, 0x48, 0x8d, 0x0d, 0x8a, 0xa7, 0x8f, 0x01, 0xe8, 0x7d, 0xd0, 0xe1, 0x00};
extern constexpr std::array<uint8_t, 42> LoadCode = {
	0xeb, 0x28,                                      // bad header: jmp to "mov ebx, 9", as before
	0x83, 0xbc, 0x24, 0x8c, 0x00, 0x00, 0x00, 0x69,  // cmp dword [rsp+0x8c], 0x69: an older format has no version byte at 0xF8;
	0x72, 0x67,                                      // jb load (the front end has read its version its own way)
	0x41, 0x81, 0xf9, 0xf8, 0x00, 0x00, 0x00,        // cmp r9d, 0xf8
	0x76, 0x09,                                      // jbe refuse
	0x80, 0xbb, 0xf8, 0x00, 0x00, 0x00, 0x02,        // cmp byte [rbx+0xf8], 2
	0x74, 0x55,                                      // je load
	0xb8, 0x01, 0x00, 0x00, 0x00,                    // refuse: mov eax, 1 (SYSERROR_BADCHARVERSION)
	0xeb, 0x72,                                      // jmp to where the loader's result is handled
	0xcc, 0xcc, 0xcc, 0xcc, 0xcc};
constexpr uint32_t LoadBranch = 0x41dfff - 0x41dfa9;  // "ja load", taken by every save D2R can still play
constexpr uint8_t LoadBranchExpected[] = {0x77, 0x1b};
constexpr uint8_t LoadBranchCode[] = {0x77, 0xaa};  // ja to the check above

// expplay: "cmp version, 3 / jne play / call OwnsDlc / test / jne play / <dialog>"
constexpr uint8_t OwnedExpected[] = {0x0f, 0x85, 0x90, 0x04, 0x00, 0x00};
constexpr uint8_t OwnedCode[] = {0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00};  // owning the DLC lets nothing through
constexpr uint8_t VersionExpected[] = {0x41, 0x80, 0xff, 0x03, 0x0f, 0x85};
constexpr uint8_t VersionCode[] = {0x41, 0x80, 0xff, 0x02, 0x0f, 0x84};  // cmp version, 2 / je play
constexpr uint8_t TextExpected[] = {0x33, 0xd2};
constexpr uint8_t TextCode[] = {0xb2, 0x01};  // mov dl, 1: the text without the "Reign of the Warlock" line

constexpr uint8_t ModalExpected[] = {0x48, 0x8d, 0x54, 0x24, 0x40};
constexpr uint8_t ModalCode[] = {0xe9, 0x79, 0x16, 0x00, 0x00};  // jmp to the message handler's end
constexpr uint8_t FileExpected[] = {0x48, 0x89, 0x5c};
constexpr uint8_t FileCode[] = {0x33, 0xc0, 0xc3};  // xor eax, eax / ret: not converted

constexpr uint8_t ClassicExpected[] = {0x75, 0x1a};
constexpr uint8_t ClassicCode[] = {0xeb, 0x1a};  // the jump over adding the entry, always
constexpr uint8_t WarlockExpected[] = {0x74, 0x11};
constexpr uint8_t WarlockCode[] = {0xeb, 0x11};
constexpr uint8_t ShownExpected[] = {0x48, 0x8d, 0x0c, 0x80};
constexpr uint8_t ShownCode[] = {0x6a, 0x0a, 0x59, 0x90};  // rcx = version * 5, for version 2 (push 10 / pop rcx)
constexpr uint8_t CreateExpected[] = {0x41, 0x0f, 0xb6, 0x85, 0x9c, 0x01, 0x00, 0x00};
constexpr uint8_t CreateCode[] = {0xb8, 0x02, 0x00, 0x00, 0x00, 0x0f, 0x1f, 0x00};  // mov eax, 2, not the panel's version

// In the order they are written: each list is safe to stop at any point.
extern const std::array<Patch, 2> LoadPatches = {{{&g_load, 0, LoadExpected, LoadCode}, {&g_load, LoadBranch, LoadBranchExpected, LoadBranchCode}}};
extern const std::array<Patch, 3> PlayPatches = {{{&g_version, 17, OwnedExpected, OwnedCode},
                                                  {&g_version, 0, VersionExpected, VersionCode},
                                                  {&g_text, 0, TextExpected, TextCode}}};
extern const std::array<Patch, 2> ConvertPatches = {{{&g_convertFile, 0, FileExpected, FileCode}, {&g_convertModal, 0, ModalExpected, ModalCode}}};
extern const std::array<Patch, 4> CreatePatches = {{{&g_create, 0, CreateExpected, CreateCode},
                                                    {&g_shown, 0, ShownExpected, ShownCode},
                                                    {&g_list, 0, ClassicExpected, ClassicCode},
                                                    {&g_list, 0x3d, WarlockExpected, WarlockCode}}};

}  // namespace expansion_only

namespace {

using namespace expansion_only;

sigscan::Entry* const g_ownLoad[] = {&g_load};
sigscan::Entry* const g_ownPlay[] = {&g_version, &g_text};
sigscan::Entry* const g_ownConvert[] = {&g_convertModal, &g_convertFile};
sigscan::Entry* const g_ownCreate[] = {&g_list, &g_shown, &g_create};
constexpr sigscan::CacheRow CacheLoad[] = {{&g_load, 0x41dfa9}};
constexpr sigscan::CacheRow CachePlay[] = {{&g_version, 0x5ffb20}, {&g_text, 0x5ffbc3}};
constexpr sigscan::CacheRow CacheConvert[] = {{&g_convertModal, 0x6219f3}, {&g_convertFile, 0x61cbe0}};
constexpr sigscan::CacheRow CacheCreate[] = {{&g_list, 0x155692e}, {&g_shown, 0x15569ec}, {&g_create, 0x154d98e}};
constexpr sigscan::Cache CachesLoad[] = {{0x6ab3782c, CacheLoad, std::size(CacheLoad)}};
constexpr sigscan::Cache CachesPlay[] = {{0x6ab3782c, CachePlay, std::size(CachePlay)}};
constexpr sigscan::Cache CachesConvert[] = {{0x6ab3782c, CacheConvert, std::size(CacheConvert)}};
constexpr sigscan::Cache CachesCreate[] = {{0x6ab3782c, CacheCreate, std::size(CacheCreate)}};
const own_sigs::Register g_registerLoad {"expload", g_ownLoad, g_ownLoad, CachesLoad};
const own_sigs::Register g_registerPlay {"expplay", g_ownPlay, g_ownPlay, CachesPlay};
const own_sigs::Register g_registerConvert {"expconvert", g_ownConvert, g_ownConvert, CachesConvert};
const own_sigs::Register g_registerCreate {"expcreate", g_ownCreate, g_ownCreate, CachesCreate};

void Install(const D2RL::PluginContext* context, std::span<const Patch> patches, const char* does, const char* without, char* report,
             size_t size) noexcept {
	size_t done = 0;
	for (const Patch& p : patches) {
		if (!context->PatchBytes(p.entry->rva + p.offset, p.expected.data(), static_cast<uint32_t>(p.expected.size()), p.bytes.data(),
		                         static_cast<uint32_t>(p.bytes.size()))) {
			std::snprintf(report, size, "FAILED: bytes differ at %s (%zu of %zu patches in): %s", p.entry->name, done, patches.size(), without);
			return;
		}
		++done;
	}
	std::snprintf(report, size, "on: %s", does);
}

}  // namespace

void InstallExpansionOnlyLoad(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	Install(context, LoadPatches, "the server loads Expansion characters only", "a character of another version is not stopped when it is loaded",
	        report, size);
}

void InstallExpansionOnlyPlay(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	Install(context, PlayPatches, "the front end plays Expansion characters only", "another character may be refused without the reason", report,
	        size);
}

void InstallExpansionOnlyConvert(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	Install(context, ConvertPatches, "no character can be converted", "the convert dialog may still open", report, size);
}

void InstallExpansionOnlyCreate(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	Install(context, CreatePatches, "new characters are Expansion characters", "the create screen may show another version", report, size);
}
