// warlock: the character create screen's class map, build 93847 (#76). See warlock.cpp.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

namespace warlock {

// RVA of the class map's end node (its first field is the root node pointer); built by the static initializer 0x6fd90.
constexpr uint64_t MapRva = 0x3bbed18;
// Tree node: child pointers at +8 and +0x10 (as IsClassAvailable, 0x154f780, walks them), key = (char*, length) at
// +0x20/+0x28, class id byte at +0x38, minimum game version byte at +0x50.
constexpr size_t NodeLeft = 0x8, NodeRight = 0x10, NodeKeyPtr = 0x20, NodeKeyLen = 0x28, NodeClassId = 0x38, NodeMinVersion = 0x50;
constexpr uint8_t WarlockClassId = 7;
constexpr uint8_t WarlockMinVersion = 3;  // Reign of the Warlock
constexpr int ClassCount = 8;             // Amazon .. Assassin, Warlock

enum class Result {
	Hidden,         // min version set to 0 now
	AlreadyHidden,  // min version was already 0
	NotReady,       // map empty or not complete yet: try again later
	Mismatch,       // map is complete but not what build 93847 has: leave it alone
};

// Finds "Warlock" in the map whose end node is at `endNode`, checks its class id and min version, and sets the min
// version to 0. Every read is guarded: a bad pointer gives NotReady, never a crash. `detail` says what was found.
auto Hide(uint8_t* endNode, char* detail, size_t size) noexcept -> Result;

// The poll loop, with its effects passed in so a test can fake them. It calls `hide` every IntervalMs until the map
// is hidden (or found already hidden), until `hide` says Mismatch MismatchTries times in a row (a walk torn by a
// rebalance can count 8 nodes and miss the Warlock, so one Mismatch is not final), or until Tries calls have gone
// by (five minutes). Every status change goes to `status`; the last call has `final` set.
constexpr int IntervalMs = 500;
constexpr int Tries = 600;
constexpr int MismatchTries = 5;

struct PollEnv {
	std::function<Result(char* detail, size_t size)> hide;
	std::function<void(int ms)> sleep;
	std::function<void(const char* text, bool final, bool warn)> status;
};
void Poll(const PollEnv& env) noexcept;

}  // namespace warlock
