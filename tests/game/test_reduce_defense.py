import unittest

import reduce_defense as rd


class ReduceDefenseTest(unittest.TestCase):
    def test_itd_zeroes_a_plain_monster(self):
        self.assertEqual(rd.classic(1000, 1, 0), 0)

    def test_itd_refused_in_the_boss_set(self):
        self.assertEqual(rd.classic(1000, 1, 0, umbrella=True), 1000)

    def test_itd_has_no_effect_on_a_player(self):
        self.assertEqual(rd.classic(1000, 1, 0, monster=False), 1000)

    def test_reduce_leaves_the_stat_fraction(self):
        self.assertEqual(rd.classic(1000, 0, 50), 500)
        self.assertEqual(rd.classic(1000, 0, 30), 300)
        self.assertEqual(rd.classic(999, 0, 50), 499)

    def test_reduce_is_not_halved_on_bosses(self):
        self.assertEqual(rd.classic(1000, 0, 50, umbrella=True), 500)
        self.assertEqual(rd.d2r(1000, 0, 50, boss=True), 750)  # stock D2R removes 25%

    def test_two_minus_50_items_change_nothing(self):
        self.assertEqual(rd.classic(1000, 0, 100), 1000)
        self.assertEqual(rd.d2r(1000, 0, 100), 0)

    def test_negative_stat_leaves_negative_defense(self):
        self.assertEqual(rd.classic(1000, 0, -25), -250)
        self.assertEqual(rd.classic(999, 0, -25), -249)
        self.assertEqual(rd.d2r(1000, 0, -25), 1000)  # stock D2R ignores a stat below 1

    def test_product_wraps_to_32_bits(self):
        self.assertEqual(rd.classic(0x40000000, 0, 4), 0)
        self.assertEqual(rd.classic(0x7FFFFFFF, 0, 2), 0)  # -2 / 100

    def test_d2r_itd_allows_champions_but_not_bosses(self):
        self.assertEqual(rd.d2r(1000, 1, 0, champion=True), 0)
        self.assertEqual(rd.d2r(1000, 1, 0, boss=True), 1000)

    def test_itd_then_reduce(self):
        self.assertEqual(rd.classic(1000, 1, 50), 0)
        self.assertEqual(rd.classic(1000, 1, 50, umbrella=True), 500)


if __name__ == "__main__":
    unittest.main()
