// ai_100_small: monster AI part ai100small (#255). Reserved stub: the ticket for #255 fills in this file (and tests/ai_100_small_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi100Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#255)");
}
