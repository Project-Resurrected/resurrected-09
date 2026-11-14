// ai_100_hard: monster AI part ai100hard (#258). Reserved stub: the ticket for #258 fills in this file (and tests/ai_100_hard_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi100Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#258)");
}
