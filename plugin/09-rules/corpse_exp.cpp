// corpse_exp: corpse experience (#41). Reserved stub: the ticket for #41 fills in this file (and tests/corpse_exp_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallCorpseExp(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#41)");
}
