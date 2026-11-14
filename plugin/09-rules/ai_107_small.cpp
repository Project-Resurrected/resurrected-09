// ai_107_small: monster AI part ai107small (#271). Reserved stub: the ticket for #271 fills in this file (and tests/ai_107_small_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi107Small(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#271)");
}
