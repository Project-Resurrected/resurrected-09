// warlock: the Warlock is unavailable in every game version (#76, backstop for the layout patch #75).
//
// The HD character create panel offers the classes of a std::map built by D2R's static initializer 0x6fd90 (map end
// node at RVA 0x3bbed18, one node per class). A node's minimum game version byte (+0x50) is 3 for the Warlock;
// IsClassAvailable (0x154f780) is true only when that byte is not 0 and not above the chosen version. Setting it to 0
// makes the Warlock unavailable for every version: a remembered last class or a Select event cannot pick it, and
// Create refuses it. It is a data write, no code patch. The write goes through plain memory because the node is on the
// heap, not in the image (PatchBytes takes image RVAs).
//
// The map exists once the front end is up, so a short-lived thread polls for it. Before writing, the node's key
// ("Warlock"), class id (7) and current min version (3) are checked, and the map must hold the 8 classes.
//
// Not covered: this only gates IsClassAvailable. Function 0x1552e00 has an `id == 7` branch of its own, and the
// selected-class getter 0x154ee60 is not gated at all. Only the layout patch (#75), which removes the Warlock's
// widget, keeps those two unreachable; without it they would be live.
#include "warlock.h"

#include "log.h"

#include <D2RLPlugin/api.h>

#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <mutex>

namespace warlock {

namespace {

// Guarded reads: false on an unreadable address.
auto ReadBytes(const uint8_t* from, void* to, size_t n) noexcept -> bool {
	__try {
		std::memcpy(to, from, n);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

auto WriteByte(uint8_t* at, uint8_t value) noexcept -> bool {
	__try {
		*at = value;
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

auto ReadPtr(const uint8_t* at, uint8_t** out) noexcept -> bool {
	return ReadBytes(at, out, sizeof(*out));
}

struct Walk {
	int count = 0;
	bool bad = false;  // an unreadable pointer, or more nodes than a sane map has
	uint8_t* warlock = nullptr;
};

// Depth-first over the tree; 'bad' on any unreadable node or when it holds too many nodes (a loop).
void Visit(uint8_t* node, Walk& w, int depth) noexcept {
	if (node == nullptr || w.bad) {
		return;
	}
	if (depth > 32 || ++w.count > ClassCount * 4) {
		w.bad = true;
		return;
	}
	uint8_t *left = nullptr, *right = nullptr, *key = nullptr;
	uint64_t len = 0;
	if (!ReadPtr(node + NodeLeft, &left) || !ReadPtr(node + NodeRight, &right) || !ReadPtr(node + NodeKeyPtr, &key) ||
	    !ReadBytes(node + NodeKeyLen, &len, sizeof(len))) {
		w.bad = true;
		return;
	}
	if (len == 7) {
		char name[7];
		if (key != nullptr && ReadBytes(key, name, sizeof(name)) && std::memcmp(name, "Warlock", 7) == 0) {
			w.warlock = node;
		}
	}
	Visit(left, w, depth + 1);
	Visit(right, w, depth + 1);
}

}  // namespace

auto Hide(uint8_t* endNode, char* detail, size_t size) noexcept -> Result {
	uint8_t* root = nullptr;
	if (!ReadPtr(endNode, &root) || root == nullptr) {
		std::snprintf(detail, size, "the class map is empty");
		return Result::NotReady;
	}
	Walk w;
	Visit(root, w, 0);
	if (w.bad) {
		std::snprintf(detail, size, "the class map is not readable as a tree yet (%d nodes read)", w.count);
		return Result::NotReady;
	}
	if (w.count < ClassCount) {
		std::snprintf(detail, size, "the class map has %d of %d classes so far", w.count, ClassCount);
		return Result::NotReady;
	}
	if (w.count > ClassCount) {
		// more than a class map has: most likely a walk torn by a rebalance while the map is built; retry
		std::snprintf(detail, size, "the class map read as %d nodes, more than the %d classes; retrying", w.count, ClassCount);
		return Result::NotReady;
	}
	if (w.warlock == nullptr) {
		std::snprintf(detail, size, "the class map has %d nodes and no Warlock node, not what build 93847 has", w.count);
		return Result::Mismatch;
	}
	uint8_t id = 0, minVersion = 0;
	if (!ReadBytes(w.warlock + NodeClassId, &id, 1) || !ReadBytes(w.warlock + NodeMinVersion, &minVersion, 1)) {
		std::snprintf(detail, size, "the Warlock node is not readable");
		return Result::Mismatch;
	}
	if (id != WarlockClassId) {
		std::snprintf(detail, size, "the Warlock node's class id is %u, not %u", id, WarlockClassId);
		return Result::Mismatch;
	}
	if (minVersion == 0) {
		std::snprintf(detail, size, "the Warlock's minimum version was already 0 (node %p)", static_cast<void*>(w.warlock));
		return Result::AlreadyHidden;
	}
	if (minVersion != WarlockMinVersion) {
		std::snprintf(detail, size, "the Warlock's minimum version is %u, not %u", minVersion, WarlockMinVersion);
		return Result::Mismatch;
	}
	uint8_t after = 0xff;
	if (!WriteByte(w.warlock + NodeMinVersion, 0) || !ReadBytes(w.warlock + NodeMinVersion, &after, 1) || after != 0) {
		std::snprintf(detail, size, "writing the Warlock's minimum version failed");
		return Result::Mismatch;
	}
	std::snprintf(detail, size, "Warlock node %p (class id %u): minimum version %u -> 0", static_cast<void*>(w.warlock), id, minVersion);
	return Result::Hidden;
}

void Poll(const PollEnv& env) noexcept {
	char detail[256] = "";
	char status[512];
	int mismatches = 0;
	for (int i = 0; i < Tries; ++i) {
		const Result r = env.hide(detail, sizeof(detail));
		if (r == Result::Hidden || r == Result::AlreadyHidden) {
			std::snprintf(status, sizeof(status),
			              r == Result::Hidden ? "on: write applied, %s" : "on: already hidden, nothing written, %s", detail);
			env.status(status, true, false);
			return;
		}
		if (r == Result::Mismatch && ++mismatches >= MismatchTries) {
			std::snprintf(status, sizeof(status), "skipped: %s (%d reads in a row); nothing written", detail, mismatches);
			env.status(status, true, true);
			return;
		}
		if (r != Result::Mismatch) {
			mismatches = 0;
		}
		std::snprintf(status, sizeof(status), "waiting for the front end: %s", detail);
		env.status(status, false, false);
		env.sleep(IntervalMs);
	}
	std::snprintf(status, sizeof(status), "skipped: gave up after %d s (%s); nothing written", Tries * IntervalMs / 1000, detail);
	env.status(status, true, true);
}

}  // namespace warlock

// --- the plugin part ------------------------------------------------------------------------------------------------

namespace {

uint8_t* g_endNode = nullptr;
char g_status[512] = "not started";
std::mutex g_lock;

void SetStatus(const char* text) noexcept {
	std::lock_guard<std::mutex> hold(g_lock);
	std::snprintf(g_status, sizeof(g_status), "%s", text);
}

DWORD WINAPI PollThread(LPVOID) {
	warlock::PollEnv env;
	env.hide = [](char* detail, size_t size) { return warlock::Hide(g_endNode, detail, size); };
	env.sleep = [](int ms) { Sleep(static_cast<DWORD>(ms)); };
	env.status = [](const char* text, bool final, bool warn) {
		SetStatus(text);
		if (final && warn) {
			plog::Warn("warlock %s", text);
		} else if (final) {
			plog::Info("warlock %s", text);
		}
	};
	warlock::Poll(env);
	return 0;
}

}  // namespace

void WarlockStatus(char* report, size_t size) noexcept {
	std::lock_guard<std::mutex> hold(g_lock);
	std::snprintf(report, size, "%s", g_status);
}

void InstallWarlock(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_endNode = reinterpret_cast<uint8_t*>(context->exeBase + warlock::MapRva);
	SetStatus("waiting for the front end");  // before the thread starts: its final status must not be overwritten
	if (HANDLE t = CreateThread(nullptr, 0, PollThread, nullptr, 0, nullptr)) {
		CloseHandle(t);
	} else {
		SetStatus("failed: could not start the thread, left alone");
	}
	WarlockStatus(report, size);
}
