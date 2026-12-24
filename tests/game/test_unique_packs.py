import unittest

from unique_packs import Mon, judge

NORMAL, LIFE = Mon(58, 68, 5905, 600), (507, 836)
LEADER, FOLLOWER = Mon(58, 71, 29525, 4800), Mon(58, 68, 5905, 1400)


class UniquePacks(unittest.TestCase):
    def test_the_1_09d_pack_passes(self):
        self.assertIn("2 followers", judge(NORMAL, LIFE, LEADER, [FOLLOWER, FOLLOWER]))

    def test_every_d2r_difference_fails(self):
        for what, leader, followers in (
                ("Fallen followers", LEADER, [FOLLOWER, FOLLOWER._replace(cls=19)]),
                ("+3 levels", LEADER, [FOLLOWER._replace(level=71)]),
                ("x5 experience", LEADER, [FOLLOWER._replace(experience=29525)]),
                ("life not doubled", LEADER, [FOLLOWER._replace(max_life=700)]),
                ("no followers", LEADER, []),
                ("leader without its levels", LEADER._replace(level=68), [FOLLOWER]),
                ("leader without its experience", LEADER._replace(experience=5905), [FOLLOWER])):
            with self.subTest(what), self.assertRaises(AssertionError):
                judge(NORMAL, LIFE, leader, followers)


if __name__ == "__main__":
    unittest.main()
