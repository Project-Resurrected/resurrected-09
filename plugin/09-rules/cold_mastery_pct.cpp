// cold_mastery_pct: Cold Mastery lowers a monster's cold resist by a percent of it, as 1.09d does (#172, from #34).
//
// 1.09d D2Game 0x6fcae350 (the resist loop): when the target's total resist is at least 1 (and, for a monster, under 100),
// Cold Mastery's state gives `res -= pct * res / 100`, pct being D2Common Ordinal 11034 over Param1/Param2 (23 at level 1,
// 85 at level 20 with 10/100).
//
// D2R 0x44f8b0 (the pierce step of the resist function 0x4523e0, one caller at 0x452452) takes a flat amount off instead:
// `ESI -= EDI` (statlist entries, state entries at 1/5 when the defender's base is 100 or more) at 0x44fa67, then
// `ESI -= EBP` (the attacker's base of the stat) at 0x44fa7b. It skips a defender at 100 or more when ctx+0x24 is non-zero
// (a monster), so an immune monster is untouched (as 1.09d). The stat id is the row's field +0x10 (row = RDX), but RBP is
// reused inside the body, so no mid-body patch can still read it.
//
// This part hooks the entry. For the passive_cold_pierce stat (335) it calls the original with the incoming resist, takes
// pct = incoming - returned (the original subtracts exactly EDI+EBP, or nothing when it skipped), and returns
// `incoming - pct * incoming / 100` when the incoming resist is at least 1, else the incoming resist unchanged. Every other
// stat (fire, lightning, poison pierce, 333/334/336) is returned as the original computed it. The data side
// (merge/merge_109d.py COLD_MASTERY_PCT) makes the stat 1.09d's percent per level.
//
// Item "-% enemy cold resistance" is the same stat 335 in D2R (properties.txt pierce-cold), so it takes the same path. No
// merged item carries it. Kept from D2R: the 1/5 weight of the state's entries when the defender's base resist is 100 or
// more (practically unreachable: a base resist is normally 0), and a hireling at 100 or more is pierced (1.09d skips it).
#include <D2RLPlugin/api.h>

#include "log.h"
#include "off_switch.h"

#include <cstdint>
#include <cstdio>

namespace cold_mastery_pct {

constexpr int32_t ColdPierceStat = 335;  // passive_cold_pierce

// incoming: the resist before the pierce step; reduced: what D2R's step returned for it (incoming - the flat amount).
auto Apply(int32_t incoming, int32_t reduced) noexcept -> int32_t {
	const int64_t pct = static_cast<int64_t>(incoming) - reduced;
	if (incoming < 1) {
		return incoming;  // 1.09d: only a total of at least 1 is reduced (D2R would push 0 and below further down)
	}
	if (pct <= 0) {
		return reduced;  // D2R skipped it (an immune monster) or took nothing off
	}
	return static_cast<int32_t>(incoming - pct * incoming / 100);
}

}  // namespace cold_mastery_pct

namespace {

constexpr uint64_t Pierce = 0x44f8b0;
// push rbx / push rbp / push rsi / push r15 / sub rsp,0xc8
constexpr uint8_t PierceEntry[] = {0x40, 0x53, 0x55, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xc8, 0x00, 0x00, 0x00};
constexpr size_t StatOffset = 0x10;  // the row's stat id

using PierceFn = int32_t (*)(void* ctx, const uint8_t* row, int32_t resist) noexcept;
PierceFn g_original = nullptr;
bool g_trace = false;  // "cmtrace" in 09-rules-off.txt: log every stat 335 step (the game check turns it on)

auto ColdPierce(void* ctx, const uint8_t* row, int32_t resist) noexcept -> int32_t {
	const int32_t reduced = g_original(ctx, row, resist);
	int32_t stat = -1;
	if (row != nullptr) {
		stat = *reinterpret_cast<const int32_t*>(row + StatOffset);
	}
	if (stat != cold_mastery_pct::ColdPierceStat) {
		if (g_trace && stat != -1) {
			plog::Info("coldmastery: other stat %d resist %d out %d", stat, resist, reduced);
		}
		return reduced;
	}
	const int32_t out = cold_mastery_pct::Apply(resist, reduced);
	if (g_trace) {
		plog::Info("coldmastery: resist %d flat %d out %d", resist, resist - reduced, out);
	}
	return out;
}

}  // namespace

void InstallColdMasteryPct(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("cmtrace");
	const bool ok = context->InstallInlineHook(Pierce, PierceEntry, sizeof(PierceEntry), ColdPierce, &g_original);
	std::snprintf(report, size, ok ? "on: Cold Mastery takes a percent of the cold resist (0x%llx)%s"
	                               : "FAILED: bytes differ at 0x%llx, Cold Mastery stays flat%s",
	              static_cast<unsigned long long>(Pierce), g_trace ? ", tracing steps" : "");
}
