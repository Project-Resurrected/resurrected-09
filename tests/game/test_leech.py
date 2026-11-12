"""Unit test of the leech model (#29):  python -m unittest discover -s tests/game"""
import unittest

from leech import classic, classic_109d, d2r


class LeechTest(unittest.TestCase):
    def test_hell_example(self):
        # 5% life steal in Hell (divisor 3) on a 10-point hit: 1.09d steals 1% (0.1 life), D2R 1.67% (0.16 life)
        self.assertEqual(classic(5, 3, 2560), 25)
        self.assertEqual(d2r(5, 3, 2560), 42)

    def test_fed_percent_gives_109d(self):
        # D2R's own steps fed pct // divisor * divisor equal 1.09d's damage * (pct / divisor) / 100, every case
        for divisor in (1, 2, 3, 4):
            for pct in range(0, 120):
                for damage in (0, 1, 7, 100, 255, 256, 999, 2560, 12345, 65535, 0x100000):
                    self.assertEqual(classic(pct, divisor, damage), classic_109d(pct, divisor, damage),
                                     (pct, divisor, damage))

    def test_normal_divisor_1_unchanged(self):
        for pct in range(0, 50):
            self.assertEqual(classic(pct, 1, 5000), d2r(pct, 1, 5000))

    def test_drain_scales_both(self):
        self.assertEqual(classic(6, 2, 2560, drain=50), 3 * 2560 * 64 // 100 * 50 // 100 >> 6)
        self.assertEqual(classic(6, 2, 2560, drain=0), 0)

    def test_outside_plain_branch_refused(self):
        with self.assertRaises(AssertionError):
            d2r(5, 3, 0x100001)


if __name__ == "__main__":
    unittest.main()
