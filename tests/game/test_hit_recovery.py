import unittest

import hit_recovery as hr


def line(mode, req, left, d2r, final, flag=0, end=None):
    end = 100 + left if end is None else end
    return f"09-rules: hitrec: mode 0x{mode:x} requested 0x{req:x} flag {flag} end {end} frame 100 left {left} D2R {d2r} -> {final}\n"


ON = "".join(line(4, 8, 1, 0, 1) for _ in range(5)) + line(9, 2, 1, 0, 4) + line(4, 8, 5, 1, 1) + line(4, 1, 3, 0, 0)
D2R = "".join(line(4, 8, 1, 0, 0) for _ in range(5)) + line(9, 2, 1, 0, 0)


class HitRecoveryTest(unittest.TestCase):
    def test_parse(self):
        cs = hr.calls(ON)
        self.assertEqual(len(cs), 8)
        self.assertEqual(cs[0]["mode"], 4)
        self.assertEqual(cs[0]["req"], 8)
        self.assertEqual(cs[5]["left"], 1)

    def test_judged_skips_passes_and_no_timer(self):
        cs = hr.calls(ON + line(4, 8, 0, 0, 0, end=0))
        self.assertEqual(len(hr.judged(cs)), 7)  # the neutral request and the no-timer call are not judged

    def test_hooked_run_passes(self):
        self.assertIn("accepted after the hook 0", hr.verdict(hr.calls(ON), 5, True))

    def test_hooked_run_needs_enough_requests(self):
        with self.assertRaises(AssertionError):
            hr.verdict(hr.calls(ON), 7, True)

    def test_hook_off_fails_the_hooked_verdict(self):
        """The part off (D2R alone): the same trace has D2R accepting at 1 frame left, and the verdict fails."""
        with self.assertRaises(AssertionError) as e:
            hr.verdict(hr.calls(D2R), 5, True)
        self.assertIn("accepted in get-hit or block", str(e.exception))

    def test_a_wrong_walk_answer_fails(self):
        with self.assertRaises(AssertionError):
            hr.verdict(hr.calls(ON + line(4, 2, 1, 0, 1)), 5, True)

    def test_non_walk_minimum(self):
        with self.assertRaises(AssertionError) as e:
            hr.verdict(hr.calls(ON), 5, True, need_non_walk=9)
        self.assertIn("attack or cast", str(e.exception))
        self.assertIn("accepted after the hook 0", hr.verdict(hr.calls(ON), 5, True, need_non_walk=5))

    def test_control_passes_on_d2r_alone(self):
        self.assertIn("D2R accepted 6", hr.verdict(hr.calls(D2R), 5, False))

    def test_control_fails_on_hooked_trace(self):
        with self.assertRaises(AssertionError):
            hr.verdict(hr.calls(ON), 5, False)


if __name__ == "__main__":
    unittest.main()
