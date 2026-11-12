"""Parsing and judging the 09-rules trace of the monster drop's TC step (the `tcdrop` part with the `tctrace` word, #46);
no game needed.

The trace hooks D2R's 0x441300, the TC step of a drop, and logs the unit it is called for, the monstats flag byte of that
unit's class, the TC id the step got and the monster's own regular TC id, the level the TC lookup was given and the row it
returned. The judge is strict: it fails when the hook never fired, when it saw no kill of the class under test, and when
any such kill differs from what the tables and the mode say.
"""
import csv
import json
import re
import time
from pathlib import Path

DROP = re.compile(
    r"tcdrop: unit type (-?\d+) class (\d+) data (\d+) difficulty (\d+) flags 0x([0-9a-f]+) level (-?\d+) tc (\d+) "
    r"regular (-?\d+) "
    r"(?:asked (-?\d+) -> row \+(-?\d+) \(group (\d+), row level (\d+)\); the group ends at row \+(-?\d+)|(no lookup))")
NO_RATIO = 0x04
BOSS = 0x40
HELL = 2
MIN_KILLS = 3  # drops of the class under test the judge wants to have seen
GATED_LEVEL = 70  # goatman1's Level(H): the unit level of the gated run
CONTROL_LEVEL = 67  # the Blood Moor's Hell area level: the unit level when noRatio is clear


class Drop:
    """One logged call of the TC step."""

    def __init__(self, m: re.Match):
        g = m.groups()
        self.unit_type, self.cls, self.data, self.difficulty = int(g[0]), int(g[1]), int(g[2]), int(g[3])
        self.flags, self.level, self.tc, self.regular = int(g[4], 16), int(g[5]), int(g[6]), int(g[7])
        self.lookup = g[13] is None
        if self.lookup:
            self.asked, self.row, self.group, self.row_level, self.group_end = (int(v) for v in g[8:13])
        else:
            self.asked = self.row = self.group = self.row_level = self.group_end = -1

    def __repr__(self) -> str:
        if not self.lookup:
            return f"<class {self.cls} level {self.level} no lookup>"
        return (f"<class {self.cls} level {self.level} flags {self.flags:#x} data {self.data} tc {self.tc} "
                f"regular {self.regular} asked {self.asked} row +{self.row} group {self.group} row level {self.row_level}>")


def drops(log: str) -> list[Drop]:
    return [Drop(m) for m in DROP.finditer(log)]


class Expect:
    """What the merged tables say about the Hell TC of a monster: the level of the TC's own row and the levels of the
    rows after it in its group."""

    def __init__(self, base_level: int, later: list[int]):
        self.base_level, self.later = base_level, later
        self.rows_after = len(later)

    @property
    def next_level(self) -> int:
        """The level of the first row after the TC's own that is above it (where an upgrade starts)."""
        return next(lv for lv in self.later if lv > self.base_level)

    def row_for(self, asked: int) -> tuple[int, int]:
        """(offset, row level) of the row a lookup at level `asked` returns: the last row, walking forward from the TC's
        own, whose level is at or below `asked`, stopping at the first row above it."""
        offset, level = 0, self.base_level
        for i, lv in enumerate(self.later, 1):
            if lv > asked:
                break
            offset, level = i, lv
        return offset, level


def judge(log: str, monster_class: int, expect: Expect, gated: bool) -> str:
    """Raise AssertionError unless `log` (the plugin log since the kills) shows at least MIN_KILLS Hell drops of
    `monster_class` through the TC step, all on one data set (not 1) and one TC, and the TC is the monster's own: the
    logged `tc` equals `regular`, the id of monstats' regular Hell column (what D2R's pick 0x447070 reads), and its group
    has the shape the tables give (`expect.rows_after` rows after it). The shape alone does not identify a TC (11 TCs of
    the merged table share goatman1's), the id does. Then:
    - gated (monlevel on): noRatio set, boss clear, the unit's level is GATED_LEVEL, every lookup was asked at level 0
      and came back on the TC's own row (offset 0, row level `expect.base_level`), although at that level D2R would have
      moved on;
    - not gated (monlevel off, the positive control): noRatio and boss clear, the unit's level is CONTROL_LEVEL, every
      lookup was asked at that level and came back on the row the tables give for it (`expect.row_for`: the last row at or
      below it, so not past it), and that row is later than the TC's own.
    The logged `level` is the unit's level stat; 0x441300 adds a bonus (0x542ea0) for units with flags 0x600
    (champion, unique), so on one of those `asked` would differ from `level`. Plain goatmen have none.
    Returns the summary line."""
    every = drops(log)
    assert every, "no tcdrop line in the log: the hook on 0x441300 never fired (tctrace not on, or no drop happened)"
    mine = [d for d in every if d.unit_type == 1 and d.cls == monster_class and d.difficulty == HELL]
    assert len(mine) >= MIN_KILLS, (f"{len(mine)} drops of class {monster_class} in Hell seen, want {MIN_KILLS}; "
                                    f"the hook saw {sorted({(d.unit_type, d.cls, d.difficulty) for d in every})[:8]}")
    bad = [d for d in mine if not d.lookup]
    assert not bad, f"{len(bad)} drops made no TC lookup: {bad[:3]}"
    other = [d for d in mine if d.tc != d.regular or d.regular < 0]
    assert not other, f"drops from a TC that is not the monster's own regular Hell TC (tc != regular): {other[:3]}"
    assert len({d.tc for d in mine}) == 1, f"drops from more than one TC: {sorted({d.tc for d in mine})}"
    assert len({d.data for d in mine}) == 1, f"drops on more than one data set: {sorted({d.data for d in mine})}"
    sets = [d for d in mine if d.data == 1]
    assert not sets, f"data set 1 closes the upgrade by itself, so it proves nothing about noRatio: {sets[:3]}"
    wrong = [d for d in mine if d.group_end != expect.rows_after]
    assert not wrong, f"drops from a group of another shape (want {expect.rows_after} rows after the TC): {wrong[:3]}"
    boss = [d for d in mine if d.flags & BOSS]
    assert not boss, f"the boss bit closes the upgrade by itself: {boss[:3]}"
    if gated:
        low = [d for d in mine if d.level != GATED_LEVEL]
        assert not low, f"unit level is not {GATED_LEVEL}: {low[:3]}"
        late = [d for d in mine if d.asked != 0]
        assert not late, f"{len(late)} drops asked the lookup at a level above 0 (monster level {late[0].level}): {late[:3]}"
        open_gate = [d for d in mine if not d.flags & NO_RATIO]
        assert not open_gate, f"noRatio is not set on the record the drop read: {open_gate[:3]}"
        moved = [d for d in mine if d.row != 0 or d.row_level != expect.base_level]
        assert not moved, f"drops came back from another row than the TC itself (level {expect.base_level}): {moved[:3]}"
        assert expect.next_level <= GATED_LEVEL, f"level {GATED_LEVEL} is below the upgrade at {expect.next_level}"
        return (f"{len(mine)} Hell drops of class {monster_class} (tc {mine[0].tc}, data {mine[0].data}, level "
                f"{mine[0].level}, noRatio set) asked their TC (row level {expect.base_level}, {expect.rows_after} rows "
                f"after it) at level 0 and got that row back; asked at their level D2R would have moved to the row at "
                f"{expect.row_for(GATED_LEVEL)[1]}")
    closed = [d for d in mine if d.flags & NO_RATIO]
    assert not closed, f"noRatio is still set on the record: the control has the gate closed: {closed[:3]}"
    low = [d for d in mine if d.level != CONTROL_LEVEL]
    assert not low, f"unit level is not {CONTROL_LEVEL}: {low[:3]}"
    wrong_level = [d for d in mine if d.asked != d.level]
    assert not wrong_level, f"the control asked at another level than the monster's: {wrong_level[:3]}"
    row, row_level = expect.row_for(CONTROL_LEVEL)
    assert row > 0, f"the tables give no upgrade at level {CONTROL_LEVEL}: the control shows nothing"
    off = [d for d in mine if d.row != row or d.row_level != row_level]
    assert not off, f"the control should come back on row +{row} (row level {row_level}) of the group: {off[:3]}"
    over = [d for d in mine if d.row_level > d.asked or d.row > d.group_end]
    assert not over, f"the control walked past the level it asked at: {over[:3]}"
    return (f"control: {len(mine)} Hell drops of class {monster_class} (tc {mine[0].tc}, data {mine[0].data}) asked their TC "
            f"at their level ({mine[0].level}) and came back {mine[0].row} rows on (row level {mine[0].row_level}, the "
            f"group ends at row +{mine[0].group_end}); the base row is {expect.base_level}")


def ids(log: str, monster_class: int) -> set[tuple[int, int]]:
    """The (tc id, data set) pairs of the Hell drops of `monster_class` in `log`."""
    return {(d.tc, d.data) for d in drops(log) if d.unit_type == 1 and d.cls == monster_class and d.difficulty == HELL}


def same_trace(gated: set[tuple[int, int]], control: set[tuple[int, int]]) -> None:
    """Raise AssertionError unless both runs are on the same TC id and data set."""
    assert gated == control, f"the control and the gated run are not on the same TC id and data set: {sorted(control)} vs {sorted(gated)}"


# The gated run's record, which the control has to match. One entry per slot, under "gated": the sha256 of the installed
# 09-rules.dll, the run id, the time, and the run's (tc id, data set) pairs. The gated run clears its slot's entry before it
# judges and writes it only on a pass; the control fails when the slot has no entry, when the sha256 is not its own, or when
# the pairs differ.

def clear_gated(path: Path, slot: int) -> None:
    """Remove the slot's gated record (the gated run does this first, so a failed run leaves nothing behind)."""
    saved = _load(path)
    saved.get("gated", {}).pop(str(slot), None)
    _store(path, saved)


def save_gated(path: Path, slot: int, sha256: str, run_id: str, pairs: set[tuple[int, int]], now: float | None = None) -> None:
    saved = _load(path)
    saved.setdefault("gated", {})[str(slot)] = {
        "sha256": sha256, "run_id": run_id, "time": time.time() if now is None else now,
        "ids": sorted([list(p) for p in pairs])}
    _store(path, saved)


def compare_gated(path: Path, slot: int, sha256: str, pairs: set[tuple[int, int]]) -> str:
    """The control's check: raise AssertionError unless the slot has a gated record of this DLL with the same pairs."""
    rec = _load(path).get("gated", {}).get(str(slot))
    assert isinstance(rec, dict), f"no gated record for slot {slot} in {path}: run guest-tc on this slot, then the control"
    assert rec.get("sha256") == sha256, (
        f"the gated record of slot {slot} (run {rec.get('run_id')}) is for another 09-rules.dll "
        f"({rec.get('sha256')} vs {sha256}): run guest-tc again")
    same_trace({tuple(v) for v in rec.get("ids", [])}, pairs)
    return f"; the same tc id and data set as gated run {rec.get('run_id')} (same slot, same 09-rules.dll)"


def _load(path: Path) -> dict:
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    return data if isinstance(data, dict) and isinstance(data.get("gated"), dict) else {}


def _store(path: Path, saved: dict) -> None:
    saved.setdefault("gated", {})
    Path(path).write_text(json.dumps(saved), encoding="utf-8")


def _tsv(path: Path) -> list[dict[str, str]]:
    with open(path, encoding="utf-8", errors="replace", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def expected_tc(excel: Path, monster_id: str) -> Expect:
    """The Hell TC (normal column) that the merged monstats names for `monster_id`, read from the merged monstats.txt and
    treasureclassex.txt in `excel`."""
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
    assert any(lv > level for lv in later), f"{name!r} (group {group}) has no later row above level {level}"
    return Expect(level, later)
