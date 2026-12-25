"""The table-diff gate (#57): the merged D2R tables against the 1.13c-shaped 1.09d tables, through the rename map.

    python merge/table_gate.py [--out <merge output>] [--d2r <D2R data root>] [--install <1.09d folder>]
                               [--report <file>] [--tables a,b,...]

Passes (exit 0) only when every difference is a placeholder row (merge/placeholders-109d.tsv) or a line on
docs/differences.md; fails (exit 1) listing each open difference as `table.row.column`, with the 1.09d value and the
merged one. Refuses to run (exit 2) when the 1.09d install does not match the baseline
(the toolkit's baselines/109d.json with 09-baseline.json over it).

What it compares: every table of the 1.13c-shaped 1.09d set (the toolkit's from_109d.py through merge/merge_109d.py's source
stage) against the table the merge wrote, row by row and column by column, with d2rAI-toolkit's gate
(shared/classic_import/diff.py). A table the merge wrote only as D2R's own (the presentation tables) is compared the
same way, and what differs there is on the differences list; a table D2R lacks is a difference of the whole table.
Beyond the toolkit gate it also checks that:
  - both table sets (excel/ and excel/base/) hold the same bytes for every table they share;
  - every merged row the 1.09d set has no row for is a placeholder row listed in placeholders-109d.tsv, and every
    listed placeholder is there (a row the merge added or lost without listing it is an open difference);
  - the Act 5 areas and superuniques hold the monsters stated by name (EXPANSION_AREAS, EXPANSION_SUPERUNIQUES);
  - the cube recipes are compared on the appended 1.09d recipes (the D2R recipes ahead of them are placeholders).

`--out` is the folder `merge_109d.py --out` wrote (MERGE_109D_OUT also names it, so a merge is not repeated). Without
either, the merge runs once into a temporary folder and the committed placeholders list must equal the one it wrote.

The built tables (the patches/ pass): the build applies patches/ after the merge, so the gate runs a second pass over
what the patches change. `--built <excel folder>` names the modkit build output (the folder holding the built tables and
its `base/`, e.g. `<slot mod folder>/Resurrected09.mpq/data/global/excel`), which is reused as it stands. Without it
the patches' table ops (set, add_row, clone_row, delete_row) are run by modkit's own code on a copy of the merge
output, so the gate needs no build; the `skill` op and any op the gate does not know need `--built`. Every cell the built tables hold differently from the merge output
must match a Gate pattern on docs/differences.md, else it is an open difference (`table.row.column`). A `layout` or
`copy` op is skipped unless it writes an excel .txt (apply_table_ops) or an excel .json (check_json).

The same pass compares each data/hd/global/excel/*.json file a patch touches, value by value, with the merge output's
(else D2R's): a changed value is `file.key.key...`, a removed or added key `….-key` / `….+key`, another list length
`….+len`. `item_hd` and `missile_hd` write only HD art files (data/hd/items, data/hd/missiles), no gameplay: not compared.

The differences list's Gate column holds the patterns (`table.row.column`, fnmatch, lower case; see the toolkit's diff.py).
"""
from __future__ import annotations

import argparse
import json
import os
import posixpath
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from types import SimpleNamespace

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import installs as M  # noqa: E402
import merge_109d as MG  # noqa: E402

sys.path.insert(0, str(M.require_toolkit()))
from shared.classic_import import diff, gen_109d_map, ids, tables as TB  # noqa: E402
from shared.classic_import.extract import sha256  # noqa: E402
from shared.classic_import.ids import Table  # noqa: E402
import modkit.project as P  # noqa: E402  (the toolkit's, read-only: the patches' table ops run through its code)

ROOT = HERE.parent
DEVIATIONS = ROOT / "docs" / "differences.md"
PLACEHOLDERS = MG.PLACEHOLDERS
PATCHES = ROOT / "patches"
STATUSES = ("D2R", "1.09d", "same", "not yet", "partial")  # docs/differences.md's, in its order
LISTED = ("placeholder", "kept")  # the placeholders-list statuses that name a merged row with no 1.09d row
EXIT_FAIL, EXIT_REFUSED = 1, 2
STOCK = gen_109d_map.baseline()  # the toolkit's stock 1.09d hashes; 09-baseline.json holds the files that differ from them
BASELINE = {"archives": STOCK["archives"],
            "binaries": {**STOCK["dlls"], **json.loads((ROOT / "09-baseline.json").read_text(encoding="utf-8"))["binaries"]}}


class InstallMismatch(diff.GateError):
    """The 1.09d install is not the one BASELINE records."""


def verify_install(baseline: dict, install: Path) -> None:
    """Every file the baseline records (archives and binaries) must be in `install` with the recorded SHA-256."""
    problems = []
    if not install.is_dir():
        raise InstallMismatch(f"no 1.09d install at {install}")
    for group in ("archives", "binaries"):
        for name, want in baseline[group].items():
            p = install / name
            if not p.is_file():
                problems.append(f"{name}: missing")
            elif (got := sha256(p)) != want:
                problems.append(f"{name}: SHA-256 {got} is not the recorded {want}")
    if problems:
        raise InstallMismatch(f"{install} does not match the 1.09d baseline:\n  " + "\n  ".join(problems))


def read_placeholders(path: Path) -> list[tuple[str, int, str, str]]:
    """(table, row number, key, status) of every line of the placeholders list."""
    out = []
    for line in path.read_text("utf-8").splitlines():
        if line and not line.startswith("#"):
            t, n, k, s = line.split("\t")[:4]
            out.append((t, int(n), k, s))
    return out


def check_sets(out: Path) -> list[tuple[str, str, str]]:
    """Open differences between the two table sets: a table the sets hold with different bytes."""
    ex, base = ids.excel(out), ids.excel(out) / "base"
    return [(f"{p.stem}.*.*", "excel/", "excel/base/ differs") for p in sorted(base.glob("*.txt"))
            if not (ex / p.name).is_file() or (ex / p.name).read_bytes() != p.read_bytes()]


def record_count(t: Table) -> int:
    return len(t.records())


def check_placeholders(src_excel: Path, mod_excel: Path, listed: list[tuple[str, int, str, str]], lists: dict,
                       select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences in the rows the merge added: a merged table must hold the 1.09d rows (less the ones an id list
    leaves out) plus exactly the rows the placeholders list names (a row it lists must exist; a row it does not list
    must not). The presentation tables are D2R's own, so their rows are no placeholders."""
    want: dict[str, int] = {}
    for t, _, _, s in listed:
        if s in LISTED:
            want[t] = want.get(t, 0) + 1
    opened = []
    for p in sorted(src_excel.glob("*.txt")):
        mod = mod_excel / p.name
        if not mod.is_file() or p.stem in MG.SHIP_D2R or not select(p.stem):
            continue
        name = p.stem
        src, mt = Table(p, ids.KEY.get(name)), Table(mod, ids.KEY.get(name))
        left_out = sum(1 for _, i, _ in lists.get(name, []) if i == ids.LEFT_OUT)
        have = len(mt.records()) - len(src.records()) + left_out
        if name == "hireling":  # the merge feeds Version 100's rows to Version 0 too
            have -= sum(1 for r in src.rows if r[src.header.index("Version")] == "100")
        if name == "gamble":  # a pool: D2R-only codes leave it, 1.09d's daggers come back; not a row-per-row table
            continue
        listed_n = want.get(name, 0)
        if have != listed_n:
            opened.append((f"{name}.*.+rows", f"{listed_n} listed placeholder rows", f"{have} merged rows beyond 1.09d's"))
    return opened


# 1.09d splits some item stats over several rows; D2R keeps one (parameterised) stat. The merge's id list
# (merge/ids-itemstatcost.tsv) points the first 1.09d row of each group at D2R's stat and leaves the rest out. The gate
# states the groups itself, independently of the list: D2R's stat -> the 1.09d rows it takes in, first one merged, the
# others left out. A line of the list that differs from this is an open difference.
COLLAPSED = {
    "item_addclassskills": ["item_addamaskillpoints", "item_addpalskillpoints", "item_addnecskillpoints",
                            "item_addsorskillpoints", "item_addbarskillpoints", "item_adddruskillpoints",
                            "item_addassskillpoints"],
    "item_singleskill": ["item_singleskill1", "item_singleskill2", "item_singleskill3",
                         *[f"item_addskill_single{n}" for n in range(4, 11)]],
    "item_elemskill": ["item_fireskill"],
    "item_addskill_tab": [f"item_addskill_tab{n}" for n in range(1, 7)],
    "item_skillonattack": [f"item_skillonattack{n}" for n in (1, 2, 3)],
    "item_skillonhit": [f"item_skillonhit{n}" for n in (1, 2, 3)],
    "item_skillongethit": [f"item_skillongethit{n}" for n in (1, 2, 3)],
    "item_charged_skill": [f"item_charged_skill{n}" for n in range(10)],
}
CAST_STATS = {"item_skillonattack", "item_skillonhit", "item_skillongethit", "item_charged_skill"}


def check_collapsed(lists: dict, d2r_excel: Path, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences between the itemstatcost id list and COLLAPSED: each group's first 1.09d row must go to D2R's
    stat (its name and row number), the rest of the group must be left out, and no other 1.09d row may take a collapsed
    stat's row number."""
    path = d2r_excel / "itemstatcost.txt"
    if not (select("itemstatcost") and lists.get("itemstatcost") and path.is_file()):
        return []
    d2r = Table(path, None)
    d2r_id = {r[0].lower(): n for n, r in enumerate(d2r.rows)}
    line = {p.lower(): (i, n) for p, i, n in lists["itemstatcost"]}
    opened, taken = [], {}
    for stat, group in COLLAPSED.items():
        want = d2r_id.get(stat)
        for k, source in enumerate(group):
            got = line.get(source.lower())
            expected = (want, stat) if k == 0 else (ids.LEFT_OUT, "")
            if got != expected:
                opened.append((f"itemstatcost.{source}.id-list", f"{expected[0]} {expected[1]}".strip(),
                               "no line" if got is None else f"{got[0]} {got[1]}".strip()))
        taken[want] = group[0].lower()
    for source, (i, n) in line.items():
        if i in taken and taken[i] != source:
            opened.append((f"itemstatcost.{source}.id-list", "left out or another id", f"{i} {n}"))
    return opened


# Charms play like 1.09d (#61) only while no unique charm and no set charm can drop: every uniqueitems row on these
# base items is disabled and no setitems row names one. Stated here, not read from the merge.
CHARM_CODES = ("cm1", "cm2", "cm3")


def check_charms(mod_excel: Path, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences: a `uniqueitems` row on a charm that is not disabled, or a `setitems` row naming a charm."""
    opened = []
    path = mod_excel / "uniqueitems.txt"
    if select("uniqueitems") and path.is_file():
        t = Table(path, None)
        head = [h.lower() for h in t.header]
        for n, r in enumerate(t.rows):
            if r[head.index("code")].lower() in CHARM_CODES and r[head.index("disabled")] != "1":
                opened.append((f"uniqueitems.{r[0].lower()}.disabled", "1", r[head.index("disabled")]))
    path = mod_excel / "setitems.txt"
    if select("setitems") and path.is_file():
        t = Table(path, None)
        head = [h.lower() for h in t.header]
        for r in t.rows:
            if r[head.index("item")].lower() in CHARM_CODES:
                opened.append((f"setitems.{r[0].lower()}.item", "not a charm", r[head.index("item")]))
    return opened


# D2R's code and data name some item types by a parent only D2R has: `sppl` is the Act 2 mercenary's arm type
# (monstats act2hire, tested through the Equiv closure by the exe's 0x373890), `blde` is Blade Mastery's passiveitype,
# `seco` is tested by the slot test 0x36e360. 1.09d's Equiv cell (`mele`, blank) would drop them. The merge keeps D2R's
# parent; each parent sits under `mele` (or alone), so 1.09d's ancestors stay. Stated here, not read from the merge:
# (itemtypes Code, column, the value). Row key as the gate prints it: `itemtypes.spea.equiv1`.
ITEM_TYPE_PARENTS = (
    ("spea", "equiv1", "sppl"), ("pole", "equiv1", "sppl"),
    ("swor", "equiv1", "blde"), ("knif", "equiv1", "blde"),
    ("bowq", "equiv2", "seco"), ("xboq", "equiv2", "seco"),
)


def check_item_type_parents(mod_excel: Path, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences: an itemtypes cell of ITEM_TYPE_PARENTS that does not hold D2R's parent."""
    path = mod_excel / "itemtypes.txt"
    if not (select("itemtypes") and path.is_file()):
        return []
    t = Table(path, None)
    head = [h.lower() for h in t.header]
    rows = {r[head.index("code")]: r for r in t.rows}
    return [(f"itemtypes.{code}.{column}", want, rows[code][head.index(column)] if code in rows else "no row")
            for code, column, want in ITEM_TYPE_PARENTS
            if code not in rows or rows[code][head.index(column)] != want]


# #362: D2R's thinks and 09-rules' read monstats SkNmode as the cast mode, and a blank one casts nothing. These rows'
# Nest is cast by no think, and D2R's own rows drop the skill. Stated here, not imported from the merge.
NO_SKILL_MODE = ("trap-firebolt", "trap-lightning", "seventombs")
# 1.09d's mode where it is not D2R's: Diablo's fire wall is cast in mode 8 (0x9bb0a), the Succubus curses in 9 (0xa1d20).
SKILL_MODE_1_09D = {("diablo", 4): "S1", ("succubus", 1): "S2", ("succubus", 2): "S2"}  # (AI, slot)


def filled_skill_modes(mod_excel: Path, d2r_excel: Path) -> dict[str, str]:
    """`monstats.<row number, as the gate names it>.skNmode` -> the mode the merge must write where 1.09d's cell is
    blank: 1.09d's, else D2R's."""
    mod, d2r = Table(mod_excel / "monstats.txt", None), Table(d2r_excel / "monstats.txt", None)
    mh, dh = ([h.lower() for h in t.header] for t in (mod, d2r))
    slots = [n for n in range(1, 9) if f"sk{n}mode" in mh]
    return {f"monstats.{i}.sk{n}mode":
            SKILL_MODE_1_09D.get((m[mh.index("ai")].lower(), n)) or d[dh.index(f"sk{n}mode")]
            for i, (m, d) in enumerate(zip(mod.rows, d2r.rows)) for n in slots if m[mh.index(f"skill{n}")]}  # rows pair by position


def check_skill_modes(mod_excel: Path, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences: an enabled monster with a SkillN and a blank SkNmode. No line of differences.md covers one."""
    path = mod_excel / "monstats.txt"
    if not (select("monstats") and path.is_file()):
        return []
    t = Table(path, None)
    head = [h.lower() for h in t.header]
    slots = [(n, head.index(f"skill{n}"), head.index(f"sk{n}mode")) for n in range(1, 9) if f"skill{n}" in head]
    on = head.index("enabled")
    return [(f"monstats.{r[0].lower()}.sk{n}mode", "a cast mode", "")
            for r in t.rows if r[on] == "1" and r[0].lower() not in NO_SKILL_MODE
            for n, js, jm in slots if r[js] and not r[jm]]


# #376: the monsters of 1.09d's Act 5 areas (mon and nmon, umon, cmon) and superuniques, stated by name: the source tables
# number them from the expansion base, so comparing with the merge's own reading of the numbers proves nothing. The names
# were checked against 1.09d's record names (number + 436) and D2R's own lists, which differ only in Siege 1 (more types).
EXPANSION_AREAS = {
    "Act 5 - Town": ("", "", ""),
    "Act 5 - Siege 1": ("minion1 deathmauler1", "minion1 imp1", "bunny"),
    "Act 5 - Barricade 1": ("imp1 siegebeast2", "imp2", "bunny"),
    "Act 5 - Barricade 2": ("overseer2 minion2", "overseer2", "bunny"),
    "Act 5 - Ice Cave 1": ("frozenhorror1 succubus3 bloodlord1", "snowyeti1 bloodlord1", ""),
    "Act 5 - Ice Cave 1A": ("snowyeti2 succubus5 reanimatedhorde1", "frozenhorror2 deathmauler3 bloodlord1", ""),
    "Act 5 - Ice Cave 2": ("deathmauler3 reanimatedhorde2 frozenhorror2", "snowyeti2 deathmauler3", ""),
    "Act 5 - Ice Cave 2A": ("snowyeti1 succubus2", "succubus3 frozenhorror3", ""),
    "Act 5 - Barricade Snow": ("siegebeast2 imp4", "imp4", "bunny"),
    "Act 5 - Ice Cave 3": ("frozenhorror3 deathmauler3 bloodlord1", "frozenhorror3 succubus1", ""),
    "Act 5 - Ice Cave 3A": ("snowyeti4 succubus3 reanimatedhorde3", "succubus5 deathmauler5 snowyeti4", ""),
    "Act 5 - Mountain Top": ("ancientbarb1 ancientbarb2 ancientbarb3", "ancientbarb1 ancientbarb2 ancientbarb3", ""),
    "Act 5 - Temple Entrance": ("", "", ""),
    "Act 5 - Temple 1": ("reanimatedhorde3 bloodlord2", "reanimatedhorde2 bloodlord2", ""),
    "Act 5 - Temple 2": ("reanimatedhorde4 deathmauler2 putriddefiler1", "reanimatedhorde3 deathmauler2 baaltaunt", ""),
    "Act 5 - Temple Boss": ("minion6 succubus4 putriddefiler2", "minion6 succubus4 putriddefiler1", ""),
    "Act 5 - Hell 1": ("bloodlord3 imp2", "overseer2 bloodlord4", ""),
    "Act 5 - Hell 2": ("bloodlord2 overseer3", "overseer3 bloodlord4", ""),
    "Act 5 - Hell 3": ("imp4 overseer4", "overseer4 bloodlord5", ""),
    "Act 5 - Baal Temple 1": ("reanimatedhorde5 succubuswitch2 putriddefiler3", "bloodlord3 succubuswitch2 putriddefiler2", ""),
    "Act 5 - Baal Temple 2": ("suicideminion6 minion7", "bloodlord4 minion7", ""),
    "Act 5 - Baal Temple 3": ("bloodlord5 imp5 putriddefiler4", "bloodlord5 succubuswitch3 putriddefiler3", ""),
    "Act 5 - Throne Room": ("bloodlord5 succubuswitch3", "bloodlord5 succubuswitch3", ""),
    "Act 5 - World Stone": ("", "", ""),
}
EXPANSION_SUPERUNIQUES = {
    "Siege Boss": "overseer1",
    "Ancient Barbarian 1": "ancientbarb1",
    "Ancient Barbarian 2": "ancientbarb2",
    "Ancient Barbarian 3": "ancientbarb3",
    "Axe Dweller": "bloodlord3",
    "Bonesaw Breaker": "reanimatedhorde2",
    "Dac Farren": "imp3",
    "Megaflow Rectifier": "minion1",
    "Eyeback Unleashed": "deathmauler1",
    "Threash Socket": "siegebeast3",
    "Pindleskin": "reanimatedhorde5",
    "Snapchip Shatter": "frozenhorror1",
    "Anodized Elite": "succubus4",
    "Vinvear Molech": "succubuswitch2",
    "Sharp Tooth Sayer": "overseer3",
    "Magma Torquer": "imp5",
    "Blaze Ripper": "deathmauler5",
    "Frozenstein": "snowyeti4",
    "Nihlathak Boss": "nihlathakboss",
    "Baal Subject 1": "fallenshaman5",
    "Baal Subject 2": "unraveler5",
    "Baal Subject 3": "baalhighpriest",
    "Baal Subject 4": "venomlord",
    "Baal Subject 5": "baalminion1",
}


def check_expansion_monsters(mod_excel: Path, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences between the stated Act 5 monsters and every monster cell of those rows."""
    opened = []
    for name, stated in (("levels", EXPANSION_AREAS), ("superuniques", EXPANSION_SUPERUNIQUES)):
        path = mod_excel / f"{name}.txt"
        if not (path.is_file() and select(name)):
            continue
        t = Table(path, None)
        for row in t.rows:
            if row[0] not in stated:
                continue
            mon, umon, cmon = ("", "", "") if name == "superuniques" else stated[row[0]]
            lists = {"mon": mon.split(), "nmon": mon.split(), "umon": umon.split(), "cmon": cmon.split()}
            for h, cell in zip(t.header, row):
                if name == "superuniques":
                    want = stated[row[0]] if h == "Class" else cell
                else:
                    m = re.fullmatch(r"([nuc]?mon)(\d+)", h)
                    want = (dict(enumerate(lists[m[1]], 1)).get(int(m[2]), "") if m else cell)
                if cell != want:
                    opened.append((f"{name}.{row[0]}.{h}", want, cell))
    return opened


# #42: 1.09d gives the Act 2 Desert Mercenary (monster class 338) Paladin skills and the Act 3 Eastern Sorceror (359) Sorceress
# skills from items (D2Game 0xb4a60). D2R reads `hireling.equivalentcharclass` for it and takes a blank as no class.
# Stated here, not imported from the merge: monster class -> the class code on every hireling row of that class.
HIRE_BONUS_CLASS = {"338": "pal", "359": "sor"}

# #49: D2R ends a missile while its owner is in town (`SrcTown`, `CltSrcTown`); 1.09d has neither column and lets it run.
# Stated here, not imported from the merge: the missiles (column 1) whose cell the merge blanks.
ABSENTEE_SRC_TOWN = {"blaze", "firewall", "blessedhammer", "firesmall", "firemedium", "immolationfire", "meteorfire",
                     "volcano", "blessedhammerex"}
ABSENTEE_CELLS = {"srctown": ABSENTEE_SRC_TOWN, "cltsrctown": ABSENTEE_SRC_TOWN | {
    "erruption center", "erruption crack 1", "erruption smoke 1", "volcano overlay fire"}}

# What the merge writes in a column 1.09d has no cell for (ids.source_columns maps nothing onto it). The merge keeps
# D2R's cell on a row D2R has, a blank on a row only 1.09d has, and writes the deliberate values below. They are stated
# here, not imported from merge_109d.py, so the gate checks the merge rather than repeating it.
#
# The cells that turn a placeholder row off (the column and the value that does), by table.
DISABLED = {
    "weapons": {"spawnable": "0"}, "armor": {"spawnable": "0"}, "misc": {"spawnable": "0"},
    "uniqueitems": {"spawnable": "0", "disabled": "1"}, "setitems": {"spawnable": "0", "disabled": "1"},
    "magicprefix": {"spawnable": "0"}, "magicsuffix": {"spawnable": "0"}, "automagic": {"spawnable": "0"},
    "monstats": {"enabled": "0"}, "cubemain": {"enabled": "0"}, "runes": {"complete": "0"},
}
KEPT_ENABLED = {"cubemain": {"enabled": "1"}}  # the kept Token recipe is on
SYNERGY = ("dmgsympercalc", "edmgsympercalc", "elensympercalc")  # 1.09d has no synergies: blank
SKILL_TERM = re.compile(r"skill\(\s*'([^']+)'\s*\.blvl\s*\)", re.I)  # another skill's base level in a formula
OWN_PASSIVES = ("dodge", "avoid", "evade", "criticalstrike", "penetrate")  # shared with the Valkyrie: 1.09d has them
GAMBLE_ODDS = {"gamblerare": "7989", "gambleset": "10", "gambleunique": "1",  # 1.09d's, every difficulty
               "gambleuber": "50", "gambleultra": "25"}
GAMEPLAY_COLS = {"uniqueitems": r"(prop|par|min|max)\d+|(first|last)ladderseason",
                 "setitems": r"(first|last)ladderseason", "runes": r"(first|last)ladderseason"}  # blank on 1.09d rows
ITEM_EVENTS = ("itemevent1", "itemeventfunc1", "itemevent2", "itemeventfunc2")  # 1.09d has none: D2R-only stats lose them
DRAIN = ("drain", "drain(n)", "drain(h)")  # 100 where 1.09d's CanStealFrom is true, else 0 (monsters 1.09d has)
CANSTEAL = ("1", "true")
EXP_RATIO = ((90, "205"), (85, "256"), (80, "341"), (75, "512"), (-1, "1024"))  # above the level: 1.09d's penalty in 1024ths
EXTRA_PACKS = {"monumin(n)": 1, "monumax(n)": 1, "monumin(h)": 2, "monumax(h)": 2}  # 1.09d adds these where a level has packs
SKILL_ROWS = 319  # the skills 1.09d has: rows 0-318 (later rows are unreachable D2R placeholders)
ES_MANA_UNIT = 4  # Energy Shield's Param5: 1.09d counts mana per damage in fourths, D2R in sixteenths
# The skill cells the gate states itself, in columns 1.09d has none for (see docs/differences.md):
#  - the Energy Shield's absorbed percent and mana cost;
#  - the Valkyrie: 1.09d's summon handler gives her Param2 / Param4 percent damage / to-hit per level above 1, no
#    strength, dexterity, flat attack rating or resists (D2R's own formulas read Param2 and Param4 as strength and
#    dexterity, add ToHitCalc and give resists).
SKILL_CELLS = {
    ("energy shield", "calc1"): "min(par3+((110*lvl)/(lvl+6)*(par4-par3)/100),par4)",
    ("energy shield", "calc2"): "par5",
    # #226: counts and the Sacrifice client missile (1.09d id 0x12) that 1.09d hard-codes
    ("charged bolt", "calc1"): "ln12",
    ("boltsentry", "calc1"): "skill('Charged Bolt Sentry'.par3) + (lvl - 1) * skill('Charged Bolt Sentry'.par4)",
    ("diabwall", "calc1"): "lvl",
    ("sacrifice", "cltmissilea"): "blood1", ("sacrifice", "cltcalc1"): "3",
    # Cold Mastery's percent (#172): Ordinal 11034 over Param1 and Param2, applied by 09-rules' coldmastery part
    ("cold mastery", "calc1"): "min(par1+((110*lvl)/(lvl+6)*(par2-par1)/100),par2)",
    ("cold mastery", "passivecalc1"): "min(par1+((110*lvl)/(lvl+6)*(par2-par1)/100),par2)",
    ("valkyrie", "aurastat1"): "damagepercent", ("valkyrie", "aurastatcalc1"): "par2 * (lvl - 1)",
    ("valkyrie", "aurastat2"): "item_tohit_percent", ("valkyrie", "aurastatcalc2"): "par4 * (lvl - 1)",
    **{("valkyrie", f"{k}{n}"): "" for n in (3, 4, 5, 6) for k in ("aurastat", "aurastatcalc")},
    ("valkyrie", "passivestat2"): "", ("valkyrie", "passivecalc2"): "",
    ("valkyrie", "passivestat1"): "skill_armor_percent",  # #151: Param3 * (level-1) to stat 171, as 1.09d
    # #44: the trap sentries carry nothing copied from the owner (1.09d has no such step): passivestat/passivecalc 1-3 on
    # four sentries, 1-7 on Death Sentry; #192: all 14 pairs on Blade Sentinel (same copy, skill function 44)
    **{(n, f"{k}{i}"): "" for n in ("charged bolt sentry", "wake of fire sentry", "lightning sentry", "inferno sentry")
       for i in (1, 2, 3) for k in ("passivestat", "passivecalc")},
    **{("death sentry", f"{k}{i}"): "" for i in range(1, 8) for k in ("passivestat", "passivecalc")},
    **{("blade sentinel", f"{k}{i}"): "" for i in range(1, 15) for k in ("passivestat", "passivecalc")},
    # #32: Param12 0 (D2R's remove-only branch) so a form-to-form cast removes the form and a second cast morphs, as 1.09d
    ("wearwolf", "param12"): "0", ("wearbear", "param12"): "0",
    # #42: Sword Mastery (row 127) is 1.09d's `swor` only (D2Common 0x6fddd968: state 74, skill 127, type swor), not D2R's `blde`
    ("blade mastery", "passiveitype"): "swor",
    # #33: Conviction's resist amounts without D2R's 150 cap, and Lower Resist's magic resist (1.09d lowers stat 0x25 too)
    **{("conviction", f"aurastatcalc{n}"): "-ln34" for n in (2, 3, 4)},
    ("lower resist", "aurastat5"): "magicresist", ("lower resist", "aurastatcalc5"): "-dm56",
}
# The skill tab's Energy Shield absorbed percent reads the skill's calc1 (D2R's min(edmn,95) reads EMin, 0 here)
DESC_CELLS = {("charged bolt", "desccalca3"): "ln12",  # #226: no cap of 24
              ("energy shield", "desccalca2"): "clc1", ("cold mastery", "desccalca1"): "clc1"}  # and Cold Mastery's percent (D2R's ln12 is the flat value)
# D2R rows that keep every cell as D2R has them: 1.09d's split item-event stats collapsed onto them
D2R_KEPT = [
    ("itemstatcost", "Stat", {"item_skillonattack", "item_skillonhit", "item_skillongethit", "item_charged_skill"}),
]
D2R_KEPT_SKIP = {"damagerelated"}  # the merge sets it from 1.09d (0), not D2R
ITEM_TABLES = ("weapons", "armor", "misc")  # a 1.09d-only row here is a droppable item: it needs a name string key
# #124: the appended armor `nec` (Hellspawn Skull, D2R's `neg`) holds these in D2R's own columns
APPENDED_CELLS = {("armor", "nec"): {"reqdex": "0", "showlevel": "0", "transmogrify": "0", "tmogtype": "xxx",
                                     "dropsfxframe": "12", "permstoreitem": "0"}}
ID_PAIRED = ("cubemain",)  # appended, not merged by key: D2R's recipes first, 1.09d's after them


def negated(cell: str) -> str:
    return str(-int(cell or 0))


def norm(name: str) -> str:
    return re.sub(r"[^a-z0-9]", "", name.lower())


def strip_synergy(cell: str, own: str) -> str:
    """A skill's or missile's cell as 1.09d reads it: a term that reads another skill's base level is 0."""
    return SKILL_TERM.sub(lambda m: m.group(0) if norm(m.group(1)) in (norm(own), *OWN_PASSIVES) else "0", cell)


def paired(name: str, mt: Table, dt: Table) -> list[tuple[list[str], "list[str] | None", int | None]]:
    """(merged row, D2R's row for it or None, the merged record number) for every merged row, the way the merge pairs
    them: by position for the id-listed tables and the cube recipes, else by row key."""
    recs = {i: n for n, i in enumerate(mt.records())}
    if name in MG.ID_TABLES or name in MG.FOLLOWS or name in ID_PAIRED:
        theirs = [dt.rows[i] for i in dt.records()]
        return [(mt.rows[i], theirs[n] if n < len(theirs) else None, n) for i, n in recs.items()]
    rows = MG.ROWS.get(name, "name")
    have = {k.lower(): r for k, r in zip(TB.row_keys(dt, rows), dt.rows)}
    return [(r, have.get(k.lower()), recs.get(i)) for i, (k, r) in enumerate(zip(TB.row_keys(mt, rows), mt.rows))]


def label(mt: Table, row: list[str]) -> str:
    return row[mt.key].lower()


def check_flags(mod_excel: Path, listed: list[tuple[str, int, str, str]],
                select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences in the flag that disables each placeholder row (and the one that keeps the Token recipe on):
    the merged row at the listed number must be the listed one, and hold the stated value."""
    opened, tables = [], {}
    for name, n, key, status in listed:
        flags = DISABLED.get(name, {}) if status == "placeholder" else KEPT_ENABLED.get(name, {}) if status == "kept" else {}
        if not flags or not select(name) or not (mod_excel / f"{name}.txt").is_file():
            continue
        if name not in tables:  # once per table, not per listed row
            t = Table(mod_excel / f"{name}.txt", ids.KEY.get(name))
            tables[name] = t, t.records(), [h.lower() for h in t.header]
        mt, recs, low = tables[name]
        if n >= len(recs) or mt.rows[recs[n]][mt.key].lower() != key.lower():
            opened.append((f"{name}.{key.lower()}.*", f"listed {status} row {n}", "not at that number"))
            continue
        row = mt.rows[recs[n]]
        for col, want in flags.items():
            if col.lower() not in low:
                opened.append((f"{name}.{key.lower()}.{col}", want, "no such column"))
            elif row[low.index(col.lower())] != want:
                opened.append((f"{name}.{key.lower()}.{col}", want, row[low.index(col.lower())]))
    return opened


# #376: 1.09d keeps the list `monpreset` holds in its code (D2Common, file offset 0x94178). It is D2R's, but for two Act 5
# places, stated here by their index in the act (a map's monster object names it).
ACT5_PRESETS = {38: "Sharp Tooth Sayer", 43: "Threash Socket"}


def check_untouched(mod: Path, d2r: Path, name: str) -> list[tuple[str, str, str]]:
    """Open differences in a table the merge writes as D2R's own (the presentation tables and every table 1.09d has
    nothing for): every cell must be D2R's, but for the stated ACT5_PRESETS."""
    mt, dt = Table(mod, ids.KEY.get(name)), Table(d2r, ids.KEY.get(name))
    if [h.lower() for h in mt.header] != [h.lower() for h in dt.header]:
        return [(f"{name}.*.[*]", "D2R's columns", "other columns")]
    if len(mt.rows) != len(dt.rows):
        return [(f"{name}.*.+rows", f"{len(dt.rows)} D2R rows", f"{len(mt.rows)} merged rows")]
    if name == "monpreset":
        act5 = [r for r in dt.rows if r[0] == "5"]
        for i, place in ACT5_PRESETS.items():
            act5[i][1] = place
    return [(f"{name}.{label(mt, a)}.{h}", b[j], a[j]) for a, b in zip(mt.rows, dt.rows)
            for j, h in enumerate(mt.header) if a[j] != b[j]]


def check_unmapped(name: str, st: Table, mt: Table, dt: Table, listed: dict[int, str],
                   steal: "list[str] | None", skills: "Table | None" = None) -> list[tuple[str, str, str]]:
    """Open differences in the columns of a merged table that 1.09d has no column for, the 1.09d header being `st`'s.
    Skipped: `*` columns (comments the game skips)."""
    cmap = ids.source_columns(name, st.header, mt.header)
    unmapped = [j for j, k in enumerate(cmap) if k is None and mt.header[j] and not mt.header[j].startswith("*")]
    dlow = {h.lower(): i for i, h in reversed(list(enumerate(dt.header)))}
    mlow = {h.lower(): i for i, h in reversed(list(enumerate(mt.header)))}
    opened = []
    delay: list[int] = []  # skills: 1.09d's Delay by record number (one shared timer: D2R's globaldelay)
    if name == "skills" and "delay" in (sh := [h.lower() for h in st.header]):
        delay = [int(st.rows[i][sh.index("delay")] or 0) for i in st.records()]
    chill: list[str] = []  # monstats: 1.09d's ColdEffect, negated by its code, by record number (#354)
    if name == "monstats" and "coldeffect" in (sh := [h.lower() for h in st.header]):
        chill = [negated(st.rows[i][sh.index("coldeffect")]) for i in st.records()]
    users: dict[str, set[str]] = {}  # skilldesc: the skills that use each description
    if name == "skilldesc" and skills is not None:
        sk = [h.lower() for h in skills.header].index("skilldesc")
        for r in skills.rows:
            users.setdefault(r[sk].lower(), set()).add(norm(r[0]))
    for row, theirs, n in paired(name, mt, dt):
        placeholder = theirs is not None and listed.get(n) == "placeholder"
        for j in unmapped:
            h = mt.header[j].lower()
            want = theirs[dlow[h]] if theirs is not None and h in dlow and dlow[h] < len(theirs) else ""
            if name in ("skills", "missiles"):
                if h in SYNERGY:
                    want = ""
                elif "blvl" in want:
                    want = strip_synergy(want, row[0] if name == "skills" else row[mlow.get("skill", 0)])
            elif name == "skilldesc" and h.startswith("dsc3"):
                want = ""  # 1.09d's skill tab has no "Receives Bonuses From" block
            elif name == "skilldesc" and "blvl" in want and skills is not None:
                d = row[mlow["skilldesc"]].lower()  # 1.09d has no synergies: another skill's level reads 0
                own = users.get(d, set()) | {norm(d)}
                want = SKILL_TERM.sub(lambda m: m.group(0) if norm(m.group(1)) in (*own, *OWN_PASSIVES) else "0", want)
            elif name == "experience" and h == "expratio" and row[mlow["level"]].isdigit():
                want = next(v for over, v in EXP_RATIO if int(row[mlow["level"]]) > over)
            elif name == "monstats" and h in DRAIN and steal is not None and n is not None and n < len(steal):
                want = "100" if steal[n].strip().lower() in CANSTEAL else "0"
            elif name == "monstats" and h in ("coldeffect(n)", "coldeffect(h)") and n is not None and n < len(chill):
                want = chill[n]  # 1.09d has one value for every difficulty
            elif name == "monstats" and h.startswith("el2") and n is not None and n < len(chill):
                want = ""  # 1.09d monsters have one elemental attack slot
            elif name == "lvlmaze" and h in ("rooms(n)", "rooms(h)") and n not in listed:
                want = row[mlow["rooms"]]  # 1.09d has one room count
            elif name in ("weapons", "armor") and h == "hratlimagiclvl" and n is not None:
                want = "0"  # 1.09d's loader misspells the column, so every row reads 0
            elif name == "hireling" and h == "resurrectcostdivisor":
                want = "1"  # 1.09d has no divisor
            elif name == "difficultylevels" and h in GAMBLE_ODDS:
                want = GAMBLE_ODDS[h]
            elif name == "itemstatcost" and h in ITEM_EVENTS and placeholder:
                want = ""
            elif name in GAMEPLAY_COLS and listed.get(n) not in ("placeholder", "kept") and re.fullmatch(GAMEPLAY_COLS[name], h):
                want = ""  # #329: a row 1.09d has plays and drops as in 1.09d: no D2R-only property slot or ladder season
            elif name in ITEM_TABLES and h == "namestr" and theirs is None:
                want = row[mlow["code"]]  # D2R's name string key is the item's code, on every D2R row
            elif name in ITEM_TABLES and theirs is None:
                want = APPENDED_CELLS.get((name, row[mlow["code"]]), {}).get(h, want)
            if name == "missiles" and row[0].lower() in ABSENTEE_CELLS.get(h, ()):
                want = ""
            if name == "skills" and h == "globaldelay" and n is not None and n < min(SKILL_ROWS, len(delay)):
                want = str(delay[n])
            if name == "skills" and (label(mt, row), h) in SKILL_CELLS:
                want = SKILL_CELLS[(label(mt, row), h)]
            if name == "skilldesc" and (label(mt, row), h) in DESC_CELLS:
                want = DESC_CELLS[(label(mt, row), h)]
            if name == "hireling" and h == "equivalentcharclass" and row[mlow["class"]] in HIRE_BONUS_CLASS:
                want = HIRE_BONUS_CLASS[row[mlow["class"]]]
            if placeholder and h in DISABLED.get(name, {}):
                want = DISABLED[name][h]
            if want != row[j]:
                opened.append((f"{name}.{label(mt, row)}.{mt.header[j]}", want, row[j]))
    return opened


def check_d2r_kept(src_excel: Path, mod_excel: Path, d2r_excel: Path, listed: list[tuple[str, int, str, str]],
                   steal: "list[str] | None" = None, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences in what the toolkit's gate cannot see, because 1.09d has no cell to compare:
      - every column of a merged table that 1.09d has no column for holds D2R's cell on a row D2R has, the value
        stated above where the merge writes one on purpose, and a blank on a row only 1.09d has (but `namestr` on an item row only 1.09d has is the row's code, and APPENDED_CELLS);
      - a table the merge leaves as D2R's holds D2R's cells (properties' `set`/`val` among them);
      - the D2R rows 1.09d's split item events collapsed onto hold D2R's cells;
      - every placeholder row's disable flag holds the stated value."""
    opened = check_flags(mod_excel, listed, select)
    by_table: dict[str, dict[int, str]] = {}
    for name, n, _, status in listed:
        by_table.setdefault(name, {})[n] = status
    skills = Table(mod_excel / "skills.txt", None) if (mod_excel / "skills.txt").is_file() else None
    for p in sorted(mod_excel.glob("*.txt")):
        name, d2r = p.stem, d2r_excel / p.name
        if not (d2r.is_file() and select(name)):
            continue
        if name in MG.SHIP_D2R or not (src_excel / p.name).is_file():
            opened += check_untouched(p, d2r, name)
            continue
        mt, dt = Table(p, ids.KEY.get(name)), Table(d2r, ids.KEY.get(name))
        opened += check_unmapped(name, Table(src_excel / p.name, ids.KEY.get(name)), mt, dt,
                                 by_table.get(name, {}), steal, skills)
    for name, key, rows in D2R_KEPT:
        mod, d2r = mod_excel / f"{name}.txt", d2r_excel / f"{name}.txt"
        if not (mod.is_file() and d2r.is_file() and select(name)):
            continue
        mt, dt = Table(mod, None), Table(d2r, None)
        mk, dk = [h.lower() for h in mt.header], [h.lower() for h in dt.header]
        theirs = {r[dk.index(key.lower())].lower(): r for r in dt.rows}
        for r in mt.rows:
            lab = r[mk.index(key.lower())]
            if lab.lower() not in theirs or lab.lower() not in rows:
                continue
            for j, h in enumerate(mt.header):
                if h.lower() not in dk or h.lower() == key.lower() or h.lower() in D2R_KEPT_SKIP:
                    continue
                want = theirs[lab.lower()][dk.index(h.lower())]
                if want != r[j]:
                    opened.append((f"{name}.{lab.lower()}.{h}", want, r[j]))
    return opened


# The values the gate expects where the merge recodes a 1.09d cell for D2R's loader. Written here, not imported from
# merge_109d.py, so the gate checks the merge independently: a cell holding any other value is an open difference.
# 1.09d names a monster's elemental mode and type by number; D2R by code (monmode.txt, elemtypes.txt).
EL_MODE = {"0": "", "4": "A1", "5": "A2", "14": "xx"}
EL_TYPE = {"0": "", "1": "fire", "2": "ltng", "4": "cold", "5": "pois", "7": "mana", "8": "stam", "9": "stun", "10": "rand"}
ITEMRATIO_MIN = ("uniquemin", "raremin", "setmin", "magicmin")  # 1.09d ignores them: 0 on every row
# skills.State1-3 are 1.09d's form codes (1 wolf, 2 bear, 0 none), not states rows (#188), so freeze (row 1) and poison
# (row 2) are wrong. The source set is already converted, so the gate states every skill that has a state: the seven
# form-only Druid skills (restrict 2) need the form, and the eighteen listed for forms 0-2 hold wolf and bear in State2/3.
FORM_STATES = {
    "feral rage": ("wolf", "", ""), "rabies": ("wolf", "", ""), "fury": ("wolf", "", ""),
    "maul": ("bear", "", ""), "shock wave": ("bear", "", ""),
    "fire claws": ("wolf", "bear", ""), "hunger": ("wolf", "bear", ""),
    **{n: ("", "wolf", "bear") for n in (
        "attack", "unsummon", "scroll of identify", "book of identify", "scroll of townportal", "book of townportal",
        "raven", "plague poppy", "wearwolf", "oak sage", "summon spirit wolf", "wearbear", "cycle of life",
        "heart of wolverine", "summon fenris", "vines", "spirit of barbs", "summon grizzly")},
}
PROP_COLUMN = re.compile(r"a?prop\d+[ab]?", re.I)
WHOLE_TABLE_OK = {"sounds", "overlay", "soundenviron"}  # whole-table `table.*.*` patterns allowed (art and sound ids)


def expected_values(props: dict[str, str]):
    """The `fix` hook for diff.compare: sets each recoded column of the expected row to the value stated here.
    `props` is D2R's property codes by lower case (the spelling D2R's loader wants)."""
    def code(v: str, table: dict[str, str]) -> str:
        return table.get(v, f"<no code for {v}>") if v.isdigit() else v

    recodes = {
        "monstats": {**{f"el{k}mode": (lambda v: code(v, EL_MODE)) for k in "123"},
                     "coldeffect": negated,  # 1.09d negates it in code; D2R wants the negative cell (#354)
                     **{f"el{k}type": (lambda v: code(v, EL_TYPE)) for k in "123"}},
        "skills": {"range": lambda v: "rng" if v == "range" else v, "passive": lambda v: "1" if v == "2" else v},
        "missiles": {"etype": lambda v: "" if v.strip() in ("", "0") else v},
        "monstats2": {"a2mv": lambda v: v if v in ("", "0", "1") else ""},
        "itemstatcost": {"encode": lambda v: "" if v == "5" else v},
        "itemratio": {c: (lambda v: "0") for c in ITEMRATIO_MIN},
    }

    def prop(v: str) -> str:  # `*code` is a property 1.09d switched off; a code in another letter case is D2R's spelling
        return "" if v.startswith("*") else props.get(v.lower(), v)

    def fix(name, mod_header, want, src_header, pr):
        src = {h.lower(): i for i, h in reversed(list(enumerate(src_header)))}  # the first copy of a repeated name
        for j, h in enumerate(mod_header):
            fn = recodes.get(name, {}).get(h.lower())
            if fn is None and name in ("uniqueitems", "setitems") and PROP_COLUMN.fullmatch(h):
                fn = prop
            if fn is not None and h.lower() in src:
                want[j] = fn(pr[src[h.lower()]])
            if name == "levels" and h.lower() in EXTRA_PACKS and int(pr[src["monumax"]] or 0) > 0:
                want[j] = str(int(pr[src[h.lower()[:7]]] or 0) + EXTRA_PACKS[h.lower()])
            if name == "skills" and h.lower() == "param5" and pr[0] == "Energy Shield" and h.lower() in src:
                want[j] = str(int(pr[src[h.lower()]]) * ES_MANA_UNIT)
            if name == "skills" and h.lower() in ("state1", "state2", "state3"):  # form codes, not states rows (#188)
                want[j] = FORM_STATES.get(pr[0].lower(), ("", "", ""))[int(h[-1]) - 1]
            if name == "skills" and h.lower() == "leftskill" and "charclass" in src:  # 1.09d's flag means NOT (#360)
                if pr[src["charclass"]]:
                    want[j] = "0" if pr[src[h.lower()]] not in ("", "0") else "1"
                else:
                    want[j] = "1" if pr[0] in ("Attack", "Throw", "Left Hand Throw") else "0"
            if name == "skills" and h.lower() == "localdelay":  # 1.09d has one shared timer, no per-skill delay (#39)
                want[j] = "0"
    return fix


def gate(src_excel: Path, mod_excel: Path, d2r_excel: Path, deviation_list: Path, *, merge_dir: Path = HERE,
         placeholders: Path = PLACEHOLDERS, lists: dict | None = None, id_map: dict | None = None,
         steal: list[str] | None = None, select=lambda table: True) -> diff.Report:
    """The gate over src_excel and mod_excel; see the module docstring. Raises diff.GateError on a bad differences list."""
    listed = read_placeholders(placeholders)
    lists = {t: ids.read_list(ids.list_path(merge_dir, t)) for t in MG.ID_TABLES} if lists is None else lists
    tables_json = {t: {"rows": r} for t, r in MG.ROWS.items()}
    props = {}
    if (d2r_excel / "properties.txt").is_file():
        pt = Table(d2r_excel / "properties.txt", None)
        props = {r[pt.header.index("code")].lower(): r[pt.header.index("code")] for r in pt.rows}
    args = dict(id_map=id_map, by_row=tuple(MG.FOLLOWS), list_paired=tuple(MG.ID_TABLES), fix=expected_values(props))
    common = dict(deviation_list=deviation_list, statuses=STATUSES, lists=lists, tables_json=tables_json,
                  compare_args=lambda table: args, source="1.09d", extract_hint="run merge_109d.py's source stage")
    cubes = (src_excel / "cubemain.txt").is_file() and (mod_excel / "cubemain.txt").is_file()
    with tempfile.TemporaryDirectory() as tmp:
        rep = diff.gate(src_excel, mod_excel, d2r_excel, select=lambda t: not (cubes and t == "cubemain") and select(t),
                        **common)
        if cubes and select("cubemain"):
            # cube recipes: the D2R ones come first (all placeholders but the Token's), 1.09d's are appended
            view = Path(tmp) / "global" / "excel"
            view.mkdir(parents=True)
            cube_src, cube_mod = Table(src_excel / "cubemain.txt", None), Table(mod_excel / "cubemain.txt", None)
            tail = max(len(cube_mod.rows) - len(cube_src.rows), 0)
            (view / "cubemain.txt").write_bytes(
                Table.of(cube_mod.header, cube_mod.rows[tail:], cube_mod.newline).text().encode("latin-1"))
            rep.results += diff.gate(src_excel, view, d2r_excel, select=lambda t: t == "cubemain", **common).results
    patterns, _ = diff.deviations(deviation_list, STATUSES)
    # like the toolkit's refusal of `table.*`: a merged gameplay table may not be covered cell by cell with `table.*.*`
    for r in rep.results:
        if r.source == "merged" and f"{r.table.lower()}.*.*" in patterns and r.table not in WHOLE_TABLE_OK:
            raise diff.GateError(f"{deviation_list.name} covers every cell of {r.table} with `{r.table.lower()}.*.*`: "
                                 "name the cells that differ (`[*]` matches the literal * of a missing row or column)")
    extra_res = diff.Result("(row counts and table sets)", check_placeholders(src_excel, mod_excel, listed, lists, select)
                            + check_d2r_kept(src_excel, mod_excel, d2r_excel, listed, steal, select)
                            + check_collapsed(lists, d2r_excel, select)
                            + check_charms(mod_excel, select)
                            + check_item_type_parents(mod_excel, select)
                            + check_expansion_monsters(mod_excel, select),
                            source="merged")
    rep.results.append(diff.triage(extra_res, patterns))
    if select("monstats") and (mod_excel / "monstats.txt").is_file() and (d2r_excel / "monstats.txt").is_file():
        modes = filled_skill_modes(mod_excel, d2r_excel)
        for r in rep.results:
            kept = [(k, want, got) for k, want, got in r.open if want or not got or modes.get(k.lower()) != got]
            r.covered += len(r.open) - len(kept)
            r.open = kept
    rep.results.append(diff.Result("(monster cast modes)", check_skill_modes(mod_excel, select), source="merged"))
    return rep


def patch_ops(patches: Path) -> list[tuple[str, dict]]:
    """(patch file name, op) of every op of every patches/*.json, in file name order (modkit's order). A patch is
    {"ops": [...]} or a bare list, as modkit reads it."""
    out = []
    for f in sorted(patches.glob("*.json")):
        data = json.loads(f.read_text("utf-8"))
        out += [(f.name, op) for op in (data if isinstance(data, list) else data["ops"])]
    return out


# Ops modkit applies that touch no table (strings, layouts, sprites, files, JSON), by name. ANY other op is treated as
# touching tables: the table ops go through modkit's own code, the rest raise. Never a block-list: the next op modkit
# adds must fail the gate until someone has looked at it.
NON_TABLE_OPS = ("string", "layout", "sprite", "panel", "copy", "json", "missile_hd", "item_hd", "hd_sequence")
MODELLED_OPS = ("set", "add_row", "clone_row", "delete_row")  # modkit's own op_* run on the copy of the merge output


class _Build:
    """The two methods modkit's table ops use (`banks`, `table`), over a copy of the merge output's excel folder."""

    def __init__(self, excel: Path):
        self.excel = excel
        self.tables: dict[tuple[str, str], object] = {}

    def _path(self, name: str, bank: str) -> Path:
        return (self.excel / "base" if bank == "base" else self.excel) / f"{name.lower()}.txt"

    def banks(self, name: str, which: str = "both") -> list[str]:
        return [b for b in (["excel", "base"] if which == "both" else [which]) if self._path(name, b).is_file()]

    def table(self, name: str, bank: str = "excel"):
        if (name.lower(), bank) not in self.tables:
            self.tables[(name.lower(), bank)] = P.Table.parse(name, self._path(name, bank).read_text("latin-1"))
        return self.tables[(name.lower(), bank)]

    def write(self) -> None:
        for (name, bank), t in self.tables.items():
            self._path(name, bank).write_bytes(t.text().encode("latin-1"))


def op_target(op: dict) -> str | None:
    """The path under data/ a `copy`, `json` or `layout` op writes, as modkit (toolkit.version) resolves it: `copy` writes `to`;
    `layout` uses `file` when it starts with `data/`, else data/global/ui/layouts/<file>. Lower case, forward slashes,
    `.`/`..` resolved, as a path the build writes (None for another op or a missing field)."""
    if op.get("op") == "copy":
        rel = op.get("to")
    elif op.get("op") == "json":
        rel = op.get("file")
    elif op.get("op") == "layout":
        f = op.get("file")
        rel = f if isinstance(f, str) and f.startswith("data/") else f"data/global/ui/layouts/{f}"
    else:
        return None
    return posixpath.normpath(str(rel).replace("\\", "/")).lower() if rel else None


def writes_excel_table(op: dict) -> bool:
    """True when a `copy` or `layout` op writes data/global/excel/**.txt: modkit's finish() writes blobs and texts after
    the tables, so such an op replaces that table in the build."""
    t = op_target(op)
    return t is not None and t.startswith("data/global/excel/") and t.endswith(".txt")


def apply_table_ops(excel: Path, patches: Path) -> None:
    """Applies the patches' table ops to the tables under `excel` (and `excel/base/`) with modkit's own `op_set`,
    `op_add_row`, `op_clone_row` and `op_delete_row` (imported read-only from the toolkit), so `where` case, Expansion
    rows, formula and bool values, bare-list patches and every error are modkit's. An op in NON_TABLE_OPS is skipped,
    except a `copy` or `layout` that writes data/global/excel/*.txt (it replaces that table in the build, after the
    table ops): it raises like the ops below. Any other op (the `skill` op among them: it edits skills, skilldesc, missiles and states) raises: gate the build
    output (--built) then."""
    b = _Build(excel)
    for name, op in patch_ops(patches):
        kind = op.get("op")
        if kind in NON_TABLE_OPS and not writes_excel_table(op):
            continue
        if kind not in MODELLED_OPS:
            why = "it writes an excel table" if kind in NON_TABLE_OPS else "it may change tables"
            raise diff.GateError(f"{name}: the {kind} op is not modelled ({why}); pass --built <excel folder>")
        try:
            P.OPS[kind](b, op)
        except (P.BuildError, KeyError, ValueError) as e:
            raise diff.GateError(f"{name}: {kind} on {op.get('table')}: {e}") from e
    b.write()


def check_built(merged: Path, built: Path, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences between the merge output's tables (`merged`, an excel folder with its base/) and the built
    ones (`built`): each changed cell as `table.row.column` (merged value, built value), a table or column only one side
    has, and a different row count. The rows pair by position, so a patch that adds or removes rows is a `table.*.+rows`
    difference. Rows are named by their first column, as the gate names them. excel/base/ cells are named like excel/'s."""
    opened = []
    for bank in ("", "base"):
        mdir, bdir = (merged / bank, built / bank) if bank else (merged, built)
        for fname in sorted({q.name for q in (*bdir.glob("*.txt"), *mdir.glob("*.txt"))}):
            p, name = bdir / fname, Path(fname).stem
            if not select(name):
                continue
            if not (mdir / fname).is_file():
                opened.append((f"{name}.*.+table", "", "built only"))
                continue
            if not p.is_file():
                opened.append((f"{name}.*.+table", "merged only", "missing from the build"))
                continue
            if (mdir / fname).read_bytes() == p.read_bytes():  # the same file: no cell differs
                continue
            mt, bt = Table(mdir / p.name, None), Table(p, None)
            if mt.header != bt.header:
                opened.append((f"{name}.*.+columns", ",".join(mt.header), ",".join(bt.header)))
                continue
            if len(mt.rows) != len(bt.rows):
                opened.append((f"{name}.*.+rows", f"{len(mt.rows)} rows", f"{len(bt.rows)} rows"))
                continue
            for k, a, b in zip(TB.row_keys(mt, "name"), mt.rows, bt.rows):
                opened += [(f"{name}.{k}.{c}", x, y) for c, x, y in zip(mt.header, a, b) if x != y]
    return opened


def json_diff(at: str, a, b):
    """(key, before, after) for every difference between two JSON values; `at` is the key so far."""
    if isinstance(a, dict) and isinstance(b, dict):
        for k in {**a, **b}:
            if k not in b:
                yield f"{at}.{k}.-key", json.dumps(a[k]), "removed"
            elif k not in a:
                yield f"{at}.{k}.+key", "", json.dumps(b[k])
            else:
                yield from json_diff(f"{at}.{k}", a[k], b[k])
    elif isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            yield f"{at}.+len", f"{len(a)} items", f"{len(b)} items"
        else:
            for i, (x, y) in enumerate(zip(a, b)):
                yield from json_diff(f"{at}.{i}", x, y)
    elif type(a) is not type(b) or a != b:  # false is not 0 here
        yield at, json.dumps(a), json.dumps(b)


def check_json(out: Path, d2r: Path | None, patches: Path, built: Path | None,
               select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences in the data/hd/global/excel/*.json files the patches touch: the merge output's file (else D2R's)
    against the build's (`built` is its global/excel folder), else against a copy the `json` ops ran on (modkit's op)."""
    touched: dict[str, list[tuple[str, dict]]] = {}
    for name, op in patch_ops(patches):
        rel = op_target(op)
        if rel and rel.startswith("data/hd/global/excel/") and rel.endswith(".json"):
            touched.setdefault(rel, []).append((name, op))
    opened = []
    for rel, ops in sorted(touched.items()):
        stem = Path(rel).stem
        if not select(stem):
            continue
        src = next((root / rel[5:] for root in (out, d2r) if root and (root / rel[5:]).is_file()), None)
        if src is None:
            raise diff.GateError(f"{ops[0][0]}: no source {rel} in the merge output or D2R's data "
                                 f"(run `modkit fetch --prefix {rel}` with MODKIT_GAME on the 3.4 install)")
        before = json.loads(src.read_text("utf-8-sig"))
        if built is not None:
            path = built.resolve().parents[1] / rel[5:]  # a relative --built too
            if not path.is_file():
                opened.append((f"{stem}.+file", "merged or D2R", "missing from the build"))
                continue
            after = json.loads(path.read_text("utf-8-sig"))
        else:
            after = json.loads(src.read_text("utf-8-sig"))
            for name, op in ops:
                if op["op"] != "json":
                    raise diff.GateError(f"{name}: the {op['op']} op on {rel} is not modelled; pass --built <excel folder>")
                try:
                    P.OPS["json"](SimpleNamespace(json=lambda _: after), op)
                except (KeyError, IndexError, TypeError, ValueError) as e:
                    raise diff.GateError(f"{name}: json on {rel}: {e!r}") from e
        opened += json_diff(stem, before, after)
    return opened


# srvstfunc 7 (Impale), 29 (Sacrifice) and 35 (Vengeance) hand SrcDam straight to D2R's weapon damage function (0x44d710), which
# multiplies by it: blank or 0 is no weapon damage. Every other skill function that reads SrcDam takes 0 as 128.
RAW_SRCDAM_STARTS = ("7", "29", "35")


def check_weapon_damage(excel: Path, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences: a skill that would hit without weapon damage (above), in the tables after patches/. No line of
    differences.md covers one."""
    if not select("skills"):
        return []
    opened = []
    for path in (excel / "skills.txt", excel / "base" / "skills.txt"):
        if path.is_file():
            t = Table(path, None)
            head = [h.lower() for h in t.header]
            start, dam = head.index("srvstfunc"), head.index("srcdam")
            opened += [(f"skills.{r[0].lower()}.srcdam", "weapon damage", r[dam]) for r in t.rows
                       if r[start] in RAW_SRCDAM_STARTS and r[dam] in ("", "0")]
    return opened


def check_patches(out: Path, patches: Path, built: Path | None, select=lambda table: True,
                  deviation_list: Path = DEVIATIONS, d2r: Path | None = None) -> diff.Result:
    """The second pass: the tables the patches leave (the build output `built`, else the merge output `out` with the
    patches' set ops applied) against the merge output, and the excel JSON files the patches touch (check_json),
    triaged by the differences list."""
    patterns, _ = diff.deviations(deviation_list, STATUSES)
    if built is not None:
        res = check_built(ids.excel(out), built, select)
        weapon = check_weapon_damage(built, select)
    else:
        with tempfile.TemporaryDirectory() as tmp:
            copy = Path(tmp) / "excel"
            shutil.copytree(ids.excel(out), copy)
            apply_table_ops(copy, patches)
            res = check_built(ids.excel(out), copy, select)
            weapon = check_weapon_damage(copy, select)
    res += check_json(out, d2r, patches, built, select)
    result = diff.triage(diff.Result("(tables after patches/)", res, source="built"), patterns)
    result.open += weapon
    return result


def prepare(tmp: Path) -> tuple[Path, dict, dict, list[str]]:
    """The 1.13c-shaped 1.09d tables written under tmp, the id lists and the id map the merge used, and 1.09d's
    CanStealFrom of each monster (the 1.13c-shaped table has no such column)."""
    src_root, t9 = MG.source_tables(tmp)
    raw = t9["monstats"]
    steal = [raw.get(r, "CanStealFrom") for r in raw.records()]
    lists = {t: ids.read_list(ids.list_path(HERE, t)) for t in MG.ID_TABLES}
    nums = {t for refs in ids.NUM_REFS.values() for t in refs.values()}
    return src_root, lists, MG.ids_of(lists, src_root, nums), steal


def run(out: Path, d2r: Path, placeholders: Path, tables: set[str] | None, prepared=None,
        built: Path | None = None, patches: Path = PATCHES) -> diff.Report:
    """The gate over the merge output `out` (the install must already have passed verify_install). `prepared` is
    prepare()'s result, to gate several outputs without extracting the 1.09d tables again."""
    with tempfile.TemporaryDirectory() as tmp:
        src_root, lists, id_map, steal = prepared or prepare(Path(tmp))
        rep = gate(ids.excel(src_root), ids.excel(out), ids.excel(d2r), DEVIATIONS, placeholders=placeholders,
                   lists=lists, id_map=id_map, steal=steal,
                   select=lambda t: tables is None or t in tables)
    sets = diff.Result("(table sets)", check_sets(out), source="merged")
    patterns, _ = diff.deviations(DEVIATIONS, STATUSES)
    rep.results.append(diff.triage(sets, patterns))
    rep.results.append(check_patches(out, patches, built, lambda t: tables is None or t in tables, d2r=d2r))
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path, default=None, help="the folder merge_109d.py --out wrote (default $MERGE_109D_OUT)")
    ap.add_argument("--d2r", type=Path, default=None, help="D2R data root (the folder holding global/)")
    ap.add_argument("--install", type=Path, default=None, help="the 1.09d install (default: $D2_PATCHES/LoD/1.09d)")
    ap.add_argument("--report", type=Path, default=None, help="also write the markdown report here")
    ap.add_argument("--built", type=Path, default=None, help="the modkit build output's excel folder (holding base/); "
                    "default: apply patches/'s set ops to the merge output")
    ap.add_argument("--tables", default=None, help="only these tables, comma separated")
    a = ap.parse_args()
    t0 = time.process_time()
    install = a.install or M.I109
    M.I109, M.I113 = install, install.parent / "1.13c"
    out = a.out or (Path(os.environ["MERGE_109D_OUT"]) if os.environ.get("MERGE_109D_OUT") else None)
    placeholders = PLACEHOLDERS
    try:
        verify_install(BASELINE, install)  # first: a wrong install stops here, before a merge or a comparison
        tmp = None
        if out is None:
            tmp = tempfile.TemporaryDirectory()
            out, placeholders_new = Path(tmp.name) / "data", Path(tmp.name) / "placeholders.tsv"
            subprocess.run([sys.executable, str(HERE / "merge_109d.py"), "--out", str(out), "--placeholders",
                            str(placeholders_new)], check=True, capture_output=True)
            read = lambda p: p.read_text("utf-8").splitlines()  # noqa: E731
            if read(placeholders_new) != read(PLACEHOLDERS):
                raise diff.GateError("merge/placeholders-109d.tsv is stale: run python merge/merge_109d.py and commit it")
        rep = run(out, a.d2r or MG.find_d2r(), placeholders, set(a.tables.split(",")) if a.tables else None,
                  built=a.built)
    except InstallMismatch as e:
        print(f"REFUSED: {e}", file=sys.stderr)
        return EXIT_REFUSED
    except diff.GateError as e:
        print(f"error: {e}", file=sys.stderr)
        return EXIT_FAIL
    text = diff.report(rep, "all" if not a.tables else a.tables, diff.commit_of(ROOT), source="1.09d")
    text += ("\n\nIn the `(tables after patches/)` rows the two values are the merge output's and the build's, "
             "not 1.09d's and the mod's; an excel/ and an excel/base/ cell carry the same name. For a JSON value the first is "
             "the merge output's, else D2R's.")
    if a.report:
        a.report.write_text(text + "\n", "utf-8")
    print(text)
    print(f"({time.process_time() - t0:.1f}s cpu)")
    return 0 if rep.ok else EXIT_FAIL


if __name__ == "__main__":
    sys.exit(main())
