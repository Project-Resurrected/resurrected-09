import unittest

import guest_tc as g

DROP = "monlevel: tc 559 level 0 -> row +0 (group 12, row level 68); the group would end at row +11; from 0x44143d"
NESTED = "monlevel: tc 224 level 0 -> row +0 (group 0, row level 0); the group would end at row +0; from 0x440d3b"
LATE = "monlevel: late class 141 type flags 0x0 level 76"
UPGRADED = "monlevel: tc 559 level 76 -> row +5 (group 12, row level 75); the group would end at row +11; from 0x44143d"


class GuestTcTest(unittest.TestCase):
    def test_lookups(self):
        rows = g.lookups(f"x\n{DROP}\n{NESTED}\n")
        self.assertEqual(rows[0], (559, 0, 0, 12, 68, 11, 0x44143d))
        self.assertEqual(rows[1][6], 0x440d3b)

    def test_old_line_without_caller(self):
        row = g.lookups("monlevel: tc 5 level 0 -> row +0 (group 0, row level 0); the group would end at row +0")[0]
        self.assertEqual(row[6], 0)

    def test_upgraded(self):
        self.assertEqual(len(g.upgraded(g.lookups(f"{DROP}\n{UPGRADED}"))), 1)

    def test_judge_passes_on_gated_drops(self):
        self.assertIn("none upgraded", g.judge(f"{LATE}\n{DROP}\n{NESTED}\n", 141))

    def test_judge_fails_on_an_upgrade(self):
        with self.assertRaises(AssertionError):
            g.judge(f"{LATE}\n{DROP}\n{UPGRADED}\n", 141)

    def test_judge_fails_when_the_drop_was_asked_at_the_monster_level(self):
        with self.assertRaises(AssertionError):
            g.judge(f"{LATE}\n{UPGRADED.replace('+5', '+0')}\n", 141)

    def test_judge_needs_the_drop_step_and_a_high_enough_monster(self):
        with self.assertRaises(AssertionError):
            g.judge(f"{LATE}\n{NESTED}\n", 141)
        with self.assertRaises(AssertionError):
            g.judge(f"monlevel: late class 141 type flags 0x0 level 40\n{DROP}\n", 141)


if __name__ == "__main__":
    unittest.main()
