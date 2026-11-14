// ai_105: monster AI part ai105 (#105). Reserved stub: the ticket for #105 fills in this file (and tests/ai_105_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi105(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#105)");
}
