// next_hit: with the part's id the list of hits has one entry per target for all NextHit missiles, as 1.09d's justhit state: the same
// cast, another cast, another skill and another caster all wait. A missile without NextHit asks for nothing. Both calls are patched
// only when they call the cast id function (#354).
#include <D2RLPlugin/api.h>

#include "own_sigs.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void InstallNextHit(const D2RL::PluginContext* context, char* report, size_t size) noexcept;

namespace next_hit {
extern const uint8_t SharedId[5];
}  // namespace next_hit

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

struct Missile {
	int32_t cast;  // one per cast; casts of any skill or player have their own
	bool nextHit;
};

// The id the lookup and the insert use: the patched bytes run as code, or D2R's cast id
auto IdOf(const Missile& m, bool patched) -> int32_t {
	if (!patched) {
		return m.cast;
	}
	static uint8_t* const page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	std::memcpy(page, next_hit::SharedId, sizeof(next_hit::SharedId));
	page[sizeof(next_hit::SharedId)] = 0xc3;
	FlushInstructionCache(GetCurrentProcess(), page, 0x10);
	return reinterpret_cast<int32_t (*)(int32_t)>(page)(m.cast);
}

// D2R's list (0x324a50 and 0x324820): blocked while an entry of the id and target ends at this frame or later
struct Hits {
	struct Entry {
		int32_t id, target, end;
	};
	std::vector<Entry> list;
	bool patched;

	auto Hit(const Missile& m, int32_t target, int32_t frame, int32_t delay) -> bool {
		if (!m.nextHit) {
			return true;
		}
		const int32_t id = IdOf(m, patched);
		for (const Entry& e : list) {
			if (e.id == id && e.target == target && frame <= e.end) {
				return false;
			}
		}
		list.push_back({id, target, frame + delay});
		return true;
	}
};

uint8_t g_image[0x200];

auto FakePatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t expectedSize, const void* bytes,
                    uint32_t size) noexcept -> bool {
	if (rva + size > sizeof(g_image) || std::memcmp(g_image + rva, expected, expectedSize) != 0) {
		return false;
	}
	std::memcpy(g_image + rva, bytes, size);
	return true;
}

void PutCall(uint32_t at, uint32_t target) {
	const int32_t rel = static_cast<int32_t>(target - (at + 5));
	g_image[at] = 0xe8;
	std::memcpy(g_image + at + 1, &rel, sizeof(rel));
}

}  // namespace

int main() {
	const Missile tornado {7, true}, tornado2 {8, true}, meteor {9, true}, allys {10, true}, arrow {11, false};
	Hits d2r {{}, false};
	Check(d2r.Hit(tornado, 1, 100, 25) && !d2r.Hit(tornado, 1, 110, 25) && d2r.Hit(tornado2, 1, 110, 25), "D2R: only the same cast waits");
	Hits now {{}, true};
	Check(now.Hit(tornado, 1, 100, 25), "the first hit lands");
	Check(!now.Hit(tornado, 1, 110, 25) && !now.Hit(tornado2, 1, 110, 25), "the same cast and another cast of the skill wait");
	Check(!now.Hit(meteor, 1, 110, 4), "another NextHit skill waits");
	Check(!now.Hit(allys, 1, 110, 25), "another caster's waits");
	Check(now.Hit(arrow, 1, 110, 0) && now.list.size() == 1, "a missile without NextHit hits and starts no delay");
	Check(now.Hit(tornado2, 2, 110, 25), "another target has its own delay");
	Check(now.Hit(meteor, 1, 126, 4) && !now.Hit(tornado, 1, 129, 25) && now.Hit(tornado, 1, 131, 25), "the last hit's own delay counts");

	const auto uses = own_sigs::UsesOf("nexthit");
	bool parsed = uses.size() == 3;
	for (const sigscan::Entry* e : uses) {
		uint8_t bytes[sigscan::MaxPattern];
		bool fixedByte[sigscan::MaxPattern];
		parsed = parsed && sigscan::Parse(e->pattern, bytes, fixedByte) > 0;
	}
	Check(parsed, "its three entries are registered and parse");
	if (!parsed) {
		return 1;
	}

	D2RL::PluginApi api {};
	api.apiSize = D2RL::PluginApiSize;
	api.patchBytes = FakePatchBytes;
	D2RL::PluginContext ctx {};
	ctx.contextSize = static_cast<uint32_t>(sizeof(ctx));
	ctx.api = &api;
	char report[512];
	uses[0]->rva = 0x20;
	uses[1]->rva = 0x40;
	uses[2]->rva = 0x100;
	PutCall(0x20, 0x100);
	PutCall(0x40, 0x101);
	InstallNextHit(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "FAILED:", 7) == 0, "a call of something else: FAILED");
	PutCall(0x20, 0x100);
	PutCall(0x40, 0x100);
	InstallNextHit(&ctx, report, sizeof(report));
	Check(std::strncmp(report, "on:", 3) == 0 && std::memcmp(g_image + 0x20, next_hit::SharedId, 5) == 0 &&
	          std::memcmp(g_image + 0x40, next_hit::SharedId, 5) == 0,
	      "both calls of the cast id function: patched");
	return g_failures == 0 ? 0 : 1;
}
