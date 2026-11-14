import unittest

import dual_wield as dw

PATCHED = """09-rules: dualwield: unit=0000A1 type=0 mode=8 swing=first ws=3 sk=0 A=-20 B=0 v1=105 v2=155 avg=130 base=105 out=105 final=96
09-rules: dualwield: unit=0000A1 type=0 mode=8 swing=second ws=3 sk=0 A=-20 B=0 v1=105 v2=155 avg=130 base=105 out=155 final=71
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

    def test_baseline_is_d2r_average_above_weapsel_1(self):
        base = PATCHED.replace("out=105", "out=130 baseline").replace("out=155", "out=130 baseline")
        self.assertEqual(dw.verify(dw.events(base), False)["calls"], 2)
        with self.assertRaises(AssertionError):
            dw.verify(dw.events(base), True)

    def test_baseline_is_the_unchanged_rate_for_weapsel_0_and_1(self):
        # plain Attack (weapsel 0): D2R never reaches the step, so its rate is base (r15d), not the average
        for ws in (0, 1):
            line = f"dualwield: unit=1 type=0 mode=7 swing=first ws={ws} sk=0 A=0 B=-20 v1=100 v2=120 avg=110 base=100 out=100 baseline final=80"
            self.assertEqual(dw.verify(dw.events(line), False)["calls"], 1)
            with self.assertRaises(AssertionError):
                dw.verify(dw.events(line.replace("out=100", "out=110")), False)

    def test_patched_plain_attack_is_the_1_09d_rule(self):
        # Hand Axe A=0, Club B=-10: s=-10, trunc(s/2)=-5; first hand v1=100 -> 95 (D2R: 100 unchanged), second v2=110 -> 105
        lines = ("dualwield: unit=1 type=0 mode=7 swing=first ws=0 sk=0 A=0 B=-10 v1=100 v2=110 avg=105 base=100 out=95 final=80\n"
                 "dualwield: unit=1 type=0 mode=8 swing=second ws=0 sk=0 A=0 B=-10 v1=100 v2=110 avg=105 base=100 out=105 final=80")
        self.assertEqual(dw.verify(dw.events(lines), True)["calls"], 2)

    def test_unidentified_hand_keeps_the_average(self):
        line = "dualwield: unit=1 type=1 mode=8 swing=none ws=3 sk=0 A=0 B=0 v1=100 v2=90 avg=95 base=100 out=95 final=?"
        self.assertEqual(dw.verify(dw.events(line), True)["none"], 1)

    def test_final_must_follow_out(self):
        two = "\n".join(
            f"dualwield: unit=1 type=0 mode=8 swing=first ws=0 sk=0 A=0 B=0 v1=100 v2=100 avg=100 base=100 out=100 final={f}" for f in (50, 51))
        with self.assertRaises(AssertionError):
            dw.final_is_function_of_out(dw.events(two))


def _hit(ts: str, unit="A", ws=0, swing="first", out=105, v2=110) -> str:
    return (f"[2026-11-12 13:14:{ts}] [INFO] [Plugin:09-rules] 09-rules: dualwield: unit={unit} type=0 mode=7 swing={swing} ws={ws} sk=0 "
            f"A=0 B=10 v1=100 v2={v2} avg=105 base=100 out={out} final=268")


def _miss(ts: str, unit="A") -> str:
    return (f"[2026-11-12 13:14:{ts}] [INFO] [Plugin:09-rules] 09-rules: dualwield: no averaging step: unit={unit} type=0 mode=15 ws=1 sk=5 "
            f"dual=1 state=0 swing=0000 final=256")


class MissRuleTest(unittest.TestCase):
    def test_transient_miss_passes(self):
        # run dw211-r3 shape: reached, miss, reached within one burst (equip re-check marking the Club 0x4000 for a few ms)
        log = "\n".join([_hit("02.517"), _miss("02.539"), _hit("02.551"), _hit("03.000")])
        persistent, transient = dw.burst_misses(log, "A")
        self.assertEqual(persistent, [])
        self.assertEqual(len(transient), 1)

    def test_persistent_miss_fails(self):
        # the burst's last line is a miss: the swing kept a rate from outside the step
        log = "\n".join([_hit("02.517"), _hit("02.530"), _miss("02.539")])
        persistent, transient = dw.burst_misses(log, "A")
        self.assertEqual(len(persistent), 1)
        self.assertEqual(transient, [])

    def test_lone_miss_between_swings_is_persistent(self):
        # reached 400 ms later is another swing, not the same burst
        log = "\n".join([_hit("02.000"), _miss("02.400"), _hit("02.800")])
        self.assertEqual(len(dw.burst_misses(log, "A")[0]), 1)

    def test_units_are_judged_apart(self):
        log = "\n".join([_miss("02.500", "B"), _hit("02.510", "A")])
        self.assertEqual(dw.burst_misses(log, "A"), ([], []))
        self.assertEqual(len(dw.burst_misses(log, "B")[0]), 1)

    def test_miss_without_time_is_persistent(self):
        log = "\n".join([_hit("02.517"), _miss("02.539").split("] ", 1)[1], _hit("02.551")])
        self.assertEqual(len(dw.burst_misses(log, "A")[0]), 1)


class SecondHandTest(unittest.TestCase):
    def test_second_hand_rule_value_is_not_the_average(self):
        evs = dw.events("\n".join([_hit("01.000", swing="first", out=105), _hit("01.500", swing="second", out=115)]))
        self.assertEqual([e["out"] for e in dw.second_hand_rule_lines(evs)], [115])

    def test_first_hand_only_or_average_second_hand_does_not_count(self):
        evs = dw.events("\n".join([_hit("01.000", swing="first", out=105), _hit("01.500", swing="second", out=105)]))
        self.assertEqual(dw.second_hand_rule_lines(evs), [])


class SwingCountTest(unittest.TestCase):
    def test_a_swing_is_a_burst_of_lines(self):
        lines = "\n".join([_hit("01.000"), _hit("01.010"), _hit("01.020"), _hit("01.950"), _hit("01.960"), _hit("02.900")])
        self.assertEqual(dw.swing_count(dw.events(lines), "A"), 3)

    def test_units_are_counted_apart(self):
        lines = "\n".join([_hit("01.000", unit="A"), _hit("01.005", unit="B"), _hit("01.900", unit="A")])
        evs = dw.events(lines)
        self.assertEqual((dw.swing_count(evs, "A"), dw.swing_count(evs, "B")), (2, 1))


class FirstHandIdentityTest(unittest.TestCase):
    def test_rule_for_the_first_hand_is_d2rs_average(self):
        """The reason a mode 18 line with swing=first cannot tell the rule from D2R (#211): D2R computes mode 18's rate once, at frame 0,
        when its hand chooser (0x34b000 -> 0x345060) still says first hand. With v1 = A + c and v2 = B + c (the hands differ by their
        own stat 0x44 only), the rule's value for the first hand, v1 - A + trunc(s/2), is the average trunc((v1 + v2)/2) whenever s = A + B
        is not negative and odd (then trunc and floor of s/2 differ and the rule is 1 higher). Only the second hand's value differs."""
        for c in (60, 100, 175):
            for a in range(-40, 41):
                for b in range(-40, 41):
                    v1, v2 = a + c, b + c
                    odd_negative = a + b < 0 and (a + b) % 2 != 0
                    if odd_negative:
                        self.assertEqual(dw.classic(v1, a, b), dw.d2r_average(v1, v2) + 1, (c, a, b))
                    else:
                        self.assertEqual(dw.classic(v1, a, b), dw.d2r_average(v1, v2), (c, a, b))
                    if abs(b - a) >= 2:
                        self.assertNotEqual(dw.classic(v2, a, b), dw.d2r_average(v1, v2), (c, a, b))


if __name__ == "__main__":
    unittest.main()
