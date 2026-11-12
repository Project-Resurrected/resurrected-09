"""Tests for the 1.09d table merge (#56).

Synthetic tests run anywhere. The checks on a real merge need the reference installs and D2R's data: set
MERGE_109D_OUT to an existing output folder (the one `python merge/merge_109d.py --out <folder>` wrote, so the test
does not merge again), or the test merges into a temporary folder itself.
"""
import os
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import column_map as M  # noqa: E402
import merge_109d as MG  # noqa: E402
from shared.classic_import import ids  # noqa: E402
from shared.classic_import.ids import Table  # noqa: E402


def table(header, rows, key=0):
    return Table.of(header, rows, "\r\n", key)


class Synthetic(unittest.TestCase):
    def setUp(self):
        self.res = MG.Result()

    def test_mark_disables_and_lists(self):
        t = table(["code", "spawnable"], [["a", "1"], ["b", "1"], ["toa", "1"]])
        MG.mark(self.res, "misc", t, [1, 2], "no 1.09d row")
        self.assertEqual([r[1] for r in t.rows], ["1", "0", "1"])  # b disabled, toa kept enabled
        self.assertEqual([(p[1], p[3]) for p in self.res.placeholders], [(1, "placeholder"), (2, "kept")])

    def test_mark_table_without_a_disable_column_lists_the_row(self):
        t = table(["name", "x"], [["a", "1"]])
        MG.mark(self.res, "states", t, [0], "no 1.09d row")
        self.assertEqual(t.rows, [["a", "1"]])
        self.assertIn("no disable column", self.res.placeholders[0][4])

    def test_essence_goes_back_in_the_first_free_slot(self):
        head = ["Treasure Class", "Item1", "Prob1", "Item2", "Prob2", "Item3", "Prob3"]
        d2r = table(head, [["Andariel (H)", "x", "5", "tes", "1", "", ""]])
        self.res.tables["treasureclassex"] = table(head, [["Andariel (H)", "y", "9", "", "", "", ""]])
        self.res.stats["treasureclassex"] = ""
        MG.keep_essence_drops(self.res, {"treasureclassex": d2r})
        self.assertEqual(self.res.tables["treasureclassex"].rows[0], ["Andariel (H)", "y", "9", "tes", "1", "", ""])

    def test_essence_with_no_free_slot_fails(self):
        head = ["Treasure Class", "Item1", "Prob1"]
        d2r = table(head, [["Baal (H)", "fed", "3"]])
        self.res.tables["treasureclassex"] = table(head, [["Baal (H)", "y", "9"]])
        self.res.stats["treasureclassex"] = ""
        with self.assertRaises(SystemExit):
            MG.keep_essence_drops(self.res, {"treasureclassex": d2r})

    def test_hardcoded_values(self):
        class Raw:
            def records(self):
                return [["1"], ["0"]]

            def get(self, row, column):
                return row[0]

        sk = ["MinLevDam3", "MinLevDam4", "MinLevDam5", "DmgSymPerCalc", "EDmgSymPerCalc", "ELenSymPerCalc"]
        self.res.tables = {
            "skills": table(sk, [["7", "1", "2", "syn", "syn", "syn"]]),
            "missiles": table(["MinLevDam3", "MinLevDam4", "MinLevDam5"], [["4", "0", "0"]]),
            "experience": table(["Level", "ExpRatio"], [["MaxLvl", "10"], ["1", "0"]]),
            "monstats": table(["Id", "Drain", "Drain(N)", "Drain(H)"], [["a", "", "", ""], ["b", "", "", ""]]),
            "difficultylevels": table(["Name", "GambleRare", "GambleSet", "GambleUnique"], [["Normal", "1", "2", "3"]]),
            "itemratio": table(["Version", "UniqueMin", "RareMin"], [["1", "9", "9"]]),
        }
        MG.hardcoded(self.res, {"monstats": Raw()})
        t = self.res.tables
        self.assertEqual(t["skills"].rows[0], ["7", "7", "7", "", "", ""])
        self.assertEqual(t["missiles"].rows[0], ["4", "4", "4"])
        self.assertEqual([r[1] for r in t["experience"].rows], ["10", "1024"])  # the MaxLvl row is not a level
        self.assertEqual(t["monstats"].rows, [["a", "100", "100", "100"], ["b", "0", "0", "0"]])
        self.assertEqual(t["difficultylevels"].rows[0], ["Normal", "8000", "10", "1"])
        self.assertEqual(t["itemratio"].rows[0], ["1", "0", "0"])

    def test_gamble_keeps_1_09d_codes_only(self):
        head = ["code", "name"]
        d2r = table(head, [["a", "A"], ["new", "N"], ["Expansion", ""]])
        with tempfile.TemporaryDirectory() as tmp:
            ex = Path(tmp) / "global" / "excel"
            ex.mkdir(parents=True)
            (ex / "gamble.txt").write_bytes(b"code\tname\r\na\tA\r\ndgr\tD\r\n")
            MG.merge_gamble(self.res, Path(tmp), d2r)
        codes = [r[0] for r in self.res.tables["gamble"].rows]
        self.assertEqual(codes, ["a", "Expansion", "dgr"])  # 'new' leaves the pool, the dagger comes back


@unittest.skipUnless(M.installs_present(),
                     "needs the 1.09d and 1.13c installs and D2R's data")
class RealMerge(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        env = os.environ.get("MERGE_109D_OUT")
        cls._tmp = None
        if env:
            cls.out = Path(env)
            cls.rows = None
        else:
            cls._tmp = tempfile.TemporaryDirectory()
            cls.out = Path(cls._tmp.name) / "data"
            import subprocess
            subprocess.run([sys.executable, str(HERE / "merge_109d.py"), "--out", str(cls.out),
                            "--placeholders", str(Path(cls._tmp.name) / "p.tsv")], check=True, capture_output=True)
        cls.d2r = MG.find_d2r()
        cls.ex, cls.base = ids.excel(cls.out), ids.excel(cls.out) / "base"
        cls.listed = HERE / "placeholders-109d.tsv" if env else Path(cls._tmp.name) / "p.tsv"

    @classmethod
    def tearDownClass(cls):
        if cls._tmp:
            cls._tmp.cleanup()

    def t(self, name):
        return Table(self.ex / f"{name}.txt", ids.KEY.get(name))

    def test_the_two_sets_are_byte_identical(self):
        names = {p.name for p in self.ex.glob("*.txt")}
        self.assertEqual(names, {p.name for p in self.base.glob("*.txt")})
        self.assertEqual(names, {p.name for p in ids.excel(self.d2r).glob("*.txt")})  # no D2R table deleted
        for n in names:
            self.assertEqual((self.ex / n).read_bytes(), (self.base / n).read_bytes(), n)

    def test_no_d2r_column_or_row_is_deleted(self):
        for p in ids.excel(self.d2r).glob("*.txt"):
            o, n = Table(p), Table(self.ex / p.name)
            self.assertTrue(set(o.header) <= set(n.header), p.name)
            self.assertGreaterEqual(len(n.rows), len(o.rows), p.name)

    def test_every_placeholder_is_listed_and_disabled(self):
        lines = [ln.split("\t") for ln in self.listed.read_text("utf-8").splitlines()[1:]]
        self.assertGreater(len(lines), 1000)
        for table_name, num, key, status, why in lines:
            if status != "placeholder" or table_name not in MG.DISABLE:
                continue
            t = self.t(table_name)
            row = t.rows[t.records()[int(num)]]
            for c, v in MG.DISABLE[table_name].items():
                self.assertEqual(row[t.header.index(c)], v, f"{table_name} {key}")

    def test_kept_rows_stay_enabled(self):
        kept = {(t, k) for t, _, k, s, _ in (ln.split("\t") for ln in self.listed.read_text("utf-8").splitlines()[1:])
                if s == "kept"}
        self.assertEqual({k for t, k in kept if t == "misc"}, set(MG.ESSENCES))
        cm = self.t("cubemain")
        out = cm.header.index("output")
        token = [r for r in cm.rows if r[out] == "toa"]
        self.assertEqual([r[cm.header.index("enabled")] for r in token], ["1"])

    def test_hard_coded_columns(self):
        sk = self.t("skills")
        for c in ("DmgSymPerCalc", "EDmgSymPerCalc", "ELenSymPerCalc"):
            self.assertEqual({r[sk.header.index(c)] for r in sk.rows}, {""})
        for r in sk.rows:
            for b in ("MinLevDam", "MaxLevDam", "EMinLev", "EMaxLev"):
                self.assertEqual(r[sk.header.index(f"{b}4")], r[sk.header.index(f"{b}3")])
                self.assertEqual(r[sk.header.index(f"{b}5")], r[sk.header.index(f"{b}3")])
        dl = self.t("difficultylevels")
        for r in dl.rows:
            self.assertEqual([r[dl.header.index(c)] for c in MG.GAMBLE], list(MG.GAMBLE.values()))
        ir = self.t("itemratio")
        for j in MG.cols_like(ir, r"(Unique|Rare|Set|Magic)Min"):
            self.assertEqual({r[j] for r in ir.rows}, {"0"})
        ex = self.t("experience")
        self.assertEqual({r[ex.header.index("ExpRatio")] for r in ex.rows if r[0].isdigit()}, {"1024"})

    def test_essences_still_drop(self):
        tc = self.t("treasureclassex")
        items = [i for i, c in enumerate(tc.header) if c.startswith("Item")]
        got = {r[0]: {r[i] for i in items} for r in tc.rows}
        for boss, code in (("Andariel (H)", "tes"), ("Duriel (H) - Base", "tes"), ("Mephisto (H)", "ceh"),
                           ("Diablo (H)", "bet"), ("Baal (H)", "fed")):
            self.assertIn(code, got[boss], boss)


if __name__ == "__main__":
    unittest.main()
