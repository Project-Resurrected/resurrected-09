// crushing_blow: crushing blow (#28). Reserved stub: the ticket for #28 fills in this file (and tests/crushing_blow_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallCrushingBlow(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#28)");
}
