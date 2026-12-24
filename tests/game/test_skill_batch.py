import json
import unittest
from pathlib import Path

import skill_batch as sb

PATCHES = Path(__file__).resolve().parents[2] / "patches"


def cells(*files):
    out = {}
    for f in files:
        for op in json.loads((PATCHES / f).read_text("utf-8"))["ops"]:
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
        c = cells("349-skill-params.json", "360-skill-missile-cells.json", "365-skill-cells.json", "368-skill-cells.json")
        param = lambda skill, n: int(c[skill][f"Param{n}"])  # noqa: E731
        want = {r: v[0] for r, v in sb.EXPECT.items()}
        self.assertEqual(want["weaken"], param("Weaken", 5))
        self.assertEqual(want["axe-mastery"], param("Axe Mastery", 1))
        self.assertEqual(want["axe-mastery"], param("Axe Mastery", 3))
        self.assertEqual(want["battle-command"], param("Battle Command", 3))
        self.assertEqual(want["oak-sage"], param("Oak Sage Aura", 3))
        self.assertEqual((want["wolverine-rating"], want["wolverine-damage"]), (param("Wolverine Aura", 3), param("Wolverine Aura", 5)))
        self.assertEqual(want["barbs"], param("Barbs Aura", 3))
        self.assertEqual(want["prayer-pulse"], int(c["Prayer"]["EMin"]) + 19 * int(c["Prayer"]["EMinLev1"]))
        self.assertEqual(want["skeleton-speed"], int(c["Raise Skeleton"]["passivecalc4"]))
        self.assertEqual({c[a]["perdelay"] for a in ("Holy Fire", "Prayer")}, {"75"})

    def test_formulas(self):
        self.assertEqual([sb.dm(n, 10, 100) for n in (1, 20)], [23, 85])  # Cold Mastery's, checked in game (#172)
        self.assertEqual(sb.ln(30, 3, 1), 32)
        self.assertEqual(sb.EXPECT["cloak"], (-52, -95))


class JudgeTest(unittest.TestCase):
    def test_drops_and_rises(self):
        samples = [(0, 100), (1, 100), (2, 90), (3, 95), (4, 80)]
        self.assertEqual(sb.drops(samples), [2, 4])
        self.assertEqual(sb.rises(samples), [5])

    def test_pulse(self):
        self.assertIn("3.00 s", sb.pulse([0, 3, 6, 9]))
        for bad in ([0, 2, 4, 6, 8], [0, 3, 6]):  # D2R's delay; too few
            with self.assertRaises(AssertionError):
                sb.pulse(bad)

    def test_released(self):
        self.assertIn("all three", sb.released([0, 1, 2, 3, 0], 2))
        for bad in ([0, 1, 2, 3, 2], [0, 1, 2, 3], [0, 1, 2, 0]):  # one spent; no attack landed; two charges only
            with self.assertRaises(AssertionError):
                sb.released(bad, 2)
        with self.assertRaisesRegex(AssertionError, "run out"):
            sb.released([0, 1, 2, 3, 0], 9)  # it ended by itself

    def test_every_resist_counts(self):
        self.assertIn("bear", sb.resists("bear-resist", [0, 0, 0, 0]))
        sb.resists("shadow-resist", [0, 30, 0, 0], gear=True)
        for row, bad, gear in (("bear-resist", [0, 85, 85, 85], False), ("shadow-resist", [0, 75, 75, 75], True), ("bear-resist", [], False)):
            with self.assertRaises(AssertionError):
                sb.resists(row, bad, gear)

    def test_life_ranges_do_not_meet_the_old_ones(self):
        low, high = 1974, 2467  # minion1 in Hell
        for kind, (new, old) in sb.LIFE.items():
            self.assertLess(old * high, new * low, kind)
            sb.life(kind, [new * low, new * high], low, high)
            with self.assertRaises(AssertionError):
                sb.life(kind, [int(old * low), int(old * high)], low, high)
            with self.assertRaises(AssertionError):
                sb.life(kind, [new * low], low, high)
        with self.assertRaises(AssertionError):
            sb.life("unique", [8 * low, 8 * high, 12 * high], low, high)  # only a champion has variants
        sb.life("champion", [4 * low, 4 * high, 12 * low], low, high)  # a variant with more life

    def test_kind(self):
        self.assertEqual([sb.kind(t) for t in (0, 0x10, 9, 0xd, 0x2d, 0xb)], ["normal", "minion", "unique", "champion", "champion", "super"])

    def test_summary(self):
        self.assertIn("PASSED a", sb.summary([("a", "passed", "x")]))
        for bad in ([], [("a", "passed", "x"), ("b", "failed", "y")]):
            with self.assertRaises(AssertionError):
                sb.summary(bad)


if __name__ == "__main__":
    unittest.main()
