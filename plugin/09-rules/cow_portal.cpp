// cowportal: a player who has not finished the cow level quest cannot step into a portal to the Secret Cow Level, whoever
// opened it and whichever portal object it is (#163, left over from #47 / PR #161).
//
// 1.09d (D2Game 0x6fc6cdc0, the portal's operate function): a portal in level 1 (Rogue Encampment) whose destination is
// 39 refuses the operating player unless THEIR quest 0x1a (classic) or 0x28 (expansion) is complete (reply code 0x12). It
// asks nothing about the portal's class or owner.
//
// D2R 3.3 (build 93847), operate function 0x58f680 (context {game, portal +8, player +0x10}, 1 done / 0 refused, a refusal
// sends code 0x14 through 0x491960): the quest block runs only for object class 59 (the town portal), and is skipped when
// the portal or its partner is the player's own (player data +0xa0). So D2R lets in (a) anyone through class 60, the
// permanent portal the cube's Cow Portal recipe makes (PortalMaker called with 0x3c at 0x5da3e8; D2R checks the quest of
// the player who opens it, not of the one who enters), and (b) a player through their own town portal's twin in the
// Rogue Encampment. #161 kept the cow level in `levels` QuestFlag, which stops only another player's class-59 portal.
// Both findings are from reading the code (Ghidra / capstone on a private copy), not from a second player in game.
//
// Rule here, one check before D2R's: portal in level 1, destination 39, operating player's quest incomplete -> refuse
// with D2R's own failure reply. Everything else goes to D2R untouched. Fails closed: a player with no quest record is
// refused. The site is byte-checked; on a mismatch the part stays off and says so.
//
// Test words in 09-rules-off.txt (the game check turns them on): cowtrace logs every portal operate that reaches the
// check, with D2R's own verdict beside ours; cowtest also gives a class-60 portal without a destination (the console's
// ospawn makes one) the cow level, which the cube's recipe would have set.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <cstdint>
#include <cstdio>
#include <iterator>

namespace cow_portal {

constexpr int32_t CowLevel = 39;
constexpr int32_t TownLevel = 1;
constexpr int32_t TownPortalClass = 59;

// The quest D2R and 1.09d both ask for the cow level: 0x1a in classic, 0x28 in an expansion
auto QuestFor(uint32_t dataFlag) noexcept -> int32_t {
	return dataFlag == 1 ? 0x1a : 0x28;
}

// Our rule: refuse a portal in the Rogue Encampment to the cow level when the operating player's quest is not done
auto Refuse(int32_t portalLevel, int32_t destLevel, bool questDone) noexcept -> bool {
	return portalLevel == TownLevel && destLevel == CowLevel && !questDone;
}

// D2R's rule for the same portal, for the trace and the unit test: only class 59 is asked, and not when it is the
// player's own pair
auto D2rAllows(int32_t portalLevel, int32_t destLevel, int32_t objectClass, bool own, bool questDone) noexcept -> bool {
	if (portalLevel != TownLevel || destLevel != CowLevel) {
		return true;
	}
	if (objectClass != TownPortalClass || own) {
		return true;
	}
	return questDone;
}

}  // namespace cow_portal

namespace {

using d2r::At;
using d2r::Unit;

// The three code addresses are 09's own signature entries (own_sigs.h): the pattern is the function's first bytes, `Code`,
// found exactly once on both builds (tools/address_scan.py); the cache rows give the RVA on each known build.
sigscan::Entry g_portalOperate {"CowPortalOperate", "cowportal", sigscan::Kind::Code, 0, 0,
                                "48 89 4c 24 08 55 53 56 57 41 56 41 57"};
sigscan::Entry g_sendRefusal {"CowSendRefusal", "cowportal", sigscan::Kind::Code, 0, 0,
                              "48 89 5c 24 08 48 89 74 24 18 57 48 83 ec 20 49 8b f8 0f b7 f2"};
sigscan::Entry g_partnerPortal {"CowPartnerPortal", "cowportal", sigscan::Kind::Code, 0, 0,
                                "48 89 5c 24 10 48 89 6c 24 18 48 89 74 24 20 57 41 56 41 57 48 83 ec 30 48 8b fa"};
sigscan::Entry* const g_ownEntries[] = {&g_portalOperate, &g_sendRefusal, &g_partnerPortal};
constexpr sigscan::CacheRow Cache93847[] = {{&g_portalOperate, 0x58f680}, {&g_sendRefusal, 0x491960}, {&g_partnerPortal, 0x490070}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 3}};
// Everything the part reads: its own entries, the shared ones, and the record offsets (UnitType, PlayerQuests, ...)
sigscan::Entry* const g_uses[] = {&g_portalOperate,       &g_sendRefusal,       &g_partnerPortal,
                                  &d2r::sig::UnitPlayerData, &d2r::sig::QuestFlag, &d2r::sig::PortalLevel,
                                  &d2r::sig::SetPortalLevel, &d2r::sig::UnitRoom,  &d2r::sig::RoomLevelId,
                                  &d2r::sig::RecordOffsets};
const own_sigs::Register g_register {"cowportal", g_uses, g_ownEntries, Caches};

// mov [rsp+8],rcx / push rbp / push rbx / push rsi / push rdi / push r14 / push r15 / mov rbp,rsp (16 bytes, whole
// instructions, none position dependent)
constexpr uint8_t PortalOperateEntry[] = {0x48, 0x89, 0x4c, 0x24, 0x08, 0x55, 0x53, 0x56,
                                          0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8b, 0xec};
// g_sendRefusal: (player, code, player), D2R's own failure reply; g_partnerPortal: (game, portal) -> the other end of the
// pair, or null
constexpr int32_t RefusalCode = 0x14;
constexpr int PlayerOwnPortal = 0xa0;  // player data: unit id of the player's own town portal
constexpr int ContextGame = 0;
constexpr int ContextPortal = 8;
constexpr int ContextPlayer = 0x10;
constexpr int UnitTypeObject = 2;
constexpr int UnitTypePlayer = 0;

using OperateFn = int32_t (*)(uint8_t* context) noexcept;
using UnitFn = void* (*)(Unit* unit) noexcept;
using LevelOfRoomFn = int32_t (*)(void* room) noexcept;
using PortalLevelFn = uint16_t (*)(Unit* portal) noexcept;
using SetPortalLevelFn = void (*)(Unit* portal, int32_t level) noexcept;
using QuestFlagFn = int32_t (*)(void* record, int32_t quest, int32_t bit) noexcept;
using SendFn = void (*)(Unit* player, int32_t code, Unit* again) noexcept;
using PartnerFn = Unit* (*)(void* game, Unit* portal) noexcept;

OperateFn g_operate = nullptr;
bool g_trace = false;
bool g_test = false;

// 1 when the player's quest for the cow level is done, 0 when not, -1 when there is no record (the caller refuses)
auto QuestDone(void* game, Unit* player) noexcept -> int32_t {
	auto* data = static_cast<uint8_t*>(d2r::Engine<UnitFn>(d2r::sig::UnitPlayerData)(player));
	if (data == nullptr) {
		return -1;
	}
	const int32_t difficulty = At<uint8_t>(game, d2r::rva::GameDifficulty);
	if (difficulty > 2) {
		return -1;
	}
	void* record = At<void*>(data, d2r::rva::PlayerQuests + difficulty * 8);
	if (record == nullptr) {
		return -1;
	}
	const int32_t quest = cow_portal::QuestFor(d2r::DataFlag(static_cast<d2r::Game*>(game)));
	return d2r::Engine<QuestFlagFn>(d2r::sig::QuestFlag)(record, quest, 0) != 0 ? 1 : 0;
}

auto IsOwn(void* game, Unit* portal, Unit* player) noexcept -> bool {
	auto* data = static_cast<uint8_t*>(d2r::Engine<UnitFn>(d2r::sig::UnitPlayerData)(player));
	if (data == nullptr) {
		return false;
	}
	const int32_t mine = At<int32_t>(data, PlayerOwnPortal);
	if (mine == 0) {
		return false;
	}
	if (At<int32_t>(portal, d2r::rva::UnitIdField) == mine) {
		return true;
	}
	const Unit* partner = d2r::Engine<PartnerFn>(g_partnerPortal)(game, portal);
	return partner != nullptr && At<int32_t>(partner, d2r::rva::UnitIdField) == mine;
}

auto Hooked(uint8_t* context) noexcept -> int32_t {
	if (g_operate == nullptr) {
		return 0;
	}
	if (context == nullptr) {
		return g_operate(context);
	}
	void* game = At<void*>(context, ContextGame);
	auto* portal = At<Unit*>(context, ContextPortal);
	auto* player = At<Unit*>(context, ContextPlayer);
	if (game == nullptr || portal == nullptr || player == nullptr ||
	    At<int32_t>(portal, d2r::rva::UnitType) != UnitTypeObject ||
	    At<int32_t>(player, d2r::rva::UnitType) != UnitTypePlayer) {
		return g_operate(context);
	}
	const int32_t klass = At<int32_t>(portal, d2r::rva::UnitClassId);
	int32_t dest = d2r::Engine<PortalLevelFn>(d2r::sig::PortalLevel)(portal);
	if (g_test && klass == 60 && dest == 0) {
		d2r::Engine<SetPortalLevelFn>(d2r::sig::SetPortalLevel)(portal, cow_portal::CowLevel);
		dest = cow_portal::CowLevel;
	}
	if (dest != cow_portal::CowLevel) {
		return g_operate(context);
	}
	void* room = d2r::Engine<UnitFn>(d2r::sig::UnitRoom)(portal);
	const int32_t level = room != nullptr ? d2r::Engine<LevelOfRoomFn>(d2r::sig::RoomLevelId)(room) : -1;
	if (level != cow_portal::TownLevel) {
		return g_operate(context);
	}
	const int32_t done = QuestDone(game, player);
	const bool refuse = done != 1;
	if (g_trace) {
		const bool own = IsOwn(game, portal, player);
		plog::Info("cowportal: class %d level %d dest %d own %d quest %d d2r %s ours %s", klass, level, dest, own ? 1 : 0, done,
		           cow_portal::D2rAllows(level, dest, klass, own, done == 1) ? "allow" : "refuse", refuse ? "refuse" : "allow");
	}
	if (refuse) {
		d2r::Engine<SendFn>(g_sendRefusal)(player, RefusalCode, player);
		return 0;
	}
	return g_operate(context);
}

}  // namespace

void InstallCowPortal(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("cowtrace");
	g_test = off_switch::Off("cowtest");
	// plugin.cpp resolves every registered entry (own_sigs::ResolveAll) before the install; again here is a cache lookup
	sigscan::Resolve(g_ownEntries, std::size(g_ownEntries), context->exeBase, Caches, std::size(Caches));
	const uint64_t PortalOperate = g_portalOperate.rva;  // the part runs only when its `uses` all resolved
	if (!context->InstallInlineHook(PortalOperate, PortalOperateEntry, sizeof(PortalOperateEntry), Hooked, &g_operate)) {
		g_operate = nullptr;
		std::snprintf(report, size,
		              "FAILED: bytes differ at 0x%llx, the cow level stays open to a player without the quest through class 60 "
		              "portals and their own town portal's twin",
		              static_cast<unsigned long long>(PortalOperate));
		return;
	}
	std::snprintf(report, size,
	              "on: a portal from the Rogue Encampment to the cow level refuses a player without the quest, whatever its "
	              "class or owner (0x%llx)%s%s",
	              static_cast<unsigned long long>(PortalOperate), g_trace ? ", tracing" : "", g_test ? ", test destination" : "");
}
