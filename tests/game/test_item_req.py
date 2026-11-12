import unittest

import item_req as r


def line(req, quality=8, ptr=0x1000, cls=100):
    return f"itemreq: item 0x{ptr:x} class {cls} quality {quality} level requirement {req}"


def log(reqs, quality=8):
    return "\n".join(line(v, quality, 0x1000 + 16 * n) for n, v in enumerate(reqs))


class ParseTest(unittest.TestCase):
    def test_reads_a_line(self):
        [i] = r.items("09-rules: " + line(108, 8, 0xabc, 7))
        self.assertEqual((i.ptr, i.cls, i.quality, i.req), (0xabc, 7, 8, 108))

    def test_only_crafted_counts(self):
        self.assertEqual(len(r.crafted(log([50, 60]) + "\n" + log([70], quality=6))), 2)


class PatchedTest(unittest.TestCase):
    def test_passes_when_a_crafted_item_is_above_the_cap(self):
        self.assertIn("highest 108", r.judge(log([60] * 20 + [108]), True))

    def test_fails_when_nothing_is_above_the_cap(self):
        with self.assertRaises(AssertionError):
            r.judge(log([60] * 19 + [98]), True)

    def test_a_rare_above_the_cap_does_not_count(self):
        with self.assertRaises(AssertionError):
            r.judge(log([60] * 20) + "\n" + log([120], quality=6), True)

    def test_fails_without_enough_crafted_items(self):
        with self.assertRaises(AssertionError) as e:
            r.judge(log([108] * 5), True)
        self.assertIn("5 crafted", str(e.exception))

    def test_fails_on_an_empty_log(self):
        with self.assertRaises(AssertionError) as e:
            r.judge("", True)
        self.assertIn("never fired", str(e.exception))


class BaselineTest(unittest.TestCase):
    def test_passes_when_clipped_at_98_and_none_above(self):
        self.assertIn("clipped at 98", r.judge(log([60] * 19 + [98, 98]), False))

    def test_fails_when_one_is_above_the_cap(self):
        with self.assertRaises(AssertionError) as e:
            r.judge(log([60] * 19 + [98, 99]), False)
        self.assertIn("cap on", str(e.exception))

    def test_fails_when_none_was_clipped(self):
        with self.assertRaises(AssertionError):
            r.judge(log([60] * 25), False)


if __name__ == "__main__":
    unittest.main()
