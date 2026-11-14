// ai_cast: the helper's 10-frame idle after a failed cast (D2R) is taken back inside SandMaggot's own think or callback (its
// caller's 30/25/20, 1.09d), with the engine's own call (event type 2, filter 0), and kept for every other caller or unit.
#include <cstdint>
#include <cstdio>

namespace ai_cast {
using RemoveFn = void (*)(void* game, void* unit, int32_t type, int32_t filter) noexcept;
auto DropHelperIdle(const void* current, void* unit, bool started, void* game, RemoveFn remove) noexcept -> bool;
}

namespace {

int g_calls = 0;
void* g_game = nullptr;
void* g_unit = nullptr;
int32_t g_type = -1;
int32_t g_filter = -1;

void Mock(void* game, void* unit, int32_t type, int32_t filter) noexcept {
	++g_calls;
	g_game = game;
	g_unit = unit;
	g_type = type;
	g_filter = filter;
}

}  // namespace

int main() {
	using ai_cast::DropHelperIdle;
	int failures = 0;
	auto check = [&](bool ok, const char* what) {
		std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
		failures += ok ? 0 : 1;
	};
	int game = 0, maggot = 0, other = 0;

	check(DropHelperIdle(&maggot, &maggot, false, &game, Mock), "SandMaggot, cast failed: dropped");
	check(g_calls == 1 && g_game == &game && g_unit == &maggot && g_type == 2 && g_filter == 0,
	      "the remove call is (game, that unit, type 2, filter 0)");
	g_calls = 0;
	check(!DropHelperIdle(&maggot, &maggot, true, &game, Mock) && g_calls == 0, "SandMaggot, cast started: nothing removed");
	check(!DropHelperIdle(nullptr, &other, false, &game, Mock) && g_calls == 0,
	      "outside SandMaggot (Scarab, BloodRaven): D2R's 10 stays");
	check(!DropHelperIdle(&maggot, &other, false, &game, Mock) && g_calls == 0,
	      "another unit's cast made inside SandMaggot's think: D2R's 10 stays");
	return failures == 0 ? 0 : 1;
}
