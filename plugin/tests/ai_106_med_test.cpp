// ai_106_med: the BladeCreeper spawn rule (1.09d, kept by D2R), as a pure function.
#include <cstdint>
#include <cstdio>

namespace ai106med {
auto CreeperSpawns(bool spawned) noexcept -> bool;
}  // namespace ai106med

int main() {
	const bool ok = ai106med::CreeperSpawns(false) && !ai106med::CreeperSpawns(true);
	std::printf("%s: the creeper spawns once\n", ok ? "ok  " : "FAIL");
	return ok ? 0 : 1;
}
