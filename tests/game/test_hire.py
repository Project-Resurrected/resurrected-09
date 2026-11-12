import unittest

import hire

LOG = """09-rules: hirelevel: row 0 level 5 player 60 (version 1 type 1 difficulty 0)
09-rules: hirelevel: row 6 level 57 player 60 (version 0 type 2 difficulty 1)
09-rules: hiregear: probe class 560 -> 4 (target the cave)
09-rules: hiregear: probe class 271 -> 8 (target the cave)
"""
LEVELS = {(100, 0): [3, 25, 49], (0, 6): [9, 31, 55]}


class HireTest(unittest.TestCase):
    def test_parse(self):
        h = hire.hirings(LOG)
        self.assertEqual([(x["row"], x["level"], x["version"]) for x in h], [(0, 5, 100), (6, 57, 0)])
        self.assertEqual(hire.gear_answers(LOG), {560: (4, "the cave"), 271: (8, "the cave")})

    def test_patched_rule(self):
        h = hire.hirings(LOG)
        self.assertEqual(hire.allowed_levels(h[0], LEVELS, True), {3, 4, 5, 6, 7, 25, 26, 27, 28, 29, 49, 50, 51, 52, 53})
        self.assertEqual(hire.allowed_levels({**h[0], "player": 4}, LEVELS, True), {3, 4})
        self.assertEqual(hire.verify_levels(h[:1] + [{**h[1], "level": 31}], LEVELS, True)["hirings"], 2)

    def test_patched_rejects_d2r_levels_only(self):
        with self.assertRaises(AssertionError):  # every hireling in D2R's window: the rules are not told apart
            hire.verify_levels([{"row": 6, "level": 57, "player": 60, "version": 0, "type": 2, "difficulty": 1}], LEVELS, True)

    def test_d2r_rule(self):
        h = hire.hirings(LOG)
        self.assertEqual(hire.allowed_levels(h[1], LEVELS, False), {55, 56, 57, 58, 59})
        self.assertEqual(hire.allowed_levels(h[0], LEVELS, False), {59})
        self.assertEqual(hire.allowed_levels({**h[1], "player": 3}, LEVELS, False), {2})
        with self.assertRaises(AssertionError):
            hire.verify_levels(h[:1], LEVELS, False)

    def test_gear(self):
        self.assertEqual(hire.verify_gear({560: (4, "the cave"), 561: (4, "the cave"), 271: (8, "the cave")}, True)["barbarian"], [4, 4])
        base = {c: (8, "0x3473d0, D2R's") for c in (560, 561, 271)}
        self.assertEqual(hire.verify_gear(base, False)["classes"], 3)
        with self.assertRaises(AssertionError):
            hire.verify_gear(base, True)
        with self.assertRaises(AssertionError):
            hire.verify_gear({560: (4, "the cave"), 561: (4, "the cave")}, False)
        with self.assertRaises(AssertionError):
            hire.verify_gear({560: (4, "the cave"), 271: (4, "the cave")}, True)


if __name__ == "__main__":
    unittest.main()
