// ai_100_med1: monster AI part ai100med1 (#256). Reserved stub: the ticket for #256 fills in this file (and tests/ai_100_med1_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi100Med1(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#256)");
}
