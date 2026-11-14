// ai_cast: monster AI part aicast (#254). Reserved stub: the ticket for #254 fills in this file (and tests/ai_cast_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAiCast(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#254)");
}
