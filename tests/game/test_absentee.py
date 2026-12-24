import unittest

import absentee

HIT = "[09-rules] absentee: owner in town, missile 69 hits monster 5 id 12: life 51200 -> 48000"
DENIED = "absentee: owner in town, missile 69 hits monster 5 id 12: life 51200 -> 51200"


class Parse(unittest.TestCase):
    def test_hits_and_damage(self):
        got = absentee.hits(f"noise\n{HIT}\n{DENIED}\n")
        self.assertEqual([(h.missile, h.unit, h.before, h.after) for h in got], [(69, 12, 51200, 48000), (69, 12, 51200, 51200)])
        self.assertEqual(absentee.damaging(got), got[:1])


if __name__ == "__main__":
    unittest.main()
