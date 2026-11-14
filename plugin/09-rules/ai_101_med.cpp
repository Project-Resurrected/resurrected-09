// ai_101_med: monster AI part ai101med (#262). Reserved stub: the ticket for #262 fills in this file (and tests/ai_101_med_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi101Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#262)");
}
