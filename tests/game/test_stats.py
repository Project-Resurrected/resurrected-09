"""Unit test of the statistical helper:  python -m unittest discover -s tests/game"""
import unittest

from stats import assert_rate, count, tolerance_for


class StatsTest(unittest.TestCase):
    def test_same_seed_same_count(self):
        trial = lambda rng: rng.random() < 0.3  # noqa: E731
        self.assertEqual(count(trial, 5000, seed=1), count(trial, 5000, seed=1))

    def test_fair_rate_passes(self):
        hits = count(lambda rng: rng.randrange(100) < 25, 20000, seed=9)
        self.assertIn("expected 0.2500", assert_rate(hits, 20000, 0.25))

    def test_wrong_rate_fails(self):
        hits = count(lambda rng: rng.randrange(100) < 30, 20000, seed=9)  # 30% where 25% is expected
        with self.assertRaises(AssertionError):
            assert_rate(hits, 20000, 0.25)

    def test_explicit_tolerance(self):
        assert_rate(46, 100, 0.42, tolerance=0.05)
        with self.assertRaises(AssertionError):
            assert_rate(48, 100, 0.42, tolerance=0.05)

    def test_default_tolerance_is_four_sigma(self):
        self.assertAlmostEqual(tolerance_for(0.25, 10000), 4 * (0.25 * 0.75 / 10000) ** 0.5)

    def test_bad_input(self):
        for args in ((5, 0, 0.5), (11, 10, 0.5), (5, 10, 1.5)):
            with self.assertRaises(AssertionError):
                assert_rate(*args)


if __name__ == "__main__":
    unittest.main()
