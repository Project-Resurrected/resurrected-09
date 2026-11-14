// ai104: the spawner and nest monster AIs of #104 play as 1.09d: EvilHole, InvisoSpawner, MosquitoNest, BoneWall, MinionSpawner.
// Research: docs/research/monster-ai-functions.md (rows 76, 82, 83, 84, 121); the addresses below were re-read by bytes in D2R build 93847.
// MinionSpawner (121) too, by data plus one init. FoulCrowNest and Sarcophagus stay D2R by the owner's call.
//
// D2R's AI table at exe+0x2396e90 has 32 bytes per AI, indexed by monstats.AI: init at +8, think at +0x10 (the initialiser 0x4a2690
// calls init when it is not null and keeps think in the unit's AI control). Both are called as f(game, unit, ctl); ctl[0] is the
// state (t0 at +0x44, count at +0x48), ctl[4] the distance to the target, ctl[5] the monstats row, ctl[7] the difficulty byte.
// Slots are written with PatchWriteU64 and the pointer D2R has there as the expected value; a mismatch leaves that AI alone.
//
//   BoneWall (84): lifetime = skill 78's Param2 (1200) + frame, as 1.09d 0x9c360 (D2R takes it from Skill1, which the row has not,
//     so the wall died on its first think); think idles 10 frames, not 15. Both functions are written here.
//   EvilHole (76): 1.09d 0x9a590 / 0x9a5b0. Init t0 = frame, count 10 (D2R: lazy, count aip1 = 100). Think: opens when the
//     target is 10 or nearer (D2R 5), a stray mode waits one frame (D2R killed the hole), a spawn is due when the gap to t0 is
//     P2 or more and t0 is then set to the frame (D2R re-armed one frame past the delay, so it spawned every second delay).
//     The spawn itself is D2R's think, run with its timer one frame back and the count put in; D2R-only class 0x2c7 (demonhole)
//     keeps D2R's whole AI.
//   InvisoSpawner (82): init t0 = frame + 125, count aip1; the data (ai-slot-map aip3 = 0) makes D2R's think spawn on every think from
//     then on, as 1.09d, which never re-arms t0 (0x9cdb0 spawns four in a row). The think slot runs D2R's think and then idles 10 frames,
//     not its 15 (a second Idle replaces the first one's event).
//   MosquitoNest (83): init t0 = frame + aip3, count 0; patches/104-mosquito-nest.json gives D2R's think the 1.09d numbers (cap 16,
//     range 25, interval 200). The think slot runs D2R's think and then idles 20 frames, not its 25, unless it died or cast. The placement
//     check D2R's think uses (0x5a7b70, class 0x14e) is 1.09d's 0x2f410: room at (x-2, y-2), collision mask 0x1c0, size 2.
//   MinionSpawner (121): 1.09d 0xa1b60 spawns skill 0x12e (mode 4) when the target is 20 or nearer and the gap to t0 is P2 or more, then
//     sets t0 = frame and does not idle; otherwise idles P2. Its minion count (callback 0xa1c50 asks for class 0x1c5 and 0x1cd of the
//     same unit) and its P3 test (ai+0x1c, never written, 0) never stop it. D2R's think 0x5c0a70 does the same from data: patches/
//     104-minion-spawner.json gives rows minionspawner1-8 aip1 32767 (spawn cap, D2R counts casts), aip3 100 (= P2, its interval), aip4
//     20 (range) and Skill1 MinionSpawner (302, mode A1 = 4). The init here starts t0 at frame + aip3 as 1.09d's gap test needs; D2R-only
//     class 710 (demonspawner) keeps D2R's t0 = frame. The think slot only traces.
#include <D2RLPlugin/api.h>

#include "log.h"
#include "off_switch.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ai104 {

constexpr uint64_t TableRva = 0x2396e90;
constexpr uint64_t RowSize = 32;
constexpr int RowEvilHole = 76, RowInvisoSpawner = 82, RowMosquitoNest = 83, RowBoneWall = 84, RowMinionSpawner = 121;
constexpr uint64_t ThinkEvilHole = 0x5ae410, ThinkInviso = 0x5c00d0, ThinkNest = 0x5c0ba0, ThinkBoneWall = 0x5bbdb0, InitBoneWall = 0x5bbdf0, InitMinion = 0x5b28e0, ThinkMinion = 0x5c0a70;
constexpr uint64_t UnitModeRva = 0x34ab60, SetModeRva = 0x4a7930, IdleRva = 0x4a6d10, DelayRva = 0x4a6e50, SkillRecRva = 0x97790;
constexpr uint32_t ClassDemonHole = 0x2c7, ClassDemonSpawner = 710;
constexpr int BoneWallSkill = 78, InvisoWait = 125, EvilHoleCount = 10, EvilHoleOpenDist = 10;

using Ctl = uint64_t;
using ThinkFn = void (*)(void* game, void* unit, Ctl* ctl) noexcept;
struct Api {
	int (*unitMode)(void* unit) noexcept;
	void (*setMode)(void* game, void* unit, int mode, int a, uint64_t b) noexcept;
	void (*idle)(void* game, void* unit, int frames) noexcept;
	void (*delay)(void* game, void* unit, int frames) noexcept;
	void* (*skillRec)(uint32_t diff, int skill) noexcept;
	ThinkFn evilHoleThink;  // D2R's, the spawn engine
	ThinkFn invisoThink;  // D2R's
	ThinkFn nestThink;  // D2R's
	ThinkFn minionThink;  // D2R's
};
Api g_api {};
bool g_trace = false;  // the `ai104trace` word of 09-rules-off.txt: one log line per think and init, for the game check

// "ai104: <ai> <what> unit=<p> frame=<f> dist=<d> mode=<m> count=<n> t0=<t>" (dist and mode as the AI sees them on entry)
void Trace(const char* ai, const char* what, void* game, void* unit, Ctl* ctl, int mode) noexcept {
	if (g_trace) {
		const int frame = *reinterpret_cast<int*>(static_cast<char*>(game) + 0x170);
		const char* st = reinterpret_cast<const char*>(ctl[0]);
		plog::Info("ai104: %s %s unit=%p frame=%d dist=%d mode=%d count=%d t0=%d", ai, what, unit, frame, static_cast<int>(ctl[4]), mode,
		           *reinterpret_cast<const int*>(st + 0x48), *reinterpret_cast<const int*>(st + 0x44));
	}
}

inline int Frame(void* game) { return *reinterpret_cast<int*>(static_cast<char*>(game) + 0x170); }
inline uint32_t Diff(void* game) { return *reinterpret_cast<uint8_t*>(static_cast<char*>(game) + 0x106); }
inline int& T0(Ctl* ctl) { return *reinterpret_cast<int*>(reinterpret_cast<char*>(ctl[0]) + 0x44); }
inline int& Count(Ctl* ctl) { return *reinterpret_cast<int*>(reinterpret_cast<char*>(ctl[0]) + 0x48); }
inline uint32_t ClassId(void* unit) { return *reinterpret_cast<uint32_t*>(static_cast<char*>(unit) + 4); }
// aipN of the row for the difficulty (D2R reads the same i16 at 0x90 + 6 * (N - 1) + 2 * diff)
inline int Aip(void* row, int n, uint32_t diff) {
	return *reinterpret_cast<int16_t*>(static_cast<char*>(row) + 0x90 + 6 * (n - 1) + 2 * diff);
}

void BoneWallInit(void* game, void* unit, Ctl* ctl) noexcept {
	const void* rec = g_api.skillRec(Diff(game), BoneWallSkill);
	T0(ctl) = (rec ? *reinterpret_cast<const int*>(static_cast<const char*>(rec) + 0x1bc) : 0) + Frame(game);
	Trace("bonewall", "init", game, unit, ctl, 0);
}

void BoneWallThink(void* game, void* unit, Ctl* ctl) noexcept {
	Trace("bonewall", "think", game, unit, ctl, 0);
	if (T0(ctl) < Frame(game)) {
		g_api.setMode(game, unit, 0, 0, 0);
	} else {
		g_api.idle(game, unit, 10);
	}
}

void EvilHoleInit(void* game, void* unit, Ctl* ctl) noexcept {
	if (ClassId(unit) == ClassDemonHole) {
		return;  // D2R's lazy init
	}
	T0(ctl) = Frame(game);
	Count(ctl) = EvilHoleCount;
	Trace("evilhole", "init", game, unit, ctl, 0);
}

void EvilHoleThink(void* game, void* unit, Ctl* ctl) noexcept {
	if (ClassId(unit) == ClassDemonHole) {
		g_api.evilHoleThink(game, unit, ctl);
		return;
	}
	const int mode = g_api.unitMode(unit);
	Trace("evilhole", "think", game, unit, ctl, mode);
	if (mode == 1) {
		if (static_cast<int>(ctl[4]) <= EvilHoleOpenDist) {
			g_api.setMode(game, unit, 10, 0, 0);
			g_api.delay(game, unit, 0x14);
		} else {
			g_api.idle(game, unit, 5);
		}
		return;
	}
	if (mode == 10) {
		g_api.setMode(game, unit, 0xb, 0, 0);
		g_api.delay(game, unit, 0x14);
		return;
	}
	if (mode != 0xb) {
		g_api.delay(game, unit, 1);
		return;
	}
	if (Count(ctl) == 0) {
		g_api.setMode(game, unit, 0, 0, 0);
		return;
	}
	const int frame = Frame(game);
	const int p2 = Aip(reinterpret_cast<void*>(ctl[5]), 2, *reinterpret_cast<uint8_t*>(&ctl[7]));
	int gap = frame - T0(ctl);
	if (gap < 0) {
		gap = -gap;
	}
	if (gap >= p2 && frame > 1) {
		T0(ctl) = frame - 1;  // D2R's think spawns when its timer is below the frame, then waits aip2
		g_api.evilHoleThink(game, unit, ctl);
		T0(ctl) = frame;
		return;
	}
	g_api.delay(game, unit, p2);
}

// D2R's think, then 1.09d's idle of 10 in place of its 15: Idle drops the unit's pending think event (type 2, 0x48b890) before it
// schedules the new one, so the second call replaces the first. No idle when the think killed the spawner (count 0 in range).
void InvisoThink(void* game, void* unit, Ctl* ctl) noexcept {
	Trace("inviso", "think", game, unit, ctl, 0);
	const bool dies = static_cast<int>(ctl[4]) <= Aip(reinterpret_cast<void*>(ctl[5]), 2, *reinterpret_cast<uint8_t*>(&ctl[7])) && Count(ctl) < 1;
	g_api.invisoThink(game, unit, ctl);
	if (!dies) {
		g_api.idle(game, unit, 10);
	}
}

// Likewise 20 in place of 25 for the nest, unless it died (more than the cap in range) or cast (its count went up).
void NestThink(void* game, void* unit, Ctl* ctl) noexcept {
	Trace("nest", "think", game, unit, ctl, 0);
	const uint32_t diff = *reinterpret_cast<uint8_t*>(&ctl[7]);
	const bool dies = static_cast<int>(ctl[4]) <= Aip(reinterpret_cast<void*>(ctl[5]), 2, diff) && Aip(reinterpret_cast<void*>(ctl[5]), 1, diff) < Count(ctl);
	const int before = Count(ctl);
	g_api.nestThink(game, unit, ctl);
	if (!dies && Count(ctl) == before) {
		g_api.idle(game, unit, 20);
	}
}

void InvisoInit(void* game, void* unit, Ctl* ctl) noexcept {
	T0(ctl) = Frame(game) + InvisoWait;
	Count(ctl) = Aip(reinterpret_cast<void*>(ctl[5]), 1, Diff(game));
	Trace("inviso", "init", game, unit, ctl, 0);
}

void NestInit(void* game, void* unit, Ctl* ctl) noexcept {
	T0(ctl) = Frame(game) + Aip(reinterpret_cast<void*>(ctl[5]), 3, Diff(game));
	Count(ctl) = 0;
	Trace("nest", "init", game, unit, ctl, 0);
}

// MinionSpawner: D2R's init sets t0 = frame; 1.09d's gap test (P2 or more from t0) is D2R's `t0 < frame` with t0 = frame + aip3.
void MinionInit(void* game, void* unit, Ctl* ctl) noexcept {
	T0(ctl) = Frame(game) + (ClassId(unit) == ClassDemonSpawner ? 0 : Aip(reinterpret_cast<void*>(ctl[5]), 3, Diff(game)));
	Count(ctl) = 0;
	Trace("minion", "init", game, unit, ctl, 0);
}

void MinionThink(void* game, void* unit, Ctl* ctl) noexcept {
	Trace("minion", "think", game, unit, ctl, 0);
	g_api.minionThink(game, unit, ctl);
}

struct Slot {
	int row;
	bool think;  // the +0x10 slot, else init at +8
	uint64_t expectedRva;  // 0: an empty slot
	void* fn;
};

}  // namespace ai104

void InstallAi104(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	using namespace ai104;
	const uint64_t base = context->exeBase;
	if (base == 0) {
		std::snprintf(report, size, "FAILED: no exe image, nothing changed");
		return;
	}
	g_trace = off_switch::Off("ai104trace");
	g_api.unitMode = reinterpret_cast<decltype(g_api.unitMode)>(base + UnitModeRva);
	g_api.setMode = reinterpret_cast<decltype(g_api.setMode)>(base + SetModeRva);
	g_api.idle = reinterpret_cast<decltype(g_api.idle)>(base + IdleRva);
	g_api.delay = reinterpret_cast<decltype(g_api.delay)>(base + DelayRva);
	g_api.skillRec = reinterpret_cast<decltype(g_api.skillRec)>(base + SkillRecRva);
	g_api.evilHoleThink = reinterpret_cast<ThinkFn>(base + ThinkEvilHole);
	g_api.invisoThink = reinterpret_cast<ThinkFn>(base + ThinkInviso);
	g_api.nestThink = reinterpret_cast<ThinkFn>(base + ThinkNest);
	g_api.minionThink = reinterpret_cast<ThinkFn>(base + ThinkMinion);
	const Slot slots[] = {
	    {RowBoneWall, false, InitBoneWall, reinterpret_cast<void*>(&BoneWallInit)},
	    {RowBoneWall, true, ThinkBoneWall, reinterpret_cast<void*>(&BoneWallThink)},
	    {RowEvilHole, false, 0, reinterpret_cast<void*>(&EvilHoleInit)},
	    {RowEvilHole, true, ThinkEvilHole, reinterpret_cast<void*>(&EvilHoleThink)},
	    {RowInvisoSpawner, false, 0, reinterpret_cast<void*>(&InvisoInit)},
	    {RowInvisoSpawner, true, ThinkInviso, reinterpret_cast<void*>(&InvisoThink)},
	    {RowMosquitoNest, false, 0, reinterpret_cast<void*>(&NestInit)},
	    {RowMosquitoNest, true, ThinkNest, reinterpret_cast<void*>(&NestThink)},
	    {RowMinionSpawner, false, InitMinion, reinterpret_cast<void*>(&MinionInit)},
	    {RowMinionSpawner, true, ThinkMinion, reinterpret_cast<void*>(&MinionThink)},
	};
	int done = 0;
	for (const Slot& s : slots) {
		const uint64_t rva = TableRva + s.row * RowSize + (s.think ? 0x10 : 8);
		const uint64_t expected = s.expectedRva ? base + s.expectedRva : 0;
		if (context->PatchWriteU64(rva, &expected, sizeof(expected), reinterpret_cast<uint64_t>(s.fn))) {
			++done;
		}
	}
	const int total = static_cast<int>(sizeof(slots) / sizeof(slots[0]));
	if (done == total) {
		std::snprintf(report, size, "on: BoneWall, EvilHole, InvisoSpawner, MosquitoNest and MinionSpawner as 1.09d (%d AI table slots)%s", done,
		              g_trace ? ", tracing" : "");
	} else {
		std::snprintf(report, size, "FAILED: %d of %d AI table slots written (the others hold something else), the rest left as D2R", done, total);
	}
}
