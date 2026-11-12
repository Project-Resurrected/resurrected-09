"""The data checks of merge_checks.py, with no game or toolkit imports so test_merge_data.py can run them anywhere.

`tables(name)` gives an object with `.header` (column names) and `.rows` (lists of cells). `placeholders` is the parsed
merge/placeholders-109d.tsv: rows of [table, row number, key, status, why]. A row is dead when its status is
"placeholder" (D2R-only, no 1.09d row) or "blank" (1.09d lists the name only); the key is the table's first column.
"""
import re

DEAD = ("placeholder", "blank")
CHEST = re.compile(r"Act \d( \([NH]\))? Chest [ABC]", re.I)  # the roots the game picks for a chest by act and difficulty
TOKEN_INPUTS = ["bet", "ceh", "fed", "tes"]  # the four essences of the Token of Absolution recipe


def dead_keys(placeholders, table, statuses=DEAD):
    return {r[2].lower() for r in placeholders if r[0] == table and r[3] in statuses}


def dead_records(placeholders, t, table, statuses=DEAD):
    """Indices into t.rows of the dead rows of a table whose keys repeat (the placeholder's row number is a record number)."""
    recs = list(t.records())
    return {recs[int(r[1])] for r in placeholders if r[0] == table and r[3] in statuses}


def _col(t, name):
    low = [c.lower() for c in t.header]
    return low.index(name.lower())


def _cells(t, row, pattern):
    return [row[i] for i, c in enumerate(t.header) if re.fullmatch(pattern, c, re.I) and i < len(row) and row[i]]


def _walk(tables, placeholders):
    """(found, reached): dead rows reachable from the tables, and every item code a treasure class can drop."""
    dead = {t: dead_keys(placeholders, t) for t in ("weapons", "armor", "misc", "monstats")}
    items = dead["weapons"] | dead["armor"] | dead["misc"]
    tc = tables("treasureclassex")
    item_cols = [i for i, c in enumerate(tc.header) if c.startswith("Item")]
    by_name = {r[0].lower(): r for r in tc.rows}
    found, reached, seen = [], set(), set()

    def walk(name, via):
        if name.lower() in seen:
            return
        seen.add(name.lower())
        row = by_name.get(name.lower())
        if row is None:
            reached.add(name.lower())
            if name.lower() in items:
                found.append((via, name))
            return
        for i in item_cols:
            if i < len(row) and row[i]:
                walk(row[i], via)

    ms = tables("monstats")
    enabled = [r for r in ms.rows if r[_col(ms, "enabled")] == "1"]
    tc_cols = [i for i, c in enumerate(ms.header) if c.startswith("TreasureClass")]
    minion_cols = [_col(ms, "minion1"), _col(ms, "minion2")]
    for r in enabled:
        for i in tc_cols:
            if r[i]:
                walk(r[i], r[0])
        for i in minion_cols:  # a minion that is a placeholder monster
            if r[i] and r[i].lower() in dead["monstats"]:
                found.append((f"{r[0]} minion", r[i]))

    # superuniques: the class is a monster, its minions come from that class, and each difficulty has its own TC
    su = tables("superuniques")
    cls = _col(su, "Class")
    by_id = {r[0].lower(): r for r in ms.rows}
    for r in su.rows:
        if r[cls].lower() in dead["monstats"]:
            found.append((r[0], r[cls]))
        for name in _cells(su, r, r"TC.*"):
            walk(name, r[0])
        base = by_id.get(r[cls].lower())
        for i in minion_cols if base else []:
            if base[i] and base[i].lower() in dead["monstats"]:
                found.append((f"{r[0]} minion", base[i]))

    # chests: the game takes the root by act and difficulty, no table names it
    for r in tc.rows:
        if CHEST.fullmatch(r[0]):
            walk(r[0], r[0])

    # a placeholder monster named by an area's monster lists
    lv = tables("levels")
    mons = [i for i, c in enumerate(lv.header) if re.fullmatch(r"[nu]?mon\d+", c, re.I)]
    dead_levels = dead_keys(placeholders, "levels", ("placeholder",))
    for r in lv.rows:
        if r[0].lower() in dead_levels:  # a placeholder area: its portals' keys no longer drop
            continue
        for i in mons:
            if r[i] and r[i].lower() in dead["monstats"]:
                found.append((r[0], r[i]))
    return found, reached


def reachable_placeholders(tables, placeholders):
    """Placeholder item codes and monsters reachable from enabled monsters, superuniques, minions, chests and levels."""
    return _walk(tables, placeholders)[0]


def live_dead_rows(tables, placeholders):
    """Dead unique, set and runeword rows that could still spawn, and live ones built on a dead base item or rune."""
    dead = {t: dead_keys(placeholders, t) for t in ("weapons", "armor", "misc")}
    items = dead["weapons"] | dead["armor"] | dead["misc"]
    out = []
    for name, code_col in (("uniqueitems", "code"), ("setitems", "item")):
        t = tables(name)
        c, d, s = _col(t, code_col), _col(t, "disabled"), _col(t, "spawnable")
        gone = dead_records(placeholders, t, name)
        for n, r in enumerate(t.rows):
            live = bool(r[c]) and r[d] != "1" and r[s] != "0"
            if live and n in gone:
                out.append((name, r[0], "a placeholder row that can still spawn"))
            if live and r[c].lower() in items:
                out.append((name, r[0], f"built on the placeholder item {r[c]}"))
    t = tables("runes")
    comp = _col(t, "complete")
    gone = dead_records(placeholders, t, "runes")
    for n, r in enumerate(t.rows):
        runes = _cells(t, r, r"Rune\d")
        live = r[comp] == "1" and bool(runes)
        if live and n in gone:
            out.append(("runes", r[0], "a placeholder runeword that can still complete"))
        for code in runes if live else []:
            if code.lower() in items:
                out.append(("runes", r[0], f"needs the placeholder item {code}"))
    return out


def token_problems(tables, placeholders):
    """What is wrong with the Token of Absolution recipe: one enabled recipe, four essences that drop, a real token."""
    cm = tables("cubemain")
    out = cm.header.index("output")
    recipes = [r for r in cm.rows if r[out] == "toa"]
    if len(recipes) != 1:
        return [f"{len(recipes)} recipes output toa, expected 1"]
    r = recipes[0]
    problems = []
    if r[_col(cm, "enabled")] != "1":
        problems.append(f"enabled is {r[_col(cm, 'enabled')]!r}")
    if r[_col(cm, "numinputs")] != "4":
        problems.append(f"numinputs is {r[_col(cm, 'numinputs')]!r}, expected 4")
    got = sorted(c.lower() for c in _cells(cm, r, r"input \d"))
    if got != TOKEN_INPUTS:
        problems.append(f"inputs are {got}, expected {TOKEN_INPUTS}")
    if r[_col(cm, "op")]:
        problems.append(f"op {r[_col(cm, 'op')]!r} makes it conditional")
    misc = tables("misc")
    codes = {x[_col(misc, "code")].lower() for x in misc.rows}
    dead = dead_keys(placeholders, "misc")
    reached = _walk(tables, placeholders)[1]
    for code in TOKEN_INPUTS + ["toa"]:
        if code not in codes:
            problems.append(f"{code} is not a misc row")
        elif code in dead:
            problems.append(f"{code} is a placeholder row")
    for code in TOKEN_INPUTS:
        if code not in reached:
            problems.append(f"no treasure class an enabled monster, superunique or chest reaches drops {code}")
    return problems
