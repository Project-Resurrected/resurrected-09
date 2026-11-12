"""Parsing and judging the 09-rules trace of the monster drop's TC step (the `tcdrop` part with the `tctrace` word, #46);
no game needed.

The trace hooks D2R's 0x441300, the TC step of a drop, and logs the unit it is called for, the monstats flag byte of that
unit's class, the level the TC lookup was given and the row it returned. The judge is strict: it fails when the hook never
fired, when it saw no kill of the class under test, and when any such kill differs from what the tables and the mode say.
"""
import csv
import re
from pathlib import Path

DROP = re.compile(
    r"tcdrop: unit type (-?\d+) class (\d+) data (\d+) difficulty (\d+) flags 0x([0-9a-f]+) level (-?\d+) tc (\d+) "
    r"(?:asked (-?\d+) -> row \+(-?\d+) \(group (\d+), row level (\d+)\); the group ends at row \+(-?\d+)|(no lookup))")
NO_RATIO = 0x04
HELL = 2
MIN_KILLS = 3  # drops of the class under test the judge wants to have seen


class Drop:
    """One logged call of the TC step."""

    def __init__(self, m: re.Match):
        g = m.groups()
        self.unit_type, self.cls, self.data, self.difficulty = int(g[0]), int(g[1]), int(g[2]), int(g[3])
        self.flags, self.level, self.tc = int(g[4], 16), int(g[5]), int(g[6])
        self.lookup = g[12] is None
        if self.lookup:
            self.asked, self.row, self.group, self.row_level, self.group_end = (int(v) for v in g[7:12])
        else:
            self.asked = self.row = self.group = self.row_level = self.group_end = -1

    def __repr__(self) -> str:
        if not self.lookup:
            return f"<class {self.cls} level {self.level} no lookup>"
        return (f"<class {self.cls} level {self.level} flags {self.flags:#x} asked {self.asked} row +{self.row} "
                f"group {self.group} row level {self.row_level}>")


def drops(log: str) -> list[Drop]:
    return [Drop(m) for m in DROP.finditer(log)]


def judge(log: str, monster_class: int, rows_after: int, base_level: int, next_level: int, gated: bool) -> str:
    """Raise AssertionError unless `log` (the plugin log since the kills) shows enough Hell drops of `monster_class` through
    the TC step, each from the TC the tables name for it, and:
    - gated (monlevel on): every lookup was asked at level 0, noRatio is set on the class's record and the row is the
      TC's own (offset 0), although the monster's level is `next_level` or more, where D2R would have moved on;
    - not gated (monlevel off, the positive control): every lookup was asked at the monster's level and came back from a
      later row of the group (offset above 0).
    Returns the summary line."""
    every = drops(log)
    assert every, "no tcdrop line in the log: the hook on 0x441300 never fired (tctrace not on, or no drop happened)"
    mine = [d for d in every if d.unit_type == 1 and d.cls == monster_class and d.difficulty == HELL]
    assert len(mine) >= MIN_KILLS, (f"{len(mine)} drops of class {monster_class} in Hell seen, want {MIN_KILLS}; "
                                    f"the hook saw {sorted({(d.unit_type, d.cls, d.difficulty) for d in every})[:8]}")
    bad = [d for d in mine if not d.lookup]
    assert not bad, f"{len(bad)} drops made no TC lookup: {bad[:3]}"
    # The game numbers the groups itself (the file's group 7 is 12 in game), so a group is identified by its shape: the
    # number of rows after the TC's own, which the lookup at level 255 reports, and the level of the TC's own row.
    wrong = [d for d in mine if d.group_end != rows_after]
    assert not wrong, f"drops from another TC than the tables name (a group with {rows_after} rows after it): {wrong[:3]}"
    low = [d for d in mine if d.level < next_level]
    assert not low, f"monster level below {next_level}, where an upgrade would differ, proves nothing: {low[:3]}"
    if gated:
        late = [d for d in mine if d.asked != 0]
        assert not late, f"{len(late)} drops asked the lookup at a level above 0 (monster level {late[0].level}): {late[:3]}"
        open_gate = [d for d in mine if not d.flags & NO_RATIO]
        assert not open_gate, f"noRatio is not set on the record the drop read: {open_gate[:3]}"
        moved = [d for d in mine if d.row != 0 or d.row_level != base_level]
        assert not moved, f"drops came back from another row than the TC itself (level {base_level}): {moved[:3]}"
        return (f"{len(mine)} Hell drops of class {monster_class} (level {mine[0].level}, noRatio set) asked their TC "
                f"(row level {base_level}, {rows_after} rows after it) at level 0 and got that row back; asked at their level D2R would have moved to "
                f"the row at {next_level} or later")
    wrong_level = [d for d in mine if d.asked != d.level]
    assert not wrong_level, f"the control asked at another level than the monster's: {wrong_level[:3]}"
    flat = [d for d in mine if d.row <= 0]
    assert not flat, f"the control found no upgrade, so it cannot show the gate does anything: {flat[:3]}"
    return (f"control: {len(mine)} Hell drops of class {monster_class} asked their TC at their level "
            f"({mine[0].level}) and came back {mine[0].row} rows on (row level {mine[0].row_level}); the base row is {base_level}")


def _tsv(path: Path) -> list[dict[str, str]]:
    with open(path, encoding="utf-8", errors="replace", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def expected_tc(excel: Path, monster_id: str) -> tuple[int, int, int]:
    """(rows after the TC in its group, row level of the TC itself, level of the next row of the group above it) for the Hell TC (normal column) that
    the merged monstats names for `monster_id`, read from the merged monstats.txt and treasureclassex.txt in `excel`."""
    monstats = _tsv(excel / "monstats.txt")
    tcx = _tsv(excel / "treasureclassex.txt")
    rec = next((r for r in monstats if r.get("Id") == monster_id), None)
    assert rec is not None, f"{monster_id} is not in {excel / 'monstats.txt'}"
    name = rec["TreasureClass(H)"]
    rows = {}
    for i, r in enumerate(tcx):
        rows.setdefault(r["Treasure Class"], i)
    assert name in rows, f"{monster_id}: Hell TC {name!r} is not a treasureclassex row"
    i = rows[name]
    group, level = int(tcx[i]["group"] or 0), int(tcx[i]["level"] or 0)
    assert group > 0, f"{name!r} has no group: no upgrade to show"
    later = []
    for r in tcx[i + 1:]:
        if int(r["group"] or 0) != group:
            break
        later.append(int(r["level"] or 0))
    above = [lv for lv in later if lv > level]
    assert above, f"{name!r} (group {group}) has no later row above level {level}"
    return len(later), level, above[0]
