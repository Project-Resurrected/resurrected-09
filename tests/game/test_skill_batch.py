import json
import unittest
from pathlib import Path

import skill_batch as sb

PATCHES = Path(__file__).resolve().parents[2] / "patches"


def cells(*files):
    out = {}
    for f in files:
        for op in json.loads((PATCHES / f).read_text("utf-8")).get("ops", []):
            if op.get("table") == "skills":
                out.setdefault(op["key"], {}).update(op["set"])
    return out


class ExpectTest(unittest.TestCase):
    def test_every_row_fails_on_the_value_before_the_fix(self):
        for row, (want, old) in sb.EXPECT.items():
            self.assertNotEqual(want, old, row)
            self.assertIn(row, sb.expect(row, want))
            with self.assertRaisesRegex(AssertionError, "before the fix"):
                sb.expect(row, old)

    def test_the_numbers_are_the_patches(self):
        c = cells("349-skill-params.json", "360-skill-missile-cells.json", "365-skill-cells.json", "368-skill-cells.json", "354-skill-play.json")
        param = lambda skill, n: int(c[skill][f"Param{n}"])  # noqa: E731
        want = {r: v[0] for r, v in sb.EXPECT.items()}
        self.assertEqual(want["weaken"], param("Weaken", 5))
        self.assertEqual(want["battle-command"], param("Battle Command", 3))
        self.assertEqual(want["oak-sage"], param("Oak Sage Aura", 3))
        self.assertEqual((want["wolverine-rating"], want["wolverine-damage"]), (param("Wolverine Aura", 3), param("Wolverine Aura", 5)))
        self.assertEqual(want["barbs"], param("Barbs Aura", 3))
        self.assertEqual(want["skeleton-speed"], int(c["Raise Skeleton"]["passivecalc4"]))
        self.assertEqual(want["double-swing"], param("Double Swing", 5))
        self.assertEqual(want["decoy-life"], int(c["Dopplezon"]["calc3"]))

    def test_cells_without_a_game_row(self):
        """1.09d's values of the fixes that are only table cells: no game check reads them, so this is what keeps them. All patches in
        order, as the build applies them."""
        c, missiles = cells(*sorted(p.name for p in PATCHES.glob("*.json"))), {}
        for f in sorted(PATCHES.glob("*.json")):
            for op in json.loads(f.read_text("utf-8")).get("ops", []):
                if op.get("table") == "missiles":
                    missiles.setdefault(op["key"], {}).update(op["set"])
        want = {
            "Multiple Shot": {"calc1": "ln12", "calc3": ""},
            "Static Field": {"EType": "ltng"},
            "Decrepify": {"aurastat4": "", "aurastatcalc4": ""},
            "Golem Mastery": {"Param2": "20"},
            "Prayer": {"EMin": "2", "EMinLev1": "1", "EMinLev2": "1", "EMinLev3": "1", "EMinLev4": "1", "EMinLev5": "1", "perdelay": "75"},
            "Meditation": {"aurastat2": "", "aurastatcalc2": "", "perdelay": "75"},
            "Resist Fire": {"aurastat2": "", "aurastatcalc2": "", "passivestat1": "", "passivecalc1": "", "perdelay": "75"},
            "Holy Fire": {"perdelay": "75"},
            "Axe Mastery": {"Param1": "28", "Param2": "8", "Param3": "28", "Param4": "5"},
            "Taunt": {"aurastat1": "tohit"},
            "Summon Grizzly": {f"aurastat{n}": "" for n in range(1, 5)},
            "Summon Spirit Wolf": {"passivestat7": "damagepercent", "passivecalc7": "skill('Summon Grizzly'.ln12)"},
            "Cloak of Shadows": {"aurastatcalc1": "-dm56", "passivestat1": "", "passivecalc1": ""},
            "Shadow Warrior": {"Param5": "9", "aurastat3": "", "aurastat4": "", **{f"passivestat{n}": "" for n in range(6, 10)}},
            "Blade Fury": {"startmana": "3"},
            "Sacrifice": {"SrcDam": "128", "calc2": "par3"},
            "Impale": {"SrcDam": "128", "Param9": "0"},
            "FireGolem": {"aurastatcalc2": "100", "aurastat5": "item_absorbfire", "aurastatcalc5": "10000"},
            "Strafe": {"calc3": "1"},
            "Fade": {"aurastatcalc5": "100-dm34", "aurastat6": "", "aurastatcalc6": ""},
            "Power Strike": {"ToHit": "", "LevToHit": ""},
            "CorpseCycler": {"calc1": "dm12", "Param1": "3", "Param2": "12"},
            "VineCycler": {"calc2": "dm12", "Param1": "1", "Param2": "8"},
            "Fist of the Heavens": {"calc4": "999"},
            "Oak Sage": {"sumsk1calc": "min(lvl,20)"},
            "Enchant": {"aurastatcalc1": "edmn", "aurastatcalc2": "edmx"},
            "IronGolem": {"Param8": "0"},
        }
        for skill, values in want.items():
            self.assertEqual({col: c[skill].get(col) for col in values}, values, skill)
        self.assertEqual(missiles["blaze"]["Range"], "90 + (lvl * 25)")

    def test_hydra_heads_cast_a_skill_that_fires(self):
        heads = {op["key"]: op["set"] for op in json.loads((PATCHES / "354-hydra-missile.json").read_text("utf-8"))["ops"]}
        self.assertEqual(heads, {f"hydra{n}": {"Skill1": "HydraMissile"} for n in (1, 2, 3)})

    def test_formulas(self):
        self.assertEqual([sb.dm(n, 10, 100) for n in (1, 20)], [23, 85])  # Cold Mastery's, checked in game (#172)
        self.assertEqual(sb.ln(30, 3, 1), 32)


class JudgeTest(unittest.TestCase):
    def test_drops(self):
        samples = [(0, 100), (1, 100), (2, 90), (3, 95), (4, 80)]
        self.assertEqual(sb.drops(samples), [2, 4])

    def test_mana_per_life(self):
        """400-point hits under a level 20 Energy Shield (63%, 2 mana a point) at 75% resist, with a little regeneration between them."""
        def samples(mana):
            return [(5000, 2000), (5000 - 37, 2000 - mana), (5000 - 36, 2001 - mana), (5000 - 73, 2001 - 2 * mana)]
        self.assertEqual(sb.mana_per_life(samples(126)), (252 / 74, 2))  # 1.09d: 3.4
        self.assertGreater(sb.mana_per_life(samples(504))[0], 13)  # D2R
        self.assertEqual(sb.mana_per_life([(100, 50), (63, 50)]), (0, 1))  # no shield
        with self.assertRaisesRegex(AssertionError, "no hit"):
            sb.mana_per_life([(100, 50), (100, 40)])

    def test_released(self):
        self.assertIn("all three", sb.released([0, 1, 2, 3, 0], 2))
        for bad in ([0, 1, 2, 3, 2], [0, 1, 2, 3], [0, 1, 2, 0]):  # one spent; no attack landed; two charges only
            with self.assertRaises(AssertionError):
                sb.released(bad, 2)
        with self.assertRaisesRegex(AssertionError, "run out"):
            sb.released([0, 1, 2, 3, 0], 9)  # it ended by itself

    def test_summary(self):
        self.assertIn("PASSED a", sb.summary([("a", "passed", "x")]))
        for bad in ([], [("a", "passed", "x"), ("b", "failed", "y")]):
            with self.assertRaises(AssertionError):
                sb.summary(bad)


if __name__ == "__main__":
    unittest.main()
