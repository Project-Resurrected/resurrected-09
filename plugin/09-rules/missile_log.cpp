// missile_log: part missilelog (#337): a trace, idle unless the word missilelogtrace is in 09-rules-off.txt. It logs each
// time the server or the client really makes one of the missiles of the skill casts #337 repaired, from D2R's two
// create functions (both take a parameter struct with the missile id at +0x20 and its level at +0x40, and return the missile, or null).
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

// (game, params) and (params, flag)
sigscan::Entry g_server {"MissileLogServer", "missilelog", sigscan::Kind::Code, 0, 0,
                         "40 55 57 41 56 48 8d 6c 24 c0 48 81 ec 40 01 00 00 48 8b 05 ?? ?? ?? ??"};
sigscan::Entry g_client {"MissileLogClient", "missilelog", sigscan::Kind::Code, 0, 0,
                         "89 54 24 10 55 57 41 55 41 57 48 8d 6c 24 c1 48 81 ec 88 00 00 00"};
sigscan::Entry* const g_ownEntries[] = {&g_server, &g_client};
constexpr sigscan::CacheRow Cache93847[] = {{&g_server, 0x5371a0}, {&g_client, 0x1b7760}};
constexpr sigscan::Cache Caches[] = {{0x6ab3782c, Cache93847, 2}};
sigscan::Entry* const g_uses[] = {&g_server, &g_client};
const own_sigs::Register g_register {"missilelog", g_uses, g_ownEntries, Caches};

// Entry bytes (whole instructions, none position dependent)
constexpr uint8_t ServerEntry[] = {0x40, 0x55, 0x57, 0x41, 0x56, 0x48, 0x8d, 0x6c, 0x24, 0xc0, 0x48, 0x81, 0xec, 0x40, 0x01, 0x00, 0x00};
constexpr uint8_t ClientEntry[] = {0x89, 0x54, 0x24, 0x10, 0x55, 0x57, 0x41, 0x55, 0x41, 0x57, 0x48, 0x8d, 0x6c, 0x24, 0xc1};

using ServerFn = void* (*)(void*, const uint8_t*) noexcept;
using ClientFn = void* (*)(const uint8_t*, uint32_t) noexcept;
ServerFn g_serverOrig = nullptr;
ClientFn g_clientOrig = nullptr;

void Log(const char* side, const uint8_t* params, const void* made) noexcept {
	const int32_t id = params != nullptr ? d2r::At<int32_t>(params, 0x20) : 0;
	// monsterlight, firehead, undeadmissile1-4
	if (id == 170 || id == 277 || (id >= 323 && id <= 326)) {
		plog::Info("missilelog: %s missile %d %s level %d", side, id, made != nullptr ? "created" : "NOT created", d2r::At<int32_t>(params, 0x40));
	}
}

auto Server(void* game, const uint8_t* params) noexcept -> void* {
	void* const made = g_serverOrig(game, params);
	Log("server", params, made);
	return made;
}

auto Client(const uint8_t* params, uint32_t flag) noexcept -> void* {
	void* const made = g_clientOrig(params, flag);
	Log("client", params, made);
	return made;
}

}  // namespace

void InstallMissileLog(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	if (!off_switch::Off("missilelogtrace")) {
		std::snprintf(report, size, "idle (trace: missilelogtrace)");
		return;
	}
	const bool server = context->InstallInlineHook(g_server.rva, ServerEntry, sizeof(ServerEntry), reinterpret_cast<void*>(Server),
	                                               reinterpret_cast<void**>(&g_serverOrig));
	const bool client = context->InstallInlineHook(g_client.rva, ClientEntry, sizeof(ClientEntry), reinterpret_cast<void*>(Client),
	                                               reinterpret_cast<void**>(&g_clientOrig));
	std::snprintf(report, size, "%s: server %s, client %s", server && client ? "on: tracing" : "FAILED",
	              server ? "hooked" : "bytes differ", client ? "hooked" : "bytes differ");
}
