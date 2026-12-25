"""The merge stage (#56): the 1.13c-shaped 1.09d tables (the toolkit's from_109d.py) merged onto D2R's, written to both table sets.

    python merge/merge_109d.py [--out generated/data] [--d2r <D2R data root>] [--seed-ids]

Both table sets get the same files: global/excel/ (read by Reign of the Warlock characters) and global/excel/base/
(read by Expansion and Classic characters). D2R's excel/ is the superset of base/, so every merge starts from the
excel/ table and its result is written to both; a table this stage does not touch is copied to each set from that set.
Output is game data: it lives under generated/ (git-ignored) and is never committed.

How a table merges (the toolkit's shared/classic_import, as pd2-resurrected uses it):
  ID_TABLES    tables D2R, saves or other tables number by row: merge/ids-<table>.tsv lists each 1.09d row's id
               (append-only; --seed-ids adds lines for rows a list lacks). objtype follows objects row for row.
  everything else in the column map: merged by row key (ROWS says which), 1.09d rows with no D2R row append.
  SHIP_D2R     presentation tables 1.09d has no gameplay in (sounds, colors, ...): D2R's own.
  cubemain, gamble, hireling: custom (see their functions).

D2R rows with no 1.09d counterpart are never deleted. Each becomes a placeholder row, disabled at its number through
the table's disable column (DISABLE) where D2R has one. These are the Warlock rows and everything D2R added after
1.09d. KEPT rows stay enabled for a convenience (the Token of Absolution, the four essences, their cube recipe).
Both lists are written to merge/placeholders-109d.tsv for the table-diff gate.

Columns 1.09d hard-coded in code get 1.09d's values: no synergy calcs, damage bracket 3 copied into 4 and 5,
ExpRatio by 1.09d's penalty table, the extra unique packs of Nightmare and Hell, hireling resurrectcostdivisor 1,
Drain from CanStealFrom, gamble odds 8000/10/1, every itemratio *Min 0, itemstatcost item events only on rows 1.09d has.
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import installs as M  # noqa: E402

sys.path.insert(0, str(M.require_toolkit()))
from shared.classic_import import from_109d as T, ids, tables as TB  # noqa: E402
from shared.classic_import.ids import Table  # noqa: E402

PLACEHOLDERS = HERE / "placeholders-109d.tsv"

# id-listed tables -> the count of leading rows both games keep from vanilla (ids.seed: same id below it)
ID_TABLES = {
    "skills": 319, "states": 160, "missiles": 644, "itemstatcost": 0, "itemtypes": 0, "uniqueitems": 286,
    "setitems": 35, "runes": 0, "magicprefix": 667, "magicsuffix": 741, "automagic": 36, "rareprefix": 46,
    "raresuffix": 155, "levels": 133, "lvlprest": 1090, "lvlwarp": 88, "objects": 573, "objgroup": 133,
}
FOLLOWS = {"objtype": "objects"}  # table -> the id-listed table it follows row for row
# tables with presentation data only (sound, art, UI layout): D2R's own, so the game keeps working
SHIP_D2R = {"sounds", "soundenviron", "automap", "overlay", "inventory", "storepage", "composit", "colors", "plrmode",
            "monmode", "objmode", "plrtype", "playerclass", "hitclass", "armtype", "bodylocs", "elemtypes", "cubemod",
            "properties"}
CUSTOM = {"cubemain", "gamble"}
# how name-merged tables pair rows (default: by the first column)
ROWS = {"weapons": ["code"], "armor": ["code"], "misc": ["code"], "monstats": "position", "shrines": "position",
        "hireling": ["Version", "Id"], "qualityitems": "position", "books": "position",
        "gems": "position", "npc": "position", "superuniques": "position"}
NAMESTR_TABLES = ("weapons", "armor", "misc")  # item tables: D2R keys an item's name string by its code
# the cells that turn a row off: the column and the value that does
DISABLE = {
    "weapons": {"spawnable": "0"}, "armor": {"spawnable": "0"}, "misc": {"spawnable": "0"},
    "uniqueitems": {"spawnable": "0", "disabled": "1"}, "setitems": {"spawnable": "0", "disabled": "1"},
    "magicprefix": {"spawnable": "0"}, "magicsuffix": {"spawnable": "0"}, "automagic": {"spawnable": "0"},
    "monstats": {"enabled": "0"}, "cubemain": {"enabled": "0"}, "runes": {"complete": "0"},
}
# D2R rows kept enabled for a convenience (differences.md): table -> {row key (lower case): why}
KEPT = {
    "misc": {c: "Token of Absolution and its essences (respec convenience)" for c in ("toa", "tes", "ceh", "bet", "fed")},
}
ESSENCES = ("tes", "ceh", "bet", "fed", "toa")
# itemstatcost columns D2R runs item events from; 1.09d dispatched them from code
EVENT_COLS = ("itemevent1", "itemeventfunc1", "itemevent2", "itemeventfunc2")
# columns where D2R's value stays on a merged row: strings (hireling descriptions, monster names) D2R's tables lack
# 1.09d's keys for
KEEP_D2R = {"hireling": ("HireDesc",), "monstats": ("NameStr",), "books": ("pSpell", "ScrollSkill", "BookSkill"),
             "misc": ("spellicon",)}
SYNERGY_COLS = ("DmgSymPerCalc", "EDmgSymPerCalc", "ELenSymPerCalc")
BLVL_TERM = re.compile(r"skill\(\s*'([^']+)'\s*\.blvl\s*\)", re.I)
# Amazon passives the Valkyrie shares with the player (sumsk1-5 calc, her attack rating): 1.09d has these, they are not
# synergies. Anything else read by .blvl in another skill's cell is a 1.10+ synergy.
SHARED_PASSIVES = ("dodge", "avoid", "evade", "criticalstrike", "penetrate")


def norm_skill(name: str) -> str:
    return re.sub(r"[^a-z0-9]", "", name.lower())


# 1.09d's gamble odds (D2Game 0x6fcb8610, 0x6fcb8760), #354: rare 7989, set 10, unique 1 in 100000; an exceptional base
# (levels over it * 50 + 1) and an elite one (* 25 + 1) in 10000: D2R's formula, 0x541ab0, has Uber and Ultra there.
GAMBLE = {"GambleRare": "7989", "GambleSet": "10", "GambleUnique": "1", "GambleUber": "50", "GambleUltra": "25"}


def col(t: Table, name: str) -> int | None:
    for i, c in enumerate(t.header):
        if c.lower() == name.lower():
            return i
    return None


def cols_like(t: Table, pattern: str) -> list[int]:
    rx = re.compile(pattern, re.I)
    return [i for i, c in enumerate(t.header) if rx.fullmatch(c)]


def load_dir(root: Path, names: list[str] | None = None) -> dict[str, Table]:
    out = {}
    for p in sorted(root.glob("*.txt")):
        if names is None or p.stem in names:
            out[p.stem] = Table(p, ids.KEY.get(p.stem))
    return out


D2R_BUILD = "95032"  # D2R 3.4: the data players run (#329)


def find_d2r() -> Path:
    root = Path(os.environ.get("MODKIT_CACHE") or M.require_toolkit() / "d2r-data") / D2R_BUILD  # as modkit
    if not (root / "data" / "global" / "excel").is_dir():
        sys.exit(f"no D2R {D2R_BUILD} data in {root.parent}: run `modkit fetch` on a 3.4 slot "
                 f"(MODKIT_GAME=<slot>) or pass --d2r")
    return root / "data"


# --------------------------------------------------------------------------------------------- source tables

MONSTER_BASE, MISSILE_BASE = 436, 385  # 1.09d record numbers: ReanimatedHorde1 and Bomb in Air, both counted from 0


def expansion_ids(t9: dict[str, Table]) -> None:
    """1.09d's Act 5 rows number monsters and missiles from an expansion base its D2Common adds (#301, #376): make them
    record numbers, as the classic rows' are.
      monstats Miss*: +385 for classes 436 up (0x5871b), 65535 is none; rows 410-435 hold none
      levels M, U:    +436 on levels 109-132 (0x176f5), only the first Mtot / Utot are used
      levels C:       the same, 0 is none (0x1772a)
      superuniques:   Class +436 when EClass is set (0x1f7b2); Baal Subject 1 and 2 have it 0"""
    def add(t: Table, r: list[str], cols: list[str], base: int, none: str = "") -> None:
        for c in map(t.col, cols):
            if r[c] not in ("", none):
                r[c] = str(base + int(r[c]))

    mon, lev, sup = t9["monstats"], t9["levels"], t9["superuniques"]
    for r in mon.rows[[r[0] for r in mon.rows].index("Expansion") + 1:]:
        add(mon, r, [f"Miss{m}" for m in "A1 A2 S1 S2 S3 S4 C SQ".split()], MISSILE_BASE, "65535")
    for r in lev.records():
        if 109 <= int(r[lev.col("Id")]) <= 132:
            for k in "MU":
                add(lev, r, [f"{k}{i}" for i in range(1, int(r[lev.col(f"{k}tot")] or 0) + 1)], MONSTER_BASE)
            add(lev, r, [f"C{i}" for i in range(1, 6)], MONSTER_BASE, "0")
    for r in sup.records():
        if r[sup.col("EClass")] not in ("", "0"):
            add(sup, r, ["Class"], MONSTER_BASE)


def source_tables(tmp: Path) -> tuple[Path, dict]:
    """Write the 1.13c-shaped 1.09d tables under tmp/global/excel (id keys trimmed of stray spaces, as 1.09d's
    'Immortal King's Soul Cage ' has one) and return (that data root, the raw 1.09d tables)."""
    ex = M.extract()
    t9 = T.tables(ex["y109"])
    expansion_ids(t9)
    t13 = T.forward(t9, T.tables(ex["y113"]))
    dest = tmp / "global" / "excel"
    dest.mkdir(parents=True)
    for name, t in t13.items():
        if not t.header:
            continue
        text = t.text()
        if name in ids.DISPLAY_KEYS | {"uniqueitems"}:
            lines = text.split("\r\n")
            lines = [lines[0]] + [("\t".join([c.rstrip(), *r.split("\t")[1:]]) if (c := r.split("\t")[0]) else r)
                                  for r in lines[1:]]
            text = "\r\n".join(lines)
        (dest / f"{name}.txt").write_bytes(text.encode("latin-1"))
    return tmp, t9


# ---------------------------------------------------------------------------------------------- the merge

class Result:
    def __init__(self):
        self.tables: dict[str, Table] = {}
        self.placeholders: list[tuple[str, int, str, str, str]] = []  # table, row number, key, status, why
        self.stats: dict[str, str] = {}


def records(t: Table) -> list[int]:
    return t.records()


def mark(res: Result, name: str, t: Table, rows: list[int], why: str) -> None:
    """Disable the D2R-only record numbers `rows` of t, and list them (kept ones stay enabled and are listed)."""
    recs = records(t)
    flags = {col(t, c): v for c, v in DISABLE.get(name, {}).items() if col(t, c) is not None}
    kept = KEPT.get(name, {})
    for n in rows:
        r = t.rows[recs[n]]
        key = r[t.header.index(ids.KEY[name])] if name in ids.KEY else r[t.key]
        if key.lower() in kept:
            res.placeholders.append((name, n, key, "kept", kept[key.lower()]))
            continue
        for j, v in flags.items():
            r[j] = v
        how = ", ".join(f"{c}={v}" for c, v in DISABLE.get(name, {}).items()) or "no disable column: row stays as D2R's"
        res.placeholders.append((name, n, key, "placeholder", f"{why}; {how}"))


# D2R-only columns that change what a 1.09d item does or when it drops (#329): the properties past 1.09d's slots and the
# ladder seasons. Blank on every row paired with a 1.09d row. The other D2R-only columns keep D2R's value.
D2R_GAMEPLAY_COLS = {
    "uniqueitems": r"(prop|par|min|max)\d+|(first|last)LadderSeason",
    "setitems": r"(first|last)LadderSeason",
    "runes": r"(first|last)LadderSeason",
}


def merge_ids(res: Result, src_data: Path, d2r_data: Path, merge_dir: Path, d2r_files: dict[str, Table]) -> None:
    names = list(ID_TABLES)
    lists = ids.lists_for(merge_dir, names, src_data, d2r_data, seed_hint="run merge_109d.py --seed-ids")
    ren = ids.renames(lists)
    nums = {t for refs in ids.NUM_REFS.values() for t in refs.values()}
    nid = ids_of(lists, src_data, nums)
    for name in names:
        d2r = d2r_files[name]
        src = ids.load(src_data, name)
        merged, dropped = ids.merge_table(
            name, src, d2r, lists[name], ren, nid,
            d2r_columns=EVENT_COLS if name == "itemstatcost" else (), source="1.09d's")
        covered = {i for _, i, _ in lists[name] if i != ids.LEFT_OUT}
        only = [n for n in range(len(d2r.records())) if n not in covered]
        mark(res, name, merged, only, "no 1.09d row")
        if name == "itemstatcost":  # 1.09d has no item events: D2R-only stats lose theirs
            for n in only:
                for c in EVENT_COLS:
                    if (j := col(merged, c)) is not None:
                        merged.rows[records(merged)[n]][j] = ""
        if name in D2R_GAMEPLAY_COLS:  # 1.09d items drop and play as in 1.09d: no D2R-only property slot, no ladder season
            gone = [j for j, c in enumerate(merged.header) if c not in src.header and re.fullmatch(D2R_GAMEPLAY_COLS[name], c)]
            for n in set(range(len(records(merged)))) - set(only):
                for j in gone:
                    merged.rows[records(merged)[n]][j] = ""
        res.tables[name] = merged
        res.stats[name] = (f"ids: {len(lists[name])} source rows, {sum(1 for _, i, _ in lists[name] if i >= len(d2r.records()))} "
                           f"appended, {len(only)} D2R-only")
    for follower, leader in FOLLOWS.items():
        src_t, d2r = ids.load(src_data, follower), d2r_files[follower]
        lead_src = ids.load(src_data, leader).names()
        lines = ids.follow(lists[leader], lead_src, d2r.names(), src_t.names())
        merged, _ = ids.merge_table(follower, src_t, d2r, lines, ren, nid, source="1.09d's")
        covered = {i for _, i, _ in lines if i != ids.LEFT_OUT}
        only = [n for n in range(len(d2r.records())) if n not in covered]
        mark(res, follower, merged, only, "no 1.09d row")
        res.tables[follower] = merged
        res.stats[follower] = f"follows {leader}: {len(lines)} source rows, {len(only)} D2R-only"


def ids_of(lists, src_data: Path, nums: set[str]) -> dict[str, dict[str, str]]:
    return ids.ids_of(lists, {t: ids.load(src_data, t).names() for t in nums if t in lists})


def hire_rows_in_1_09d_order(t: Table, d2r_only: set[int]) -> None:
    """1.09d's row finder (D2Common 0x20780) takes the first row of the table with the hire list's Act and difficulty, then
    the rows that have that row's Level; it has no Version filter. D2R's finder (exe 0x396690) walks the same way over the
    rows of one Version. D2R lists its own Version 100 rows (ids 30 to 35, 36 to 38) among the rows 1.09d has, and ids 30 to
    32 (Act 2 Nightmare, Level 43) come before 1.09d's (Level 31), so they set the level. Each D2R-only row that stands
    ahead of a 1.09d row of its Version, Act and difficulty moves behind the last of those: the first row is then 1.09d's
    and a D2R-only row is reached only with a Level that row has (#42)."""
    v, a, d = col(t, "Version"), col(t, "Act"), col(t, "Difficulty")
    group = [(r[v], r[a], r[d]) for r in t.rows]
    last = {}
    for i, g in enumerate(group):
        if i not in d2r_only:
            last[g] = i
    held: dict[tuple, list[list[str]]] = {}
    out = []
    for i, r in enumerate(t.rows):
        if i in d2r_only and i < last.get(group[i], -1):
            held.setdefault(group[i], []).append(r)
            continue
        out.append(r)
        if i == last.get(group[i]):
            out.extend(held.pop(group[i], []))
    t.rows[:] = out


# An item row only 1.09d has is blank in D2R's own columns. Hellspawn Skull is `nec` in 1.09d and `neg` in D2R, so D2R's
# disabled `neg` row is the same item and gives these cells (#124).
COUNTERPART = {("armor", "nec"): "neg"}
COUNTERPART_COLUMNS = ("reqdex", "ShowLevel", "Transmogrify", "TMogType", "dropsfxframe", "HratliMagicLvl",
                       "PermStoreItem")


def merge_named(res: Result, src_data: Path, d2r_files: dict[str, Table], lists_for_ren) -> None:
    for p in sorted(ids.excel(src_data).glob("*.txt")):
        name = p.stem
        if name in ID_TABLES or name in FOLLOWS or name in SHIP_D2R or name in CUSTOM or name not in d2r_files:
            continue
        rows = ROWS.get(name, "name")
        src, d2r = ids.load(src_data, name), d2r_files[name]
        if name == "hireling":  # D2R reads Version 0 (Classic/LoD) and Version 100 (RotW): 1.09d's rows feed both
            hv = col(src, "Version")
            src = Table.of(src.header, src.rows + [r[:hv] + ["0"] + r[hv + 1:] for r in src.rows if r[hv] == "100"],
                           src.newline)
        sk = {k.lower() for k in TB.row_keys(src, rows)}
        dk = TB.row_keys(d2r, rows)
        merged = TB.merge_table(name, src, d2r, lists_for_ren, rows=rows, d2r_columns=KEEP_D2R.get(name, ()))
        if rows == "position":  # the key is a label here, and D2R's other files name the row by D2R's
            for mine, theirs in zip(merged.rows, d2r.rows):
                mine[0] = theirs[0]
        # D2R-only rows: record numbers whose key the source lacks (Expansion rows are not records)
        recs = records(d2r)
        only = [n for n, i in enumerate(recs) if dk[i].lower() not in sk]
        if name == "hireling":  # the rows keep their keys; the D2R-only ones move, so the record numbers are read again
            mk = TB.row_keys(merged, rows)
            hire_rows_in_1_09d_order(merged, {i for i, k in enumerate(mk) if k.lower() not in sk})
            mk = TB.row_keys(merged, rows)
            only = [n for n, i in enumerate(records(merged)) if mk[i].lower() not in sk]
        mark(res, name, merged, only, "no 1.09d row")
        if name in NAMESTR_TABLES and (jn := col(merged, "namestr")) is not None:
            dset = {k.lower() for k in dk}  # an appended 1.09d item: D2R's name string key is its code (D2R's own rows)
            for k, r in zip(TB.row_keys(merged, rows), merged.rows):
                if k.lower() not in dset and not r[jn]:
                    r[jn] = k
        theirs = dict(zip((k.lower() for k in dk), d2r.rows))
        for (table, code), same in COUNTERPART.items():
            if table == name:
                for k, r in zip(TB.row_keys(merged, rows), merged.rows):
                    if k.lower() == code:
                        for c in COUNTERPART_COLUMNS:
                            r[col(merged, c)] = theirs[same][col(d2r, c)]
        res.tables[name] = merged
        res.stats[name] = (f"by {rows}: {len(src.rows)} source rows, "
                           f"{sum(1 for k in sk if k not in {x.lower() for x in dk})} appended, {len(only)} D2R-only")


def merge_cubemain(res: Result, src_data: Path, d2r: Table) -> None:
    """Every D2R recipe is a placeholder (disabled) except the Token recipe; 1.09d's recipes append."""
    src = ids.load(src_data, "cubemain")
    out_col = col(d2r, "output")
    en = col(d2r, "enabled")
    merged = Table.of(d2r.header, [list(r) for r in d2r.rows], d2r.newline)
    cmap = ids.source_columns("cubemain", src.header, d2r.header)
    n_d2r = len(merged.rows)
    for r in src.rows:
        row = [""] * len(d2r.header)
        for j, k in enumerate(cmap):
            if k is not None and not d2r.header[j].startswith("*"):
                row[j] = ids.spell("cubemain", d2r.header[j], r[k], {})
        merged.rows.append(row)
    for i in range(n_d2r):
        row = merged.rows[i]
        key = row[col(d2r, "description")]
        if row[out_col] == "toa":
            res.placeholders.append(("cubemain", i, key, "kept", "the Token of Absolution recipe (respec convenience)"))
            row[en] = "1"
            continue
        row[en] = "0"
        res.placeholders.append(("cubemain", i, key, "placeholder",
                                 "D2R recipe, 1.09d has no recipe at this number; enabled=0"))
    res.tables["cubemain"] = merged
    res.stats["cubemain"] = f"{n_d2r} D2R recipes disabled but the Token's, {len(src.rows)} 1.09d recipes appended"


def merge_gamble(res: Result, src_data: Path, d2r: Table) -> None:
    """1.09d's gamble list, on D2R's row layout; D2R-only codes (added after 1.09d) leave the pool."""
    src = ids.load(src_data, "gamble")
    sk = {r[src.key].lower() for r in src.rows if r[0] != "Expansion"}
    kept = [r for r in d2r.rows if r[0] == "Expansion" or r[d2r.key].lower() in sk]
    dropped = [r[d2r.key] for r in d2r.rows if r[0] != "Expansion" and r[d2r.key].lower() not in sk]
    have = {r[d2r.key].lower() for r in kept}
    absent = [r for r in src.rows if r[0] != "Expansion" and r[src.key].lower() not in have]
    cmap = ids.source_columns("gamble", src.header, d2r.header)
    for r in absent:  # codes D2R 3.0 took out of the pool (daggers): 1.09d gambles them
        kept.append([ids.spell("gamble", d2r.header[j], r[k], {}) if k is not None else "" for j, k in enumerate(cmap)])
    absent = [r[src.key] for r in absent]
    merged = Table.of(d2r.header, kept, d2r.newline, d2r.key)
    res.tables["gamble"] = merged
    res.stats["gamble"] = f"{len(dropped)} D2R-only codes left out ({', '.join(dropped[:6])}...); {len(absent)} 1.09d codes added back ({', '.join(absent)})"
    for c in dropped:
        res.placeholders.append(("gamble", -1, c, "left out", "D2R gamble code with no 1.09d row; not in the pool"))


# ------------------------------------------------------------------------------------- hard-coded values

# Energy Shield's absorbed percent in 1.09d (D2Common Ordinal 11035, which D2Game's absorb handler calls with the skill's
# level): min(Param3 + (110*lvl/(lvl+6)) * (Param4-Param3) / 100, Param4), the curve Berserk and the other level-scaled
# skills use. D2R reads it from EMin and the EMinLev brackets, which 1.09d's table does not have.
ES_ABSORB = "min(par3+((110*lvl)/(lvl+6)*(par4-par3)/100),par4)"
ES_MANA_UNIT = 4  # 1.09d's Param5 is mana per damage in fourths (8 = 2 mana); D2R's is in sixteenths (32)
# The Valkyrie in 1.09d (D2Game 0x6fcd6e70, the summon handler): for a skill level above 1 it adds Param2 * (level-1) to
# her damage percent (stat 25), Param3 * (level-1) to skill_armor_percent (171) and Param4 * (level-1) to
# item_tohit_percent (119), and Param1 * (level-1) percent to her hit points. Nothing else: no resists (her monstats
# row sets them, 0), no strength, dexterity or flat attack rating. D2R's row feeds Param2 and Param4 to strength and
# dexterity (`aurastat1/2`), adds its own flat attack rating (`passivestat2`, ToHitCalc), and gives resists
# (`aurastat3-6`). Param3 goes to stat 171 in `passivestat1`. Here Param2 and Param4 go to the two percent stats 1.09d uses, and the rest is blank.
VALKYRIE_CELLS = {
    "aurastat1": "damagepercent", "aurastatcalc1": "par2 * (lvl - 1)",
    "aurastat2": "item_tohit_percent", "aurastatcalc2": "par4 * (lvl - 1)",
    **{f"{k}{n}": "" for n in (3, 4, 5, 6) for k in ("aurastat", "aurastatcalc")},
    "passivestat2": "", "passivecalc2": "",
    "passivestat1": "skill_armor_percent",  # Param3 * (level-1) goes to stat 171, not item_armor_percent (16) (#151)
}
# The trap sentries (#44). D2R copies the summoning skill's `passivestat`/`passivecalc` list onto each sentry (0x55ef80),
# which gives it the owner's +% elemental skill damage (stats 329/330, `passive_*_mastery`) and pierces; 1.09d has no
# such step. Named cells, not a `passivestat*` pattern (that also matches `passivestate`). The whole list is blanked,
# pierce pairs included, as the research doc's fix says (docs/research/trap-scaling-44.md). Blade Sentinel (#192) goes
# through the same copy: its function 44 (0x56f370) calls the shared summon creator 0x56e6a0 like the sentries' function
# 45 does, and that calls 0x55ef80 on every pet, so its whole 14-pair list (tohit at lvl*5, the pierces, the masteries)
# is blanked too.
SENTRY_CELLS = {
    **{(n, f"{k}{i}"): "" for n in ("Charged Bolt Sentry", "Wake of Fire Sentry", "Lightning Sentry", "Inferno Sentry")
       for i in (1, 2, 3) for k in ("passivestat", "passivecalc")},
    **{("Death Sentry", f"{k}{i}"): "" for i in range(1, 8) for k in ("passivestat", "passivecalc")},
    **{("Blade Sentinel", f"{k}{i}"): "" for i in range(1, 15) for k in ("passivestat", "passivecalc")},
}
# Werewolf and Werebear (#32). 1.09d's skill functions (0x6fcdeac0, 0x6fcdecd0) only remove the other form and start the
# delay, so a switch takes two casts; D2R's function (0x5775b0) morphs in the same cast when `Param12` is 1, and its
# remove-only branch, `Param12` 0, is the 1.09d behaviour (docs/research/shapeshift-switch-32.md).
SHAPESHIFT_CELLS = {("Wearwolf", "Param12"): "0", ("Wearbear", "Param12"): "0"}
# Conviction and Lower Resist (#33). Conviction's three resist amounts are `-ln34` (Param3 + (level-1) * Param4, 1.09d's
# formula); D2R wraps them in `min(.., 150)`, which 1.09d does not have (it bites from level 25). Lower Resist lowers magic
# resist too in 1.09d (stat 0x25); D2R's row stops at fire, lightning, cold and poison, so a fifth stat is added. Both
# curses leave a monster at 100 or more alone through 09-rules' curseimmune part (docs/research/lower-resist-33.md).
CURSE_CELLS = {
    **{("Conviction", f"aurastatcalc{n}"): "-ln34" for n in (2, 3, 4)},
    ("Lower Resist", "aurastat5"): "magicresist", ("Lower Resist", "aurastatcalc5"): "-dm56",
}
# Counts and missiles 1.09d hard-codes and D2R reads from a column (#226); D2Game/D2Client, D2R reads `calc1` (+0x190).
# 38 Charged Bolt (0x6fcf06d0 / 0x6fac4a10): Param1 + (lvl-1) * Param2, no cap (D2R: min(24, ln12)).
# 306 BoltSentry (0x6fce1a10 / 0x6fac0090): Param3 + (lvl-1) * Param4 of skill 261, not of its own row (all 0 there).
# 197 DiabWall (0x6fce7cb0 / 0x6fac1fb0): the skill level.
# 96 Sacrifice client (0x6fac3f80): missile 0x12 (ids-missiles: blood1) plus rand(3); D2R reads cltmissilea and cltcalc1.
HARDCODED_CELLS = {
    ("Charged Bolt", "calc1"): "ln12",
    ("BoltSentry", "calc1"): "skill('Charged Bolt Sentry'.par3) + (lvl - 1) * skill('Charged Bolt Sentry'.par4)",
    ("DiabWall", "calc1"): "lvl",
    ("Sacrifice", "cltmissilea"): "blood1", ("Sacrifice", "cltcalc1"): "3",
}
ES_DESC = "clc1"  # the skill tab's absorbed percent: skills.txt calc1 (D2R's skilldesc had min(edmn,95), EMin is 0 here)
# Cold Mastery's percent in 1.09d (D2Common Ordinal 11034, which D2Game's resist loop 0x6fcae350 calls with the skill's
# level): the same curve over Param1 and Param2 (10 and 100). The merge keeps D2R's passivecalc1 `ln12`, which reads the
# same two cells as par1 + (lvl-1)*par2: a flat 10, 110, ... 1910 (#172). 09-rules' coldmastery part applies the stat as
# a percent of the target's resist.
COLD_MASTERY_PCT = "min(par1+((110*lvl)/(lvl+6)*(par2-par1)/100),par2)"
COLD_DESC = "clc1"  # the skill tab's percent: skills.txt calc1 (D2R's ln12 would show the flat value)


def skill_formulas(t: Table) -> None:
    """The skills D2R computes differently from 1.09d's code: Energy Shield's absorption and mana cost, Cold Mastery's
    percent, the Valkyrie's per-level strength, dexterity, attack rating and resists (VALKYRIE_CELLS) and the trap
    sentries' copied passives (SENTRY_CELLS), the shapeshift switch (SHAPESHIFT_CELLS), Conviction's and Lower
    Resist's resist cells (CURSE_CELLS) and the hard-coded counts and missiles (HARDCODED_CELLS)."""
    for r in t.rows:
        if r[0] == "Energy Shield":
            r[col(t, "calc1")] = ES_ABSORB
            r[col(t, "calc2")] = "par5"
            j = col(t, "Param5")
            r[j] = str(int(r[j]) * ES_MANA_UNIT)
        elif r[0] == "Valkyrie":
            for c, v in VALKYRIE_CELLS.items():
                r[col(t, c)] = v
        elif r[0] == "Cold Mastery":
            r[col(t, "calc1")] = COLD_MASTERY_PCT
            r[col(t, "passivecalc1")] = COLD_MASTERY_PCT
        for (name, c), v in {**SENTRY_CELLS, **SHAPESHIFT_CELLS, **CURSE_CELLS, **HARDCODED_CELLS}.items():
            if r[0] == name:
                r[col(t, c)] = v


LEFT_CLASSLESS = ("Attack", "Throw", "Left Hand Throw")  # the classless skills D2R lets a player put on the left


def invert_left_skill(t: Table) -> None:
    """1.09d's `leftskl` set means NOT on the left button (D2Client 0x6fb1ce76); D2R's `leftskill` set means allowed
    (0x438f90). Class skills get the inverse; classless rows (utility and monster skills) keep D2R's own values (#360)."""
    j, cls = col(t, "leftskill"), col(t, "charclass")
    if j is None or cls is None:  # a cut-down table (the synthetic tests)
        return
    for i in t.records()[:ID_TABLES["skills"]]:
        r = t.rows[i]
        if r[cls]:
            r[j] = "0" if r[j] not in ("", "0") else "1"
        else:
            r[j] = "1" if r[0] in LEFT_CLASSLESS else "0"


def share_casting_delay(t: Table) -> None:
    """Casting delay as 1.09d has it (#39): one timer per player, shared by every skill with a Delay. D2R keeps that
    timer in `globaldelay`; its `localdelay` is a per-skill timer 1.09d does not have, and the toolkit's rename fills
    it from `Delay`. So on the skills 1.09d has (rows 0-318; later rows are unreachable placeholders and keep D2R's
    cells) the Delay moves to `globaldelay` and `localdelay` is cleared. Cleared is '0', the cell the merge already
    holds for a skill with no Delay, in both columns."""
    jl, jg = col(t, "localdelay"), col(t, "globaldelay")
    for i in t.records()[:ID_TABLES["skills"]]:
        r = t.rows[i]
        r[jg] = str(int(r[jl] or 0))
        r[jl] = "0"


def drop_description_synergies(skills: Table, desc: Table) -> None:
    """The same synergy edit as for skills and missiles, in the skill description formulas (the numbers the skill tab
    shows): a `skill('X'.blvl)` term is 0 unless X is a skill that uses this description (its own level) or a shared
    passive."""
    js, jd = col(skills, "skilldesc"), col(desc, "skilldesc")
    users: dict[str, set[str]] = {}
    for r in skills.rows:
        users.setdefault(r[js].lower(), set()).add(norm_skill(r[0]))
    # the "Receives Bonuses From" block (Sksyn header plus one line per synergy) is all dsc3* columns
    dsc3 = [j for j, c in enumerate(desc.header) if c.lower().startswith("dsc3")]
    for r in desc.rows:
        for j in dsc3:
            r[j] = ""
        own = users.get(r[jd].lower(), set()) | {norm_skill(r[jd])}
        for j, v in enumerate(r):
            if "blvl" in v:
                r[j] = BLVL_TERM.sub(lambda m: m.group(0) if norm_skill(m.group(1)) in (*own, *SHARED_PASSIVES)
                                     else "0", v)
        if r[jd].lower() == "energy shield":
            r[col(desc, "desccalca2")] = ES_DESC
        elif r[jd].lower() == "charged bolt":
            r[col(desc, "desccalca3")] = "ln12"  # the tab's bolt count, without D2R's cap of 24 (#226)
        elif r[jd].lower() == "cold mastery":
            r[col(desc, "desccalca1")] = COLD_DESC


def exp_ratio(level: int) -> str:
    """1.09d divides the experience of a kill by 2, 3, 4, 5 above character level 75, 80, 85, 90 (D2Game 0x6fcb1070, table
    0x6fd03a10); D2R takes ExpRatio / 1024 of it, by the level's own row."""
    return str(round(1024 / next((d for over, d in ((90, 5), (85, 4), (80, 3), (75, 2)) if level > over), 1)))


def hardcoded(res: Result, t9) -> None:
    T_ = res.tables
    # no synergies: 1.09d has none. The damage synergy columns are blanked in skills and missiles, and a term that
    # reads another skill's base level (skill('X'.blvl)) in any other skills or missiles cell is replaced by 0, which
    # leaves the skill's own formula (ln34 + (0*par8) is ln34).
    for name in ("skills", "missiles"):
        t = T_[name]
        for c in SYNERGY_COLS:
            if (j := col(t, c)) is not None:
                for r in t.rows:
                    r[j] = ""
        for r in t.rows:
            own = norm_skill(r[0] if name == "skills" else r[col(t, "Skill") or 0])
            for j, v in enumerate(r):
                if "blvl" in v:
                    r[j] = BLVL_TERM.sub(lambda m: m.group(0) if norm_skill(m.group(1)) in (own, *SHARED_PASSIVES)
                                         else "0", v)
    skill_formulas(T_["skills"])
    share_casting_delay(T_["skills"])
    invert_left_skill(T_["skills"])
    drop_description_synergies(T_["skills"], T_["skilldesc"])
    # 3 damage brackets in 1.09d: bracket 3 fills 4 and 5, skills and missiles
    for name in ("skills", "missiles"):
        t = T_[name]
        for base in ("MinLevDam", "MaxLevDam", "EMinLev", "EMaxLev"):
            j3 = col(t, f"{base}3")
            if j3 is None:
                continue
            for k in (4, 5):
                if (jk := col(t, f"{base}{k}")) is not None:
                    for r in t.rows:
                        r[jk] = r[j3]
    ex = T_["experience"]
    jr, jl = col(ex, "ExpRatio"), col(ex, "Level")
    for r in ex.rows:
        if r[jl].isdigit():
            r[jr] = exp_ratio(int(r[jl]))
    # 1.09d adds difficultylevels.ExtraUniqueMonsters (0, 1, 2) to both ends in code, where a level has packs (D2Common 0x6fd982df)
    lv, raw = T_["levels"], t9["levels"]
    packs = {raw.get(r, "Id"): (int(raw.get(r, "MonUMin") or 0), int(raw.get(r, "MonUMax") or 0)) for r in raw.records()}
    for i in records(lv):
        low, high = packs.get(lv.rows[i][col(lv, "Id")], (0, 0))
        for extra, d in ((1, "(N)"), (2, "(H)")):
            if high > 0:
                lv.rows[i][col(lv, f"MonUMin{d}")] = str(low + extra)
                lv.rows[i][col(lv, f"MonUMax{d}")] = str(high + extra)
    # reviving a hireling costs 15 x level squared (D2Common 0x6fd97e00); D2R divides it by this column (0x3c1ad0)
    hire = T_["hireling"]
    for r in hire.rows:
        r[col(hire, "resurrectcostdivisor")] = "1"
    # leech: Drain from the monster's CanStealFrom, in order (monstats rows pair by position)
    ms = T_["monstats"]
    raw = t9["monstats"]
    steal = [raw.get(r, "CanStealFrom") for r in raw.records()]
    mrecs = records(ms)
    for n, v in enumerate(steal):
        d = "100" if v.strip() in ("1", "TRUE", "true") else "0"
        for c in ("Drain", "Drain(N)", "Drain(H)"):
            if (j := col(ms, c)) is not None:
                ms.rows[mrecs[n]][j] = d
    # gamble odds
    dl = T_["difficultylevels"]
    for r in dl.rows:
        for c, v in GAMBLE.items():
            if (j := col(dl, c)) is not None:
                r[j] = v
    # item generation ignores the *Min columns
    ir = T_["itemratio"]
    for j in cols_like(ir, r"(Unique|Rare|Set|Magic)Min"):
        for r in ir.rows:
            r[j] = "0"


def d2r_only_columns(res: Result, t9) -> None:
    """D2R-only columns whose D2R value plays differently from 1.09d (#354)."""
    ms, raw = res.tables["monstats"], t9["monstats"]
    chill = [raw.get(r, "ColdEffect") for r in raw.records()]
    el2 = cols_like(ms, r"El2.*")
    cold = cols_like(ms, r"coldeffect(\([NH]\))?")
    for v, i in zip(chill, records(ms)):
        r = ms.rows[i]
        for j in cold:  # 1.09d negates its one ColdEffect in code; D2R slows only on a negative cell
            r[j] = str(-int(v or 0))
        for j in el2:  # 1.09d monsters have one elemental attack slot
            r[j] = ""
    mz, raw = res.tables["lvlmaze"], t9["lvlmaze"]
    rooms = col(mz, "Rooms")
    for _, i in zip(raw.records(), records(mz)):  # 1.09d has one room count for every difficulty
        for c in ("Rooms(N)", "Rooms(H)"):
            mz.rows[i][col(mz, c)] = mz.rows[i][rooms]
    # 1.09d's loader asks for `HraltiMagicLvl`, which the weapons and armor headers do not have: 0 on every row
    for name in ("weapons", "armor"):
        t = res.tables[name]
        for i in records(t):
            t.rows[i][col(t, "HratliMagicLvl")] = "0"


# D2R's parents of item types whose 1.09d Equiv1 / Equiv2 is a grandparent or blank. D2R's code names these parents:
# the Act 2 mercenary's arm type `sppl` (monstats act2hire, tested through the Equiv closure by 0x373890), Blade
# Mastery's `passiveitype` `blde`, and `seco` (0x36e360). Each parent is itself under `mele` (or alone), so 1.09d's
# own ancestors stay: spea -> sppl -> mele, swor -> blde -> mele. (type code, column, D2R's value)
D2R_PARENTS = (
    ("spea", "Equiv1", "sppl"), ("pole", "Equiv1", "sppl"),
    ("swor", "Equiv1", "blde"), ("knif", "Equiv1", "blde"),
    ("bowq", "Equiv2", "seco"), ("xboq", "Equiv2", "seco"),
)


def keep_d2r_item_type_parents(res: Result) -> None:
    """Put D2R's parent back on the item types of D2R_PARENTS (the merge wrote 1.09d's Equiv cell over it)."""
    t = res.tables["itemtypes"]
    jc = col(t, "Code")
    for code, column, parent in D2R_PARENTS:
        rows = [r for r in t.rows if r[jc] == code]
        if len(rows) != 1:
            raise SystemExit(f"itemtypes has {len(rows)} rows for {code}, wanted 1")
        rows[0][col(t, column)] = parent


# 1.09d gives items' class skill bonuses to the Act 2 Desert Mercenary as Paladin skills and the Act 3 Eastern Sorceror as
# Sorceress skills (D2Game 0xb4a60, table 0xee4e0: 338 to Paladin, 359 to Sorceress). D2R's skill-level code asks the hireling
# row's `equivalentcharclass` (exe 0x3473d0) and takes a blank as no class (8). (monster class, class code)
HIRE_BONUS_CLASS = ((338, "pal"), (359, "sor"))


def hire_class_skill_bonus(res: Result) -> None:
    """Write `equivalentcharclass` on every hireling row of the Act 2 (338) and Act 3 (359) mercenary (#42). The cell is blank
    on those rows; the Rogue's `ama` and the Barbarian's `bar` are D2R's own and stay."""
    t = res.tables["hireling"]
    jc, je = col(t, "Class"), col(t, "equivalentcharclass")
    for cls, code in HIRE_BONUS_CLASS:
        rows = [r for r in t.rows if r[jc] == str(cls)]
        if not rows:
            raise SystemExit(f"hireling has no row of class {cls}")
        for r in rows:
            if r[je]:
                raise SystemExit(f"hireling class {cls} already has equivalentcharclass {r[je]!r}")
            r[je] = code


def sword_mastery_item_type(res: Result) -> None:
    """Skills row 127 is 1.09d's Sword Mastery (paired with D2R's Blade Mastery). 1.09d hard-codes its item type: the
    D2Common table at 0x6fddd968 holds (state 74, skill 127, type `swor`), so daggers and throwing knives get nothing.
    `passiveitype` has no 1.09d column, so the merge kept D2R's `blde` (swords and knives); write `swor` (#42)."""
    t = res.tables["skills"]
    row = t.rows[t.records()[127]]
    if row[0].lower() != "blade mastery":
        raise SystemExit(f"skills row 127 is {row[0]!r}, wanted Blade Mastery (1.09d's Sword Mastery)")
    row[col(t, "passiveitype")] = "swor"


# D2R ends these missiles when their owner is in town (`SrcTown`, and the client's `CltSrcTown`); 1.09d has neither column:
# its missile tick never looks at the owner, so a fire wall burns on after its caster went to town (#49).
ABSENTEE_SRC_TOWN = ("blaze", "firewall", "blessedhammer", "firesmall", "firemedium", "immolationfire", "meteorfire",
                     "volcano", "blessedhammerex")
ABSENTEE_CLT_TOWN = ABSENTEE_SRC_TOWN + ("erruption center", "erruption crack 1", "erruption smoke 1", "volcano overlay fire")


def absentee_missiles(res: Result) -> None:
    """Blank D2R's owner-in-town columns on the rows of the skills 1.09d lets run on (the plugin's `absentee` part lifts
    the matching damage test)."""
    t = res.tables["missiles"]
    for column, names in (("SrcTown", ABSENTEE_SRC_TOWN), ("CltSrcTown", ABSENTEE_CLT_TOWN)):
        jc = col(t, column)
        for name in names:
            rows = [r for r in t.rows if r[0].lower() == name]
            if len(rows) != 1:
                raise SystemExit(f"missiles has {len(rows)} rows named {name}, wanted 1")
            rows[0][jc] = ""


def recode(t: Table, name: str, fix) -> int:
    """Apply fix(value) to every cell of column `name` (case aside); the count of cells changed."""
    j, n = col(t, name), 0
    if j is None:
        return 0
    for r in t.rows:
        new = fix(r[j])
        if new != r[j]:
            r[j], n = new, n + 1
    return n


def schema(res: Result, d2r_files: dict[str, Table]) -> None:
    """1.09d spellings D2R's loader rejects (the build's validation names them): numbers where D2R wants a code,
    '0' where it wants a blank. Each fix is exact for the values 1.09d has; an unknown value is left for the
    validation to name."""
    T_ = res.tables
    modes = [r[col(d2r_files["monmode"], "code")] for r in d2r_files["monmode"].rows]
    elems = [r[col(d2r_files["elemtypes"], "Code")] for r in d2r_files["elemtypes"].rows]
    ms = T_["monstats"]
    for k in (1, 2, 3):
        recode(ms, f"El{k}Mode", lambda v: (modes[int(v)] if int(v) else "") if v.isdigit() else v)
        recode(ms, f"El{k}Type", lambda v: (elems[int(v)] if int(v) else "") if v.isdigit() else v)
    recode(T_["missiles"], "EType", lambda v: "" if v.strip() in ("", "0") else v)
    sk = T_["skills"]
    recode(sk, "seqnum", lambda v: "" if v == "0" else v)
    recode(sk, "range", lambda v: "rng" if v == "range" else v)
    recode(sk, "passive", lambda v: "1" if v == "2" else v)
    recode(T_["itemstatcost"], "Encode", lambda v: "" if v == "5" else v)
    recode(T_["monstats2"], "A2mv", lambda v: v if v in ("", "0", "1") else "")
    props = {r[col(d2r_files["properties"], "code")].lower(): r[col(d2r_files["properties"], "code")]
             for r in d2r_files["properties"].rows}
    for name in ("uniqueitems", "setitems"):  # '*code' is a property 1.09d switched off; a code in another letter case
        t = T_[name]
        for j in cols_like(t, r"a?prop\d+[ab]?"):
            for r in t.rows:
                v = r[j]
                if v.startswith("*"):
                    r[j] = ""
                elif v.lower() in props and props[v.lower()] != v:
                    r[j] = props[v.lower()]
    for name, t in T_.items():  # a cell Excel broke in 1.09d's own file
        d = d2r_files[name]
        for r in t.rows:
            for j, v in enumerate(r):
                if v == "#REF!":
                    same = [x for x in d.rows if x[d.key] == r[d.key]]
                    r[j] = same[0][j] if same and j < len(same[0]) else ""


# 1.09d's thinks pass the cast mode from code (Skill1Seq 0), so the merged SkNmode is blank, and D2R's thinks and
# 09-rules' read it (#362). D2R stock's mode is 1.09d's in every think read but for the slots below: Diablo's fire wall is
# mode 8 (S1, 0x9bb0a), and the Succubus casts of 0xa1d20 are mode 9 (S2), two skills D2R's rows lack.
SKILL_MODE_1_09D = {("succubus", 1): "S2", ("succubus", 2): "S2", ("diablo", 4): "S1"}  # (AI, slot)
# rows whose Nest no think casts: D2R's own rows drop the skill, so there is no mode to take
NO_SKILL_MODE = ("trap-firebolt", "trap-lightning", "seventombs")


def skill_modes(res: Result, d2r_files: dict[str, Table]) -> None:
    """Give every monster skill slot that has a skill and no mode D2R stock's mode (rows pair by position)."""
    ms, d2r = res.tables["monstats"], d2r_files["monstats"]
    ai = col(ms, "AI")
    for mine, theirs in zip(records(ms), records(d2r)):
        r = ms.rows[mine]
        for i in range(1, 9):
            js, jm = col(ms, f"Skill{i}"), col(ms, f"Sk{i}mode")
            if r[js] and not r[jm]:
                r[jm] = SKILL_MODE_1_09D.get((r[ai].lower(), i)) or d2r.rows[theirs][col(d2r, f"Sk{i}mode")]


def keep_essence_drops(res: Result, d2r_files: dict[str, Table]) -> None:
    """1.09d's treasure classes replace D2R's, and with them the slots that drop the four essences: put each back in
    its boss's treasure class, in the first free Item slot, with D2R's chance."""
    d2r, out = d2r_files["treasureclassex"], res.tables["treasureclassex"]
    mine = {r[0].lower(): r for r in out.rows}
    items = [j for j, c in enumerate(d2r.header) if re.fullmatch(r"Item\d+", c)]
    n_fixed = 0
    for r in d2r.rows:
        for j in items:
            if r[j] in ESSENCES and r[0].lower() in mine and "desecrated" not in r[0].lower():
                target = mine[r[0].lower()]
                if r[j] in [target[k] for k in items]:
                    continue
                free = [k for k in items if not target[k]]
                if not free:
                    raise SystemExit(f"treasureclassex '{r[0]}' has no free Item slot for {r[j]}")
                target[free[0]], target[free[0] + 1] = r[j], r[j + 1]
                n_fixed += 1
    res.stats["treasureclassex"] += f"; {n_fixed} essence slots restored"


BLANKED = {"uniqueitems": "code", "runes": "Rune1"}  # table -> the column that is empty on a name-only 1.09d row


def list_blanked(res: Result, d2r_files: dict[str, Table]) -> None:
    """1.09d lists some uniques and runewords by name only. A blank 1.09d cell overwrites D2R's, so such a row ends up
    with no base item (unique) or no runes (runeword) where D2R had one: effectively disabled. List them."""
    for name, column in BLANKED.items():
        out, d2r = res.tables[name], d2r_files[name]
        jo, jd = out.header.index(column), d2r.header.index(column)
        listed = {(p[0], p[2]) for p in res.placeholders}
        ro, rd = records(out), records(d2r)
        for n in range(min(len(ro), len(rd))):
            r = out.rows[ro[n]]
            key = r[out.header.index(ids.KEY[name])] if name in ids.KEY else r[out.key]
            if not r[jo] and d2r.rows[rd[n]][jd] and (name, key) not in listed:
                res.placeholders.append((name, n, key, "blank", f"1.09d lists the name only; {column} is blank, so it "
                                         "never drops or completes"))


def cut_placeholder_drops(res: Result) -> None:
    """A treasure class names its items directly, and 1.09d drops a named item whatever its spawnable flag says: blank
    every Item slot (and its chance) that names a placeholder weapon, armor or misc code, and list the slot."""
    dead = {p[2].lower() for p in res.placeholders if p[0] in ("weapons", "armor", "misc") and p[3] == "placeholder"}
    out = res.tables["treasureclassex"]
    items = [j for j, c in enumerate(out.header) if re.fullmatch(r"Item\d+", c)]
    recs = records(out)
    n_cut = 0
    for n, i in enumerate(recs):
        r = out.rows[i]
        for j in items:
            if r[j] and r[j].lower() in dead:
                res.placeholders.append(("treasureclassex", n, f"{r[0]}: {out.header[j]}={r[j]}", "cut",
                                         "item slot names a placeholder item; slot and chance blanked"))
                r[j], r[j + 1] = "", ""
                n_cut += 1
    res.stats["treasureclassex"] += f"; {n_cut} slots naming placeholder items blanked"


# ---------------------------------------------------------------------------------------------- the driver

def swap_act5_presets(res: Result, d2r_files: dict[str, Table]) -> None:
    """1.09d's preset list (D2Common, file offset 0x94178) has these two Act 5 superuniques in each other's place: Sharp
    Tooth Sayer at the ice cave entrance, Threash Socket in the Frigid Highlands' prison (#376)."""
    t = d2r_files["monpreset"]
    a, b = (next(r for r in t.rows if r[:2] == ["5", place]) for place in ("Threash Socket", "Sharp Tooth Sayer"))
    a[1], b[1] = b[1], a[1]
    res.tables["monpreset"] = t


def write_sets(res: Result, d2r_root: Path, out: Path) -> None:
    """Every table to both sets, the same bytes: the merged table, or D2R's excel/ table (the superset of base/) for a
    table this stage leaves alone. The two sets hold the same file names, so no file is read from one set only."""
    ex_in, base_in = ids.excel(d2r_root), ids.excel(d2r_root) / "base"
    ex_out, base_out = ids.excel(out), ids.excel(out) / "base"
    for d in (ex_out, base_out):
        if d.exists():
            shutil.rmtree(d)
        d.mkdir(parents=True)
    for p in sorted(ex_in.glob("*.txt")):
        data = res.tables[p.stem].text().encode("latin-1") if p.stem in res.tables else p.read_bytes()
        (ex_out / p.name).write_bytes(data)
        if (base_in / p.name).exists():
            (base_out / p.name).write_bytes(data)
    for p in sorted(base_in.glob("*.txt")):  # a table only base/ has (none today) stays base's own
        if not (ex_in / p.name).exists():
            shutil.copyfile(p, base_out / p.name)


def base_covered(d2r_root: Path, out: Path) -> list[str]:
    """Tables where a row D2R's base set has is missing from what both sets now hold (the merge must cover base)."""
    bad = []
    for p in sorted((ids.excel(d2r_root) / "base").glob("*.txt")):
        k = ids.KEY.get(p.stem)
        b, o = Table(p, k), Table(ids.excel(out) / p.name, k)
        if p.stem in ids.DISPLAY_KEYS or not b.rows or "Expansion" in b.names():  # numbered rows: count them
            miss = len(b.records()) - len(o.records())
            if miss > 0:
                bad.append(f"{p.stem}: {miss} base rows missing")
            continue
        have = {n.lower() for n in o.names()}
        miss = [n for n in b.names() if n.lower() not in have]
        if miss:
            bad.append(f"{p.stem}: {len(miss)} base rows missing, e.g. {miss[:3]}")
    return bad


def write_placeholders(res: Result, path: Path) -> None:
    lines = ["# table\trow\tkey\tstatus\twhy (generated by merge_109d.py; the table-diff gate reads this)"]
    for t, n, k, s, w in sorted(res.placeholders, key=lambda x: (x[0], x[1], x[2])):
        lines.append(f"{t}\t{n}\t{k}\t{s}\t{w}")
    path.write_text("\n".join(lines) + "\n", "utf-8", newline="\n")


def build(d2r_root: Path, src_root: Path, t9, merge_dir: Path = HERE) -> Result:
    res = Result()
    d2r_files = load_dir(ids.excel(d2r_root))
    merge_ids(res, src_root, d2r_root, merge_dir, d2r_files)
    ren = ids.renames({t: ids.read_list(ids.list_path(merge_dir, t)) for t in ID_TABLES})
    merge_named(res, src_root, d2r_files, ren)
    merge_cubemain(res, src_root, d2r_files["cubemain"])
    merge_gamble(res, src_root, d2r_files["gamble"])
    hardcoded(res, t9)
    d2r_only_columns(res, t9)
    keep_d2r_item_type_parents(res)
    sword_mastery_item_type(res)
    hire_class_skill_bonus(res)
    absentee_missiles(res)
    schema(res, d2r_files)
    skill_modes(res, d2r_files)
    keep_essence_drops(res, d2r_files)
    cut_placeholder_drops(res)
    list_blanked(res, d2r_files)
    swap_act5_presets(res, d2r_files)
    return res


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path, default=HERE.parent / "generated" / "data")
    ap.add_argument("--d2r", type=Path, default=None, help="D2R data root (the folder holding global/)")
    ap.add_argument("--seed-ids", action="store_true", help="add id-list lines for 1.09d rows the lists lack")
    ap.add_argument("--placeholders", type=Path, default=PLACEHOLDERS)
    a = ap.parse_args()
    if not M.installs_present():
        sys.exit(f"needs {M.I109}, {M.I113} (D2_PATCHES sets the d2-patches folder)")
    d2r_root = a.d2r or find_d2r()
    print(f"D2R data: {d2r_root}")
    t0 = time.process_time()
    with tempfile.TemporaryDirectory() as tmp:
        src_root, t9 = source_tables(Path(tmp))
        if a.seed_ids:
            added = ids.seed_lists(HERE, list(ID_TABLES), src_root, d2r_root, ID_TABLES, "_09")
            print("seeded:", {k: v for k, v in added.items() if v})
        res = build(d2r_root, src_root, t9)
    write_sets(res, d2r_root, a.out)
    bad = base_covered(d2r_root, a.out)
    write_placeholders(res, a.placeholders)
    for name in sorted(res.stats):
        print(f"{name:16} {res.stats[name]}")
    for b in bad:
        print("BASE NOT COVERED:", b)
    print(f"{len(res.tables)} tables merged, {len(res.placeholders)} placeholder/kept rows -> {a.out} "
          f"({time.process_time() - t0:.1f}s cpu)")


if __name__ == "__main__":
    main()
