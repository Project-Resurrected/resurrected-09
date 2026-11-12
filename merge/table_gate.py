"""The table-diff gate (#57): the merged D2R tables against the 1.13c-shaped 1.09d tables, through the rename map.

    python merge/table_gate.py [--out <merge output>] [--d2r <D2R data root>] [--install <1.09d folder>]
                               [--report <file>] [--tables a,b,...]

Passes (exit 0) only when every difference is a placeholder row (merge/placeholders-109d.tsv) or a line on
docs/deviations.md; fails (exit 1) listing each open difference as `table.row.column`, with the 1.09d value and the
merged one. Refuses to run (exit 2) when the 1.09d install does not match 09-baseline.json.

What it compares: every table of the 1.13c-shaped 1.09d set (merge/to_113c.py through merge/merge_109d.py's source
stage) against the table the merge wrote, row by row and column by column, with d2rAI-toolkit's gate
(shared/classic_import/diff.py). A table the merge wrote only as D2R's own (the presentation tables) is compared the
same way, and what differs there is on the deviation list; a table D2R lacks is a difference of the whole table.
Beyond the toolkit gate it also checks that:
  - both table sets (excel/ and excel/base/) hold the same bytes for every table they share;
  - every merged row the 1.09d set has no row for is a placeholder row listed in placeholders-109d.tsv, and every
    listed placeholder is there (a row the merge added or lost without listing it is an open difference);
  - the cube recipes are compared on the appended 1.09d recipes (the D2R recipes ahead of them are placeholders).

`--out` is the folder `merge_109d.py --out` wrote (MERGE_109D_OUT also names it, so a merge is not repeated). Without
either, the merge runs once into a temporary folder and the committed placeholders list must equal the one it wrote.

The deviation list's Gate column holds the patterns (`table.row.column`, fnmatch, lower case; see the toolkit's diff.py).
"""
from __future__ import annotations

import argparse
import hashlib
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import column_map as M  # noqa: E402
import merge_109d as MG  # noqa: E402

sys.path.insert(0, str(M.require_toolkit()))
from shared.classic_import import diff, ids  # noqa: E402
from shared.classic_import.ids import Table  # noqa: E402

ROOT = HERE.parent
DEVIATIONS = ROOT / "docs" / "deviations.md"
PLACEHOLDERS = MG.PLACEHOLDERS
STATUSES = ("kept", "cut", "not a deviation", "not yet")  # docs/deviations.md's, in its order
LISTED = ("placeholder", "kept")  # the placeholders-list statuses that name a merged row with no 1.09d row
EXIT_FAIL, EXIT_REFUSED = 1, 2


class InstallMismatch(diff.GateError):
    """The 1.09d install is not the one 09-baseline.json records."""


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while chunk := f.read(1 << 22):
            h.update(chunk)
    return h.hexdigest()


def verify_install(baseline: dict, install: Path) -> None:
    """Every file 09-baseline.json records (archives and binaries) must be in `install` with the recorded SHA-256."""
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
        raise InstallMismatch(f"{install} does not match 09-baseline.json:\n  " + "\n  ".join(problems))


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


def check_skill_cells(mod_excel: Path, select=lambda table: True) -> list[tuple[str, str, str]]:
    """Open differences in the SKILL_CELLS: the merged cell must hold the value stated there."""
    path = mod_excel / "skills.txt"
    if not (select("skills") and path.is_file()):
        return []
    t = Table(path, None)
    head = [h.lower() for h in t.header]
    rows = {r[0].lower(): r for r in t.rows}
    opened = []
    for (skill, column), want in SKILL_CELLS.items():
        got = rows[skill][head.index(column)] if skill in rows and column in head else "no cell"
        if got != want:
            opened.append((f"skills.{skill}.{column}", want, got))
    return opened


# Cells the merge leaves as D2R has them because 1.09d has nothing to compare them with: the gate checks them against
# D2R's own table. (table, key column, the rows, or None for every row, the columns, or None for every column, and
# whether to skip the columns 1.09d has: those are compared with 1.09d, not D2R)
D2R_KEPT = [
    ("properties", "code", None, [f"{k}{n}" for k in ("func", "stat") for n in range(1, 8)], False),
    ("itemstatcost", "Stat", CAST_STATS, None, False),
    # a stat collapsed onto D2R's keeps D2R's value in every column 1.09d has none for (save and send bits, description,
    # item events)
    ("itemstatcost", "Stat", set(COLLAPSED) - CAST_STATS, None, True),
]


D2R_KEPT_SKIP = {"damagerelated"}  # the merge sets it from 1.09d (0), not D2R


def check_d2r_kept(mod_excel: Path, d2r_excel: Path, select=lambda table: True,
                   src_excel: Path | None = None) -> list[tuple[str, str, str]]:
    """Open differences in the cells D2R_KEPT names: the merged cell must be D2R's."""
    opened = []
    for name, key, rows, cols, unmapped in D2R_KEPT:
        mod, d2r = mod_excel / f"{name}.txt", d2r_excel / f"{name}.txt"
        if not (mod.is_file() and d2r.is_file() and select(name)):
            continue
        mt, dt = Table(mod, None), Table(d2r, None)
        mk, dk = [h.lower() for h in mt.header], [h.lower() for h in dt.header]
        has_1_09d = set()
        if unmapped:
            src = src_excel / f"{name}.txt" if src_excel else None
            if src is None or not src.is_file():
                continue
            has_1_09d = {h.lower() for h in Table(src, None).header}
        theirs = {r[dk.index(key.lower())].lower(): r for r in dt.rows}
        for r in mt.rows:
            label = r[mk.index(key.lower())]
            if label.lower() not in theirs or (rows is not None and label.lower() not in rows):
                continue
            for j, h in enumerate(mt.header):
                if (h.lower() not in dk or h.lower() == key.lower() or h.lower() in D2R_KEPT_SKIP
                        or h.lower() in has_1_09d or (cols is not None and h.lower() not in cols)):
                    continue
                want = theirs[label.lower()][dk.index(h.lower())]
                if want != r[j]:
                    opened.append((f"{name}.{label.lower()}.{h}", want, r[j]))
    return opened


# The values the gate expects where the merge recodes a 1.09d cell for D2R's loader. Written here, not imported from
# merge_109d.py, so the gate checks the merge independently: a cell holding any other value is an open difference.
# 1.09d names a monster's elemental mode and type by number; D2R by code (monmode.txt, elemtypes.txt).
EL_MODE = {"0": "", "4": "A1", "5": "A2", "14": "xx"}
EL_TYPE = {"0": "", "1": "fire", "2": "ltng", "4": "cold", "5": "pois", "7": "mana", "8": "stam", "9": "stun", "10": "rand"}
ITEMRATIO_MIN = ("uniquemin", "raremin", "setmin", "magicmin")  # 1.09d ignores them: 0 on every row
ES_MANA_UNIT = 4  # Energy Shield's Param5: 1.09d counts mana per damage in fourths, D2R in sixteenths
# The skill cells whose value the gate states itself (skills 1.09d's source tables have no calc columns for): the
# Energy Shield's absorbed percent and mana cost, and no resists for the Valkyrie (1.09d gives her none).
SKILL_CELLS = {
    ("energy shield", "calc1"): "min(par3+((110*lvl)/(lvl+6)*(par4-par3)/100),par4)",
    ("energy shield", "calc2"): "par5",
    **{("valkyrie", f"{k}{n}"): "" for n in (3, 4, 5, 6) for k in ("aurastat", "aurastatcalc")},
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
            if name == "skills" and h.lower() == "param5" and pr[0] == "Energy Shield" and h.lower() in src:
                want[j] = str(int(pr[src[h.lower()]]) * ES_MANA_UNIT)
    return fix


def gate(src_excel: Path, mod_excel: Path, d2r_excel: Path, deviation_list: Path, *, merge_dir: Path = HERE,
         placeholders: Path = PLACEHOLDERS, lists: dict | None = None, id_map: dict | None = None,
         select=lambda table: True) -> diff.Report:
    """The gate over src_excel and mod_excel; see the module docstring. Raises diff.GateError on a bad deviation list."""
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
                            + check_d2r_kept(mod_excel, d2r_excel, select, src_excel)
                            + check_collapsed(lists, d2r_excel, select)
                            + check_skill_cells(mod_excel, select)
                            + check_charms(mod_excel, select),
                            source="merged")
    rep.results.append(diff.triage(extra_res, patterns))
    return rep


def prepare(tmp: Path) -> tuple[Path, dict, dict]:
    """The 1.13c-shaped 1.09d tables written under tmp, the id lists and the id map the merge used."""
    src_root, _ = MG.source_tables(tmp)
    lists = {t: ids.read_list(ids.list_path(HERE, t)) for t in MG.ID_TABLES}
    nums = {t for refs in ids.NUM_REFS.values() for t in refs.values()}
    return src_root, lists, MG.ids_of(lists, src_root, nums)


def run(out: Path, d2r: Path, placeholders: Path, tables: set[str] | None, prepared=None) -> diff.Report:
    """The gate over the merge output `out` (the install must already have passed verify_install). `prepared` is
    prepare()'s result, to gate several outputs without extracting the 1.09d tables again."""
    with tempfile.TemporaryDirectory() as tmp:
        src_root, lists, id_map = prepared or prepare(Path(tmp))
        rep = gate(ids.excel(src_root), ids.excel(out), ids.excel(d2r), DEVIATIONS, placeholders=placeholders,
                   lists=lists, id_map=id_map, select=lambda t: tables is None or t in tables)
    sets = diff.Result("(table sets)", check_sets(out), source="merged")
    patterns, _ = diff.deviations(DEVIATIONS, STATUSES)
    rep.results.append(diff.triage(sets, patterns))
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path, default=None, help="the folder merge_109d.py --out wrote (default $MERGE_109D_OUT)")
    ap.add_argument("--d2r", type=Path, default=None, help="D2R data root (the folder holding global/)")
    ap.add_argument("--install", type=Path, default=None, help="the 1.09d install (default: 09-baseline.json's)")
    ap.add_argument("--report", type=Path, default=None, help="also write the markdown report here")
    ap.add_argument("--tables", default=None, help="only these tables, comma separated")
    a = ap.parse_args()
    t0 = time.process_time()
    install = a.install or M.I109
    M.I109, M.I113 = install, install.parent / "1.13c"
    out = a.out or (Path(os.environ["MERGE_109D_OUT"]) if os.environ.get("MERGE_109D_OUT") else None)
    placeholders = PLACEHOLDERS
    try:
        verify_install(M.BASELINE, install)  # first: a wrong install stops here, before a merge or a comparison
        tmp = None
        if out is None:
            tmp = tempfile.TemporaryDirectory()
            out, placeholders_new = Path(tmp.name) / "data", Path(tmp.name) / "placeholders.tsv"
            subprocess.run([sys.executable, str(HERE / "merge_109d.py"), "--out", str(out), "--placeholders",
                            str(placeholders_new)], check=True, capture_output=True)
            read = lambda p: p.read_text("utf-8").splitlines()  # noqa: E731
            if read(placeholders_new) != read(PLACEHOLDERS):
                raise diff.GateError("merge/placeholders-109d.tsv is stale: run python merge/merge_109d.py and commit it")
        rep = run(out, a.d2r or MG.find_d2r(), placeholders, set(a.tables.split(",")) if a.tables else None)
    except InstallMismatch as e:
        print(f"REFUSED: {e}", file=sys.stderr)
        return EXIT_REFUSED
    except diff.GateError as e:
        print(f"error: {e}", file=sys.stderr)
        return EXIT_FAIL
    text = diff.report(rep, "all" if not a.tables else a.tables, diff.commit_of(ROOT), source="1.09d")
    if a.report:
        a.report.write_text(text + "\n", "utf-8")
    print(text)
    print(f"({time.process_time() - t0:.1f}s cpu)")
    return 0 if rep.ok else EXIT_FAIL


if __name__ == "__main__":
    sys.exit(main())
