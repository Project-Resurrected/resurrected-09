// ai_101_unres: monster AI part ai101unres (#260). Reserved stub: the ticket for #260 fills in this file (and tests/ai_101_unres_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi101Unres(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#260)");
}
