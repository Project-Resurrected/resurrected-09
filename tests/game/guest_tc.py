"""Parsing and judging the 09-rules TC lookup trace (monlevel's `tctrace` word, #46); no game needed."""
import re

LOOKUP = re.compile(r"monlevel: tc (\d+) level (-?\d+) -> row \+(-?\d+) \(group (\d+), row level (\d+)\); the group would "
                    r"end at row \+(-?\d+)(?:; from 0x([0-9a-f]+))?")


# Return addresses (the trace logs the RVA after the call) of the lookups in the monster drop step 0x441300 (call at 0x441438)
# and in its twin 0x43df20 (call at 0x43e036). The nested picks of 0x4404f0 return to 0x4408ed and 0x440d3b.
MONSTER_DROP = (0x44143d, 0x43e03b)
GROUP = 12  # treasureclassex group of the potion chain, the TC the monster drop step asks for in Hell
BASE_ROW_LEVEL = 68  # "Act 1 (H) Cpot C"; the rows after it are at levels 69, 71, 72, 74, 75, 77 ...
NEXT_ROW_LEVEL = 69  # "Act 2 (H) Cpot A": a monster at or above this level is upgraded by D2R's lookup when asked at its level
MONSTER_LEVEL = re.compile(r"monlevel: late class (\d+) type flags 0x[0-9a-f]+ level (\d+)")


def lookups(log: str) -> list[tuple[int, int, int, int, int, int, int]]:
    """(tc id, level asked, row offset returned, group, level of the returned row, rows the group continues, caller RVA)."""
    return [tuple(int(v) for v in m.groups()[:6]) + (int(m.group(7) or "0", 16),) for m in LOOKUP.finditer(log)]


def upgraded(rows) -> list[tuple[int, int, int, int, int, int, int]]:
    """Lookups that came back from a later row of the TC's group than the TC itself."""
    return [r for r in rows if r[2] > 0]


def judge(log: str, monster_class: int) -> str:
    """Raise AssertionError unless `log` (the plugin log since the kills) shows the monster drop step asking for the group's
    TC at level 0 and getting that TC back, and no lookup at all coming back from a later row of its group. Returns the
    summary line."""
    every = lookups(log)
    drops = [r for r in every if r[6] in MONSTER_DROP]
    assert every, "no TC lookup logged after the kills (tctrace not on?)"
    assert drops, f"no TC lookup from the monster drop step 0x441300 among {len(every)} lookups, callers {sorted({hex(r[6]) for r in every})}"
    levels = [int(lv) for c, lv in MONSTER_LEVEL.findall(log) if int(c) == monster_class]
    assert levels, f"no level logged for class {monster_class}"
    level = max(levels)
    assert level >= NEXT_ROW_LEVEL, f"class {monster_class} is at level {level}: below the group's next row ({NEXT_ROW_LEVEL}), proves nothing"
    base = [r for r in drops if r[3] == GROUP and r[4] == BASE_ROW_LEVEL]
    assert base, f"no monster drop from TC group {GROUP} level {BASE_ROW_LEVEL}: {sorted({(r[3], r[4], r[1]) for r in drops})[:12]}"
    assert all(r[1] == 0 for r in base), f"the monster drop asked at levels {sorted({r[1] for r in base})}, want 0 (D2R passes the monster level)"
    assert all(r[2] == 0 for r in base) and all(r[5] >= 2 for r in base), f"drops came back upgraded or the group is short: {base[:3]}"
    up = upgraded(every)
    assert not up, f"{len(up)} lookups came back from a later row of their group, e.g. {up[:3]}"
    return (f"{len(drops)} monster drops of level {level} class {monster_class} asked TC group {GROUP} (row level {BASE_ROW_LEVEL}) "
            f"at level 0 and got that row back; asked at level {level} D2R would have walked on to the last row at or below it "
            f"(rows at {NEXT_ROW_LEVEL}, 71, 72, 74, 75); {len(every)} lookups in all, none upgraded")
