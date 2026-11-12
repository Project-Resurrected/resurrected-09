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

    def test_patched_sink_takes_the_exact_resist_step_for_a_big_blow(self):
        # life 19469256, boss, resist 50: blow 1946925, 1.09d takes 973462 off the blow
        self.assertEqual(cb.classic(19469256, 50, boss=True), 18495793)

    def test_unpatched_sink_rounded_a_big_blow_resist_down_first(self):
        self.assertEqual(cb.unpatched_sink(19469256, 50, boss=True), 18495781)  # 12 points less taken off the blow
        self.assertEqual(cb.unpatched_sink(1000, 50), cb.classic(1000, 50))  # a small blow is the same
        self.assertEqual(cb.unpatched_sink(19469256, 0, boss=True), cb.classic(19469256, 0, boss=True))
        self.assertEqual(cb.unpatched_sink(0x100000 * 4, 50), cb.classic(0x100000 * 4, 50))  # one below the threshold
        self.assertEqual(cb.unpatched_sink(0x100001 * 4, 99), 0x100001 * 4 - (0x100001 - 0x100001 // 100 * 99))

    def test_resist_product_wraps_in_32_bits_as_1_09d(self):
        # blow 0x2000000 (33554432) at resist 100: 3355443200 wraps to -939524096, /100 truncates to -9395240
        life = 0x2000000 * 4
        self.assertEqual(cb.classic(life, 100), life - (0x2000000 + 9395240))
        self.assertEqual(cb.classic(life, 50), life - (0x2000000 - 16777216))  # 1677721600 < 2^31: exact

    def test_life_never_below_zero(self):
        self.assertEqual(cb.classic(0, 0), 0)


if __name__ == "__main__":
    unittest.main()
