// ai_102_hard: monster AI part ai102hard (#267). Reserved stub: the ticket for #267 fills in this file (and tests/ai_102_hard_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi102Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#267)");
}
