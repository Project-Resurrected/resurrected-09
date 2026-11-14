// ai_102_med: monster AI part ai102med (#266). Reserved stub: the ticket for #266 fills in this file (and tests/ai_102_med_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi102Med(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#266)");
}
