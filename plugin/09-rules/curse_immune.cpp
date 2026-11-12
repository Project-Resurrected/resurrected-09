// curseimmune: Lower Resist, Conviction and the other curses and auras leave a monster at 100 resist or more alone, as in
// 1.09d (#33). Research: docs/research/lower-resist-33.md (PR #159); the build plan is issue #33's comment, which replaces
// the doc's patch plan.
//
// 1.09d (D2Game 0x6fceab20, 0x6fcf2480): the curse callback makes the statlist first, then adds each reduction only if the
// target's current TOTAL for that resist (Ordinal 10519) is below 100. Players and the five hireling classes always take it.
// So a curse lands on every monster, and an immune one simply gets no reduction on that stat.
//
// D2R 3.3 (build 93847), the stat-value step 0x55bfb0 (game, target, stat, value) -> value, called once per stat by the curse
// callback 0x55a7e0 (Lower Resist, Amplify Damage, Decrepify, Weaken, Iron Maiden, Terror, Life Tap, Dim Vision, Defense
// Curse, Blood Mana: srvdo 30) and by the aura callback 0x5616f0 (Conviction, Holy Fire, Holy Shock, Sanctuary, the Ancients'
// pierce skills: srvdo 66): for stats 0x24 0x25 0x27 0x29 0x2b 0x2d, a value of 0 or less, a target that is not a player and
// not a pet (0x3af240), and a BASE resist (0x2f48c0) of 100 or more, it returns value/5. So D2R takes a fifth off an immune
// monster, and tests the base, not the total (a monster under 100 base but over 100 total is cut in full).
//
// Rule here, inside those two callbacks only: such a stat is 0 when the target's total is 100 or more, else the full
// value. The total (0x2f5020) leaves out the stat value the target's list of the same state already holds: D2R tests the
// target before it replaces the old list, 1.09d removes the old list first, so a recast would otherwise count the previous
// reduction. The state comes from the callback's own parameters: the entry hooks of 0x55a7e0 (params + 0x58, aurastate) and
// 0x5616f0 (record + 0). Outside those two callbacks (the other callers are 0x51e4b0, srvdo 163, and 0x55ac40, srvdo 61 Confuse, whose call is at 0x55ae15; neither has an in-game effect today)
// 0x55bfb0 keeps D2R's result.
//
// The curse callback also skips the whole target when the first stat comes out 0 (`jz 0x55a8c9` at 0x55a874): a Lower
// Resist on a fire-immune monster would not land at all, and an Amplify Damage on a physical-immune one neither. 1.09d
// always lands the curse, so that 2-byte jump becomes two NOPs (the zero first stat is then set on the list; 0 is no change).
//
// Install order: the stat-value hook first (it alone changes nothing outside the two callbacks), then the two context
// hooks, then the NOPs; every site is byte-checked. Missing a context hook leaves that callback on D2R's 1/5; missing the
// stat-value hook leaves all of it off.
//
// Test word in 09-rules-off.txt (the game check turns it on): citrace logs every decision in a callback and the result of
// every curse cast.
#include <D2RLPlugin/api.h>

#include "d2r.h"
#include "log.h"
#include "off_switch.h"

#include <cstdint>
#include <cstdio>

namespace curse_immune {

constexpr int32_t ImmuneAt = 100;

// The stats the stat-value step looks at: physical 0x24, magic 0x25, fire 0x27, light 0x29, cold 0x2b, poison 0x2d
auto Covered(int32_t stat) noexcept -> bool {
	switch (stat) {
		case 0x24: case 0x25: case 0x27: case 0x29: case 0x2b: case 0x2d:
			return true;
		default:
			return false;
	}
}

// 1.09d's value for one stat of a curse: value is the reduction the skill computed, exempt a player or a hireling, total
// the target's total for the stat without the old same-state list.
auto Apply(int32_t stat, int32_t value, bool exempt, int32_t total) noexcept -> int32_t {
	if (!Covered(stat) || value >= 1 || exempt) {
		return value;
	}
	return total >= ImmuneAt ? 0 : value;
}

// D2R's own result, for the trace and the unit test: value/5 (truncated) on a covered negative value when the BASE is 100+
auto D2r(int32_t stat, int32_t value, bool exempt, int32_t base) noexcept -> int32_t {
	if (!Covered(stat) || value >= 1 || exempt || base < ImmuneAt) {
		return value;
	}
	return value / 5;
}

}  // namespace curse_immune

namespace {

using d2r::At;
using d2r::Unit;

constexpr uint64_t StatValue = 0x55bfb0;
// mov [rsp+8],rbx / mov [rsp+0x10],rsi / push rdi / sub rsp,0x20 (15 bytes, whole instructions, none position dependent)
constexpr uint8_t StatValueEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20};
constexpr uint64_t CurseCallback = 0x55a7e0;  // (target, params) -> 1 landed
// mov [rsp+8],rbx / mov [rsp+0x18],rbp / mov [rsp+0x20],rsi / push rdi (the toolkit's ApplyCurseEntry)
constexpr uint8_t CurseEntry[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57};
constexpr uint64_t AuraCallback = 0x5616f0;  // (aura, target) -> 1
// push rbp / push rsi / push r12 / push r13 / push r14 / push r15 / lea rbp,[rsp-0x2f]
constexpr uint8_t AuraEntry[] = {0x40, 0x55, 0x56, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8d, 0x6c, 0x24, 0xd1};
constexpr uint64_t FirstStatJump = 0x55a874;  // `jz 0x55a8c9` after `test eax,eax`: the curse is dropped on a zero first stat
constexpr uint8_t FirstStatJumpBytes[] = {0x74, 0x53};
constexpr uint8_t FirstStatNops[] = {0x90, 0x90};

constexpr int CurseParamsState = 0x58;  // params: aurastate (the state the curse puts on the target)
constexpr int CurseParamsSkill = 0x18;
constexpr int CurseParamsLevel = 0x1c;
constexpr int CurseParamsFirstStat = 0x28;
constexpr int AuraRecord = 0x18;  // aura context: pointer to the record whose first dword is the state

using StatValueFn = int32_t (*)(void* game, Unit* target, int32_t stat, int32_t value) noexcept;
using CurseFn = int32_t (*)(Unit* target, uint8_t* params) noexcept;
using AuraFn = uint64_t (*)(uint8_t* aura, Unit* target) noexcept;
using IsPetFn = int32_t (*)(Unit* unit) noexcept;
using UnitStateListFn = void* (*)(Unit* unit, int32_t state) noexcept;
using ListStatValueFn = int32_t (*)(uint32_t dataFlag, void* list, int32_t stat, int32_t layer) noexcept;


StatValueFn g_statValue = nullptr;
CurseFn g_curse = nullptr;
AuraFn g_aura = nullptr;
bool g_trace = false;

struct Context {
	bool active = false;
	int32_t state = -1;
};
thread_local Context t_context;

// Sets the context for one callback and puts the previous one back (a callback can reach the stat step only inside itself)
struct Scope {
	Context saved;
	explicit Scope(int32_t state) noexcept : saved(t_context) {
		t_context.active = true;
		t_context.state = state;
	}
	~Scope() { t_context = saved; }
	Scope(const Scope&) = delete;
	Scope& operator=(const Scope&) = delete;
};

auto Exempt(Unit* target) noexcept -> bool {
	return At<int32_t>(target, d2r::rva::UnitType) == 0 || d2r::Engine<IsPetFn>(d2r::rva::IsPet)(target) != 0;
}

// The stat value the target's list of `state` holds for `stat` (what a recast replaces)
auto OwnContribution(void* game, Unit* target, int32_t state, int32_t stat) noexcept -> int32_t {
	if (state < 0) {
		return 0;
	}
	void* list = d2r::Engine<UnitStateListFn>(d2r::rva::UnitStateList)(target, state);
	if (list == nullptr) {
		return 0;
	}
	return d2r::Engine<ListStatValueFn>(d2r::rva::ListStatValue)(d2r::DataFlag(static_cast<d2r::Game*>(game)), list, stat, 0);
}

auto Hooked(void* game, Unit* target, int32_t stat, int32_t value) noexcept -> int32_t {
	if (g_statValue == nullptr) {
		return value;
	}
	if (!t_context.active || target == nullptr || d2r::api.unitStat == nullptr || !curse_immune::Covered(stat) || value >= 1) {
		return g_statValue(game, target, stat, value);
	}
	if (Exempt(target)) {
		return value;
	}
	const int32_t own = OwnContribution(game, target, t_context.state, stat);
	const int32_t total = d2r::api.unitStat(target, stat, 0) - own;
	const int32_t out = curse_immune::Apply(stat, value, false, total);
	if (g_trace) {
		const int32_t d2rOut = g_statValue(game, target, stat, value);
		plog::Info("curseimm: stat %d value %d class %d total %d own %d out %d d2r %d state %d", stat, value,
		           At<int32_t>(target, d2r::rva::UnitClassId), total, own, out, d2rOut, t_context.state);
	}
	return out;
}

auto HookedCurse(Unit* target, uint8_t* params) noexcept -> int32_t {
	if (g_curse == nullptr) {
		return 0;
	}
	if (params == nullptr) {
		return g_curse(target, params);
	}
	const int32_t state = At<int32_t>(params, CurseParamsState);
	const Scope scope(state);
	const int32_t r = g_curse(target, params);
	if (g_trace) {
		plog::Info("curseimm: curse skill %d level %d state %d first stat %d class %d landed %d", At<int32_t>(params, CurseParamsSkill),
		           At<int32_t>(params, CurseParamsLevel), state, At<int32_t>(params, CurseParamsFirstStat),
		           target != nullptr ? At<int32_t>(target, d2r::rva::UnitClassId) : -1, r);
	}
	return r;
}

auto HookedAura(uint8_t* aura, Unit* target) noexcept -> uint64_t {
	if (g_aura == nullptr) {
		return 0;
	}
	int32_t state = -1;
	if (aura != nullptr) {
		const uint8_t* record = At<const uint8_t*>(aura, AuraRecord);
		if (record != nullptr) {
			state = At<int32_t>(record, 0);
		}
	}
	const Scope scope(state);
	return g_aura(aura, target);
}

}  // namespace

void InstallCurseImmune(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	g_trace = off_switch::Off("citrace");
	if (!context->InstallInlineHook(StatValue, StatValueEntry, sizeof(StatValueEntry), Hooked, &g_statValue)) {
		g_statValue = nullptr;
		std::snprintf(report, size, "FAILED: bytes differ at 0x%llx, curses keep D2R's fifth on immune monsters",
		              static_cast<unsigned long long>(StatValue));
		return;
	}
	const bool curse = context->InstallInlineHook(CurseCallback, CurseEntry, sizeof(CurseEntry), HookedCurse, &g_curse);
	const bool aura = context->InstallInlineHook(AuraCallback, AuraEntry, sizeof(AuraEntry), HookedAura, &g_aura);
	const bool lands = curse && context->PatchBytes(FirstStatJump, FirstStatJumpBytes, sizeof(FirstStatJumpBytes), FirstStatNops,
	                                                sizeof(FirstStatNops));
	if (!curse) {
		g_curse = nullptr;
	}
	if (!aura) {
		g_aura = nullptr;
	}
	std::snprintf(report, size, "%s: curses %s, auras %s, curse lands on a zero first stat %s (0x%llx, 0x%llx, 0x%llx, 0x%llx)%s",
	              curse && aura && lands ? "on" : "PARTLY", curse ? "skip immune stats" : "FAILED (D2R's fifth)",
	              aura ? "skip immune stats" : "FAILED (D2R's fifth)", lands ? "yes" : "NO (D2R's skip)",
	              static_cast<unsigned long long>(StatValue), static_cast<unsigned long long>(CurseCallback),
	              static_cast<unsigned long long>(AuraCallback), static_cast<unsigned long long>(FirstStatJump),
	              g_trace ? ", tracing" : "");
}
