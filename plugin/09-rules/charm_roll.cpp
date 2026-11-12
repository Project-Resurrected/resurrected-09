// charm_roll: reserved for #61 charms skip the unique and set roll (#61). The ticket replaces this stub.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallCharmRoll(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#61)");
}
