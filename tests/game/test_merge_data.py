"""Tests for merge_data.py, the data checks behind merge_checks.py. Synthetic tables run anywhere; the real-table test
needs MERGE_109D_OUT (a folder `python merge/merge_109d.py --out <folder>` wrote) and the toolkit."""
import os
import sys
import unittest
from pathlib import Path

import merge_data as D

REPO = Path(__file__).resolve().parents[2]


class T:
    def __init__(self, header, *rows):
        self.header = header.split("|")
        self.rows = [r.split("|") for r in rows]

    def records(self):
        return range(len(self.rows))


def world(**over):
    """A small consistent set of tables; `over` replaces a whole table."""
    t = {
        "treasureclassex": T("Treasure Class|Item1|Item2", "Act 1 Chest A|Act 1 Good|", "Act 1 Good|axe|", "Mon TC|sword|",
                             "Boss TC|ess|"),
        "monstats": T("Id|enabled|minion1|minion2|TreasureClass", "zombie|1|||Mon TC", "boss|1|zombie||Boss TC",
                      "ghost|0|||Mon TC"),
        "superuniques": T("Superunique|Class|TC|TC(N)", "Bishibosh|boss|Boss TC|Boss TC"),
        "levels": T("Name|mon1|nmon1", "Moor|zombie|zombie"),
        "uniqueitems": T("index|disabled|spawnable|code", "Real|0|1|axe", "Dead|1|0|axe"),
        "setitems": T("index|disabled|spawnable|item", "Piece|0|1|sword", "DeadPiece|1|0|sword"),
        "runes": T("Name|complete|Rune1|Rune2", "Stealth|1|r01|r02", "Dead RW|0|r01|r02", "Blank|1||"),
        "misc": T("code", "tes", "ceh", "bet", "fed", "toa", "r01", "r02"),
        "cubemain": T("description|enabled|op|numinputs|input 1|input 2|input 3|input 4|output",
                      "token|1||4|tes|ceh|bet|fed|toa"),
    }
    t.update(over)
    return t.__getitem__


def tc_world(**over):  # the Token's essences drop from the boss
    over.setdefault("treasureclassex", T("Treasure Class|Item1|Item2|Item3|Item4", "Act 1 Chest A|Act 1 Good||||",
                                         "Act 1 Good|axe||||", "Mon TC|sword||||", "Boss TC|tes|ceh|bet|fed"))
    return world(**over)


def ph(*rows):
    return [r.split("|") + ["why"] for r in rows]


class Reachable(unittest.TestCase):
    def test_clean_world_has_nothing_reachable(self):
        self.assertEqual(D.reachable_placeholders(tc_world(), ph("armor|1|xxx|placeholder")), [])

    def test_item_in_a_monster_treasure_class(self):
        self.assertEqual(D.reachable_placeholders(tc_world(), ph("weapons|1|sword|placeholder")), [("zombie", "sword")])

    def test_item_in_a_chest_treasure_class(self):
        found = D.reachable_placeholders(tc_world(), ph("weapons|1|axe|placeholder"))
        self.assertEqual(found, [("Act 1 Chest A", "axe")])

    def test_chest_roots_are_found_for_every_difficulty(self):
        tc = T("Treasure Class|Item1", "Act 5 (H) Chest C|axe", "Act 5 (H) Chest D|sword")
        found = D.reachable_placeholders(tc_world(treasureclassex=tc, monstats=T("Id|enabled|minion1|minion2", "a|0||")),
                                         ph("weapons|1|axe|placeholder", "weapons|2|sword|placeholder"))
        self.assertEqual(found, [("Act 5 (H) Chest C", "axe")])

    def test_item_in_a_superunique_treasure_class(self):
        monstats = T("Id|enabled|minion1|minion2|TreasureClass", "boss|0|||Mon TC")  # not enabled: only the superunique
        found = D.reachable_placeholders(tc_world(monstats=monstats), ph("misc|1|fed|placeholder"))
        self.assertEqual(found, [("Bishibosh", "fed")])

    def test_superunique_difficulty_column_is_walked(self):
        tc = T("Treasure Class|Item1", "Only N|axe")
        su = T("Superunique|Class|TC|TC(N)", "Bishibosh|boss||Only N")
        found = D.reachable_placeholders(tc_world(treasureclassex=tc, superuniques=su,
                                                  monstats=T("Id|enabled|minion1|minion2", "boss|0||")),
                                         ph("weapons|1|axe|placeholder"))
        self.assertEqual(found, [("Bishibosh", "axe")])

    def test_superunique_of_a_placeholder_class(self):
        found = D.reachable_placeholders(tc_world(), ph("monstats|1|boss|placeholder"))
        self.assertIn(("Bishibosh", "boss"), found)

    def test_minion_of_an_enabled_monster_and_of_a_superunique_class(self):
        found = D.reachable_placeholders(tc_world(), ph("monstats|1|zombie|placeholder"))
        self.assertIn(("boss minion", "zombie"), found)
        self.assertIn(("Bishibosh minion", "zombie"), found)

    def test_minion_of_a_disabled_monster_is_ignored(self):
        ms = T("Id|enabled|minion1|minion2|TreasureClass", "boss|0|zombie||Boss TC", "zombie|1|||Mon TC")
        su = T("Superunique|Class|TC", "S|zombie|Mon TC")
        found = D.reachable_placeholders(tc_world(monstats=ms, superuniques=su), ph("monstats|1|ghost|placeholder"))
        self.assertEqual(found, [])

    def test_placeholder_monster_in_a_live_level_only(self):
        both = D.reachable_placeholders(tc_world(), ph("monstats|1|zombie|placeholder"))
        self.assertIn(("Moor", "zombie"), both)
        dead = D.reachable_placeholders(tc_world(), ph("monstats|1|zombie|placeholder", "levels|1|Moor|placeholder"))
        self.assertNotIn(("Moor", "zombie"), dead)


class DeadRows(unittest.TestCase):
    def test_disabled_placeholders_pass(self):
        placeholders = ph("uniqueitems|1|Dead|placeholder", "setitems|1|DeadPiece|placeholder",
                          "runes|1|Dead RW|placeholder", "runes|2|Blank|blank")
        self.assertEqual(D.live_dead_rows(world(), placeholders), [])

    def test_each_kind_of_live_placeholder_is_reported(self):
        placeholders = ph("uniqueitems|0|Real|placeholder", "setitems|0|Piece|placeholder", "runes|0|Stealth|placeholder")
        got = {(t, k) for t, k, _ in D.live_dead_rows(world(), placeholders)}
        self.assertEqual(got, {("uniqueitems", "Real"), ("setitems", "Piece"), ("runes", "Stealth")})

    def test_a_blank_runeword_with_a_rune_is_live(self):
        runes = T("Name|complete|Rune1", "Odd|1|r01")
        self.assertEqual(D.live_dead_rows(world(runes=runes), ph("runes|0|Odd|blank"))[0][:2], ("runes", "Odd"))

    def test_live_rows_on_a_placeholder_base_item_or_rune(self):
        placeholders = ph("weapons|1|axe|placeholder", "misc|1|r02|placeholder")
        got = D.live_dead_rows(world(), placeholders)
        self.assertEqual({(t, k) for t, k, _ in got}, {("uniqueitems", "Real"), ("runes", "Stealth")})
        self.assertTrue(all("placeholder item" in why for *_, why in got))

    def test_disabled_or_unspawnable_rows_on_a_placeholder_base_are_fine(self):
        placeholders = ph("weapons|1|axe|placeholder")
        uq = T("index|disabled|spawnable|code", "A|1|1|axe", "B|0|0|axe")
        self.assertEqual(D.live_dead_rows(world(uniqueitems=uq), placeholders), [])


class Token(unittest.TestCase):
    def cm(self, row):
        return T("description|enabled|op|numinputs|input 1|input 2|input 3|input 4|output", row)

    def test_intact_recipe_passes(self):
        self.assertEqual(D.token_problems(tc_world(), []), [])

    def test_disabled(self):
        got = D.token_problems(tc_world(cubemain=self.cm("t|0||4|tes|ceh|bet|fed|toa")), [])
        self.assertEqual(got, ["enabled is '0'"])

    def test_wrong_input_count_or_inputs(self):
        got = D.token_problems(tc_world(cubemain=self.cm("t|1||3|tes|ceh|bet||toa")), [])
        self.assertEqual(len(got), 2)
        self.assertIn("numinputs", got[0])
        self.assertIn("inputs are", got[1])

    def test_conditional_recipe(self):
        got = D.token_problems(tc_world(cubemain=self.cm("t|1|2|4|tes|ceh|bet|fed|toa")), [])
        self.assertEqual(len(got), 1)
        self.assertIn("conditional", got[0])

    def test_two_recipes_or_none(self):
        two = T("description|enabled|op|numinputs|input 1|input 2|input 3|input 4|output",
                "a|1||4|tes|ceh|bet|fed|toa", "b|1||4|tes|ceh|bet|fed|toa")
        self.assertIn("2 recipes", D.token_problems(tc_world(cubemain=two), [])[0])
        self.assertIn("0 recipes", D.token_problems(tc_world(cubemain=self.cm("t|1||4|tes|ceh|bet|fed|xxx")), [])[0])

    def test_placeholder_essence_or_token(self):
        got = D.token_problems(tc_world(), ph("misc|1|fed|placeholder", "misc|2|toa|placeholder"))
        self.assertEqual(sorted(got), ["fed is a placeholder row", "toa is a placeholder row"])

    def test_missing_misc_row(self):
        got = D.token_problems(tc_world(misc=T("code", "tes", "ceh", "bet", "fed")), [])
        self.assertEqual(got, ["toa is not a misc row"])

    def test_essence_that_no_treasure_class_drops(self):
        tc = T("Treasure Class|Item1|Item2|Item3", "Boss TC|tes|ceh|bet", "Mon TC|axe||")
        got = D.token_problems(tc_world(treasureclassex=tc), [])
        self.assertEqual(len(got), 1)
        self.assertIn("drops fed", got[0])


class RealTables(unittest.TestCase):
    """The merge's own output passes every check."""

    @classmethod
    def setUpClass(cls):
        out = os.environ.get("MERGE_109D_OUT")
        if not out:
            raise unittest.SkipTest("MERGE_109D_OUT not set")
        sys.path.insert(0, str(REPO / "merge"))
        import column_map as M
        sys.path.insert(0, str(M.require_toolkit()))
        from shared.classic_import import ids
        cls.root = Path(out) / "global" / "excel"
        cls.T = lambda self, name: ids.Table(cls.root / (name + ".txt"), ids.KEY.get(name))
        path = REPO / "merge" / "placeholders-109d.tsv"
        cls.placeholders = [ln.split("\t") for ln in path.read_text("utf-8").splitlines()[1:]]

    def test_nothing_reachable(self):
        self.assertEqual(D.reachable_placeholders(self.T, self.placeholders), [])

    def test_no_dead_unique_set_or_runeword_live(self):
        self.assertEqual(D.live_dead_rows(self.T, self.placeholders), [])

    def test_token_recipe(self):
        self.assertEqual(D.token_problems(self.T, self.placeholders), [])

    def test_the_checks_see_the_real_rows(self):
        # a check that walks nothing passes everything: the sets and TCs must be non-trivial
        for name, floor in (("uniqueitems", 100), ("setitems", 20), ("runes", 50), ("superuniques", 20)):
            self.assertGreater(len(self.T(name).rows), floor, name)
        chests = [r[0] for r in self.T("treasureclassex").rows if D.CHEST.fullmatch(r[0])]
        self.assertEqual(len(chests), 45)
        for status in ("uniqueitems", "setitems", "runes"):
            self.assertTrue(D.dead_keys(self.placeholders, status), status)


if __name__ == "__main__":
    unittest.main()
