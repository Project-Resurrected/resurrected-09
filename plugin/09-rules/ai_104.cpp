// ai_104: monster AI part ai104 (#104). Reserved stub: the ticket for #104 fills in this file (and tests/ai_104_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi104(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#104)");
}
