import unittest

import item_req as r


def line(n, top, v, ptr=0x1000, aff=(1, 2, 0, 0, 0, 0)):
    a = " ".join(str(x) for x in aff)
    return f"itemreq-probe: item 0x{ptr:x} quality 6 affixes {a} n {n} top {top} crafted {v}"


def log(*rows):
    return "\n".join(line(*row, ptr=0x1000 + 16 * k) for k, row in enumerate(rows))


# a forced Freezing Arrows rare (n=5, top 86: raw 111) and a low control (n=3, top 20: raw 39)
PATCHED = log((5, 86, 111), (3, 20, 39))
BASELINE = log((5, 86, 98), (3, 20, 39))


class ParseTest(unittest.TestCase):
    def test_reads_a_line(self):
        [p] = r.probes("09-rules: " + line(5, 86, 111, 0xabc, (495, 1, 2, 3, 4, 5)))
        self.assertEqual((p.ptr, p.n, p.top, p.v, p.raw, p.affixes), (0xabc, 5, 86, 111, 111, [495, 1, 2, 3, 4, 5]))

    def test_a_repeated_pointer_counts_once(self):
        self.assertEqual(len(r.probes(PATCHED + "\n" + PATCHED)), 2)


class PatchedTest(unittest.TestCase):
    def test_passes(self):
        self.assertIn("uncapped", r.judge(PATCHED, True))

    def test_fails_on_the_clipped_value(self):
        with self.assertRaises(AssertionError):
            r.judge(BASELINE, True)

    def test_fails_without_a_candidate(self):
        with self.assertRaises(AssertionError) as e:
            r.judge(log((3, 20, 39), (2, 10, 26)), True)
        self.assertIn("forced affix is missing", str(e.exception))

    def test_fails_without_a_control(self):
        with self.assertRaises(AssertionError) as e:
            r.judge(log((5, 86, 111)), True)
        self.assertIn("control", str(e.exception))

    def test_fails_on_an_empty_log(self):
        with self.assertRaises(AssertionError) as e:
            r.judge("", True)
        self.assertIn("did not run", str(e.exception))

    def test_unidentified_items_fail(self):
        with self.assertRaises(AssertionError):
            r.judge(PATCHED + "\n" + line(0, 0, 10, 0x9000), True)


class DedupTest(unittest.TestCase):
    ROW = "itemreq: item 0x9 class 334 quality 6 level requirement 5"

    def test_repeated_trace_lines_fail(self):
        self.assertEqual(r.trace_repeats(self.ROW + "\n" + self.ROW), [self.ROW])
        with self.assertRaises(AssertionError) as e:
            r.judge(PATCHED + "\n" + self.ROW + "\n" + self.ROW, True)
        self.assertIn("dedup", str(e.exception))

    def test_distinct_results_of_one_item_are_not_repeats(self):
        other = self.ROW.replace("requirement 5", "requirement 0")
        self.assertEqual(r.trace_repeats(self.ROW + "\n" + other), [])


class BaselineTest(unittest.TestCase):
    def test_passes_when_clipped_at_98(self):
        self.assertIn("clipped at 98", r.judge(BASELINE, False))

    def test_fails_when_not_clipped(self):
        with self.assertRaises(AssertionError) as e:
            r.judge(PATCHED, False)
        self.assertIn("not clipped", str(e.exception))

    def test_a_natural_98_cannot_pass(self):
        # top 80 with n=2: raw 96, the control; and no candidate whose raw is above 98
        with self.assertRaises(AssertionError) as e:
            r.judge(log((2, 82, 98), (3, 20, 39)), False)
        self.assertIn("forced affix is missing", str(e.exception))

    def test_a_second_clipped_item_must_be_clipped_too(self):
        with self.assertRaises(AssertionError):
            r.judge(log((5, 86, 98), (6, 82, 110), (3, 20, 39)), False)
        self.assertIn("clipped at 98", r.judge(log((5, 86, 98), (6, 82, 98), (3, 20, 39)), False))

    def test_a_changing_control_fails(self):
        with self.assertRaises(AssertionError):
            r.judge(log((5, 86, 98), (3, 20, 50)), False)


if __name__ == "__main__":
    unittest.main()
