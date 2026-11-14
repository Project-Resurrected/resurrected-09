// ai_101_small: monster AI part ai101small (#261). Reserved stub: the ticket for #261 fills in this file (and tests/ai_101_small_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi101Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#261)");
}
