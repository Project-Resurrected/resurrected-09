"""Tests for the table-diff gate (#57).

Synthetic tests run anywhere. The checks on the real merged tables need the reference installs and D2R's data: set
MERGE_109D_OUT to an existing output folder (the one `python merge/merge_109d.py --out <folder>` wrote, so the test does
not merge again), or the test merges into a temporary folder itself.
"""
import hashlib
import io
import json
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
import installs as M  # noqa: E402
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
        (self.root / "differences.md").write_text(
            "# Differences from 1.09d\n\n| Deviation | Status | Gate | Why |\n|---|---|---|---|\n" + rows, "utf-8")

    def placeholders(self, text):
        (self.root / "placeholders.tsv").write_text("# table\trow\tkey\tstatus\twhy\n" + text, "utf-8")

    def gate(self):
        return G.gate(self.excel("src"), self.excel("mod"), self.excel("d2r"), self.root / "differences.md",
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
        self.dev("| Blood Moor is harder | D2R | `lvlmaze.blood moor.monlvl` | test |\n")
        self.assertTrue(self.gate().ok)

    def test_a_wrong_act_5_monster_fails_even_when_source_and_merge_agree(self):
        """#376: the source numbers were read as absolute on both sides, so the gate passed; it states the names now."""
        names = "Name | mon1 | mon2 | nmon1 | nmon2 | umon1 | umon2 | cmon1"
        right = "Act 5 - Siege 1 | minion1 | deathmauler1 | minion1 | deathmauler1 | minion1 | imp1 | bunny"
        wrong = "Act 5 - Siege 1 | foulcrow3 | deathmauler1 | minion1 | scarab3 | minion1 | imp1 | willowisp3"
        for side in ("src", "mod"):
            self.write(side, "levels", names, right)
            self.write(side, "superuniques", "Superunique | Class", "Pindleskin | reanimatedhorde5", "The Cow King | hellbovine")
        self.assertTrue(self.gate().ok, self.gate().open())
        for side in ("src", "mod"):
            self.write(side, "levels", names, wrong)
            self.write(side, "superuniques", "Superunique | Class", "Pindleskin | skeleton5", "The Cow King | hellbovine")
        self.assertEqual(sorted(self.gate().open()), [
            ("levels.Act 5 - Siege 1.cmon1", "bunny", "willowisp3"), ("levels.Act 5 - Siege 1.mon1", "minion1", "foulcrow3"),
            ("levels.Act 5 - Siege 1.nmon2", "deathmauler1", "scarab3"),
            ("superuniques.Pindleskin.Class", "reanimatedhorde5", "skeleton5")])

    def test_act_5_presets_hold_109ds_places(self):
        """#376: 1.09d has the superuniques of places 38 and 43 the other way round from D2R."""
        d2r = ["1 | gheed"] + [f"5 | place{i}" for i in range(44)]
        d2r[39], d2r[44] = "5 | Threash Socket", "5 | Sharp Tooth Sayer"
        right = [*d2r]
        right[39], right[44] = d2r[44], d2r[39]
        self.same_tables()
        self.write("d2r", "monpreset", "Act | Place", *d2r)
        self.write("mod", "monpreset", "Act | Place", *right)
        self.assertTrue(self.gate().ok, self.gate().open())
        self.write("mod", "monpreset", "Act | Place", *d2r)
        self.assertEqual(self.gate().open(), [("monpreset.5.Place", "Sharp Tooth Sayer", "Threash Socket"),
                                              ("monpreset.5.Place", "Threash Socket", "Sharp Tooth Sayer")])

    def test_placeholder_flags_are_all_checked_and_each_table_is_read_once(self):
        self.write("mod", "misc", "name | code | spawnable", "A | a | 0", "B | b | 1", "C | c | 0")
        self.write("mod", "runes", "Name | complete", "R1 | 0", "R2 | 1")
        listed = [("misc", 0, "a", "placeholder"), ("runes", 1, "R2", "placeholder"), ("misc", 1, "b", "placeholder"),
                  ("misc", 2, "x", "placeholder"), ("misc", 9, "c", "placeholder"), ("runes", 0, "R1", "placeholder")]
        with mock.patch.object(G, "Table", wraps=Table) as read:
            got = G.check_flags(self.excel("mod"), listed)
        self.assertEqual(got, [("runes.r2.complete", "0", "1"), ("misc.b.spawnable", "0", "1"),
                               ("misc.x.*", "listed placeholder row 2", "not at that number"),
                               ("misc.c.*", "listed placeholder row 9", "not at that number")])
        self.assertEqual(read.call_count, 2)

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

    def test_a_column_1_09d_lacks_must_hold_d2rs_cell(self):
        for side in ("mod", "d2r"):
            self.write(side, "lvlmaze", "Name | MonLvl | NumMon", "Rogue Encampment | 1 | 3", "Blood Moor | 2 | 4")
        self.write("src", "lvlmaze", "Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 2")
        self.assertTrue(self.gate().ok, self.gate().open())
        self.write("mod", "lvlmaze", "Name | MonLvl | NumMon", "Rogue Encampment | 1 | 3", "Blood Moor | 2 | 9")
        self.assertEqual(self.gate().open(), [("lvlmaze.blood moor.NumMon", "4", "9")])

    def test_skilldesc_dsc3_cells_must_be_blank(self):
        for side in ("mod", "d2r"):
            self.write(side, "skilldesc", "skilldesc | dsc3line1", "bash | 40", "zeal | 40")
        self.write("src", "skilldesc", "skilldesc", "bash", "zeal")
        self.write("mod", "skilldesc", "skilldesc | dsc3line1", "bash | ", "zeal | 40")
        self.assertEqual(self.gate().open(), [("skilldesc.zeal.dsc3line1", "", "40")])

    def test_a_row_only_1_09d_has_holds_blanks_in_a_column_it_lacks(self):
        self.write("src", "lvlmaze", "Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 2")
        self.write("d2r", "lvlmaze", "Name | MonLvl | NumMon", "Rogue Encampment | 1 | 3")
        self.write("mod", "lvlmaze", "Name | MonLvl | NumMon", "Rogue Encampment | 1 | 3", "Blood Moor | 2 | ")
        self.assertTrue(self.gate().ok, self.gate().open())
        self.write("mod", "lvlmaze", "Name | MonLvl | NumMon", "Rogue Encampment | 1 | 3", "Blood Moor | 2 | 5")
        self.assertEqual(self.gate().open(), [("lvlmaze.blood moor.NumMon", "", "5")])

    def test_a_placeholder_row_must_hold_its_disable_flag(self):
        self.write("src", "monstats", "Id | enabled", "rat | 1")
        self.write("d2r", "monstats", "Id | enabled", "rat | 1", "ghost | 1")
        self.write("mod", "monstats", "Id | enabled", "rat | 1", "ghost | 0")
        self.placeholders("monstats\t1\tghost\tplaceholder\tno 1.09d row; enabled=0\n")
        self.assertTrue(self.gate().ok, self.gate().open())
        self.write("mod", "monstats", "Id | enabled", "rat | 1", "ghost | 1")
        self.assertEqual(self.gate().open(), [("monstats.ghost.enabled", "0", "1")])

    def test_a_table_the_merge_leaves_as_d2rs_must_hold_d2rs_cells(self):
        self.same_tables()
        self.write("d2r", "properties", "code | set1 | val1", "nec | 1 | 2")
        self.write("mod", "properties", "code | set1 | val1", "nec | 1 | 2")
        self.assertTrue(self.gate().ok, self.gate().open())
        self.write("mod", "properties", "code | set1 | val1", "nec | 1 | 9")
        self.assertIn(("properties.nec.val1", "2", "9"), self.gate().open())

    def test_the_two_table_sets_must_hold_the_same_bytes(self):
        out = self.root / "out"
        for sub in ("global/excel", "global/excel/base"):
            (out / sub).mkdir(parents=True)
            (out / sub / "lvlmaze.txt").write_bytes(table("Name | MonLvl", "A | 1"))
        self.assertEqual(G.check_sets(out), [])
        (out / "global/excel/base/lvlmaze.txt").write_bytes(table("Name | MonLvl", "A | 2"))
        self.assertEqual([k for k, *_ in G.check_sets(out)], ["lvlmaze.*.*"])


class StatedValues(unittest.TestCase):
    """The charm check (#61), which states its expected values in the gate."""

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


    PARENTS = ("itemtype | code | equiv1 | equiv2", "Spear | spea | sppl | ", "Polearm | pole | sppl | ",
               "Sword | swor | blde | ", "Knife | knif | blde | ", "Bow Quiver | bowq | misl | seco",
               "Xbow Quiver | xboq | misl | seco")

    def test_d2r_item_type_parents_pass(self):
        self.assertEqual(self.check(G.check_item_type_parents, itemtypes=self.PARENTS), [])

    def test_a_spear_under_mele_instead_of_sppl_fails(self):
        rows = (self.PARENTS[0], "Spear | spea | mele | ", *self.PARENTS[2:])
        got = self.check(G.check_item_type_parents, itemtypes=rows)
        self.assertEqual(got, [("itemtypes.spea.equiv1", "sppl", "mele")])

    def test_a_blank_quiver_equiv2_and_a_missing_row_fail(self):
        rows = (*self.PARENTS[:5], "Bow Quiver | bowq | misl | ")
        got = self.check(G.check_item_type_parents, itemtypes=rows)
        self.assertEqual([k for k, *_ in got], ["itemtypes.bowq.equiv2", "itemtypes.xboq.equiv2"])
        self.assertEqual(got[1][2], "no row")

    def test_an_enabled_monster_skill_without_a_mode_fails(self):
        rows = ("Id | enabled | Skill1 | Sk1mode", "andariel | 1 | AndyPoisonBolt | ", "diablo | 1 | DiabLight | SC",
                "trap-firebolt | 1 | Nest | ", "ghost | 0 | Nest | ", "rat | 1 |  | ")
        got = self.check(G.check_skill_modes, monstats=rows)
        self.assertEqual([k for k, *_ in got], ["monstats.andariel.sk1mode"])

    def monster_modes(self, mode, listed=""):
        """The open differences of a gate run where 1.09d leaves Diablo's Sk4mode blank, D2R has S3 and the merge `mode`."""
        head = "Id | AI | enabled | Skill4 | Sk4mode"
        with tempfile.TemporaryDirectory() as tmp:
            sides = {s: Path(tmp) / s / "global" / "excel" for s in ("src", "mod", "d2r")}
            for (side, folder), cell in zip(sides.items(), ("", mode, "S3")):
                folder.mkdir(parents=True)
                (folder / "monstats.txt").write_bytes(table(head, f"diablo | Diablo | 1 | DiabWall | {cell}"))
            dev, ph = Path(tmp) / "differences.md", Path(tmp) / "placeholders.tsv"
            dev.write_text("| Deviation | Status | Gate | Why |\n|---|---|---|---|\n" + listed, "utf-8")
            ph.write_text("", "utf-8")
            rep = G.gate(sides["src"], sides["mod"], sides["d2r"], dev, placeholders=ph, lists={}, id_map={})
            return [d for d in rep.open() if d[0].endswith("mode")]

    def test_the_gate_wants_the_stated_cast_mode(self):
        self.assertEqual(self.monster_modes("S1"), [])  # 1.09d's
        self.assertEqual(self.monster_modes("S3"), [("monstats.0.Sk4mode", "", "S3")])  # D2R's

    def test_no_differences_line_covers_a_blank_cast_mode(self):
        listed = "| modes | D2R | `monstats.*.sk?mode` | test |\n"
        self.assertEqual(self.monster_modes("", listed), [("monstats.diablo.sk4mode", "a cast mode", "")])


    def hire_unmapped(self, cells):
        """check_unmapped on hireling tables whose rows are (Id, Class) with the merged equivalentcharclass `cells`."""
        head_src, head_mod = "Hireling | Version | Id | Class", "Hireling | Version | Id | Class | equivalentcharclass"
        rows = [(f"Merc | 100 | {i} | {c}", f"Merc | 100 | {i} | {c} | {cell}") for i, (c, cell) in enumerate(cells)]
        with tempfile.TemporaryDirectory() as tmp:
            for name, h, r in (("src", head_src, [a for a, _ in rows]), ("mod", head_mod, [b for _, b in rows]),
                               ("d2r", head_mod, [b if c not in (338, 359) else b.rsplit("|", 1)[0] + "| " for (c, _), (_, b) in zip(cells, rows)])):
                (Path(tmp) / f"{name}.txt").write_bytes(table(h, *r))
            t = {n: Table(Path(tmp) / f"{n}.txt", ids.KEY.get("hireling")) for n in ("src", "mod", "d2r")}
            return G.check_unmapped("hireling", t["src"], t["mod"], t["d2r"], {}, None)

    def test_hire_class_skill_bonus_cells_pass(self):
        got = self.hire_unmapped([(338, "pal"), (359, "sor"), (359, "sor"), (271, "ama"), (560, "bar")])
        self.assertEqual([k for k, *_ in got if k.endswith("equivalentcharclass")], [])

    def test_a_blank_or_wrong_class_on_338_and_359_fails(self):
        got = self.hire_unmapped([(338, ""), (359, "pal"), (271, "ama")])
        self.assertEqual([(w, g) for k, w, g in got if k.endswith("equivalentcharclass")], [("pal", ""), ("sor", "pal")])


class Absentee(unittest.TestCase):
    """#49: the owner-in-town cells are blank on the listed missiles and D2R's everywhere else."""

    def unmapped(self, *rows):
        with tempfile.TemporaryDirectory() as tmp:
            def make(name, lines):
                (Path(tmp) / name).write_bytes(table(*lines))
                return Table(Path(tmp) / name, None)

            head = "Missile | SrcTown | CltSrcTown | Town"
            src = make("src.txt", ["Missile"] + [r.split("|")[0] for r, _ in rows])
            d2r = make("d2r.txt", [head] + [d for _, d in rows])
            mod = make("mod.txt", [head] + [m for m, _ in rows])
            return [(k, w, g) for k, w, g in G.check_unmapped("missiles", src, mod, d2r, {}, None) if "Town" in k]

    def test_blank_on_the_listed_missiles_passes(self):
        self.assertEqual(self.unmapped(("firewall | | |", "firewall | 1 | 12 |"),
                                       ("erruption center | | |", "erruption center | | 1 |"),
                                       ("diablight | | | 1", "diablight | | | 1")), [])

    def test_a_kept_cell_or_another_blanked_one_fails(self):
        got = self.unmapped(("firewall | 1 | |", "firewall | 1 | 12 |"),
                            ("vampiremeteorfire | | 12 |", "vampiremeteorfire | 1 | 12 |"))
        self.assertEqual([(w, g) for _, w, g in got], [("", "1"), ("1", "")])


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
        self.assertIn("does not match the 1.09d baseline", err.getvalue())


class PatchedTables(unittest.TestCase):
    """The second pass (#144): the tables after patches/ against the merge output, by the differences list."""

    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.out = self.root / "out"
        self.excel = self.out / "global" / "excel"
        (self.excel / "base").mkdir(parents=True)
        for d in (self.excel, self.excel / "base"):
            (d / "lvlmaze.txt").write_bytes(table("Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 2"))
        (self.root / "patches").mkdir()
        self.dev("")

    def tearDown(self):
        self._tmp.cleanup()

    def dev(self, rows):
        (self.root / "differences.md").write_text(
            "# Differences from 1.09d\n\n| Deviation | Status | Gate | Why |\n|---|---|---|---|\n" + rows, "utf-8")

    def patch(self, *ops):
        (self.root / "patches" / "1-test.json").write_text(json.dumps({"about": "t", "ops": list(ops)}), "utf-8")

    def second_pass(self, built=None):
        return G.check_patches(self.out, self.root / "patches", built, deviation_list=self.root / "differences.md")

    SET = {"op": "set", "table": "lvlmaze", "key": "Blood Moor", "set": {"MonLvl": 9}}

    def test_no_patch_changes_nothing(self):
        self.patch({"op": "json", "file": "x.json", "path": ["a"], "value": 1})
        self.assertEqual(self.second_pass().open, [])

    def test_a_patch_changing_a_gameplay_cell_with_no_pattern_fails(self):
        self.patch(self.SET)
        res = self.second_pass()
        self.assertEqual(res.open, [("lvlmaze.Blood Moor.MonLvl", "2", "9")] * 2)  # excel/ and excel/base/

    def test_a_patch_changing_a_cell_a_pattern_names_passes(self):
        self.patch(self.SET)
        self.dev("| Blood Moor is harder | D2R | `lvlmaze.blood moor.monlvl` | test |\n")
        res = self.second_pass()
        self.assertEqual((res.open, res.covered), ([], 2))

    def test_a_pattern_for_another_cell_does_not_cover_it(self):
        self.patch(self.SET)
        self.dev("| Other | D2R | `lvlmaze.rogue encampment.monlvl` | test |\n")
        self.assertEqual(len(self.second_pass().open), 2)

    def test_a_skill_that_would_hit_without_weapon_damage_fails_whatever_the_list_says(self):
        rows = ("Impale | 7 | 0", "Bash | 32 | 0", "Vengeance | 35 | 128")  # Bash's function takes 0 as 128
        (self.excel / "skills.txt").write_bytes(table("skill | srvstfunc | SrcDam", *rows))
        self.dev("| Impale | D2R | `skills.impale.srcdam` | test |\n")
        self.patch()
        self.assertEqual(self.second_pass().open, [("skills.impale.srcdam", "weapon damage", "0")])
        self.patch({"op": "set", "table": "skills", "key": "Impale", "set": {"SrcDam": 128}})
        self.assertEqual(self.second_pass().open, [])

    def test_a_bank_option_limits_the_change_to_that_bank(self):
        self.patch({**self.SET, "bank": "base"})
        self.assertEqual(len(self.second_pass().open), 1)

    def test_a_set_that_finds_no_row_fails(self):
        self.patch({**self.SET, "key": "Nowhere"})
        with self.assertRaisesRegex(diff.GateError, "no row .Nowhere."):
            self.second_pass()

    def test_a_delete_row_op_runs_through_modkit(self):
        self.patch({"op": "delete_row", "table": "lvlmaze", "key": "Blood Moor"})
        self.assertEqual([k for k, *_ in self.second_pass().open], ["lvlmaze.*.+rows"] * 2)

    def test_a_skill_op_is_not_skipped(self):  # it edits skills, skilldesc, missiles and states
        self.patch({"op": "skill", "name": "Frost Lance", "clone": "Ice Bolt", "skills": {"mindam": 99}})
        with self.assertRaisesRegex(diff.GateError, "skill op is not modelled.*--built"):
            self.second_pass()

    def test_an_op_the_gate_does_not_know_is_not_skipped(self):
        self.patch({"op": "next_modkit_op"})
        with self.assertRaisesRegex(diff.GateError, "next_modkit_op op is not modelled"):
            self.second_pass()

    def test_a_copy_onto_an_excel_table_is_not_skipped(self):  # finish() writes blobs after the tables
        self.patch({"op": "copy", "from": "assets/lvlmaze.txt", "to": "data/global/excel/lvlmaze.txt"})
        with self.assertRaisesRegex(diff.GateError, "copy op is not modelled.*--built"):
            self.second_pass()

    def test_a_layout_aimed_at_an_excel_table_is_not_skipped(self):  # `file` under data/ is used as given
        self.patch({"op": "layout", "file": "data/global/excel/lvlmaze.txt", "replace": [["Blood Moor	2", "Blood Moor	99"]]})
        with self.assertRaisesRegex(diff.GateError, "layout op is not modelled.*--built"):
            self.second_pass()

    def test_a_copy_and_a_layout_off_the_tables_are_skipped(self):
        self.patch({"op": "copy", "from": "assets/x.flac", "to": "data/hd/global/sfx/x.flac"},
                   {"op": "layout", "file": "bankexpansionlayouthd.json", "replace": [["a", "b"]]})
        self.assertEqual(self.second_pass().open, [])

    ZONES = {"zones": [{"on": True, "tiers": 5}]}
    OFF = {"op": "json", "file": "data/hd/global/excel/zones.json", "path": ["zones", 0, "on"], "value": False}

    def zones(self, root, doc):
        (root / "hd" / "global" / "excel").mkdir(parents=True)
        (root / "hd" / "global" / "excel" / "zones.json").write_text(json.dumps(doc), "utf-8")

    def test_a_json_change_passes_only_when_a_pattern_names_it(self):
        self.zones(self.out, self.ZONES)
        self.patch(self.OFF)
        self.assertEqual(self.second_pass().open, [("zones.zones.0.on", "true", "false")])
        self.dev("| zones off | 1.09d | `zones.zones.*.on` | x |\n")
        res = self.second_pass()
        self.assertEqual((res.open, res.covered), ([], 1))

    def test_a_removed_key_and_another_list_length_are_not_covered_by_a_value_pattern(self):
        self.zones(self.out, self.ZONES)
        self.dev("| zones off | 1.09d | `zones.zones.*.on` | x |\n")
        self.patch({**self.OFF, "path": ["zones"], "value": []})
        self.assertEqual([k for k, *_ in self.second_pass().open], ["zones.zones.+len"])
        self.patch({**self.OFF, "path": ["zones", 0], "value": {"tiers": 5}})
        self.assertEqual([k for k, *_ in self.second_pass().open], ["zones.zones.0.on.-key"])
        self.patch({**self.OFF, "path": ["zones", 0, "new"], "value": 1})
        self.assertEqual([k for k, *_ in self.second_pass().open], ["zones.zones.0.new.+key"])

    def test_a_patched_json_with_no_source_stops_the_gate(self):
        self.patch(self.OFF)
        with self.assertRaisesRegex(diff.GateError, "no source data/hd/global/excel/zones.json"):
            self.second_pass()

    def test_the_build_outputs_json_is_compared_with_the_source(self):
        self.zones(self.out, self.ZONES)
        built = self.root / "built" / "global" / "excel"
        shutil.copytree(self.excel, built)
        self.zones(self.root / "built", {"zones": [{"on": True, "tiers": 0}]})
        self.patch(self.OFF)
        self.assertEqual(self.second_pass(built).open, [("zones.zones.0.tiers", "5", "0")])

    def test_the_skill_op_is_gated_through_the_build_output(self):
        built = self.root / "built"
        shutil.copytree(self.excel, built)
        self.patch({"op": "skill", "name": "Frost Lance", "clone": "Ice Bolt"})
        (built / "lvlmaze.txt").write_bytes(table("Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 99"))
        self.assertEqual(self.second_pass(built).open, [("lvlmaze.Blood Moor.MonLvl", "2", "99")])

    def put(self, name, *rows):
        for d in (self.excel, self.excel / "base"):
            (d / f"{name}.txt").write_bytes(table(*rows))

    def test_where_compares_case_insensitively_as_modkit_does(self):
        self.put("weapons", "name | type | mindam", "Hand Axe | AXE | 3", "Axe | axe | 4", "Club | club | 5")
        self.patch({"op": "set", "table": "weapons", "where": {"type": "Axe"}, "set": {"mindam": 7}})
        self.assertEqual(sorted(k for k, *_ in self.second_pass().open),
                         ["weapons.Axe.mindam"] * 2 + ["weapons.Hand Axe.mindam"] * 2)

    def test_where_skips_expansion_rows(self):
        self.put("weapons", "name | type | mindam", "Expansion | | ", "Stick | | 1", "Club | club | 5")
        self.patch({"op": "set", "table": "weapons", "where": {"type": ""}, "set": {"mindam": 7}})
        self.assertEqual(sorted(k for k, *_ in self.second_pass().open), ["weapons.Stick.mindam"] * 2)

    def test_a_formula_value_is_written_as_modkit_writes_it(self):
        self.patch({"op": "set", "table": "lvlmaze", "key": "Blood Moor", "set": {"MonLvl": "x*-5"}})
        self.assertEqual(self.second_pass().open[0], ("lvlmaze.Blood Moor.MonLvl", "2", "x*(0-5)"))

    def test_bool_and_none_values_are_written_as_modkit_writes_them(self):
        self.patch({"op": "set", "table": "lvlmaze", "key": "Blood Moor", "bank": "excel", "set": {"MonLvl": True}},
                   {"op": "set", "table": "lvlmaze", "key": "Rogue Encampment", "bank": "excel", "set": {"MonLvl": None}})
        self.assertEqual(sorted(self.second_pass().open),
                         [("lvlmaze.Blood Moor.MonLvl", "2", "1"), ("lvlmaze.Rogue Encampment.MonLvl", "1", "")])

    def test_a_bare_list_patch_is_read(self):
        (self.root / "patches" / "1-test.json").write_text(json.dumps([self.SET]), "utf-8")
        self.assertEqual(len(self.second_pass().open), 2)

    def test_an_unknown_column_is_a_gate_error(self):
        self.patch({**self.SET, "set": {"NoSuchColumn": 1}})
        with self.assertRaisesRegex(diff.GateError, "no column"):
            self.second_pass()

    def test_a_table_the_build_lacks_is_reported(self):
        built = self.root / "built"
        shutil.copytree(self.excel, built)
        (built / "lvlmaze.txt").unlink()
        self.assertEqual(self.second_pass(built).open, [("lvlmaze.*.+table", "merged only", "missing from the build")])

    def test_the_build_output_is_compared_as_it_stands(self):
        built = self.root / "built"
        shutil.copytree(self.excel, built)
        self.assertEqual(self.second_pass(built).open, [])
        (built / "lvlmaze.txt").write_bytes(table("Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 7"))
        self.assertEqual(self.second_pass(built).open, [("lvlmaze.Blood Moor.MonLvl", "2", "7")])
        (built / "lvlmaze.txt").write_bytes(table("Name | MonLvl", "Rogue Encampment | 1"))
        self.assertEqual([k for k, *_ in self.second_pass(built).open], ["lvlmaze.*.+rows"])

    def test_the_table_filter_applies_to_the_second_pass(self):
        built = self.root / "built"
        shutil.copytree(self.excel, built)
        (built / "lvlmaze.txt").write_bytes(table("Name | MonLvl", "Rogue Encampment | 1", "Blood Moor | 7"))
        res = G.check_patches(self.out, self.root / "patches", built, lambda t: t != "lvlmaze",
                              self.root / "differences.md")
        self.assertEqual(res.open, [])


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
        G.verify_install(G.BASELINE, M.I109)

    def test_the_real_patches_pass_on_the_tables_they_build(self):
        res = [r for r in self.report.results if r.table == "(tables after patches/)"]
        self.assertEqual(len(res), 1)
        self.assertEqual(res[0].open, [])
        self.assertGreater(res[0].covered, 0)  # patch 127's Bank Page rows

    def test_the_354_patch_states_1_09d_numbers(self):
        """Life of special monsters, the Fire Enchanted explosion, potions and MonProp on the built tables, both banks."""
        excel = Path(self._tmp.name) / "patched"
        shutil.copytree(ids.excel(self.out), excel)
        G.apply_table_ops(excel, HERE.parent / "patches")
        for bank in (excel, excel / "base"):
            def col(name, column):
                t = Table(bank / f"{name}.txt", None)
                return t, t.header.index(column)
            t, j = col("monumod", "constants")
            got = [int(r[j] or 0) for r in t.rows[1:34]]
            self.assertEqual(got[:9], [100] * 3 + [300] * 3 + [700] * 3)  # minions x2, champions x4, uniques x8
            self.assertEqual(got[9:], [70, 35, 0, 70, 0, 70, 0, 0, 0, 0, 0, 0, 10, 6, 6, 22, 14, 12, 50, 32, 28, 108, 70, 60])
            t, j = col("difficultylevels", "MonsterFireEnchantExplosionDamagePercent")
            self.assertEqual([r[j] for r in t.rows], ["400", "74", "50"])
            t, j = col("misc", "calc1")
            code, desc = t.header.index("code"), t.header.index("spelldesccalc")
            cells = {r[code]: (r[j], r[desc]) for r in t.rows}
            for kind, amounts in (("hp", (30, 50, 80, 120, 200)), ("mp", (20, 40, 60, 80, 100))):
                self.assertEqual([cells[f"{kind}{i}"] for i in range(1, 6)], [(str(a), str(a)) for a in amounts])
            for c in ("yps", "wms"):
                row = next(r for r in t.rows if r[code] == c)
                self.assertEqual([row[t.header.index(x)] for x in ("stat1", "calc1", "stat2", "calc2")], [""] * 4)
            t, j = col("monstats", "MonProp")
            left = {r[0] for r in t.rows if r[j]}
            self.assertFalse(left & {"mephisto", "bloodraven", "baalhighpriest", "blunderbore1", "councilmember1"}, left)

    def test_the_missile_element_patch_states_1_09d_cells(self):
        """The missile cells D2R's hit and damage functions read, on the built tables, both banks (#354)."""
        want = {
            "fireball": {"EType": "fire", "Skill": "Fire Ball"},
            "immolationarrow": {"EType": "fire"},
            "glacialspike": {"EType": "frze"},
            "firearrow": {"EType": "fire", "DmgCalc1": "dl12", "dParam1": "50", "dParam2": "0"},  # half, at every level
            "magicarrow": {"EType": ""},  # no conversion
            "coldarrow": {"EType": ""},
            "blessedhammer": {"EType": "mag", "dParam1": "50", "dParam2": "0"},  # +50% to undead, not to demons
            "lightningjavelin": {"pSrvDmgFunc": "", "Skill": "Lightning Bolt"},
            "explodingarrow": {"Skill": "", "SrcDamage": "128"},  # the fire comes from its explosion alone
            "explodingarrowexp2": {"Skill": "Exploding Arrow", "EType": "fire", "sHitPar1": "3"},  # the radius
            "holybolt": {"sHitPar2": "1", "sHitPar3": "3", "cHitPar2": "1", "cHitPar3": "3"},  # undead only, and it stops there; server and client
            "fistoftheheavensbolt": {"sHitPar2": "1", "sHitPar3": "3", "cHitPar2": "1", "cHitPar3": "3"},
        }
        excel = Path(self._tmp.name) / "patched-missiles"
        shutil.copytree(ids.excel(self.out), excel)
        G.apply_table_ops(excel, HERE.parent / "patches")
        for bank in (excel, excel / "base"):
            t = Table(bank / "missiles.txt", None)
            rows = {r[0].lower(): r for r in t.rows}
            for missile, cells in want.items():
                self.assertEqual({c: rows[missile][t.header.index(c)] for c in cells}, cells, missile)

    def test_the_354_audit_patch_states_1_09d_cells(self):
        """Start item skills, the Experience Shrine and the crow nests, on the built tables, both banks (#354)."""
        want = {
            ("charstats", "Sorceress"): {"StartSkill": "fire bolt"},
            ("charstats", "Necromancer"): {"StartSkill": "raise skeleton"},
            **{("charstats", c): {"StartSkill": ""} for c in ("Amazon", "Paladin", "Barbarian", "Druid", "Assassin")},
            ("shrines", "Experience Shrine"): {"Arg0": "50"},
            ("levels", "Act 1 - Wilderness 3"): {"mon3": "crownest1", "nmon3": "crownest1", "umon3": "foulcrow1"},
            ("levels", "Act 1 - Wilderness 5"): {"mon2": "crownest2", "nmon2": "crownest2", "umon2": "foulcrow2"},
            ("levels", "Act 2 - Desert 3"): {"mon1": "crownest3", "nmon1": "crownest3", "umon1": "foulcrow3"},
            **{("monstats", f"crownest{n}"): {"Rarity": "1", "placespawn": "1", "spawn": f"foulcrow{n}"} for n in (1, 2, 3)},
        }
        excel = Path(self._tmp.name) / "patched-audit"
        shutil.copytree(ids.excel(self.out), excel)
        G.apply_table_ops(excel, HERE.parent / "patches")
        for bank in (excel, excel / "base"):
            for (table, key), cells in want.items():
                t = Table(bank / f"{table}.txt", None)
                row = next(r for r in t.rows if r[0] == key)
                self.assertEqual({c: row[t.header.index(c)] for c in cells}, cells, (table, key))

    def test_a_monumod_cell_the_354_patch_leaves_alone_is_open(self):
        """The champion chance (20), a bonus cell that is D2R's own and the cells past them (curse chance, Herald missile)."""
        for key in ("none", "champion", "ai_after_death", "shatter_on_death", "ghostly"):
            with self.subTest(key), tempfile.TemporaryDirectory() as tmp:
                op = {"op": "set", "table": "monumod", "key": key, "set": {"constants": 90}}
                (Path(tmp) / "1.json").write_text(json.dumps({"about": "t", "ops": [op]}), "utf-8")
                res = G.check_patches(self.out, Path(tmp), None, lambda t: t == "monumod")
                self.assertEqual([k for k, *_ in res.open], [f"monumod.{key}.constants"] * 2)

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
        self.assertIn("misc.*.+rows", [k for k, *_ in rep.open()])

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
        ("properties", "code", "fire-min", "stat1", lambda v: "coldmindam"),
        ("monstats2", "Id", "cain2", "A2mv", lambda v: "31"),
        # #119: the 13 gameplay changes in columns 1.09d has no column for that #115's review found passing
        ("itemstatcost", "Stat", "item_extra_charges", "Save Bits", lambda v: "13"),
        ("itemstatcost", "Stat", "item_thorns_perlevel", "Save Bits", lambda v: "12"),
        ("itemstatcost", "Stat", "item_damage_demon_perlevel", "op base", lambda v: "strength"),
        ("properties", "code", "nec", "val1", lambda v: "9"),
        ("properties", "code", "ass", "val1", lambda v: "13"),
        ("properties", "code", "color", "set1", lambda v: "8"),
        ("skills", "skill", "Dopplezon", "srvdofunc", lambda v: "22"),
        ("skills", "skill", "Summon Fenris", "passivestat1", lambda v: "strength"),
        ("missiles", "Missile", "vines trail", "pSrvHitFunc", lambda v: "23"),
        ("missiles", "Missile", "moltenboulder", "SubMissile1", lambda v: "firebolt"),
        ("monstats", "Id", "turret2", "AI", lambda v: "Zombie"),
        ("monstats", "Id", "tentaclehead3", "minion1", lambda v: "skeleton1"),
        ("levels", "Name", "Act 2 - Sewer 1 B", "NumMon", lambda v: "10"),
        # #119: the flag that makes a placeholder row a placeholder
        ("runes", "Name", "Runeword174", "complete", lambda v: "1"),
        ("uniqueitems", "index", "Cranebeak", "spawnable", lambda v: "1"),
        ("uniqueitems", "index", "Cranebeak", "disabled", lambda v: "0"),
        ("setitems", "index", "Warlord's Conquest", "disabled", lambda v: "0"),
        ("monstats", "Id", "batdemon6", "enabled", lambda v: "1"),
        # #119: the merge's deliberate writes in those columns
        ("skills", "skill", "Fire Bolt", "DmgSymPerCalc", lambda v: "skill('Fire Ball'.blvl)"),
        ("skills", "skill", "Guided Arrow", "calc1", lambda v: "ln34 + (skill('Multiple Shot'.blvl)*par8)"),
        ("missiles", "Missile", "immolationfire", "EDmgSymPerCalc", lambda v: "5"),
        ("experience", "Level", "75", "ExpRatio", lambda v: "512"),
        ("experience", "Level", "91", "ExpRatio", lambda v: "1024"),
        ("hireling", None, None, "resurrectcostdivisor", lambda v: "2"),
        ("levels", "Name", "Act 1 - Wilderness 2", "MonUMin(N)", lambda v: "1"),
        ("levels", "Name", "Act 1 - Wilderness 2", "MonUMax(H)", lambda v: "2"),
        ("difficultylevels", None, None, "GambleRare", lambda v: "10000"),
        ("difficultylevels", None, None, "GambleUnique", lambda v: "50"),
        # #354: the odds of a better base, and D2R-only columns that played differently from 1.09d
        ("difficultylevels", None, None, "GambleUber", lambda v: "90"),
        ("difficultylevels", None, None, "GambleUltra", lambda v: "33"),
        ("monstats", "Id", "fallen1", "coldeffect", lambda v: "50"),
        ("monstats", "Id", "fallen1", "coldeffect(H)", lambda v: "-25"),
        ("monstats", "Id", "willowisp1", "El2Type", lambda v: "ltng"),
        ("lvlmaze", "Name", "Act 3 - Mephisto 2", "Rooms(H)", lambda v: "48"),
        ("weapons", "code", "hax", "HratliMagicLvl", lambda v: "255"),
        ("monstats", "Id", "skeleton1", "Drain", lambda v: "100"),
        ("monstats", "Id", "skeleton1", "Drain(H)", lambda v: "100"),
        ("itemstatcost", "Stat", "item_healafterkill", "itemevent1", lambda v: "kill"),
        # #114: the skill cells the gate states itself, and the stats collapsed onto D2R's
        ("skills", "skill", "Energy Shield", "calc1", lambda v: "min(edmn,95)"),
        ("skills", "skill", "Energy Shield", "calc2", lambda v: "par5-skill('Telekinesis'.blvl)"),
        ("skills", "skill", "Energy Shield", "Param5", lambda v: "8"),
        ("skills", "skill", "Valkyrie", "aurastat1", lambda v: "strength"),
        ("skills", "skill", "Valkyrie", "aurastatcalc1", lambda v: "lvl * par2"),
        ("skills", "skill", "Valkyrie", "aurastat2", lambda v: "dexterity"),
        ("skills", "skill", "Valkyrie", "aurastatcalc2", lambda v: "lvl * par4"),
        ("skills", "skill", "Valkyrie", "passivestat1", lambda v: "item_armor_percent"),
        ("skills", "skill", "Valkyrie", "passivestat2", lambda v: "tohit"),
        ("skills", "skill", "Valkyrie", "passivecalc2", lambda v: "toht"),
        ("skills", "skill", "Valkyrie", "aurastat3", lambda v: "fireresist"),
        ("skills", "skill", "Valkyrie", "aurastatcalc6", lambda v: "min(lvl*2,85)"),
        ("skilldesc", "skilldesc", "energy shield", "desccalca2", lambda v: "min(edmn,95)"),
        # #172: Cold Mastery's percent
        ("skills", "skill", "Cold Mastery", "passivecalc1", lambda v: "ln12"),
        ("skills", "skill", "Cold Mastery", "calc1", lambda v: "ln12"),
        ("skilldesc", "skilldesc", "cold mastery", "desccalca1", lambda v: "ln12"),
        # #32: shapeshift switching goes through human form
        ("skills", "skill", "Wearwolf", "Param12", lambda v: "1"),
        ("skills", "skill", "Wearbear", "Param12", lambda v: "1"),
        # #188: form codes, not states rows
        ("skills", "skill", "Feral Rage", "State1", lambda v: "freeze"),
        ("skills", "skill", "Maul", "State1", lambda v: "poison"),
        ("skills", "skill", "Fire Claws", "State2", lambda v: "poison"),
        ("skills", "skill", "Hunger", "State1", lambda v: "freeze"),
        ("skills", "skill", "Wearwolf", "State2", lambda v: "freeze"),
        ("skills", "skill", "Attack", "State3", lambda v: "poison"),
        # #33: Conviction's cap and Lower Resist's missing magic resist
        ("skills", "skill", "Conviction", "aurastatcalc2", lambda v: "-min(ln34,150)"),
        ("skills", "skill", "Conviction", "aurastatcalc3", lambda v: "-min(ln34,150)"),
        ("skills", "skill", "Conviction", "aurastatcalc4", lambda v: "-min(ln34,150)"),
        ("skills", "skill", "Lower Resist", "aurastat5", lambda v: ""),
        ("skills", "skill", "Lower Resist", "aurastatcalc5", lambda v: ""),
        # #44: the trap sentries' copied passives
        ("skills", "skill", "Charged Bolt Sentry", "passivestat3", lambda v: "passive_ltng_mastery"),
        ("skills", "skill", "Wake of Fire Sentry", "passivecalc1", lambda v: "stat('item_pierce_fire_immunity'.accr)"),
        ("skills", "skill", "Lightning Sentry", "passivestat2", lambda v: "passive_ltng_pierce"),
        ("skills", "skill", "Inferno Sentry", "passivestat3", lambda v: "passive_fire_mastery"),
        ("skills", "skill", "Death Sentry", "passivestat7", lambda v: "passive_fire_mastery"),
        ("skills", "skill", "Death Sentry", "passivecalc6", lambda v: "stat('passive_ltng_mastery'.accr)"),
        # #192: Blade Sentinel's list (skill function 44 reaches the same copy)
        ("skills", "skill", "Blade Sentinel", "passivestat1", lambda v: "tohit"),
        ("skills", "skill", "Blade Sentinel", "passivecalc1", lambda v: "lvl*5"),
        ("skills", "skill", "Blade Sentinel", "passivestat2", lambda v: "item_pierce_damage_immunity"),
        ("skills", "skill", "Blade Sentinel", "passivestat14", lambda v: "passive_pois_pierce"),
        ("skilldesc", "skilldesc", "bone armor", "desccalca2", lambda v: "(ln12 + (skill('Bone Wall'.blvl) + 0) * par8)"),
        ("itemstatcost", "Stat", "item_addclassskills", "Save Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_singleskill", "Save Param Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_elemskill", "Save Bits", lambda v: str(int(v) + 1)),
        ("itemstatcost", "Stat", "item_addskill_tab", "Save Param Bits", lambda v: str(int(v) + 1)),
        # #39: one shared casting delay: globaldelay is 1.09d's Delay, localdelay is clear
        ("skills", "skill", "Blizzard", "globaldelay", lambda v: "46"),
        ("skills", "skill", "Blizzard", "localdelay", lambda v: "45"),
        ("skills", "skill", "Meteor", "globaldelay", lambda v: ""),
        ("skills", "skill", "Wearwolf", "globaldelay", lambda v: "0"),
        ("skills", "skill", "Wearbear", "localdelay", lambda v: "25"),
        ("skills", "skill", "Fire Bolt", "globaldelay", lambda v: "15"),
        # #124: the appended armor row holds D2R's `neg` values in D2R's own columns
        *(("armor", "code", "nec", c, lambda v: "5") for c in ("reqdex", "ShowLevel", "Transmogrify", "TMogType",
                                                              "dropsfxframe", "HratliMagicLvl", "PermStoreItem")),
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
                    src_root, lists, id_map, steal = self.prepared
                    rep = G.gate(ids.excel(src_root), ids.excel(copy), ids.excel(self.d2r), G.DEVIATIONS, lists=lists,
                                 id_map=id_map, steal=steal, select=lambda x: x == table_name)
                finally:
                    path.write_bytes(original)
                self.assertFalse(rep.ok, f"{table_name}.{row_key}.{column} {old!r} -> {row[j]!r} passed")
                shown = {"localdelay": "delay"}.get(column.lower(), column.lower())  # the gate names the 1.09d column
                self.assertTrue(any(k.lower().endswith("." + shown) and k.lower().startswith(table_name + ".")
                                    for k, *_ in rep.open()), rep.open())

    def test_a_change_in_a_column_1_09d_lacks_fails_in_every_merged_table(self):
        """One cell of an unmapped column, on a row D2R also has, in each merged table that has such a column."""
        src_root, lists, id_map, steal = self.prepared
        copy = Path(self._tmp.name) / "unmapped"
        shutil.copytree(self.out, copy)
        placeholder_rows = {(t, n) for t, n, _, s in G.read_placeholders(G.PLACEHOLDERS) if s == "placeholder"}
        covered = set()
        for p in sorted(ids.excel(self.out).glob("*.txt")):
            name = p.stem
            if name in MG.SHIP_D2R or name == "gamble" or not (ids.excel(src_root) / p.name).is_file():
                continue
            st, dt = Table(ids.excel(src_root) / p.name, ids.KEY.get(name)), Table(ids.excel(self.d2r) / p.name, ids.KEY.get(name))
            path = ids.excel(copy) / p.name
            original = path.read_bytes()
            mt = Table(path, ids.KEY.get(name))
            cmap = ids.source_columns(name, st.header, mt.header)
            cols = [j for j, k in enumerate(cmap) if k is None and mt.header[j] and not mt.header[j].startswith("*")]
            if not cols:
                continue
            row = next(r for r, theirs, n in G.paired(name, mt, dt) if theirs is not None and (name, n) not in placeholder_rows)
            j = cols[0]
            old, row[j] = row[j], row[j] + "7"
            with self.subTest(f"{name}.{mt.header[j]}"):
                path.write_bytes(mt.text().encode("latin-1"))
                try:
                    rep = G.gate(ids.excel(src_root), ids.excel(copy), ids.excel(self.d2r), G.DEVIATIONS, lists=lists,
                                 id_map=id_map, steal=steal, select=lambda x: x == name)
                finally:
                    path.write_bytes(original)
                self.assertIn((f"{name}.{G.label(mt, row)}.{mt.header[j]}", old, row[j]), rep.open())
            covered.add(name)
        self.assertGreaterEqual(len(covered), 30)
        self.assertLessEqual({"skills", "missiles", "monstats", "itemstatcost", "levels", "hireling", "uniqueitems",
                              "setitems", "experience", "difficultylevels", "cubemain"}, covered)

    def test_a_1_09d_only_item_row_with_a_blank_name_string_fails(self):
        """armor.nec (Hellspawn Skull) is a droppable item only 1.09d has: its namestr is its code, never blank (#119)."""
        src_root, lists, id_map, steal = self.prepared
        copy = Path(self._tmp.name) / "namestr"
        shutil.copytree(self.out, copy)
        for name in ("armor", "weapons", "misc"):  # the merge fills it on each appended row; a blank is the bug
            path = ids.excel(copy) / f"{name}.txt"
            original = path.read_bytes()
            mt = Table(path, ids.KEY.get(name))
            dt = Table(ids.excel(self.d2r) / f"{name}.txt", ids.KEY.get(name))
            jn, jc = mt.header.index("namestr"), mt.header.index("code")
            rows = [r for r, theirs, _ in G.paired(name, mt, dt) if theirs is None]
            if name == "armor":
                self.assertIn("nec", [r[jc] for r in rows])
            for row in rows:
                with self.subTest(f"{name}.{row[jc]}"):
                    self.assertEqual(row[jn], row[jc])
                    row[jn] = ""
                    path.write_bytes(mt.text().encode("latin-1"))
                    try:
                        rep = G.gate(ids.excel(src_root), ids.excel(copy), ids.excel(self.d2r), G.DEVIATIONS,
                                     lists=lists, id_map=id_map, steal=steal, select=lambda x: x == name)
                    finally:
                        path.write_bytes(original)
                    self.assertFalse(rep.ok)
                    self.assertIn((f"{name}.{row[jc]}.namestr", row[jc], ""), rep.open())

    def test_every_listed_placeholder_row_is_checked_for_its_flag(self):
        listed = G.read_placeholders(G.PLACEHOLDERS)
        flagged = [(t, n) for t, n, _, s in listed if s == "placeholder" and t in G.DISABLED]
        self.assertGreater(len(flagged), 500)
        self.assertEqual(G.check_flags(ids.excel(self.out), listed), [])
        for table_name in ("uniqueitems", "monstats", "runes", "cubemain", "armor"):
            self.assertTrue(any(t == table_name for t, _ in flagged), table_name)

    def test_the_gate_states_the_collapsed_stats_itself(self):
        # the gate's own COLLAPSED groups, not the merge's list, say where each 1.09d split stat goes
        src_root, lists, id_map, steal = self.prepared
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
        dev.write_text("| Deviation | Status | Gate | Why |\n|---|---|---|---|\n| x | D2R | `weapons.*.*` | x |\n", "utf-8")
        src_root, lists, id_map, _ = self.prepared
        with self.assertRaisesRegex(diff.GateError, r"weapons\.\*\.\*"):
            G.gate(ids.excel(src_root), ids.excel(self.out), ids.excel(self.d2r), dev, lists=lists, id_map=id_map,
                   select=lambda x: x == "weapons")


if __name__ == "__main__":
    unittest.main()
