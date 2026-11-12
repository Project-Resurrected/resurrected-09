import unittest

import cow_portal as cp

GAP = "cowportal: class 60 level 1 dest 39 own 0 quest 0 d2r allow ours refuse"
DONE = "cowportal: class 60 level 1 dest 39 own 0 quest 1 d2r allow ours allow"
OWN = "cowportal: class 59 level 1 dest 39 own 1 quest 0 d2r allow ours refuse"
THEIRS = "cowportal: class 59 level 1 dest 39 own 0 quest 0 d2r refuse ours refuse"


class Parse(unittest.TestCase):
    def test_lines(self):
        got = cp.operates(f"noise\n{GAP}\n{DONE}\n")
        self.assertEqual([(o.cls, o.quest, o.d2r, o.ours) for o in got], [(60, 0, "allow", "refuse"), (60, 1, "allow", "allow")])

    def test_no_lines(self):
        self.assertEqual(cp.operates("nothing"), [])


class Judge(unittest.TestCase):
    def test_gap_is_where_d2r_allows_and_we_refuse(self):
        got = cp.operates("\n".join([GAP, DONE, OWN, THEIRS]))
        self.assertEqual([o.cls for o in cp.gap(got)], [60, 59])
        self.assertEqual(cp.gap(cp.operates(THEIRS)), [])

    def test_wrong_is_a_verdict_that_does_not_follow_the_quest(self):
        good = cp.operates("\n".join([GAP, DONE, OWN, THEIRS]))
        self.assertEqual(cp.wrong(good), [])
        bad = good[0]._replace(ours="allow")
        self.assertEqual(cp.wrong([bad]), [bad])
        self.assertEqual(cp.wrong([good[1]._replace(ours="refuse")]), [good[1]._replace(ours="refuse")])


if __name__ == "__main__":
    unittest.main()
