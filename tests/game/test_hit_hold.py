import unittest

import hit_click as hc
import hit_hold as hh
from test_hit_click import mode, req, stamp

# get-hit from frame 100 to 108 (server), the client leaves at 1.28 s, a little ahead of the server's mode line at 1.32 s
HIT_IN = mode(1.00, 100, 1, 4, end=108) + mode(1.32, 108, 4, 1)
CLIENT_IN = [(1.00, 1, 4), (1.28, 4, 1)]


def changes(*rows):
    return [(stamp(t), a, b) for t, a, b in rows]


def measure(text, ch, press=1.05, release=1.70, pm=4):
    return hh.measure(stamp(press), stamp(release), ch, hc.reqs(text), hc.modes(text), pm)


class MeasureTest(unittest.TestCase):
    def test_early_d2r(self):
        # D2R's answer: the held repeat is taken 1 frame before the mode end, the client animates and the server runs it
        text = HIT_IN + req(1.28, 107, 4, 7, 0, 7, end=108)
        p = measure(text, changes(*CLIENT_IN, (1.28, 1, 7)))
        self.assertEqual(p["cls"], "early")
        self.assertEqual(p["first_rel"], -1)
        self.assertEqual(p["phantoms"], 0)
        self.assertEqual(p["refused"], 0)
        self.assertAlmostEqual(p["held_after"], 0.42, places=2)

    def test_rule_refuses_then_retry(self):
        text = HIT_IN + req(1.28, 107, 4, 7, 1, 4, end=108) + req(1.34, 109, 1, 7, 0, 7)
        p = measure(text, changes(*CLIENT_IN, (1.28, 1, 7), (1.31, 7, 1), (1.34, 1, 7)))
        self.assertEqual(p["cls"], "retry")
        self.assertEqual(p["first_rel"], 1)
        self.assertEqual(p["refused"], 1)
        self.assertEqual(p["retries"], 0)
        self.assertEqual(p["client_starts"], 2)
        self.assertEqual(p["phantoms"], 1)  # the client animated at 1.28 and the server ran nothing

    def test_retries_counted(self):
        text = (HIT_IN + req(1.28, 107, 4, 7, 1, 4, end=108) + req(1.30, 108, 4, 7, 1, 4) + req(1.34, 109, 1, 7, 0, 7))
        p = measure(text, changes(*CLIENT_IN, (1.34, 1, 7)))
        self.assertEqual(p["refused"], 2)
        self.assertEqual(p["retries"], 1)

    def test_late_without_refusal(self):
        text = HIT_IN + req(1.36, 110, 1, 7, 0, 7)
        p = measure(text, changes(*CLIENT_IN, (1.36, 1, 7)))
        self.assertEqual(p["cls"], "late")
        self.assertEqual(p["first_rel"], 2)

    def test_new_block_ends_retry_window(self):
        # refused at L-1, the unit is blocked again at 109, a request at the end of that block is not a retry
        text = (HIT_IN + req(1.28, 107, 4, 7, 1, 4, end=108) + mode(1.36, 109, 1, 9, end=116)
                + req(1.60, 116, 9, 7, 1, 9))
        p = measure(text, changes(*CLIENT_IN, (1.28, 1, 7)))
        self.assertEqual(p["refused"], 2)
        self.assertEqual(p["retries"], 0)

    def test_stuck(self):
        text = HIT_IN + req(1.28, 107, 4, 7, 1, 4, end=108)
        p = measure(text, changes(*CLIENT_IN, (1.28, 1, 7)))
        self.assertEqual(p["cls"], "stuck")
        self.assertEqual(p["phantoms"], 1)

    def test_walk_is_not_counted(self):
        text = HIT_IN + req(1.34, 109, 1, 2, 0, 2)
        p = measure(text, changes(*CLIENT_IN))
        self.assertEqual(p["cls"], "walk")
        self.assertEqual(hh.summary([p]).split(";")[0], "0 counted presses (1 not counted: stale or walk)")

    def test_stale_when_not_in_get_hit(self):
        p = measure(HIT_IN, changes(*CLIENT_IN), press=2.0, release=2.5)
        self.assertEqual(p["cls"], "stale")

    def test_walk_requests_ignored(self):
        text = HIT_IN + req(1.28, 107, 4, 2, 4, 4, end=108) + req(1.34, 109, 1, 7, 0, 7)
        p = measure(text, changes(*CLIENT_IN, (1.34, 1, 7)))
        self.assertEqual(p["refused"], 0)


class SummaryTest(unittest.TestCase):
    def ps(self):
        text = HIT_IN + req(1.28, 107, 4, 7, 0, 7, end=108)
        return [measure(text, changes(*CLIENT_IN, (1.28, 1, 7)))]

    def test_summary(self):
        s = hh.summary(self.ps())
        self.assertIn("1 counted presses", s)
        self.assertIn("[-1]", s)

    def test_verdict_counts(self):
        with self.assertRaises(AssertionError):
            hh.verdict(self.ps(), 14, 4, 6)
        self.assertIn("mode 4", hh.verdict(self.ps(), 1, 1, 0))

    def test_verdict_rejects_short_hold(self):
        ps = self.ps()
        ps[0]["held_after"] = 0.1
        with self.assertRaises(AssertionError):
            hh.verdict(ps, 1, 1, 0)

    def test_enough(self):
        self.assertTrue(hh.enough(self.ps(), 1, 1, 0))
        self.assertFalse(hh.enough(self.ps(), 1, 1, 1))


if __name__ == "__main__":
    unittest.main()
