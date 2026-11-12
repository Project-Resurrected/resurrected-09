import unittest

import block_lock as bl

TEXT = """\
09-rules: blocklock: roll frame 100 mode 1 class 4 flags 10 started 1 last 100 fbr 40
09-rules: blocklock: roll frame 104 mode 9 class 4 flags 10 started 1 last 104 fbr 40
09-rules: blocklock: roll frame 112 mode 1 class 4 flags 8010 started 1 last 112 fbr 40
09-rules: blocklock: roll frame 140 mode 1 class 4 flags 10 started 1 last 140 fbr 40
09-rules: something else
"""


class BlockLockTest(unittest.TestCase):
    def test_rolls_parse(self):
        rs = bl.rolls(TEXT)
        self.assertEqual(len(rs), 4)
        self.assertEqual(rs[2]["flags"], 0x8010)
        self.assertEqual(rs[0]["fbr"], 40)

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
