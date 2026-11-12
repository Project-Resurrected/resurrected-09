import unittest

import curse_immune as ci

IMMUNE_STEP = "curseimm: stat 43 value -30 class 7 total 100 own 0 out 0 d2r -6 state 12"
FULL_STEP = "curseimm: stat 39 value -30 class 7 total 0 own 0 out -30 d2r -30 state 12"
CAST = "curseimm: curse skill 91 level 5 state 12 first stat 39 class 7 landed 1"


class Parse(unittest.TestCase):
    def test_steps(self):
        got = ci.steps(f"x\n{IMMUNE_STEP}\nnoise\n{FULL_STEP}\n")
        self.assertEqual([(s.stat, s.value, s.total, s.out, s.d2r) for s in got],
                         [(43, -30, 100, 0, -6), (39, -30, 0, -30, -30)])

    def test_casts_group_the_steps_before_each_cast_line(self):
        text = "\n".join([FULL_STEP, IMMUNE_STEP, CAST, FULL_STEP, CAST])
        got = ci.casts(text)
        self.assertEqual([len(c.steps) for c in got], [2, 1])
        self.assertEqual((got[0].skill, got[0].level, got[0].first_stat, got[0].landed), (91, 5, 39, 1))

    def test_a_curse_line_before_any_step_has_no_steps(self):
        self.assertEqual(ci.casts(CAST)[0].steps, ())


class Rule(unittest.TestCase):
    def test_d2r_is_a_fifth_truncated_toward_zero(self):
        self.assertEqual([ci.d2r_value(v) for v in (-30, -34, -4, -5, -1, 0, 7)], [-6, -6, 0, -1, 0, 0, 1])

    def test_rule_follows_the_total(self):
        s = ci.steps(IMMUNE_STEP)[0]
        self.assertEqual(ci.rule(s), 0)
        self.assertEqual(ci.rule(s._replace(total=99)), -30)
        self.assertEqual(ci.rule(s._replace(total=150)), 0)

    def test_wrong_finds_the_steps_that_are_not_1_09ds(self):
        good = ci.steps(IMMUNE_STEP)[0]
        self.assertEqual(ci.wrong([good, good._replace(out=-6), good._replace(total=0, out=-30)]),
                         [good._replace(out=-6)])


if __name__ == "__main__":
    unittest.main()
