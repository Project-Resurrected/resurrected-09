// charm_roll: Charms skip the unique and set roll (#61). Reserved stub: the ticket for #61 fills in this file (and tests/charm_roll_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallCharmRoll(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#61)");
}
