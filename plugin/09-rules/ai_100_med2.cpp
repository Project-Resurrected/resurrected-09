// ai_100_med2: monster AI part ai100med2 (#257). Reserved stub: the ticket for #257 fills in this file (and tests/ai_100_med2_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi100Med2(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#257)");
}
