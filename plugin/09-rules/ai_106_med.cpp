// ai_106_med: monster AI part ai106med (#269). Reserved stub: the ticket for #269 fills in this file (and tests/ai_106_med_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi106Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#269)");
}
