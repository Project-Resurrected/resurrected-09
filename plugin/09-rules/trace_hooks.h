// Test-only hook points shared by the trace words of two parts. Idle (null) unless a trace word sets them.
#pragma once

// Called on the game thread with (game, unit) right after umodtrace's creator hook gave a unique its forced mods.
// The cursed part's `curse-sample` command uses it to roll the Cursed hit handler on that unique.
inline void (*g_afterUniqueCreated)(void* game, void* unit) noexcept = nullptr;
