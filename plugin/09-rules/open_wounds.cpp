// open_wounds: Open wounds (#27). Reserved stub: the ticket for #27 fills in this file (and tests/open_wounds_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallOpenWounds(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#27)");
}
