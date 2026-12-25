import unittest

import audit_batch as ab


class JudgeTest(unittest.TestCase):
    def test_speeds(self):
        self.assertEqual(ab.speeds([ab.FAST, 5], 1), (60, 200))  # D2R: 100 and 100
        self.assertEqual(ab.speeds([ab.FAST], 12), (42, 200))
        self.assertEqual(ab.speeds([ab.GHOSTLY], 1), (-50, 100))
        self.assertEqual(ab.speeds([ab.FANATIC, ab.FAST], 1), (210, 200))
        self.assertEqual(ab.speeds([ab.POSSESSED], 1), (0, 100))

    def test_aura_fails_on_d2rs(self):
        self.assertIn("level 34", ab.aura({0: 1, 102: 34}, 68))
        for skills in ({368: 11}, {102: 11}, {}, {98: 17, 122: 17}):
            with self.assertRaises(AssertionError):
                ab.aura(skills, 68)

    def test_hits(self):
        self.assertIn("5 hits", ab.waits([0, 1.0, 2.04, 3.1, 4.2]))
        for hits in ([0, 1, 2, 2.4, 3.4, 4.4], [0, 1]):
            with self.assertRaises(AssertionError):
                ab.waits(hits)
        self.assertIn("4 delays", ab.shared([(0, 100), (0, 126), (0, 151), (0, 180)]))
        for delays in ([], [(0, 100), (0, 110), (0, 140), (0, 170)], [(7, 100), (8, 126), (9, 152), (10, 178)]):
            with self.assertRaises(AssertionError):
                ab.shared(delays)
        self.assertIn("3 of 5", ab.crowds([0, 0.2, 0.4, 0.6, 2]))
        with self.assertRaises(AssertionError):
            ab.crowds([0, 1, 2, 3, 4])


if __name__ == "__main__":
    unittest.main()
