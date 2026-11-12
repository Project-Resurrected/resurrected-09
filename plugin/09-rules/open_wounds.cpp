// open_wounds: reserved for #27 open wounds (#27). The ticket replaces this stub.
#include <D2RLPlugin/api.h>

#include <cstdio>

void InstallOpenWounds(const D2RL::PluginContext* context, char* report, size_t size) noexcept {
	(void)context;
	std::snprintf(report, size, "off: not built yet (#27)");
}
