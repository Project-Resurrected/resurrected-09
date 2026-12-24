import unittest

import block_lock as bl

TEXT = """\
09-rules: blocklock: roll frame 100 mode 1 class 4 flags 10 started 1 last 100 fbr 40
09-rules: blocklock: roll frame 104 mode 9 class 4 flags 10 started 1 last 104 fbr 40
09-rules: blocklock: roll frame 112 mode 1 class 4 flags 8010 started 1 last 112 fbr 40
09-rules: blocklock: roll frame 140 mode 1 class 4 flags 10 started 1 last 140 fbr 40
09-rules: something else
"""

TEXT2 = """09-rules: blocklock: roll frame 100 mode 1 class 4 flags 10 started 1 last 100 fbr 40 after 9 skill -1
09-rules: blocklock: roll frame 101 mode 1 class 4 flags 10 started 1 last 101 fbr 40 after 1 skill -1
09-rules: blocklock: roll frame 110 mode 19 class 4 flags 8010 started 1 last 110 fbr 40 after 9 skill -1
09-rules: blocklock: roll frame 120 mode 12 class 6 flags 10 started 1 last 120 fbr 0 after 12 skill 255
09-rules: blocklock: roll frame 130 mode 18 class 6 flags 10 started 1 last 130 fbr 0 after 9 skill 266
09-rules: blocklock: roll frame 140 mode 1 class 4 flags 8010 started 1 last 140 fbr 40 after 9 skill -1
"""


class BlockLockTest(unittest.TestCase):
    def test_rolls_parse(self):
        rs = bl.rolls(TEXT)
        self.assertEqual(len(rs), 4)
        self.assertEqual(rs[2]["flags"], 0x8010)
        self.assertEqual(rs[0]["fbr"], 40)

    def test_old_lines_have_no_after(self):
        r = bl.rolls(TEXT)[0]
        self.assertIsNone(r["after"])
        self.assertIsNone(r["skill"])

    def test_after_and_skill_parse(self):
        rs = bl.rolls(TEXT2)
        self.assertEqual([r["after"] for r in rs], [9, 1, 9, 12, 9, 9])
        self.assertEqual(rs[3]["skill"], 255)

    def test_a_start_needs_block_mode_after(self):
        # the roll at 101 ended in mode 1 (a refused request, the stat moved anyway) and the one at 110 began in knockback (0x13), which counts: since #37 it is a real start
        self.assertEqual(bl.starts(bl.rolls(TEXT2)), [100, 110, 130, 140])

    def test_block_rolls_and_interrupted(self):
        rs = bl.rolls(TEXT2)
        kick = bl.block_rolls(rs, 0xc)
        self.assertEqual(len(kick), 1)
        self.assertFalse(bl.interrupted(kick[0]))
        fury = bl.block_rolls(rs, 0x12, 266)
        self.assertEqual(len(fury), 1)
        self.assertTrue(bl.interrupted(fury[0]))
        self.assertEqual(bl.block_rolls(rs, 0x12, 10), [])

    def test_bad_rolls(self):
        cut = {"mode": 12, "after": 9, "started": 1}
        by_part = {"mode": 12, "after": 12, "started": 0}
        by_intgate = {"mode": 12, "after": 12, "started": 1}
        self.assertEqual(bl.bad_rolls([by_part, by_intgate, cut], False), [by_intgate, cut])
        self.assertEqual(bl.bad_rolls([cut, by_part], True), [by_part])
        self.assertEqual(bl.bad_rolls([by_part, cut], None), [])
        self.assertEqual(bl.bad_rolls([by_part], None), [by_part])

    def test_hits_parse(self):
        text = ("09-rules: blocklock: hit frame 628 call 3 mode 5 flags 5\n"
                "09-rules: blocklock: hit frame 9 call 4 mode 1 flags 8010\n")
        self.assertEqual(bl.hits(text), [(5, 5), (1, 0x8010)])

    def test_starts_and_gaps(self):
        rs = bl.rolls(TEXT)
        self.assertEqual(bl.starts(rs), [100, 112, 140])  # the roll at 104 is in mode 9
        self.assertEqual(bl.gaps(bl.starts(rs)), [12, 28])

    def test_no_gaps_from_one_start(self):
        self.assertEqual(bl.gaps([5]), [])
        self.assertEqual(bl.gaps([]), [])

    def test_cooldown_is_16_plus_fbr_over_8(self):
        self.assertEqual(bl.cooldown(0), 16)
        self.assertEqual(bl.cooldown(7), 16)
        self.assertEqual(bl.cooldown(40), 21)
        self.assertEqual(bl.cooldown(200), 41)
        self.assertEqual(bl.cooldown(-9), 15)  # trunc(-9 / 8) = -1


if __name__ == "__main__":
    unittest.main()
