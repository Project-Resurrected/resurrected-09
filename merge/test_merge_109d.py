"""Tests for the 1.09d table merge (#56).

Synthetic tests run anywhere. The checks on a real merge need the reference installs and D2R's data: set
MERGE_109D_OUT to an existing output folder (the one `python merge/merge_109d.py --out <folder>` wrote, so the test
does not merge again), or the test merges into a temporary folder itself.
"""
import os
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import installs as M  # noqa: E402
import merge_109d as MG  # noqa: E402
from shared.classic_import import ids  # noqa: E402
from shared.classic_import.ids import Table  # noqa: E402


def table(header, rows, key=0):
    return Table.of(header, rows, "\r\n", key)


def source(name, header, rows):
    """A 1.09d source table, as the extracted files give it."""
    return MG.T.tables({f"{name}.txt": "".join("\t".join(r) + "\r\n" for r in (header, *rows)).encode("latin-1")})[name]


def item_type_descendants(t: Table) -> dict[str, set[str]]:
    """Each itemtypes code -> the codes under it through Equiv1 / Equiv2, itself included."""
    jc, e1, e2 = (t.header.index(c) for c in ("Code", "Equiv1", "Equiv2"))
    parents = {r[jc]: {r[e1], r[e2]} - {""} for r in t.rows if r[jc]}
    out = {c: {c} for c in parents}
    for c in parents:
        seen, todo = set(), [c]
        while todo:
            for p in parents.get(todo.pop(), ()):
                if p not in seen:
                    seen.add(p)
                    todo.append(p)
        for p in seen:
            out.setdefault(p, {p}).add(c)
    return out


class Synthetic(unittest.TestCase):
    def setUp(self):
        self.res = MG.Result()

    def test_mark_disables_and_lists(self):
        t = table(["code", "spawnable"], [["a", "1"], ["b", "1"], ["toa", "1"]])
        MG.mark(self.res, "misc", t, [1, 2], "no 1.09d row")
        self.assertEqual([r[1] for r in t.rows], ["1", "0", "1"])  # b disabled, toa kept enabled
        self.assertEqual([(p[1], p[3]) for p in self.res.placeholders], [(1, "placeholder"), (2, "kept")])

    def test_hireling_d2r_only_rows_do_not_come_first(self):
        # Version, Act, Difficulty, Id: D2R lists its own Act 2 Nightmare rows (30, 31) ahead of 1.09d's (9, 10)
        t = table(["Version", "Act", "Difficulty", "Id"],
                  [["100", "2", "1", "6"], ["100", "2", "2", "30"], ["100", "2", "2", "31"], ["100", "2", "2", "9"],
                   ["100", "2", "2", "10"], ["100", "2", "3", "33"], ["100", "5", "1", "24"], ["100", "5", "1", "36"]])
        MG.hire_rows_in_1_09d_order(t, {1, 2, 5, 7})
        self.assertEqual([r[3] for r in t.rows], ["6", "9", "10", "30", "31", "33", "24", "36"])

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

        sk = ["MinLevDam3", "MinLevDam4", "MinLevDam5", "DmgSymPerCalc", "EDmgSymPerCalc", "ELenSymPerCalc", "skilldesc",
              "localdelay", "globaldelay"]
        self.res.tables = {
            "skills": table(sk, [["7", "1", "2", "syn", "syn", "syn", "d", "30", ""]]),
            "skilldesc": table(["skilldesc"], [["d"]]),
            "missiles": table(["MinLevDam3", "MinLevDam4", "MinLevDam5"], [["4", "0", "0"]]),
            "experience": table(["Level", "ExpRatio"], [["MaxLvl", "10"]] + [[str(n), "0"] for n in (1, 75, 76, 80, 81, 85, 86, 90, 91, 99)]),
            "levels": table(["Id", "MonUMin", "MonUMax", "MonUMin(N)", "MonUMax(N)", "MonUMin(H)", "MonUMax(H)"],
                            [["1", *["0"] * 6], ["2", *["1", "2"] * 3], ["140", "", "", "3", "4", "7", "9"]]),
            "hireling": table(["Class", "resurrectcostdivisor"], [["271", "2"], ["338", "2"]]),
            "monstats": table(["Id", "Drain", "Drain(N)", "Drain(H)"], [["a", "", "", ""], ["b", "", "", ""]]),
            "difficultylevels": table(["Name", "GambleRare", "GambleSet", "GambleUnique"], [["Normal", "1", "2", "3"]]),
            "itemratio": table(["Version", "UniqueMin", "RareMin"], [["1", "9", "9"]]),
        }
        t_sk = self.res.tables["skills"]
        t_sk.header.append("calc1")
        t_sk.rows[0].append("ln34 + skill('Fire Bolt'.blvl)*par8 + skill('Dodge'.blvl) + skill('x'.blvl)")
        self.res.tables["missiles"].header.append("Skill")
        self.res.tables["missiles"].rows[0].append("")
        self.res.tables["missiles"].header.append("SrvCalc1")
        self.res.tables["missiles"].rows[0].append("skill('Fire Arrow'.blvl)")
        raw_levels = table(["Id", "MonUMin", "MonUMax"], [["1", "0", "0"], ["2", "1", "2"]])
        raw_levels.records = lambda: raw_levels.rows
        raw_levels.get = lambda r, c: r[raw_levels.header.index(c)]
        MG.hardcoded(self.res, {"monstats": Raw(), "levels": raw_levels})
        t = self.res.tables
        self.assertEqual(t["skills"].rows[0][:6], ["7", "7", "7", "", "", ""])
        self.assertEqual(t["missiles"].rows[0], ["4", "4", "4", "", "0"])
        self.assertEqual(t["skills"].rows[0][-1], "ln34 + 0*par8 + skill('Dodge'.blvl) + 0")
        # the MaxLvl row is not a level; a level up to 75 is not reduced, then 1/2, 1/3, 1/4, 1/5
        self.assertEqual([r[1] for r in t["experience"].rows], ["10", "1024", "1024", "512", "512", "341", "341", "256", "256", "205", "205"])
        # no packs stay none, a pack area has 1 and 2 more, an area 1.09d lacks is not touched
        self.assertEqual([r[1:] for r in t["levels"].rows], [["0"] * 6, ["1", "2", "2", "3", "3", "4"], ["", "", "3", "4", "7", "9"]])
        self.assertEqual([r[1] for r in t["hireling"].rows], ["1", "1"])
        self.assertEqual(t["monstats"].rows, [["a", "100", "100", "100"], ["b", "0", "0", "0"]])
        self.assertEqual(t["difficultylevels"].rows[0], ["Normal", "7989", "10", "1"])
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


class SkillFormulas(unittest.TestCase):
    def test_energy_shield_and_valkyrie(self):
        head = ["skill", "calc1", "calc2", "Param5"] + [f"{k}{n}" for n in range(1, 7) for k in ("aurastat", "aurastatcalc")] \
            + ["passivestat1", "passivestat2", "passivecalc2"]
        t = Table.of(head, [["Energy Shield", "min(edmn,95)", "par5-0", "8"] + [""] * 15,
                            ["Valkyrie", "", "", ""] + ["strength", "lvl * par2", "dexterity", "lvl * par4"]
                            + ["fireresist", "min(lvl,85)"] * 4 + ["item_armor_percent", "tohit", "toht"]], "\r\n")
        MG.skill_formulas(t)
        es, val = t.rows
        self.assertEqual(es[1:4], [MG.ES_ABSORB, "par5", "32"])
        # 1.09d: Param2 and Param4 are percent damage and to-hit per level above 1; no resists, no flat attack rating
        self.assertEqual(val[4:], ["damagepercent", "par2 * (lvl - 1)", "item_tohit_percent", "par4 * (lvl - 1)"]
                         + [""] * 8 + ["skill_armor_percent", "", ""])

    def test_hard_coded_counts_and_missiles(self):
        """#226: 1.09d's counts in calc1 and Sacrifice's client missile; other rows stay."""
        t = Table.of(["skill", "calc1", "cltmissilea", "cltcalc1"],
                     [[n, "min(24,ln12)", "x", "y"] for n in ("Charged Bolt", "BoltSentry", "DiabWall", "Sacrifice", "Fire Bolt")],
                     "\r\n")
        MG.skill_formulas(t)
        bolt, sentry, wall, sac, other = [r[1:] for r in t.rows]
        self.assertEqual(bolt, ["ln12", "x", "y"])
        self.assertEqual(sentry[0], "skill('Charged Bolt Sentry'.par3) + (lvl - 1) * skill('Charged Bolt Sentry'.par4)")
        self.assertEqual(wall, ["lvl", "x", "y"])
        self.assertEqual(sac, ["min(24,ln12)", "blood1", "3"])
        self.assertEqual(other, ["min(24,ln12)", "x", "y"])

    def test_trap_sentries_carry_no_owner_passives(self):
        """#44: D2R copies passivestat/passivecalc onto the sentry; named cells blank, passivestate and other rows stay."""
        head = ["skill", "passivestate"] + [f"{k}{n}" for n in range(1, 15) for k in ("passivestat", "passivecalc")]
        full = ["x"] * 28
        names = ["Charged Bolt Sentry", "Wake of Fire Sentry", "Lightning Sentry", "Inferno Sentry", "Death Sentry",
                 "Blade Sentinel", "Fire Trauma", "Shock Field"]
        t = Table.of(head, [[n, "keep"] + full for n in names], "\r\n")
        MG.skill_formulas(t)
        for r in t.rows[:4]:  # passivestat1-3 / passivecalc1-3 only (columns 2-7), the rest stays
            self.assertEqual(r[1:], ["keep"] + [""] * 6 + ["x"] * 22, r[0])
        self.assertEqual(t.rows[4][1:], ["keep"] + [""] * 14 + ["x"] * 14, "Death Sentry")
        self.assertEqual(t.rows[5][1:], ["keep"] + [""] * 28, "Blade Sentinel (#192): all 14 pairs")
        for r in t.rows[6:]:  # player missiles: nothing to blank
            self.assertEqual(r[1:], ["keep"] + full, r[0])

    def test_shapeshift_switch_goes_through_human_form(self):
        """#32: Param12 0 on Wearwolf and Wearbear only (D2R's cell is 1); other rows keep theirs."""
        t = Table.of(["skill", "Param12"], [["Wearwolf", "1"], ["Wearbear", "1"], ["Fire Bolt", "1"]], "\r\n")
        MG.skill_formulas(t)
        self.assertEqual([r[1] for r in t.rows], ["0", "0", "1"])

    def test_conviction_has_no_cap_and_lower_resist_lowers_magic(self):
        """#33: Conviction's -min(ln34,150) becomes -ln34; Lower Resist gets a fifth stat, magic resist."""
        head = ["skill", "aurastat5", "aurastatcalc2", "aurastatcalc3", "aurastatcalc4", "aurastatcalc5"]
        t = Table.of(head, [["Conviction", "", "-min(ln34,150)", "-min(ln34,150)", "-min(ln34,150)", ""],
                            ["Lower Resist", "", "", "", "", ""],
                            ["Fanaticism", "", "x", "y", "z", ""]], "\r\n")
        MG.skill_formulas(t)
        conv, lr, other = t.rows
        self.assertEqual(conv[2:5], ["-ln34"] * 3)
        self.assertEqual((lr[1], lr[5]), ("magicresist", "-dm56"))
        self.assertEqual(other, ["Fanaticism", "", "x", "y", "z", ""])

    def test_cold_mastery_is_1_09ds_percent(self):
        """#172: Param1 10 / Param2 100 under D2R's ln12 gave a flat 10 + 100 * (lvl - 1)."""
        t = Table.of(["skill", "calc1", "passivecalc1", "Param1", "Param2"],
                     [["Cold Mastery", "", "ln12", "10", "100"], ["Fire Mastery", "", "ln12", "30", "5"]], "\r\n")
        MG.skill_formulas(t)
        cm, fm = t.rows
        self.assertEqual(cm[1:3], [MG.COLD_MASTERY_PCT] * 2)
        self.assertEqual(fm[1:3], ["", "ln12"])

        def pct(lvl, lo=10, hi=100):  # the formula with C integer division, as D2Common Ordinal 11034
            return min(lo + (110 * lvl) // (lvl + 6) * (hi - lo) // 100, hi)

        self.assertEqual(MG.COLD_MASTERY_PCT, "min(par1+((110*lvl)/(lvl+6)*(par2-par1)/100),par2)")
        self.assertEqual([pct(1), pct(2), pct(20), pct(60)], [23, 34, 85, 100])

    def test_tooltips_have_no_receives_bonuses_from_lines(self):
        skills = Table.of(["skill", "skilldesc"], [["Concentrate", "concentrate"]], "\r\n")
        desc = Table.of(["skilldesc", "dsc3line1", "dsc3texta1", "dsc3textb1", "dsc3calca1"],
                        [["concentrate", "40", "Sksyn", "skillname144", "2"]], "\r\n")
        MG.drop_description_synergies(skills, desc)
        self.assertEqual(desc.rows[0][1:], ["", "", "", ""])

    def test_cold_mastery_tooltip_reads_calc1(self):
        skills = Table.of(["skill", "skilldesc"], [["Cold Mastery", "cold mastery"]], "\r\n")
        desc = Table.of(["skilldesc", "desccalca1"], [["cold mastery", "ln12"], ["other", "ln12"]], "\r\n")
        MG.drop_description_synergies(skills, desc)
        self.assertEqual([r[1] for r in desc.rows], ["clc1", "ln12"])

    def test_energy_shield_tooltip_reads_calc1(self):
        skills = Table.of(["skill", "skilldesc"], [["Energy Shield", "energy shield"]], "\r\n")
        desc = Table.of(["skilldesc", "desccalca2"], [["energy shield", "min(edmn,95)"], ["other", "min(edmn,95)"]], "\r\n")
        MG.drop_description_synergies(skills, desc)
        self.assertEqual([r[1] for r in desc.rows], ["clc1", "min(edmn,95)"])


class CastingDelay(unittest.TestCase):
    def test_delay_moves_to_the_shared_timer_on_rows_0_to_318_only(self):
        rows = [[f"s{i}", "0", ""] for i in range(MG.ID_TABLES["skills"])]
        rows[1:4] = [["Blizzard", "45", ""], ["Meteor", "30", ""], ["Werewolf", "25", "25"]]
        rows.insert(2, ["Expansion", "", ""])  # not a record
        late = ["Apocalypse", "45", "9"]  # row 319 and up: unreachable, keeps D2R's cells
        t = Table.of(["skill", "localdelay", "globaldelay"], rows + [late], "\r\n")
        MG.share_casting_delay(t)
        got = {r[0]: r[1:] for r in t.rows}
        self.assertEqual(got["Blizzard"], ["0", "45"])
        self.assertEqual(got["Meteor"], ["0", "30"])
        self.assertEqual(got["Werewolf"], ["0", "25"])  # D2R's own 25 now comes from the rule
        self.assertEqual(got["s0"], ["0", "0"])
        self.assertEqual(got["Apocalypse"], ["45", "9"])


class DescriptionSynergies(unittest.TestCase):
    def test_other_skills_levels_are_zero_in_descriptions(self):
        skills = Table.of(["skill", "skilldesc"], [["Bone Wall", "bone wall"], ["Dodge", "dodge"]], "\r\n")
        desc = Table.of(["skilldesc", "desccalca1"],
                        [["bone wall", "ln12 + (skill('Bone Armor'.blvl) + skill('Bone Wall'.blvl)) * par8"],
                         ["dodge", "skill('Dodge'.blvl) + skill('Evade'.blvl)"]], "\r\n")
        MG.drop_description_synergies(skills, desc)
        self.assertEqual(desc.rows[0][1], "ln12 + (0 + skill('Bone Wall'.blvl)) * par8")
        self.assertEqual(desc.rows[1][1], "skill('Dodge'.blvl) + skill('Evade'.blvl)")  # shared passives stay


class AiSlotValues(unittest.TestCase):
    def test_the_toolkits_slot_map_gives_the_values_this_mod_plays(self):
        ai = MG.T.load_ai_table()

        def slot(name, name_slot, *p):
            return [MG.T.slot_value(ai.slot_map(name)[name_slot], list(p), d) for d in range(3)]

        for name, name_slot, p, want in (
                ("Skeleton", "aip2", "10 75 15 50 0", "15 15 15"), ("Skeleton", "aip3", "10 75 15 50 0", "75 75 75"),
                ("BloodHawk", "aip1", "0 0 0 0 0", "30 30 30"), ("BloodHawk", "aip2", "0 0 0 0 0", "89 89 89"),
                ("BloodHawk", "aip4", "0 0 0 0 0", "50 50 50"), ("BloodHawk", "aip5", "0 0 0 0 0", "100 100 100"),
                ("Arach", "aip2", "1 2 3 4 5", "3 3 3"),
                ("Zombie", "aip1", "5 60 40 0 0", "60 70 80"), ("Zombie", "aip2", "5 60 40 0 0", "5 10 15"),
                ("Brute", "aip4", "75 30 0 0 0", "70 70 70"), ("ThornHulk", "aip6", "1 1 1 1 1", "5 5 5"),
                ("Swarm", "aip3", "0 0 0 0 0", "50 50 50"), ("Mosquito", "aip5", "2 4 40 40 0", "5 5 5"),
                ("GargoyleTrap", "aip4", "24 20 12 0 0", "12 12 12")):
            with self.subTest(ai=name, slot=name_slot):
                self.assertEqual(slot(name, name_slot, *p.split()), want.split())
        self.assertEqual(ai.slot_map("Trap-Missile")["aip3"], "keep")


class ItemTypeParents(unittest.TestCase):
    def test_d2r_parents_go_back_and_the_rest_of_the_row_stays(self):
        head = ["ItemType", "Code", "Equiv1", "Equiv2"]
        res = MG.Result()
        res.tables["itemtypes"] = table(head, [["Spear", "spea", "mele", ""], ["Pole", "pole", "mele", ""],
                                               ["Sword", "swor", "mele", ""], ["Knife", "knif", "mele", ""],
                                               ["Bow Quiver", "bowq", "misl", ""], ["Xbow Quiver", "xboq", "misl", ""],
                                               ["Axe", "axe", "mele", ""]], key=1)
        MG.keep_d2r_item_type_parents(res)
        got = {r[1]: r[2:] for r in res.tables["itemtypes"].rows}
        self.assertEqual([got[c] for c in ("spea", "pole")], [["sppl", ""]] * 2)
        self.assertEqual([got[c] for c in ("swor", "knif")], [["blde", ""]] * 2)
        self.assertEqual([got[c] for c in ("bowq", "xboq")], [["misl", "seco"]] * 2)
        self.assertEqual(got["axe"], ["mele", ""])

    def test_a_missing_row_stops_the_merge(self):
        res = MG.Result()
        res.tables["itemtypes"] = table(["ItemType", "Code", "Equiv1", "Equiv2"], [["Axe", "axe", "mele", ""]], key=1)
        with self.assertRaises(SystemExit):
            MG.keep_d2r_item_type_parents(res)


class ExpansionIds(unittest.TestCase):
    """1.09d's Act 5 rows count monsters from 436 and missiles from 385 (#301, #376)."""

    def test_only_the_cells_the_1_09d_loader_shifts(self):
        miss = [f"Miss{m}" for m in "A1 A2 S1 S2 S3 S4 C SQ".split()]
        mon = source("monstats", ["Class", *miss], [["Archer", "1", *["65535"] * 7], ["Expansion", *[""] * 8], ["Witch", *["65535"] * 3, "103", *["65535"] * 4]])
        head = ["Name", "Id", "Mtot", "M1", "M2", "Utot", "U1", "U2", *[f"C{i}" for i in range(1, 6)]]
        lev = source("levels", head, [["Hell", "108", "1", "306", "0", "1", "312", "0", "9", "0", "0", "0", "0"], ["Expansion", *[""] * 12],
                            ["Siege", "110", "2", "17", "0", "1", "93", "0", "120", "0", "0", "0", "0"]])
        sup = source("superuniques", ["Name", "Class", "EClass"], [["Cow", "391", "0"], ["Expansion", "", ""], ["Shenk", "43", "1"], ["Subject", "62", "0"]])
        MG.expansion_ids({"monstats": mon, "levels": lev, "superuniques": sup})
        self.assertEqual([mon.rows[0][1], mon.rows[2][4], mon.rows[2][1]], ["1", "488", "65535"])
        self.assertEqual(lev.rows[0][3:9], ["306", "0", "1", "312", "0", "9"])  # below level 109: absolute
        # a used M of 0 is a monster (436), a slot past the total and a C of 0 are none
        self.assertEqual(lev.rows[2][3:10], ["453", "436", "1", "529", "0", "556", "0"])
        self.assertEqual([r[1] for r in sup.rows], ["391", "", "479", "62"])  # EClass decides, not the position


class HireClassSkillBonus(unittest.TestCase):
    HEAD = ["Hireling", "Version", "Id", "Class", "equivalentcharclass"]

    def merged(self, rows):
        res = MG.Result()
        res.tables["hireling"] = table(self.HEAD, rows, key=0)
        MG.hire_class_skill_bonus(res)
        return [r[3:] for r in res.tables["hireling"].rows]

    def test_338_gets_pal_359_gets_sor_and_d2rs_own_cells_stay(self):
        got = self.merged([["Rogue", "0", "1", "271", "ama"], ["Desert", "0", "2", "338", ""], ["Desert", "100", "3", "338", ""],
                           ["Eastern", "0", "4", "359", ""], ["Barb", "100", "5", "560", "bar"]])
        self.assertEqual(got, [["271", "ama"], ["338", "pal"], ["338", "pal"], ["359", "sor"], ["560", "bar"]])

    def test_a_missing_class_or_a_filled_cell_stops_the_merge(self):
        with self.assertRaises(SystemExit):
            self.merged([["Desert", "0", "2", "338", ""]])  # no 359 row
        with self.assertRaises(SystemExit):
            self.merged([["Desert", "0", "2", "338", "ama"], ["Eastern", "0", "4", "359", ""]])


class SkillModes(unittest.TestCase):
    HEADER = "Id | AI | Skill1 | Sk1mode | Skill2 | Sk2mode | Skill3 | Sk3mode | Skill4 | Sk4mode | Skill5 | " \
             "Sk5mode | Skill6 | Sk6mode | Skill7 | Sk7mode | Skill8 | Sk8mode"

    def monstats(self, *rows):
        cells = [[c.strip() for c in r.split("|")] for r in (self.HEADER, *rows)]
        width = len(cells[0])
        return Table.of(cells[0], [r + [""] * (width - len(r)) for r in cells[1:]], "\r\n")

    def test_a_blank_mode_takes_d2rs_or_the_stated_one_and_a_filled_one_stays(self):
        res = MG.Result()
        res.tables["monstats"] = self.monstats("a | Andariel | Bolt | | Spray | seq_x", "s | Succubus | Curse |")
        MG.skill_modes(res, {"monstats": self.monstats("a | Andariel | Bolt | A1 | Spray | A2", "s | Succubus | |")})
        self.assertEqual([r[3] for r in res.tables["monstats"].rows], ["A1", "S2"])
        self.assertEqual(res.tables["monstats"].rows[0][5], "seq_x")


class PlaceholdersFile(unittest.TestCase):
    """#335: the writer and the committed file both use LF, so running the merge leaves git clean."""

    def test_writer_uses_lf_and_committed_file_matches_form(self):
        from types import SimpleNamespace
        with tempfile.TemporaryDirectory() as d:
            out = Path(d) / "p.tsv"
            MG.write_placeholders(SimpleNamespace(placeholders=[("b", "2", "k", "s", "w"), ("a", "1", "k", "s", "w")]), out)
            data = out.read_bytes()
        self.assertNotIn(b"\r", data)
        self.assertEqual(data.count(b"\n"), 3)
        self.assertLess(data.index(b"\na\t"), data.index(b"\nb\t"))
        attr = subprocess.run(["git", "check-attr", "eol", "--", "placeholders-109d.tsv"], cwd=HERE, capture_output=True, text=True).stdout
        self.assertTrue(attr.strip().endswith("eol: lf"), attr)


@unittest.skipUnless(M.installs_present(),
                     "needs the 1.09d and 1.13c installs and D2R's data")
class RealMerge(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        env = os.environ.get("MERGE_109D_OUT")
        cls._tmp = None
        if env:
            cls.out = Path(env)
            cls.fresh = os.environ.get("MERGE_109D_PLACEHOLDERS")  # the list the same merge wrote, if given
        else:
            cls._tmp = tempfile.TemporaryDirectory()
            cls.out = Path(cls._tmp.name) / "data"
            cls.fresh = str(Path(cls._tmp.name) / "p.tsv")
            import subprocess
            subprocess.run([sys.executable, str(HERE / "merge_109d.py"), "--out", str(cls.out),
                            "--placeholders", str(Path(cls._tmp.name) / "p.tsv")], check=True, capture_output=True)
        cls.d2r = MG.find_d2r()
        cls.ex, cls.base = ids.excel(cls.out), ids.excel(cls.out) / "base"
        cls.listed = HERE / "placeholders-109d.tsv" if env else Path(cls.fresh)

    @classmethod
    def tearDownClass(cls):
        if cls._tmp:
            cls._tmp.cleanup()

    def t(self, name):
        return Table(self.ex / f"{name}.txt", ids.KEY.get(name))

    def test_09_rules_knows_every_monster_above_65535(self):
        """D2R keeps 16 bits of monstats life and experience; big_life.cpp adds the multiples of 65536 the highest lose, by row number.
        The game skips the "Expansion" line."""
        source = (HERE.parent / "plugin/09-rules/big_life.cpp").read_text("utf-8")
        rows = [[int(n) for n in m] for m in re.findall(r"^\t\{(\d+), (\d+), \{(\d+), (\d+), (\d+)\}\},", source, re.M)]
        listed = {}
        for row, life, *exp in rows:
            listed.update({(row, c): v for c, v in {"minhp(h)": life, "maxhp(h)": life, "exp": exp[0], "exp(n)": exp[1], "exp(h)": exp[2]}.items() if v})
        for folder in (self.ex, self.base):
            t = Table(folder / "monstats.txt", ids.KEY.get("monstats"))
            h = {c.lower(): j for j, c in enumerate(t.header)}
            cells = {(i, c): int(r[h[c]] or 0) for i, r in enumerate(r for r in t.rows if r[0] != "Expansion")
                     for c in h if re.fullmatch(r"(m(in|ax)hp|exp)(\([nh]\))?", c)}
            self.assertEqual({k: v >> 16 for k, v in cells.items() if v > 0xFFFF}, listed)
            self.assertGreaterEqual(min(cells.values()), 0)

    def test_1_09d_items_have_no_d2r_only_properties_or_ladder_season(self):
        """#329: D2R's extra property slots and ladder seasons on rows paired with 1.09d rows are blank; The Atlantian
        (3.4 gave it `ease` -20 in prop11) is 1.09d's."""
        t = self.t("uniqueitems")
        h = {c: j for j, c in enumerate(t.header)}
        row = next(r for r in t.rows if r[0] == "The Atlantian")
        for c in ("prop11", "par11", "min11", "max11", "prop12", "firstLadderSeason", "lastLadderSeason"):
            self.assertEqual(row[h[c]], "", c)
        sets = self.t("setitems")
        self.assertEqual(next(r for r in sets.rows if r[0] == "Isenhart's Parry")[sets.header.index("firstLadderSeason")], "")

    def test_scrolls_and_tomes_keep_d2r_spell_columns(self):
        """#338: 1.09d hard-codes the town portal and identify scroll and tome, so its cells are 0; D2R reads them."""
        t = self.t("books")
        h = {c.lower(): j for j, c in enumerate(t.header)}
        got = {r[0]: (r[h["pspell"]], r[h["scrollskill"]], r[h["bookskill"]]) for r in t.rows}
        d2r = {r[0]: (r[h["pspell"]], r[h["scrollskill"]], r[h["bookskill"]]) for r in Table(ids.excel(self.d2r) / "books.txt").rows}
        for name, want in (("Tome of Town Portal", ("2", "Scroll of Townportal", "Book of Townportal")),
                           ("Tome of Identify", ("1", "Scroll of Identify", "Book of Identify"))):
            self.assertEqual(got[name], want, name)
        self.assertEqual(got, d2r)
        misc, dmisc = self.t("misc"), Table(ids.excel(self.d2r) / "misc.txt")
        col = lambda t, c: t.header.index(c)
        d2r_icon = {r[col(dmisc, "code")]: r[col(dmisc, "spellicon")] for r in dmisc.rows}
        for r in misc.rows:
            if r[col(misc, "code")] in ("isc", "ibk"):
                self.assertEqual(r[col(misc, "spellicon")], d2r_icon[r[col(misc, "code")]], r[0])

    def test_casting_delay_is_one_shared_timer(self):
        t = self.t("skills")
        jl, jg = t.header.index("localdelay"), t.header.index("globaldelay")
        got = {r[0]: (r[jl], r[jg]) for r in t.rows}
        for skill, delay in (("Blizzard", "45"), ("Meteor", "30"), ("Frozen Orb", "25"), ("Wearwolf", "25"),
                             ("Wearbear", "25"), ("Fire Bolt", "0")):
            self.assertEqual(got[skill], ("0", delay), skill)
        for i in t.records()[:319]:  # 1.09d's skills: no per-skill timer
            self.assertEqual(t.rows[i][jl], "0", t.rows[i][0])

    def test_form_only_druid_skills_need_the_wolf_or_bear_state(self):
        """#188: 1.09d's State1-3 are form codes (1 wolf, 2 bear). The seven restrict-2 skills require the form state,
        not the freeze / poison states the code numbers name as states.txt rows; the 1.09d '0, 1, 2' rows hold
        wolf / bear and no freeze / poison anywhere."""
        t = self.t("skills")
        h = {c.lower(): j for j, c in enumerate(t.header)}
        got = {r[0]: (r[h["restrict"]], *(r[h[f"state{i}"]] for i in (1, 2, 3))) for r in t.rows[:319]}
        want = {"Feral Rage": "wolf", "Rabies": "wolf", "Fury": "wolf", "Maul": "bear", "Shock Wave": "bear"}
        for n, s in want.items():
            self.assertEqual(got[n], ("2", s, "", ""), n)
        for n in ("Fire Claws", "Hunger"):
            self.assertEqual(got[n], ("2", "wolf", "bear", ""), n)
        for n in ("Wearwolf", "Wearbear", "Attack", "Raven"):
            self.assertEqual(got[n][1:], ("", "wolf", "bear"), n)
        states = {c for v in got.values() for c in v[1:]}
        self.assertLessEqual(states, {"", "wolf", "bear"})
        d2r_states = {r[0] for r in Table(ids.excel(self.d2r) / "states.txt").rows}
        self.assertTrue({"wolf", "bear"} <= d2r_states)

    def test_act2_mercenary_arm_type_reaches_spear_and_polearm(self):
        """#42: D2R's equip test follows the Equiv closure from the mercenary's arm type. Merged `act2hire` has `sppl`;
        `spea` and `pole` must be under it, and a sword must not."""
        ms = self.t("monstats")
        row = next(r for r in ms.rows if r[0] == "act2hire")
        arm = row[ms.header.index("rightArmItemType")]
        self.assertEqual(arm, "sppl")
        reach = item_type_descendants(self.t("itemtypes"))
        self.assertLessEqual({"spea", "pole"}, reach[arm])
        self.assertNotIn("swor", reach[arm])

    def test_act2_and_act3_mercenaries_get_the_paladin_and_sorceress_class_skill_bonus(self):
        """#42: 1.09d gives class 338 Paladin skills and class 359 Sorceress skills (D2Game 0xb4a60); D2R reads the hireling
        row's `equivalentcharclass`. All 45 class 338 rows and all 36 class 359 rows are written; the Rogue's and the
        Barbarian's cells are D2R's own."""
        t = self.t("hireling")
        jc, je = t.header.index("Class"), t.header.index("equivalentcharclass")
        by = {}
        for r in t.rows:
            by.setdefault(r[jc], []).append(r[je])
        self.assertEqual({c: (len(v), set(v)) for c, v in by.items()},
                         {"271": (24, {"ama"}), "338": (45, {"pal"}), "359": (36, {"sor"}), "560": (6, {"bar"}), "561": (24, {"bar"})})

    def test_pal_and_sor_class_item_types_never_reach_a_mercenarys_equip_types(self):
        """#42: with the column filled, the item placement checks 0x472b10 and 0x159e60 (unhooked callers of the class getter)
        see Paladin and Sorceress for 338 and 359 and compare the item's class with it. They then pass an item only if it is
        body armor (`tors`), a helm (`helm`), or of one of the monstats arm types. No item type of class `pal` or `sor` may
        reach any of those, so a Paladin shield and an orb stay refused."""
        it = self.t("itemtypes")
        jc, jk = it.header.index("Code"), it.header.index("Class")
        reach = item_type_descendants(it)
        ms = self.t("monstats")
        arms = set()
        for r in ms.rows:
            if r[0] in ("act2hire", "act3hire"):
                arms |= {r[ms.header.index(c)] for c in ("rightArmItemType", "leftArmItemType")} - {"", "none"}
        self.assertEqual(arms, {"sppl", "swor", "shie"})
        wanted = arms | {"tors", "helm"}
        classed = {r[jc] for r in it.rows if r[jk] in ("pal", "sor")}
        self.assertLessEqual({"ashd", "pala", "orb", "sorc"}, classed)
        reached = {(c, w) for w in wanted for c in classed if c in reach[w]}
        self.assertEqual(reached, set())

    def test_sword_mastery_is_swords_only_as_1_09d(self):
        """1.09d's D2Common table at 0x6fddd968 pairs skill 127 (Sword Mastery) with item type `swor`; main kept D2R's
        `blde`, which had no children, so it did nothing. Row 127 ends up `swor`, and `swor` has no knife below it."""
        sk = self.t("skills")
        row = sk.rows[sk.records()[127]]
        self.assertEqual(row[sk.header.index("passiveitype")], "swor")
        self.assertNotIn("knif", item_type_descendants(self.t("itemtypes"))["swor"])

    def test_every_item_type_d2r_names_still_reaches_its_d2r_descendants(self):
        """The merge replaces D2R's Equiv1 / Equiv2 with 1.09d's, and an item type loses the D2R-only ancestor its
        code or data names (sppl for spear / polearm, blde, seco: #42). For every type named by monstats' arm types and
        skills' passiveitype / itypea* / itypeb*, each D2R descendant must still be one in the merged closure."""
        named = set()
        ms, sk = Table(ids.excel(self.d2r) / "monstats.txt"), Table(ids.excel(self.d2r) / "skills.txt")
        for t, pattern in ((ms, r"(right|left)ArmItemType"), (sk, r"passiveitype|itype[ab]\d")):
            for j in MG.cols_like(t, pattern):
                for r in t.rows:
                    if r[j] and r[j] != "none":
                        named.add(r[j])
        self.assertGreater(len(named), 10)
        self.assertLessEqual({"sppl", "blde"}, named)
        named.add("seco")  # named by code only: the exe's slot test 0x36e360 (0x36e631) tests type 0x36
        theirs = item_type_descendants(Table(ids.excel(self.d2r) / "itemtypes.txt"))
        ours = item_type_descendants(self.t("itemtypes"))
        lost = {(n, c) for n in named if n in theirs for c in sorted(theirs[n] - ours.get(n, set()))}
        # D2R changed the rule for Blade Mastery (swords and knives); 1.09d's Sword Mastery is swords only, so the merge
        # writes `swor` on skills row 127 (docs/differences.md). Only then may the knife types be missing under `blde`.
        sk_m = self.t("skills")
        if sk_m.rows[sk_m.records()[127]][sk_m.header.index("passiveitype")] == "swor":
            lost -= {("blde", "knif"), ("blde", "tkni")}
        self.assertEqual(lost, set(), "item types that no longer reach a type D2R puts under a named type")

    def test_committed_placeholders_list_is_not_stale(self):
        if not self.fresh:
            self.skipTest("set MERGE_109D_PLACEHOLDERS to the list the MERGE_109D_OUT merge wrote")
        read = lambda p: Path(p).read_text("utf-8").splitlines()  # noqa: E731  (a checkout may convert line endings)
        self.assertEqual(read(HERE / "placeholders-109d.tsv"), read(self.fresh),
                         "merge/placeholders-109d.tsv is stale: run python merge/merge_109d.py and commit it")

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

    def test_left_skill_is_the_inverse_of_1_09d(self):
        sk = self.t("skills")
        j = sk.header.index("leftskill")
        got = {r[0]: r[j] for r in sk.rows}
        for name in ("Attack", "Throw", "Jab", "Fire Bolt", "Teeth", "Zeal", "Bash"):
            self.assertEqual(got[name], "1", name)
        for name in ("Kick", "Teleport", "Might", "Amplify Damage", "Raise Skeleton", "Scroll of Townportal"):
            self.assertEqual(got[name], "0", name)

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
        ratio = {int(r[0]): int(r[ex.header.index("ExpRatio")]) for r in ex.rows if r[0].isdigit()}
        self.assertEqual([ratio[n] for n in (1, 75, 76, 81, 86, 91, 99)], [1024, 1024, 512, 341, 256, 205, 205])
        lv = self.t("levels")
        marsh = next(r for r in lv.rows if r[0] == "Act 1 - Wilderness 5")
        self.assertEqual([marsh[lv.header.index(f"MonU{e}{d}")] for d in ("", "(N)", "(H)") for e in ("Min", "Max")], list("122334"))

    def test_d2r_only_columns_play_as_1_09d(self):  # #354
        t = self.t("monstats")
        h = {c.lower(): j for j, c in enumerate(t.header)}
        rows = {r[h["id"]]: r for r in t.rows}
        for c in ("coldeffect", "coldeffect(n)", "coldeffect(h)"):  # D2R slows only on a negative cell
            self.assertEqual(rows["fallen1"][h[c]], "-50")
        self.assertEqual({rows["willowisp1"][j] for c, j in h.items() if c.startswith("el2")}, {""})
        t = self.t("lvlmaze")
        row = next(r for r in t.rows if r[0] == "Act 3 - Mephisto 2")
        self.assertEqual({row[t.header.index(c)] for c in ("Rooms", "Rooms(N)", "Rooms(H)")}, {"12"})
        for name in ("weapons", "armor"):
            t = self.t(name)
            j = t.header.index("HratliMagicLvl")
            self.assertEqual({t.rows[i][j] for i in t.records()}, {"0"})

    def test_no_synergy_term_in_any_skills_or_missiles_cell(self):
        for name in ("skills", "missiles"):
            t = self.t(name)
            for c in MG.SYNERGY_COLS:
                if c in t.header:
                    self.assertEqual({r[t.header.index(c)] for r in t.rows}, {""}, f"{name}.{c}")
            for r in t.rows:
                own = MG.norm_skill(r[0] if name == "skills" else "")
                for j, v in enumerate(r):
                    for m in MG.BLVL_TERM.finditer(v):
                        ref = MG.norm_skill(m.group(1))
                        self.assertTrue(ref == own or ref in MG.SHARED_PASSIVES,
                                        f"{name} '{r[0]}' {t.header[j]}: {v}")

    def test_chance_to_cast_stats_keep_their_item_events(self):
        d2r_stats = Table(ids.excel(self.d2r) / "itemstatcost.txt")
        out_stats = self.t("itemstatcost")
        ev = [out_stats.header.index(c) for c in MG.EVENT_COLS]

        def events(t, stat):
            return [t.rows[i][j] for i in t.records() for j in [t.header.index(c) for c in MG.EVENT_COLS]
                    if t.rows[i][0] == stat]

        props = self.t("properties")
        stat_cols = [i for i, c in enumerate(props.header) if re.fullmatch(r"stat\d", c)]
        by_code = {r[0].lower(): [r[i] for i in stat_cols if r[i]] for r in props.rows}
        used = set()  # property codes on enabled 1.09d rows
        uq = self.t("uniqueitems")
        for r in uq.rows:
            if r[uq.header.index("disabled")] != "1":
                used |= {r[i].lower() for i, c in enumerate(uq.header) if re.fullmatch(r"prop\d+", c) and r[i]}
        st = self.t("setitems")
        for r in st.rows:
            if r[st.header.index("disabled")] != "1":
                used |= {r[i].lower() for i, c in enumerate(st.header) if re.fullmatch(r"a?prop\d[ab]?", c) and r[i]}
        for n in ("magicprefix", "magicsuffix"):
            t = self.t(n)
            for r in t.rows:
                if r[t.header.index("spawnable")] != "0":
                    used |= {r[i].lower() for i, c in enumerate(t.header) if re.fullmatch(r"mod\dcode", c) and r[i]}
        for code in ("hit-skill", "gethit-skill", "att-skill", "charged"):
            self.assertIn(code, used, code)
        dead_stats = {k.lower() for t, _, k, st, _ in (ln.split("	") for ln in self.listed.read_text("utf-8").splitlines()[1:])
                      if t == "itemstatcost" and st == "placeholder"}
        checked = 0
        rw = self.t("runes")
        for r in rw.rows:
            if r[rw.header.index("complete")] == "1":
                used |= {r[i].lower() for i, c in enumerate(rw.header) if re.fullmatch(r"T1Code\d", c) and r[i]}
        gm = self.t("gems")
        for r in gm.rows:
            used |= {r[i].lower() for i, c in enumerate(gm.header) if re.fullmatch(r"(weapon|helm|shield)Mod\dCode", c) and r[i]}
        for code in used:
            for stat in by_code.get(code, []):
                # every property a 1.09d row uses must reach a live stat, not a D2R-only placeholder
                self.assertNotIn(stat.lower(), dead_stats, f"property {code}: stat {stat} is a placeholder")
                if any(events(d2r_stats, stat)):
                    self.assertTrue(any(events(out_stats, stat)), f"property {code}: stat {stat} lost its events")
                    checked += 1
        self.assertGreater(checked, 5)

    def test_stormrider_hit_skill_lands_on_a_stat_with_events(self):
        uq = self.t("uniqueitems")
        row = next(r for r in uq.rows if r[0] == "Stormrider")
        self.assertNotEqual(row[uq.header.index("disabled")], "1")
        codes = [row[i] for i, c in enumerate(uq.header) if re.fullmatch(r"prop\d+", c)]
        self.assertIn("hit-skill", codes)
        props = self.t("properties")
        stat = props.rows[[r[0] for r in props.rows].index("hit-skill")][props.header.index("stat1")]
        stats = self.t("itemstatcost")
        got = next(r for r in stats.rows if r[0] == stat)
        self.assertTrue(got[stats.header.index("itemevent1")] and got[stats.header.index("itemeventfunc1")], stat)

    def test_essences_still_drop(self):
        tc = self.t("treasureclassex")
        items = [i for i, c in enumerate(tc.header) if c.startswith("Item")]
        got = {r[0]: {r[i] for i in items} for r in tc.rows}
        for boss, code in (("Andariel (H)", "tes"), ("Duriel (H) - Base", "tes"), ("Mephisto (H)", "ceh"),
                           ("Diablo (H)", "bet"), ("Baal (H)", "fed")):
            self.assertIn(code, got[boss], boss)


if __name__ == "__main__":
    unittest.main()
