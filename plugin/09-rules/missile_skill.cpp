// missile_skill: part missileskill (#337): skill 183 MissileSkill1 fires as in 1.09d.
//
// 1.09d's functions for the skill (server 0x6fce5d10, client 0x6fac21c0) take the skill level as the missile id and the
// monster's level as the missile's level; its AIs set that level just before the cast. D2R's generic functions
// (srvdofunc 110 0x57b120, cltdofunc 66 0x223ab0) fire srvmissile / cltmissile, blank for this skill: nothing comes out.
// Each hook puts the id in the blank column for the one call; every other skill and level runs as D2R.
//
// Test word in 09-rules-off.txt: missileskilltrace logs every cast and hooks D2R's server missile create (0x4333f0) to
// log each of these missiles that was really made.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace missileskill {

// The missiles the ported AIs ask for: ZakarumPriest 170, Vampire 277, AbyssKnight 323-326. Matched on the low byte:
// shortcut: the client's level arrives by network and D2 carries it in a byte (not checked on D2R); match the whole
// level if the game check's client line shows it whole. Any other level (1, the data's own) keeps D2R: no missile.
auto MissileFor(int32_t level) noexcept -> int32_t {
	for (const int32_t id : {170, 277, 323, 324, 325, 326}) {
		if ((level & 0xff) == (id & 0xff)) {
			return id;
		}
	}
	return -1;
}

}  // namespace missileskill

namespace {

using Unit = d2r::Unit;
template <typename R, typename... A>
using Fn = R (*)(A...) noexcept;

constexpr int32_t SkillMissile = 183, StatLevel = 12;
constexpr int SrvMissileOff = 0x68, CltMissileOff = 0x140;  // skills record: srvmissile, cltmissile

// (game, unit, skill, level)
sigscan::Entry g_srvDo {"MissileSkillSrvDo", "missileskill", sigscan::Kind::Code, 0, 0,
                        "48 89 5c 24 10 48 89 6c 24 18 44 89 4c 24 20 56 57 41 56"};
// (unit, skill, level)
sigscan::Entry g_cltDo {"MissileSkillCltDo", "missileskill", sigscan::Kind::Code, 0, 0,
                        "48 89 5c 24 08 44 89 44 24 18 55 56 57 41 56 41 57 48 83 ec 50"};
// (game, missile, unit, skill, level, 7 more) -> the missile, or null. Trace only, so not in g_uses.
sigscan::Entry g_create {"MissileSkillCreate", "missileskill", sigscan::Kind::Code, 0, 0,
                         "40 55 53 56 57 41 56 41 57 48 8d 6c 24 f9 48 81 ec f8 00 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4 48 89 45 ef "
                         "0f 57 c0 33 c0 48 89 45 df 45 8b f9 49 8b f8"};
sigscan::Entry* const g_ownEntries[] = {&g_srvDo, &g_cltDo, &g_create};
constexpr sigscan::CacheRow Cache93847[] = {{&g_srvDo, 0x57b120}, {&g_cltDo, 0x223ab0}, {&g_create, 0x4333f0}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 3}};
sigscan::Entry* const g_uses[] = {&g_srvDo, &g_cltDo, &d2r::sig::GetSkillRecord, &d2r::sig::UnitStat, &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"missileskill", g_uses, g_ownEntries, Caches};

// Entry bytes (whole instructions, none position dependent)
constexpr uint8_t SrvEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18,
                                0x44, 0x89, 0x4c, 0x24, 0x20, 0x56, 0x57, 0x41, 0x56};
constexpr uint8_t CltEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x44, 0x89, 0x44, 0x24, 0x18,
                                0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x50};
constexpr uint8_t CreateEntry[] = {0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8d, 0x6c, 0x24, 0xf9};

using SrvFn = int32_t (*)(uint8_t*, Unit*, int32_t, int32_t) noexcept;
using CltFn = int32_t (*)(Unit*, int32_t, int32_t) noexcept;
SrvFn g_srvOrig = nullptr;
CltFn g_cltOrig = nullptr;
std::atomic<uint32_t> g_srvHits, g_cltHits;
bool g_trace = false;

using CreateFn = void* (*)(void*, int32_t, Unit*, int32_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                           uint64_t) noexcept;
CreateFn g_createOrig = nullptr;

auto Create(void* game, int32_t missile, Unit* u, int32_t skill, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8,
            uint64_t a9, uint64_t a10, uint64_t a11) noexcept -> void* {
	void* const made = g_createOrig(game, missile, u, skill, a5, a6, a7, a8, a9, a10, a11);
	if (skill == SkillMissile && missileskill::MissileFor(missile) == missile) {
		plog::Info("missileskill: server missile %d %s", missile, made != nullptr ? "created" : "NOT created");
	}
	return made;
}

// Runs call(missileLevel) with the record's blank missile column holding 1.09d's missile; call(level) otherwise.
template <typename Call>
auto Fire(const char* side, std::atomic<uint32_t>& hits, Unit* u, uint32_t bank, int32_t skill, int32_t level, int column,
          Call call) noexcept -> int32_t {
	const int32_t id = skill == SkillMissile && u != nullptr ? missileskill::MissileFor(level) : -1;
	auto* const rec = id < 0 ? nullptr
	                         : const_cast<uint8_t*>(d2r::Engine<Fn<const uint8_t*, uint32_t, int32_t>>(d2r::sig::GetSkillRecord)(bank, skill));
	auto* const slot = rec == nullptr ? nullptr : reinterpret_cast<int16_t*>(rec + column);
	if (slot == nullptr || *slot >= 0) {
		return call(level);
	}
	int32_t monLevel = d2r::Engine<Fn<int32_t, Unit*, int32_t, int32_t>>(d2r::sig::UnitStat)(u, StatLevel, 0);
	monLevel = monLevel > 0 ? monLevel : 1;
	const int16_t blank = *slot;
	*slot = static_cast<int16_t>(id);
	const int32_t fired = call(monLevel);
	*slot = blank;
	if (g_trace || plog::Sample(hits)) {
		plog::Info("missileskill: %s missile %d (skill level %d, missile level %d) %s (%u so far)", side, id, level, monLevel,
		           fired != 0 ? "asked for" : "REFUSED", hits.load());
	}
	return fired;
}

auto SrvDo(uint8_t* game, Unit* u, int32_t skill, int32_t level) noexcept -> int32_t {
	const uint32_t bank = game != nullptr ? d2r::At<uint8_t>(game, 0x106) : 0;
	return Fire("server", g_srvHits, u, bank, skill, level, SrvMissileOff,
	            [&](int32_t l) noexcept { return g_srvOrig(game, u, skill, l); });
}

auto CltDo(Unit* u, int32_t skill, int32_t level) noexcept -> int32_t {
	const uint32_t bank = u != nullptr ? d2r::At<uint8_t>(u, 0x1bd) : 0;
	return Fire("client", g_cltHits, u, bank, skill, level, CltMissileOff,
	            [&](int32_t l) noexcept { return g_cltOrig(u, skill, l); });
}

}  // namespace

void InstallMissileSkill(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("missileskilltrace");
	const bool traced = g_trace && g_create.rva != 0 &&
	                    context->InstallInlineHook(g_create.rva, CreateEntry, sizeof(CreateEntry), reinterpret_cast<void*>(Create),
	                                               reinterpret_cast<void**>(&g_createOrig));
	const bool srv = context->InstallInlineHook(g_srvDo.rva, SrvEntry, sizeof(SrvEntry), reinterpret_cast<void*>(SrvDo),
	                                            reinterpret_cast<void**>(&g_srvOrig));
	const bool clt = context->InstallInlineHook(g_cltDo.rva, CltEntry, sizeof(CltEntry), reinterpret_cast<void*>(CltDo),
	                                            reinterpret_cast<void**>(&g_cltOrig));
	std::snprintf(report, size, "%s: skill 183 server 0x%llx %s, client 0x%llx %s%s", srv && clt ? "on" : "FAILED",
	              static_cast<unsigned long long>(g_srvDo.rva), srv ? "hooked" : "bytes differ",
	              static_cast<unsigned long long>(g_cltDo.rva), clt ? "hooked" : "bytes differ", g_trace ? (traced ? ", tracing" : ", trace hook FAILED") : "");
}
