// charm_roll: Charms skip the unique and set roll (#61). Not needed: D2R's failed-unique and failed-set fallbacks give a
// charm the same quality as 1.09d, so the part stays off and keeps its row (convention at the top of plugin.cpp).
//
// 1.09d D2Game.dll 0x6fc4f250 (Items.cpp, the treasure class drop): when the itemtypes Rare flag (record +0x19) is 0 it
// skips the unique, set and rare rolls together and goes to the magic check (flag +0x18: magic if set).
// D2R 0x4421b0 (Items.cpp, same drop) rolls unique and set for every type and gates only rare (itemtypes +0x15, read by
// 0x36aac0). A charm that wins the unique roll goes to 0x442d60 case 7: unique 0x443910 finds no row (the charm uniques
// are disabled=1 in the merge, there is no set charm), the quality becomes rare, 0x58ac70 returns 0 because Rare is 0,
// and 0x442750 makes it magic through 0x442c60. A charm that wins the set roll goes to case 5: 0x58acd0 finds no row and
// 0x442750 again makes it magic. Same end result as 1.09d (a charm is always magic), only the random numbers used differ.
// It holds only while every uniqueitems row on a charm base (cm1, cm2, cm3) is disabled=1 and no setitems row names one.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallCharmRoll(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not needed (#61)");
}
