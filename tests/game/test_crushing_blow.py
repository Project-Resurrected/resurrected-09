import unittest

import crushing_blow as cb


class CrushingBlowTest(unittest.TestCase):
    def test_normal_monster_loses_a_quarter(self):
        self.assertEqual(cb.classic(1000, 0), 750)
        self.assertEqual(cb.d2r(1000, 0), 750)

    def test_boss_loses_a_tenth_not_an_eighth(self):
        self.assertEqual(cb.classic(1000, 0, boss=True), 900)
        self.assertEqual(cb.d2r(1000, 0, boss=True), 875)

    def test_missile_doubles_the_divisor(self):
        self.assertEqual(cb.classic(1000, 0, missile=1), 875)
        self.assertEqual(cb.classic(1000, 0, boss=True, missile=1), 950)

    def test_resist_reduces_the_blow_and_caps_at_100(self):
        self.assertEqual(cb.classic(1000, 50), 875)
        self.assertEqual(cb.classic(1000, 150), 1000)
        self.assertEqual(cb.classic(1000, -20), 750)  # a negative resist is not applied

    def test_life_never_below_zero(self):
        self.assertEqual(cb.classic(0, 0), 0)


if __name__ == "__main__":
    unittest.main()
