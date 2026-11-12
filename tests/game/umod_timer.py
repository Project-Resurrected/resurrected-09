"""The model of unique mod timers (#40) and the parser of 09-rules' umodtrace lines, without the game.

1.09d's type-7 timer runs slot 2 of every mod the monster has. D2R 3.3 runs only the slot 2 of the mod that started the timer.
The umodtimer part (umod_timer.cpp) restores 1.09d's rule for the starting mod ids below 40; ids 40 and up keep D2R's.
"""
import re

FIRST_SELF_SCHEDULED = 40
# The mods umodtrace wraps (the ones with a slot 2 handler the check can see): fire, poisondead, lightning, cold, scarab,
# killself, goboom, firespike_explode, suicideminion_explode, ai_after_death.
TRACED = frozenset({9, 10, 17, 18, 20, 21, 31, 32, 33, 34})

TIMER = re.compile(r"umodtrace: timer id=(-?\d+) unit=(\S+) mods=(\S+) \((\d+)\)")
SLOT2 = re.compile(r"umodtrace: slot2 id=(\d+) unit=(\S+)")
FORCED = re.compile(r"umodtrace: forced (\d+) mod\(s\) on unit=(\S+)")


def expected_slot2(timer_id: int, mods: list[int], patched: bool) -> list[int]:
    """The traced slot 2 handlers one timer runs, in mod-byte order."""
    if timer_id >= FIRST_SELF_SCHEDULED or not patched:
        return [timer_id] if timer_id in TRACED and timer_id in mods else []
    return [m for m in mods if m < FIRST_SELF_SCHEDULED and m in TRACED]


def timers(log: str) -> list[dict]:
    """Every timer line with the slot 2 calls that follow it on the same unit, up to the next timer line."""
    out: list[dict] = []
    for line in log.splitlines():
        m = TIMER.search(line)
        if m:
            mods = [int(v) for v in m.group(3).split(",") if v.isdigit()]
            out.append({"id": int(m.group(1)), "unit": m.group(2), "mods": mods, "slot2": [], "n": int(m.group(4))})
            continue
        m = SLOT2.search(line)
        if m and out and out[-1]["unit"] == m.group(2):
            out[-1]["slot2"].append(int(m.group(1)))
    return out


def forced(log: str) -> list[tuple[str, int]]:
    """(unit, mod count) of each `umod-force` that took effect."""
    return [(m.group(2), int(m.group(1))) for m in FORCED.finditer(log)]


def verify(events: list[dict], patched: bool) -> dict[str, int]:
    """Asserts every timer ran exactly the slot 2 handlers the model says. Returns counts by kind."""
    count = {"timers": 0, "chained": 0, "alone": 0}
    for e in events:
        want = expected_slot2(e["id"], e["mods"], patched)
        assert sorted(e["slot2"]) == sorted(want), (
            f"timer id {e['id']} on unit {e['unit']} (mods {e['mods']}, line {e['n']}): slot 2 ran {e['slot2']}, "
            f"{'1.09d' if patched else 'D2R 3.3'} runs {want}")
        count["timers"] += 1
        count["chained" if len(want) > 1 else "alone"] += 1
    return count
