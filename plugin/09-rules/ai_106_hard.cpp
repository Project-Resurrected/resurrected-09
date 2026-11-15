// ai_106_hard: monster AI part ai106hard (#270). Reserved stub: the ticket for #270 fills in this file (and tests/ai_106_hard_test.cpp), nothing else.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallAi106Hard(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: no hook, data only (patches/270-pet-skills.json; ShadowWarrior and ShadowMaster not built yet, #270)");
}
