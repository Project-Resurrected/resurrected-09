// 09-rules: Era of Destruction's engine rules (1.09d behaviour the tables cannot carry). Built on d2rAI-toolkit's shared
// plugin library (shared/plugin-common): log, crash guard, image guard, off switch, environment guard.
//
// Target: D2R 3.3.0 build 93847 under D2RLoader 1.3.1, PluginSDK 0.4.0.
//
// At load: one "<version> loaded (...)" log line (the game checks wait for it), the off-switch words, the image check,
// then one line per part. The console command "09-rules" prints the state of every part.
//
// Adding a rule: write Install<Part>(context, report, size) in its own file and add a row to g_parts with a one-word
// name (the word 09-rules-off.txt uses) and whether it needs the expected image. CMake globs 09-rules/*.cpp, so a new
// file needs no CMake edit. A part whose engine addresses are signature entries registers them in its own file
// (own_sigs.h, which also tells how to convert a file): it then installs on any image where they all resolved, and
// this file needs no edit for it.
//
// Reserved parts (convention for tickets that run in parallel): the declaration and the g_parts row are added here
// ahead of time, with a stub file that reports "off: not built yet", so the ticket edits nothing in this file. The ticket
// fills in its own files only:
//   - 09-rules/<part>.cpp, one .cpp per part, named after the file (crushing_blow.cpp), not the off-switch word
//   - plugin/tests/<part>_test.cpp, which CMake pairs with 09-rules/<part>.cpp (configure fails on a mismatch)
//   - its own block in docs/differences.md
// A live status line rewrites the `report` buffer the part was given in Install<Part>, or gives its g_parts row a state
// function (toolkit parts.h).
// A part that turns out not to be needed reports "off: not needed (#n)" and keeps its row; once every reserved part has
// landed, such rows and their stubs are removed in one follow-up.
// Reserved parts: crushblow (crushing_blow.cpp, #28), corpseexp (corpse_exp.cpp, #41) and atma (atma.cpp, #50), all built;
// openwounds (open_wounds.cpp, #27), monlevel (monster_level.cpp, #59), monhp (monster_hp.cpp, #60), charmroll (charm_roll.cpp, #61) and ancientsxp (ancients_xp.cpp, #51), reserved by #120.
// Monster AI parts, reserved by #253 (one per build ticket, file and ticket in the stub): aicast (ai_cast.cpp, #254),
// ai100small (ai_100_small.cpp, #255), ai100med1 (ai_100_med1.cpp, #256), ai100med2 (ai_100_med2.cpp, #257), ai100hard
// (ai_100_hard.cpp, #258), ai101unres (ai_101_unres.cpp, #260), ai101small (ai_101_small.cpp, #261), ai101med (ai_101_med.cpp,
// #262), ai101hard1 (ai_101_hard1.cpp, #263), ai101hard2 (ai_101_hard2.cpp, #264), ai102med (ai_102_med.cpp, #266), ai102hard
// (ai_102_hard.cpp, #267), ai104 (ai_104.cpp, #104), ai105 (ai_105.cpp, #105), ai106med (ai_106_med.cpp, #269), ai106hard
// (ai_106_hard.cpp, #270), ai107small (ai_107_small.cpp, #271, #285), ai107med (ai_107_med.cpp, #272).
// A part's own status line says whether it is built.
#include <D2RLPlugin/api.h>

#include "build_guard.h"
#include "crash_guard.h"
#include "d2r.h"
#include "env_guard.h"
#include "log.h"
#include "off_switch.h"
#include "own_sigs.h"
#include "parts.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>

static_assert(D2RL_PLUGIN_ABI_VERSION <= 4, "D2RLoader 1.3.1 refuses plugins above ABI 4: use third_party/PluginSDK");

void InstallOffsetCalibration(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // offset_calibration.cpp (#323)
void InstallDrCap(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // dr_cap.cpp
void InstallWarlock(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // warlock.cpp
void WarlockStatus(char* report, size_t size) noexcept;  // warlock.cpp
void InstallExpansionOnlyLoad(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // expansion_only.cpp (#389)
void InstallExpansionOnlyTouch(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // expansion_only.cpp (#389)
void InstallExpansionOnlyPlay(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // expansion_only.cpp (#389)
void InstallExpansionOnlyConvert(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // expansion_only.cpp (#389)
void InstallExpansionOnlyCreate(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // expansion_only.cpp (#389)
void InstallLeech(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // leech.cpp
void InstallCrushingBlow(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // crushing_blow.cpp (#28)
void InstallCorpseExp(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // corpse_exp.cpp (#41)
void InstallAtma(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // atma.cpp (#50)
void InstallOpenWounds(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // open_wounds.cpp (#27)
void InstallMonsterLevel(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // monster_level.cpp (#59)
void InstallTcDrop(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // tc_drop.cpp (#46, trace only)
void InstallMonsterHp(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // monster_hp.cpp (#60)
void InstallCharmRoll(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // charm_roll.cpp (#61)
void InstallAncientsXp(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ancients_xp.cpp (#51)
void InstallLootFilter(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // loot_filter.cpp (#134)
void InstallUmodTimer(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // umod_timer.cpp (#40)
void InstallItemReqCap(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // item_req_cap.cpp (#45)
void InstallItemReqLog(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // item_req_trace.cpp (#45, trace only)

void InstallColdMasteryPct(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // cold_mastery_pct.cpp (#172)
void InstallEvade(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // evade.cpp (#37)
void InstallInterruptGate(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // interrupt_gate.cpp (#37)
void InstallInterruptWrapperTrace(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // interrupt_gate.cpp (#37)
void InstallKnockbackGate(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // knockback_gate.cpp (#37)
void InstallDualWield(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // dual_wield.cpp (#30)
void InstallHitRecovery(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // hit_recovery.cpp (#38)
void InstallHitClickTrace(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // hit_click_trace.cpp (#225, trace only)
void InstallBlockLock(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // block_lock.cpp (#36)
void InstallCurseImmune(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // curse_immune.cpp (#33)
void InstallReduceDefense(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // reduce_defense.cpp (#35)
void InstallMonsterAr(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // monster_ar.cpp (#367)
void InstallCowPortal(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // cow_portal.cpp (#163)
void InstallHireGear(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // hire_gear.cpp (#42)
void InstallHireLevel(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // hire_level.cpp (#42)
void InstallCursed(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // cursed_amplify.cpp (#179)
void InstallManaBurn(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // mana_burn.cpp (#354)
void InstallMinionBonus(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // unique_packs.cpp (#354)
void InstallFollowers(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // unique_packs.cpp (#354)
void InstallRoyalStrike(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // royal_strike.cpp (#354)
void InstallTerrorLength(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // terror_length.cpp (#354)
void InstallAbsorbOrder(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // absorb_order.cpp (#354)
void InstallEnchantMissile(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // enchant_missile.cpp (#354)
void InstallPetDefense(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // pet_defense.cpp (#354)
void InstallNextHit(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // next_hit.cpp (#354)
void InstallExtraFast(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // champion_mods.cpp (#354)
void InstallChampionTypes(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // champion_mods.cpp (#354)
void InstallAuraEnchanted(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // champion_mods.cpp (#354)
void InstallMonsterPoison(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // code_numbers.cpp (#354)
void InstallChampionCc(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // code_numbers.cpp (#354)
void InstallHellforge(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // code_numbers.cpp (#354)
void InstallMercExperience(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // code_numbers.cpp (#354)
void InstallRecharge(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // code_numbers.cpp (#354)
void InstallBigLife(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // big_life.cpp
void InstallAbsenteeSkills(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // absentee_skills.cpp (#49)
void InstallAiCast(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_cast.cpp (#254)
void InstallAi100Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_100_small.cpp (#255)
void InstallAi100Med1(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_100_med1.cpp (#256)
void InstallAi100Med2(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_100_med2.cpp (#257)
void InstallAi100Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_100_hard.cpp (#258)
void InstallAi101Unres(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_101_unres.cpp (#260)
void InstallAi101Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_101_small.cpp (#261)
void InstallAi101Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_101_med.cpp (#262)
void InstallAi101Hard1(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_101_hard1.cpp (#263)
void InstallMissileLog(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // missile_log.cpp (#337)
void InstallAi101Hard2(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_101_hard2.cpp (#264)
void InstallAi102Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_102_med.cpp (#266)
void InstallAi102Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_102_hard.cpp (#267)
void InstallAi104(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_104.cpp (#104)
void InstallAi105(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_105.cpp (#105)
void InstallAi106Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_106_med.cpp (#269)
void InstallAi106Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_106_hard.cpp (#270)
void InstallAi106Sw(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_106_hard.cpp (#270, ShadowWarrior)
void InstallAi106Pet(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_106_hard.cpp (#270, trace only)
void InstallAi107Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_107_small.cpp (#271)
void InstallAi107Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_107_med.cpp (#272)
void InstallAi107Ov(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_107_med.cpp (#300, Overseer)
void InstallAi107Su(const D2RL::PluginContext* context, char* report, size_t size) noexcept;  // ai_107_med.cpp (#301, Succubus)

namespace {

constexpr const char* PluginName = MODKIT_PLUGIN_NAME;
constexpr const char* PluginVersion = MODKIT_PLUGIN_VERSION;

const D2RL::PluginContext* g_context = nullptr;
uint32_t g_stamp = 0;
char g_selfPath[520] = "?";

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = MODKIT_PLUGIN_NAME,
	.name        = MODKIT_PLUGIN_NAME,
	.version     = MODKIT_PLUGIN_VERSION,
	.author      = "Synpoo",
	.description = "Lord of Destruction 1.09d engine rules for Era of Destruction.",
	.flags       = D2RL::PluginFlags::Shared | D2RL::PluginFlags::ModScopedOnly | D2RL::PluginFlags::NativeHooks,
};

void InstallEnvironment(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	StartEnvironmentGuard(context, MODKIT_MOD_NAME);
	EnvironmentStatus(report, size);
}

// Live status lines: the environment guard checks again after load, the Warlock write lands once the front end is up.
void EnvironmentState(const parts::Part&, char* out, size_t size) noexcept { EnvironmentStatus(out, size); }
void WarlockState(const parts::Part&, char* out, size_t size) noexcept { WarlockStatus(out, size); }

parts::Part g_parts[] = {
	{"envguard", false, InstallEnvironment, EnvironmentState},
	{"offsets", false, InstallOffsetCalibration},  // #323: record offsets found at table load, any build
	{"drcap", true, InstallDrCap},
	{"warlock", true, InstallWarlock, WarlockState},
	{"expload", true, InstallExpansionOnlyLoad},  // #389: in expansion_only.cpp
	{"exptouch", true, InstallExpansionOnlyTouch},  // #389: in expansion_only.cpp
	{"expplay", true, InstallExpansionOnlyPlay},  // #389: in expansion_only.cpp
	{"expconvert", true, InstallExpansionOnlyConvert},  // #389: in expansion_only.cpp
	{"expcreate", true, InstallExpansionOnlyCreate},  // #389: in expansion_only.cpp
	{"leech", true, InstallLeech},
	{"crushblow", true, InstallCrushingBlow},  // #28
	{"corpseexp", true, InstallCorpseExp},  // #41
	{"atma", true, InstallAtma},  // #50
	{"openwounds", true, InstallOpenWounds},  // #27
	{"monlevel", true, InstallMonsterLevel},  // #59
	{"tcdrop", true, InstallTcDrop},  // #46: a trace, idle unless the word tctrace is in the off-file
	{"monhp", true, InstallMonsterHp},  // #60
	{"charmroll", true, InstallCharmRoll},  // #61
	{"ancientsxp", true, InstallAncientsXp},  // #51
	{"lootfilter", true, InstallLootFilter},  // #134
	{"umodtimer", true, InstallUmodTimer},  // #40
	{"coldmastery", true, InstallColdMasteryPct},  // #172
	{"evade", true, InstallEvade},  // #37
	{"intgate", true, InstallInterruptGate},  // #37
	{"intwrap", true, InstallInterruptWrapperTrace},  // #37: a trace, idle unless the word wraptrace is in the off-file
	{"knockback", true, InstallKnockbackGate},  // #37
	{"dualwield", true, InstallDualWield},  // #30
	{"itemreq", true, InstallItemReqCap},  // #45
	{"itemreqlog", true, InstallItemReqLog},  // #45: a trace, idle unless the word itemreqtrace is in the off-file
	{"blocklock", true, InstallBlockLock},  // #36
	{"hitrec", true, InstallHitRecovery},  // #38
	{"hitclick", true, InstallHitClickTrace},  // #225: a trace, idle unless the word hitclicktrace is in the off-file
	{"curseimmune", true, InstallCurseImmune},  // #33
	{"reducedef", true, InstallReduceDefense},  // #35
	{"monsterar", true, InstallMonsterAr},  // #367
	{"cowportal", true, InstallCowPortal},  // #163
	{"hiregear", true, InstallHireGear},  // #42
	{"hirelevel", true, InstallHireLevel},  // #42
	{"cursed", true, InstallCursed},  // #179
	{"manaburn", true, InstallManaBurn},  // #354
	{"minionbonus", true, InstallMinionBonus},  // #354: in unique_packs.cpp
	{"followers", true, InstallFollowers},  // #354: in unique_packs.cpp
	{"royalstrike", true, InstallRoyalStrike},  // #354
	{"terrorlen", true, InstallTerrorLength},  // #354
	{"absorborder", true, InstallAbsorbOrder},  // #354
	{"enchantmiss", true, InstallEnchantMissile},  // #354
	{"petdef", true, InstallPetDefense},  // #354
	{"nexthit", true, InstallNextHit},  // #354
	{"extrafast", true, InstallExtraFast},  // #354: in champion_mods.cpp
	{"champtypes", true, InstallChampionTypes},  // #354: in champion_mods.cpp
	{"auraench", true, InstallAuraEnchanted},  // #354: in champion_mods.cpp
	{"monpoison", true, InstallMonsterPoison},  // #354: in code_numbers.cpp
	{"champcc", true, InstallChampionCc},  // #354: in code_numbers.cpp
	{"hellforge", true, InstallHellforge},  // #354: in code_numbers.cpp
	{"mercxp", true, InstallMercExperience},  // #354: in code_numbers.cpp
	{"recharge", true, InstallRecharge},  // #354: in code_numbers.cpp
	{"biglife", true, InstallBigLife},
	{"absentee", true, InstallAbsenteeSkills},  // #49
	{"aicast", true, InstallAiCast},  // #254
	{"ai100small", true, InstallAi100Small},  // #255
	{"ai100med1", true, InstallAi100Med1},  // #256
	{"ai100med2", true, InstallAi100Med2},  // #257
	{"ai100hard", true, InstallAi100Hard},  // #258
	{"ai101unres", true, InstallAi101Unres},  // #260
	{"ai101small", true, InstallAi101Small},  // #261
	{"ai101med", true, InstallAi101Med},  // #262
	{"ai101hard1", true, InstallAi101Hard1},  // #263
	{"ai101hard2", true, InstallAi101Hard2},  // #264
	{"ai102med", true, InstallAi102Med},  // #266
	{"ai102hard", true, InstallAi102Hard},  // #267
	{"ai104", true, InstallAi104},  // #104
	{"ai105", true, InstallAi105},  // #105
	{"ai106med", true, InstallAi106Med},  // #269
	{"ai106hard", true, InstallAi106Hard},  // #270
	{"ai106sw", true, InstallAi106Sw},  // #270: ShadowWarrior, in ai_106_hard.cpp
	{"ai106pet", true, InstallAi106Pet},  // #270: a trace, idle unless the word ai106pettrace is in the off-file
	{"ai107small", true, InstallAi107Small},  // #271
	{"ai107med", true, InstallAi107Med},  // #272
	{"missilelog", true, InstallMissileLog},  // #337: a trace, idle unless the word missilelogtrace is in the off-file
	{"ai107ov", true, InstallAi107Ov},  // #300: Overseer, in ai_107_med.cpp
	{"ai107su", true, InstallAi107Su},  // #301: Succubus and SuccubusWitch, in ai_107_med.cpp
};

auto StatusCommand(D2R::Game::Client* client, const D2RL::ConsoleCommandContext* command, void* userData) noexcept
	-> D2RL::ConsoleCommandResult {
	(void)client;
	(void)userData;
	if (command == nullptr || command->plugin == nullptr || g_context == nullptr) {
		return D2RL::ConsoleCommandResult::Failed;
	}
	char line[1100];
	char image[200];
	build_guard::Describe(image, sizeof(image), g_stamp, g_context->buildVersion);
	std::snprintf(line, sizeof(line), "%s %s | %s | mod %s | file %s", PluginName, PluginVersion, image,
	              g_context->activeMod != nullptr ? g_context->activeMod : "?", g_selfPath);
	command->plugin->WriteConsoleMessage(line);
	if (off_switch::Words()[0] != '\0') {
		std::snprintf(line, sizeof(line), "off-file: %s", off_switch::Words());
		command->plugin->WriteConsoleMessage(line);
	}
	parts::WriteStatus(g_parts, std::size(g_parts), command);
	OtherPlugins(line, sizeof(line));
	command->plugin->WriteConsoleMessage(line);
	plog::Info("%s", line);
	return D2RL::ConsoleCommandResult::Handled;
}

}  // namespace

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) {
		return false;
	}
	g_context = context;
	plog::Init(context, PluginName);
	crash_guard::Install(PluginVersion, context->exeBase);
	g_stamp = build_guard::ImageStamp(context->exeBase);
	if (context->pluginPath != nullptr) {
		std::snprintf(g_selfPath, sizeof(g_selfPath), "%ls", context->pluginPath);
	}
	char image[200];
	build_guard::Describe(image, sizeof(image), g_stamp, context->buildVersion);
	plog::Info("%s loaded (mod %s, %s, file %s)", PluginVersion, context->activeMod != nullptr ? context->activeMod : "?", image, g_selfPath);
	off_switch::Read(context->pluginPath);
	if (off_switch::Words()[0] != '\0') {
		plog::Info("%s-off.txt leaves out: %s", PluginName, off_switch::Words());
	}
	const bool imageOk = d2r::Bind(context->exeBase);  // binds nothing on any other image
	if (!imageOk) {
		plog::Warn("not the expected game image: every engine part stays off, except a part that registered its signature entries (own_sigs.h) and finds them all");
	}
	own_sigs::ResolveAll(g_stamp != 0 ? context->exeBase : 0);  // the parts' own signature entries
	if (own_sigs::g_dropped != 0) {
		plog::Warn("own_sigs: %zu registrations past the cap of %zu were dropped; those parts run without their gate", own_sigs::g_dropped, own_sigs::MaxGroups);
	}
	for (size_t i = 0; i < own_sigs::g_count; ++i) {
		bool known = own_sigs::g_groups[i].uses.empty();  // the shared entries: gated in each part's own uses
		for (const parts::Part& p : g_parts) {
			known = known || std::strcmp(p.word, own_sigs::g_groups[i].word) == 0;
		}
		if (!known) {
			plog::Warn("own_sigs: '%s' registered entries but no g_parts row has that word; they gate nothing", own_sigs::g_groups[i].word);
		}
	}
	for (parts::Part& p : g_parts) {
		p.uses = own_sigs::UsesOf(p.word);  // a part that registered its entries installs on any image where they all resolved
	}
	parts::InstallAll(g_parts, std::size(g_parts), context, PluginName, imageOk);
	return context->RegisterConsoleCommand(PluginName, StatusCommand, "Status of Era of Destruction's engine plugin and its guards.");
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept {
	crash_guard::Remove();
	g_context = nullptr;
}
