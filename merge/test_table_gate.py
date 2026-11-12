"""Tests for the table-diff gate (#57).

Synthetic tests run anywhere. The checks on the real merged tables need the reference installs and D2R's data: set
MERGE_109D_OUT to an existing output folder (the one `python merge/merge_109d.py --out <folder>` wrote, so the test does
not merge again), or the test merges into a temporary folder itself.
"""
import hashlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import column_map as M  # noqa: E402
import merge_109d as MG  # noqa: E402
import table_gate as G  # noqa: E402
from shared.classic_import import diff, ids  # noqa: E402
from shared.classic_import.ids import Table  # noqa: E402


def table(*rows: str) -> bytes:
    return "".join("\t".join(c.strip() for c in r.split("|")) + "\r\n" for r in rows).encode("latin-1")


class Synthetic(unittest.TestCase):
    """The gate on small tables: source (1.09d), mod (merged) and D2R side by side."""

    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        for side in ("src", "mod", "d2r"):
            (self.root / side / "global" / "excel").mkdir(parents=True)
        self.dev("")
        self.placeholders("")

    def tearDown(self):
        self._tmp.cleanup()

    def excel(self, side):
        return self.root / side / "global" / "excel"

    def write(self, side, name, *rows):
        (self.excel(side) / f"{name}.txt").write_bytes(table(*rows))

    def dev(self, rows):
        (self.root / "deviations.md").write_text(
            "# Deviation list\n\n| Deviation | Status | Gate | Why |\n|---|---|---|---|\n" + rows, "utf-8")

    def placeholders(self, text):
        (self.root / "placeholders.tsv").write_text("# table\trow\tkey\tstatus\twhy\n" + text, "utf-8")

    def gate(self):
        return G.gate(self.excel("src"), self.excel("mod"), self.excel("d2r"), self.root / "deviations.md",
                      placeholders=self.root / "placeholders.tsv", lists={})

    def same_tables(self):
        for side in ("src", "mod"):
            self.write(side, "lvlmaze", "Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 2")

    def test_equal_tables_pass(self):
        self.same_tables()
        rep = self.gate()
        self.assertTrue(rep.ok, rep.open())

    def test_a_changed_cell_fails_and_names_table_row_and_column(self):
        self.same_tables()
        self.write("mod", "lvlmaze", "Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 5")
        self.assertEqual(self.gate().open(), [("lvlmaze.Blood Moor.MonLvl", "2", "5")])

    def test_a_deviation_list_line_covers_the_cell(self):
        self.same_tables()
        self.write("mod", "lvlmaze", "Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 5")
        self.dev("| Blood Moor is harder | kept | `lvlmaze.blood moor.monlvl` | test |\n")
        self.assertTrue(self.gate().ok)

    def test_a_missing_row_fails(self):
        self.same_tables()
        self.write("mod", "lvlmaze", "Name | MonLvl", "Rogue Encampment | 1")
        self.assertIn(("lvlmaze.Blood Moor.*", "", ""), self.gate().open())

    def test_a_row_the_placeholders_list_does_not_name_fails(self):
        self.same_tables()
        self.write("mod", "lvlmaze", "Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 2", "Warlock Lair | 9")
        self.assertEqual([k for k, *_ in self.gate().open()], ["lvlmaze.*.+rows"])

    def test_a_placeholder_row_the_list_names_passes(self):
        self.same_tables()
        self.write("mod", "lvlmaze", "Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 2", "Warlock Lair | 9")
        self.placeholders("lvlmaze\t2\tWarlock Lair\tplaceholder\tno 1.09d row\n")
        self.assertTrue(self.gate().ok)

    def test_a_listed_placeholder_row_that_is_gone_fails(self):
        self.same_tables()
        self.placeholders("lvlmaze\t2\tWarlock Lair\tplaceholder\tno 1.09d row\n")
        self.assertEqual([k for k, *_ in self.gate().open()], ["lvlmaze.*.+rows"])

    def test_cube_recipes_compare_on_the_appended_1_09d_recipes(self):
        self.write("src", "cubemain", "description | enabled", "a -> b | 1")
        self.write("mod", "cubemain", "description | enabled", "a -> b | 0", "a -> b | 1")  # D2R's recipe, then 1.09d's
        self.placeholders("cubemain\t0\ta -> b\tplaceholder\tD2R recipe\n")
        self.assertTrue(self.gate().ok)
        self.write("mod", "cubemain", "description | enabled", "a -> b | 0", "a -> b | 0")
        self.assertEqual(self.gate().open(), [("cubemain.a -> b.enabled", "1", "0")])

    def test_the_two_table_sets_must_hold_the_same_bytes(self):
        out = self.root / "out"
        for sub in ("global/excel", "global/excel/base"):
            (out / sub).mkdir(parents=True)
            (out / sub / "lvlmaze.txt").write_bytes(table("Name | MonLvl", "A | 1"))
        self.assertEqual(G.check_sets(out), [])
        (out / "global/excel/base/lvlmaze.txt").write_bytes(table("Name | MonLvl", "A | 2"))
        self.assertEqual([k for k, *_ in G.check_sets(out)], ["lvlmaze.*.*"])


class StatedValues(unittest.TestCase):
    """The checks that state their expected values in the gate: charms (#61) and the skill formulas."""

    def check(self, fn, **tables):
        with tempfile.TemporaryDirectory() as tmp:
            for name, rows in tables.items():
                (Path(tmp) / f"{name}.txt").write_bytes(table(*rows))
            return fn(Path(tmp))

    UNIQUE = ("index | code | disabled", "Gheed's Fortune | cm3 | 1", "Skin of the Vipermagi | xea | 0")

    def test_charms_disabled_and_not_in_a_set_pass(self):
        got = self.check(G.check_charms, uniqueitems=self.UNIQUE, setitems=("index | item", "Sigon's Gage | hgl"))
        self.assertEqual(got, [])

    def test_an_enabled_unique_charm_fails(self):
        rows = ("index | code | disabled", "Gheed's Fortune | cm3 | 0", "Annihilus | cm1 | 1")
        got = self.check(G.check_charms, uniqueitems=rows)
        self.assertEqual([k for k, *_ in got], ["uniqueitems.gheed's fortune.disabled"])

    def test_a_set_item_on_a_charm_fails(self):
        got = self.check(G.check_charms, setitems=("index | item", "Odd | cm2"))
        self.assertEqual([k for k, *_ in got], ["setitems.odd.item"])

    def test_skill_formulas(self):
        head = "skill | calc1 | calc2 | aurastat3 | aurastatcalc3 | aurastat4 | aurastatcalc4 | aurastat5 | " \
               "aurastatcalc5 | aurastat6 | aurastatcalc6"
        es = "Energy Shield | " + G.SKILL_CELLS[("energy shield", "calc1")] + " | par5 | | | | | | | |"
        val = "Valkyrie | | | | | | | | | |"
        self.assertEqual(self.check(G.check_skill_cells, skills=(head, es, val)), [])
        bad = (head, es.replace("par5 ", "par5-0 "), val.replace("Valkyrie |", "Valkyrie | | | fireresist |", 1))
        got = [k for k, *_ in self.check(G.check_skill_cells, skills=bad)]
        self.assertIn("skills.energy shield.calc2", got)


class Install(unittest.TestCase):
    """The gate refuses an install that does not match the baseline."""

    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.install = Path(self._tmp.name)
        (self.install / "a.mpq").write_bytes(b"archive")
        (self.install / "b.dll").write_bytes(b"binary")
        h = lambda b: hashlib.sha256(b).hexdigest()  # noqa: E731
        self.baseline = {"archives": {"a.mpq": h(b"archive")}, "binaries": {"b.dll": h(b"binary")}}

    def tearDown(self):
        self._tmp.cleanup()

    def test_a_matching_install_is_accepted(self):
        G.verify_install(self.baseline, self.install)

    def test_a_changed_file_is_refused_and_named(self):
        (self.install / "b.dll").write_bytes(b"patched")
        with self.assertRaisesRegex(G.InstallMismatch, r"b\.dll: SHA-256"):
            G.verify_install(self.baseline, self.install)

    def test_a_missing_file_is_refused_and_named(self):
        (self.install / "a.mpq").unlink()
        with self.assertRaisesRegex(G.InstallMismatch, r"a\.mpq: missing"):
            G.verify_install(self.baseline, self.install)

    def test_a_missing_install_is_refused(self):
        with self.assertRaisesRegex(G.InstallMismatch, "no 1.09d install"):
            G.verify_install(self.baseline, self.install / "nowhere")

    def test_the_command_exits_2_on_a_wrong_install_before_comparing_anything(self):
        err = io.StringIO()
        with mock.patch.object(sys, "argv", ["table_gate.py", "--install", str(self.install), "--out", str(self.install)]), \
                mock.patch.object(M, "I109", M.I109), mock.patch.object(M, "I113", M.I113), \
                redirect_stderr(err), redirect_stdout(io.StringIO()):
            code = G.main()
        self.assertEqual(code, G.EXIT_REFUSED)
        self.assertIn("REFUSED", err.getvalue())
        self.assertIn("does not match 09-baseline.json", err.getvalue())


@unittest.skipUnless(M.installs_present(), "needs the 1.09d and 1.13c installs and D2R's data")
class RealTables(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        env = os.environ.get("MERGE_109D_OUT")
        cls._tmp = tempfile.TemporaryDirectory()
        if env:
            cls.out = Path(env)
        else:
            cls.out = Path(cls._tmp.name) / "data"
            subprocess.run([sys.executable, str(HERE / "merge_109d.py"), "--out", str(cls.out), "--placeholders",
                            str(Path(cls._tmp.name) / "p.tsv")], check=True, capture_output=True)
        cls.d2r = MG.find_d2r()
        cls.src_tmp = tempfile.TemporaryDirectory()
        cls.prepared = G.prepare(Path(cls.src_tmp.name))  # the 1.09d tables, extracted once
        cls.report = G.run(cls.out, cls.d2r, G.PLACEHOLDERS, None, cls.prepared)

    @classmethod
    def tearDownClass(cls):
        cls.src_tmp.cleanup()
        cls._tmp.cleanup()

    def test_the_reference_install_matches_the_baseline(self):
        G.verify_install(M.BASELINE, M.I109)

    def test_the_gate_passes_on_the_merged_tables(self):
        self.assertEqual(self.report.open()[:20], [])
        self.assertTrue(self.report.ok)

    def test_it_compares_every_1_09d_table(self):
        compared = {r.table for r in self.report.results}
        self.assertTrue({"weapons", "skills", "monstats", "treasureclassex", "cubemain", "uniqueitems"} <= compared)
        self.assertGreater(len(compared), 60)

    def test_a_deliberately_changed_cell_fails_naming_table_row_and_column(self):
        copy = Path(self._tmp.name) / "changed"
        shutil.copytree(self.out, copy)
        for sub in ("", "base"):  # both sets, as the merge writes them
            path = ids.excel(copy) / sub / "weapons.txt"
            t = Table(path, ids.KEY.get("weapons"))
            j = t.header.index("mindam")
            row = next(r for r in t.rows if r[t.header.index("code")] == "hax")  # the Hand Axe: weapons rows are named by code
            old = row[j]
            row[j] = str(int(old) + 1)
            path.write_bytes(t.text().encode("latin-1"))
        rep = G.run(copy, self.d2r, G.PLACEHOLDERS, None, self.prepared)
        self.assertFalse(rep.ok)
        self.assertEqual(rep.open(), [("weapons.hax.mindam", old, row[j])])
        text = diff.report(rep, "all")
        self.assertIn("FAIL", text)
        self.assertIn("`weapons.hax.mindam`", text)

    def test_an_unlisted_extra_row_fails(self):
        copy = Path(self._tmp.name) / "extra"
        shutil.copytree(self.out, copy)
        for sub in ("", "base"):
            path = ids.excel(copy) / sub / "misc.txt"
            t = Table(path, ids.KEY.get("misc"))
            t.rows.append(list(t.rows[-1]))
            path.write_bytes(t.text().encode("latin-1"))
        rep = G.run(copy, self.d2r, G.PLACEHOLDERS, None, self.prepared)
        self.assertEqual([k for k, *_ in rep.open()], ["misc.*.+rows"])

    def test_a_table_set_that_differs_fails(self):
        copy = Path(self._tmp.name) / "sets"
        shutil.copytree(self.out, copy)
        path = ids.excel(copy) / "base" / "weapons.txt"
        path.write_bytes(path.read_bytes() + b"\r\n")
        rep = G.run(copy, self.d2r, G.PLACEHOLDERS, None, self.prepared)
        self.assertEqual([k for k, *_ in rep.open()], ["weapons.*.*"])

    # (table, key column, row key, column, new value): each one alone must fail the gate. The cells the recode patterns
    # used to wave through, and the live rows beside the collapsed itemstatcost stats.
    WRONG = [
        ("weapons", "code", "hax", "mindam", lambda v: str(int(v) + 96)),  # the control: never covered
        ("uniqueitems", "index", "The Gnasher", "prop1", lambda v: "openwounds"),
        ("uniqueitems", "index", "The Gnasher", "prop10", lambda v: "dmg%"),
        ("monstats", "Id", "fallen1", "El1Type", lambda v: "cold"),
        ("monstats", "Id", "fallen1", "El1Mode", lambda v: "S4"),
        ("skills", "skill", "Fire Mastery", "passive", lambda v: "0"),
        ("skills", "skill", "Fire Bolt", "range", lambda v: "h2h"),
        ("setitems", "index", "Civerb's Ward", "aprop1a", lambda v: "res-all"),
        ("missiles", "Missile", "firebolt", "EType", lambda v: "cold"),
        ("itemstatcost", "Stat", "strength", "Encode", lambda v: "2"),
        ("itemratio", None, None, "UniqueMin", lambda v: "900"),
        ("itemstatcost", "Stat", "item_skillonattack", "Save Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_skillonhit", "Save Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_skillongethit", "Save Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_charged_skill", "Save Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_addclassskills", "Save Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_singleskill", "Save Param Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_elemskill", "Save Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_addskill_tab", "Save Param Bits", lambda v: str(int(v) + 1)),
        ("properties", "code", "fire-min", "stat1", lambda v: "coldmindam"),
        ("monstats2", "Id", "cain2", "A2mv", lambda v: "31"),
    ]

    def test_each_wrong_value_in_a_recoded_or_listed_column_fails(self):
        copy = Path(self._tmp.name) / "wrong"
        shutil.copytree(self.out, copy)
        for table_name, key, row_key, column, new in self.WRONG:
            with self.subTest(f"{table_name} {row_key} {column}"):
                path = ids.excel(copy) / f"{table_name}.txt"
                original = path.read_bytes()
                t = Table(path, ids.KEY.get(table_name))
                low = [h.lower() for h in t.header]
                j = low.index(column.lower())
                if key is None:
                    row = t.rows[0]
                else:
                    row = next(r for r in t.rows if r[low.index(key.lower())].strip() == row_key)
                old, row[j] = row[j], new(row[j])
                self.assertNotEqual(old, row[j])
                path.write_bytes(t.text().encode("latin-1"))
                try:
                    src_root, lists, id_map = self.prepared
                    rep = G.gate(ids.excel(src_root), ids.excel(copy), ids.excel(self.d2r), G.DEVIATIONS, lists=lists,
                                 id_map=id_map, select=lambda x: x == table_name)
                finally:
                    path.write_bytes(original)
                self.assertFalse(rep.ok, f"{table_name}.{row_key}.{column} {old!r} -> {row[j]!r} passed")
                self.assertTrue(any(k.lower().endswith("." + column.lower()) and k.lower().startswith(table_name + ".")
                                    for k, *_ in rep.open()), rep.open())

    def test_the_gate_states_the_collapsed_stats_itself(self):
        # the gate's own COLLAPSED groups, not the merge's list, say where each 1.09d split stat goes
        src_root, lists, id_map = self.prepared
        d2r = ids.excel(self.d2r)
        self.assertEqual(G.check_collapsed(lists, d2r), [])
        lines = lists["itemstatcost"]
        by = {p: k for k, (p, _, _) in enumerate(lines)}
        wrong = {
            "item_addpalskillpoints": ("item_addpalskillpoints", 368, "item_addpalskillpoints"),  # a stray new row
            "item_singleskill1": ("item_singleskill1", 108, "item_restinpeace"),  # the wrong D2R stat
            "item_fireskill": ("item_fireskill", ids.LEFT_OUT, ""),  # left out instead of merged
            "item_addskill_tab1": ("item_addskill_tab1", 188, "item_addskill_tab"),  # unchanged: must not open
        }
        for source, line in wrong.items():
            with self.subTest(source):
                changed = list(lines)
                changed[by[source]] = line
                opened = G.check_collapsed({**lists, "itemstatcost": changed}, d2r)
                if source == "item_addskill_tab1":
                    self.assertEqual(opened, [])
                else:
                    self.assertTrue(any(k == f"itemstatcost.{source}.id-list" for k, *_ in opened), opened)
        self.assertEqual(lists["itemstatcost"][by["item_addamaskillpoints"]][1:], (83, "item_addclassskills"))

    def test_a_table_star_star_pattern_on_a_gameplay_table_is_refused(self):
        dev = Path(self._tmp.name) / "star.md"
        dev.write_text("| Deviation | Status | Gate | Why |\n|---|---|---|---|\n| x | kept | `weapons.*.*` | x |\n", "utf-8")
        src_root, lists, id_map = self.prepared
        with self.assertRaisesRegex(diff.GateError, r"weapons\.\*\.\*"):
            G.gate(ids.excel(src_root), ids.excel(self.out), ids.excel(self.d2r), dev, lists=lists, id_map=id_map,
                   select=lambda x: x == "weapons")


if __name__ == "__main__":
    unittest.main()
