// monster_level: Monster level in Nightmare and Hell (#59). Reserved stub: the ticket for #59 fills in this file (and tests/monster_level_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallMonsterLevel(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#59)");
}
