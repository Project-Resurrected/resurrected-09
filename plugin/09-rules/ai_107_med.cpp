// ai_107_med: monster AI part ai107med (#272). Reserved stub: the ticket for #272 fills in this file (and tests/ai_107_med_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi107Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#272)");
}
