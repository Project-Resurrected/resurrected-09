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
        self.assertEqual(rd.d2r(1000, 0, 50, types=rd.TYPE_SUPER), 750)  # stock D2R removes 25%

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

    def test_d2r_itd_refusal_set(self):
        self.assertEqual(rd.d2r(1000, 1, 0, types=rd.TYPE_CHAMPION), 0)  # a champion-only monster is zeroed
        self.assertEqual(rd.d2r(1000, 1, 0, types=rd.TYPE_UNIQUE), 1000)
        self.assertEqual(rd.d2r(1000, 1, 0, types=rd.TYPE_SUPER), 1000)
        self.assertEqual(rd.d2r(1000, 1, 0, types=0xd), 1000)  # a console champion carries bit 8 as well
        self.assertEqual(rd.d2r(1000, 1, 0, boss_flag=True), 1000)
        self.assertEqual(rd.d2r(1000, 1, 0, pet=True), 1000)
        self.assertEqual(rd.d2r(1000, 1, 0), 0)
        self.assertEqual(rd.d2r(1000, 1, 0, monster=False), 1000)

    def test_d2r_halving_set(self):
        self.assertEqual(rd.d2r(1000, 0, 50), 500)
        self.assertEqual(rd.d2r(1000, 0, 50, types=rd.TYPE_UNIQUE), 500)  # not halved
        self.assertEqual(rd.d2r(1000, 0, 50, types=0xd), 500)  # not halved
        self.assertEqual(rd.d2r(1000, 0, 50, types=rd.TYPE_SUPER), 750)
        self.assertEqual(rd.d2r(1000, 0, 50, boss_flag=True), 750)
        self.assertEqual(rd.d2r(1000, 0, 50, pet=True), 750)
        self.assertEqual(rd.d2r(1000, 0, 50, player=True), 750)

    def test_d2r_reduce_value_clamp_and_floor(self):
        self.assertEqual(rd.d2r(80, 0, 30), 56)  # removes 30%: 1.09d leaves 24
        self.assertEqual(rd.classic(80, 0, 30), 24)
        self.assertEqual(rd.d2r(80, 0, 100), 0)  # 1.09d leaves 80
        self.assertEqual(rd.d2r(80, 0, 250), 0)  # clamped to 100
        self.assertEqual(rd.d2r(80, 0, 0), 80)
        self.assertEqual(rd.d2r(80, 0, -25), 80)

    def test_the_discriminating_game_cases_differ(self):
        for args, kw in (((80, 0, 30), {}), ((80, 0, 100), {}), ((80, 0, 50), {"types": rd.TYPE_SUPER}),
                         ((80, 1, 50), {"types": rd.TYPE_SUPER}), ((80, 1, 0), {"types": rd.TYPE_CHAMPION})):
            umbrella = bool(kw.get("types"))
            self.assertNotEqual(rd.classic(*args, umbrella=umbrella), rd.d2r(*args, **kw), (args, kw))
        for args, kw in (((80, 0, 50), {}), ((80, 1, 0), {}), ((80, 1, 0), {"types": rd.TYPE_UNIQUE}),
                         ((80, 0, 50), {"types": rd.TYPE_UNIQUE})):  # the cases PR 195 run 3 had: equal to stock
            umbrella = bool(kw.get("types"))
            self.assertEqual(rd.classic(*args, umbrella=umbrella), rd.d2r(*args, **kw), (args, kw))

    def test_itd_then_reduce(self):
        self.assertEqual(rd.classic(1000, 1, 50), 0)
        self.assertEqual(rd.classic(1000, 1, 50, umbrella=True), 500)


if __name__ == "__main__":
    unittest.main()
