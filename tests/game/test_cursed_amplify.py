import unittest

import cursed_amplify as ca

LOG = """09-rules: cursedtrace: cast unit=0000A1 clvl=85 roll=10 curse=0 level=-1 duration=-1
09-rules: cursedtrace: cast unit=0000A1 clvl=85 roll=50 curse=1 level=21 duration=900
09-rules: cursedtrace: cast unit=0000A1 clvl=85 roll=99 curse=1 level=21 duration=900
09-rules: cursedtrace: skip unit=0000A2 clvl=85
09-rules: cursedtrace: sampled 3
"""


def rolls(curses, level):
    """100 rolls, 0..99, one each, at clvl 85; `curses(r)` says whether roll r cursed, `level` is the level it carries."""
    return [{"unit": "u", "clvl": 85, "roll": r, "curse": curses(r), "level": level if curses(r) else -1, "duration": 1} for r in range(100)]


class CursedTest(unittest.TestCase):
    def test_levels(self):
        self.assertEqual([ca.level_109d(c) for c in (0, 3, 4, 8, 85, 99)], [1, 1, 1, 2, 21, 24])
        self.assertEqual([ca.level_d2r(c) for c in (0, 4, 5, 85, 99)], [1, 1, 2, 18, 20])

    def test_parse(self):
        ev = ca.casts(LOG)
        self.assertEqual([(e["roll"], e["curse"], e["level"]) for e in ev], [(10, False, -1), (50, True, 21), (99, True, 21)])
        self.assertEqual(ca.skips(LOG), 1)
        self.assertEqual(ca.sampled(LOG), 3)

    def test_patched_rule(self):
        out = ca.verify_patched(rolls(lambda r: r >= 50, 21))
        self.assertEqual((out["rolls"], out["cursed"], out["levels"]), (100, 50, [21]))

    def test_patched_wrong_level(self):
        with self.assertRaises(AssertionError):
            ca.verify_patched(rolls(lambda r: r >= 50, 18))  # D2R's clvl/5+1

    def test_patched_wrong_chance(self):
        with self.assertRaises(AssertionError):
            ca.verify_patched(rolls(lambda r: r < 50, 21))  # the roll rule turned round
        with self.assertRaises(AssertionError):
            ca.verify_patched(rolls(lambda r: r >= 30, 21))  # a table chance of 70%

    def test_rate_band_catches_a_stuck_chance(self):
        # every roll cursing is a 100% chance: the per-roll rule already fails, and so does the band
        ev = rolls(lambda r: True, 21)
        with self.assertRaises(AssertionError):
            ca.verify_patched(ev)

    def test_baseline_threshold(self):
        out = ca.verify_baseline(rolls(lambda r: r < 30, 18))
        self.assertEqual((out["v_low"], out["v_high"], out["cursed"]), (30, 30, 30))
        ev = rolls(lambda r: r < 30, 18)
        ev[5].update(curse=False, level=-1)
        ev[80].update(curse=True, level=18)
        with self.assertRaises(AssertionError):
            ca.verify_baseline(ev)  # not a threshold rule
        with self.assertRaises(AssertionError):
            ca.verify_baseline(rolls(lambda r: r < 30, 21))  # 1.09d's level on a baseline

    def test_band(self):
        lo, hi = ca.rate_band(200)
        self.assertTrue(0.39 < lo < 0.40 and 0.60 < hi < 0.61)


if __name__ == "__main__":
    unittest.main()
