import unittest

import dual_wield as dw

PATCHED = """09-rules: dualwield: unit=0000A1 type=0 mode=8 swing=first A=-20 B=0 v1=105 v2=155 avg=130 out=105 final=96
09-rules: dualwield: unit=0000A1 type=0 mode=8 swing=second A=-20 B=0 v1=105 v2=155 avg=130 out=155 final=71
"""


class DualWieldTest(unittest.TestCase):
    def test_trunc_half_goes_toward_zero(self):
        self.assertEqual([dw.trunc_half(n) for n in (5, -5, 4, -4, 0, 1, -1)], [2, -2, 2, -2, 0, 0, 0])

    def test_classic_formula(self):
        # A = -20, B = 0: s = -20, trunc(s/2) = -10; the swinging hand keeps its own rate offset by A and the half
        self.assertEqual(dw.classic(105, -20, 0), 105 + 20 - 10)
        self.assertEqual(dw.classic(155, 0, 30), 155 - 0 + 15)

    def test_parse(self):
        ev = dw.events(PATCHED)
        self.assertEqual([(e["swing"], e["out"], e["final"]) for e in ev], [("first", 105, 96), ("second", 155, 71)])

    def test_verify_patched_accepts_the_model_and_rejects_d2r(self):
        good = PATCHED.replace("out=105", "out=115").replace("out=155", "out=165")
        ev = dw.events(good)
        self.assertEqual(dw.verify(ev, True)["calls"], 2)
        with self.assertRaises(AssertionError):
            dw.verify(dw.events(PATCHED), True)

    def test_baseline_is_d2r_average(self):
        base = PATCHED.replace("out=105", "out=130 baseline").replace("out=155", "out=130 baseline")
        self.assertEqual(dw.verify(dw.events(base), False)["calls"], 2)
        with self.assertRaises(AssertionError):
            dw.verify(dw.events(base), True)

    def test_unidentified_hand_keeps_the_average(self):
        line = "dualwield: unit=1 type=1 mode=8 swing=none A=0 B=0 v1=100 v2=90 avg=95 out=95 final=?"
        self.assertEqual(dw.verify(dw.events(line), True)["none"], 1)

    def test_final_must_follow_out(self):
        two = "\n".join(
            f"dualwield: unit=1 type=0 mode=8 swing=first A=0 B=0 v1=100 v2=100 avg=100 out=100 final={f}" for f in (50, 51))
        with self.assertRaises(AssertionError):
            dw.final_is_function_of_out(dw.events(two))


if __name__ == "__main__":
    unittest.main()
