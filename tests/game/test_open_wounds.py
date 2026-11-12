import unittest

import open_wounds as ow


class OpenWoundsTest(unittest.TestCase):
    def test_classic_is_9_per_level_plus_40(self):
        self.assertEqual(ow.classic(1), -49)
        self.assertEqual(ow.classic(0), -49)
        self.assertEqual(ow.classic(30), -310)
        self.assertEqual(ow.classic(99), -931)

    def test_boss_and_player_are_halved(self):
        self.assertEqual(ow.classic(30, boss=True), -155)
        self.assertEqual(ow.classic(30, player=True), -155)
        self.assertEqual(ow.classic(1, boss=True), -24)

    def test_d2r_curve_segments(self):
        self.assertEqual(ow.d2r(1), -40)
        self.assertEqual(ow.d2r(15), -166)
        self.assertEqual(ow.d2r(16), -184)
        self.assertEqual(ow.d2r(31), -463)
        self.assertEqual(ow.d2r(46), -877)
        self.assertEqual(ow.d2r(61), -1426)

    def test_d2r_player_divisors(self):
        self.assertEqual(ow.d2r(30, melee=True, player=True), -54)
        self.assertEqual(ow.d2r(30, melee=False, player=True), -109)


if __name__ == "__main__":
    unittest.main()
