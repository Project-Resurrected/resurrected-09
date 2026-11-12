// atma: Atma (#50). Reserved stub: the ticket for #50 fills in this file (and tests/atma_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAtma(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#50)");
}
