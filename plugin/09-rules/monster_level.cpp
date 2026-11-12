// monster_level: reserved for #59 monster level in Nightmare and Hell (#59). The ticket replaces this stub.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallMonsterLevel(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#59)");
}
