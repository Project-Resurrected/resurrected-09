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
        cls.report = G.run(cls.out, cls.d2r, G.PLACEHOLDERS, None)

    @classmethod
    def tearDownClass(cls):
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
        rep = G.run(copy, self.d2r, G.PLACEHOLDERS, None)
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
        rep = G.run(copy, self.d2r, G.PLACEHOLDERS, None)
        self.assertEqual([k for k, *_ in rep.open()], ["misc.*.+rows"])

    def test_a_table_set_that_differs_fails(self):
        copy = Path(self._tmp.name) / "sets"
        shutil.copytree(self.out, copy)
        path = ids.excel(copy) / "base" / "weapons.txt"
        path.write_bytes(path.read_bytes() + b"\r\n")
        rep = G.run(copy, self.d2r, G.PLACEHOLDERS, None)
        self.assertEqual([k for k, *_ in rep.open()], ["weapons.*.*"])


if __name__ == "__main__":
    unittest.main()
