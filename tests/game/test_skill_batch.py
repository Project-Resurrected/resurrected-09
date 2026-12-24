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
        self.assertEqual(want["battle-command"], param("Battle Command", 3))
        self.assertEqual(want["oak-sage"], param("Oak Sage Aura", 3))
        self.assertEqual((want["wolverine-rating"], want["wolverine-damage"]), (param("Wolverine Aura", 3), param("Wolverine Aura", 5)))
        self.assertEqual(want["barbs"], param("Barbs Aura", 3))
        self.assertEqual(want["skeleton-speed"], int(c["Raise Skeleton"]["passivecalc4"]))

    def test_formulas(self):
        self.assertEqual([sb.dm(n, 10, 100) for n in (1, 20)], [23, 85])  # Cold Mastery's, checked in game (#172)
        self.assertEqual(sb.ln(30, 3, 1), 32)


class JudgeTest(unittest.TestCase):
    def test_drops(self):
        samples = [(0, 100), (1, 100), (2, 90), (3, 95), (4, 80)]
        self.assertEqual(sb.drops(samples), [2, 4])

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
