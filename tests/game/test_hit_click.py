import unittest

import hit_click as hc


def t(sec):
    return f"2026-11-12 13:00:{sec:06.3f}"


def mode(sec, frame, frm, to, end=0):
    return f"[{t(sec)}] [INFO] [Plugin:09-rules] 09-rules: hitclick: mode frame {frame} from {frm} to {to} end {end}\n"


def req(sec, frame, before, requested, ret, after, end=0, forced=0):
    return (f"[{t(sec)}] [INFO] [Plugin:09-rules] 09-rules: hitclick: req frame {frame} before {before} requested 0x{requested:x} "
            f"forced {forced} end {end} ret {ret} after {after}\n")


def stamp(sec):
    return hc.stamp(t(sec))


# get-hit from frame 100 to 108; the click at 1.02 s (frame ~ 102)
HIT_IN = mode(1.00, 100, 1, 4, end=108) + mode(1.32, 108, 4, 1)


class ClassifyTest(unittest.TestCase):
    def run_(self, text, kind="attack", until=5.0):
        return hc.classify(stamp(1.02), kind, stamp(until), hc.reqs(text), hc.modes(text))

    def test_parse(self):
        text = HIT_IN + req(1.28, 107, 4, 7, 0, 7, end=108)
        self.assertEqual(len(hc.modes(text)), 2)
        self.assertEqual(hc.reqs(text)[0]["frame"], 107)
        self.assertEqual(hc.modes(text)[0]["end"], 108)

    def test_early_is_d2r(self):
        c = self.run_(HIT_IN + req(1.28, 107, 4, 7, 0, 7, end=108))
        self.assertEqual(c["cls"], "early")
        self.assertEqual(c["rel"], [-1])

    def test_late_once(self):
        c = self.run_(HIT_IN + req(1.28, 107, 4, 7, 1, 4, end=108) + req(1.34, 109, 1, 7, 0, 7))
        self.assertEqual(c["cls"], "late")
        self.assertEqual(c["rel"], [1])
        self.assertEqual(c["sent"], [(107, 1)])

    def test_repeat(self):
        c = self.run_(HIT_IN + req(1.34, 109, 1, 7, 0, 7) + req(1.9, 120, 1, 7, 0, 7))
        self.assertEqual(c["cls"], "repeat")

    def test_lost(self):
        c = self.run_(HIT_IN + req(1.28, 107, 4, 7, 1, 4, end=108))
        self.assertEqual(c["cls"], "lost")

    def test_unsent(self):
        self.assertEqual(self.run_(HIT_IN)["cls"], "unsent")

    def test_stale_click_after_leave(self):
        c = hc.classify(stamp(2.0), "attack", stamp(5.0), hc.reqs(HIT_IN), hc.modes(HIT_IN))
        self.assertEqual(c["cls"], "stale")

    def test_next_get_hit_ends_the_window(self):
        text = HIT_IN + mode(1.8, 120, 1, 4, end=128) + req(2.0, 121, 1, 7, 0, 7)  # a start in the next get-hit's frames
        c = self.run_(text)
        self.assertEqual(c["cls"], "unsent")

    def test_walk_kind_ignores_attacks(self):
        c = self.run_(HIT_IN + req(1.28, 107, 4, 7, 0, 7) + req(1.28, 107, 4, 3, 4, 4) + req(1.34, 109, 1, 3, 0, 3), kind="walk")
        self.assertEqual(c["cls"], "late")
        self.assertEqual(c["sent"], [(107, 4)])

    def test_block(self):
        text = mode(1.00, 100, 1, 9, end=106) + mode(1.24, 106, 9, 1) + req(1.20, 105, 9, 7, 1, 9) + req(1.26, 107, 1, 7, 0, 7)
        c = self.run_(text)
        self.assertEqual((c["mode"], c["cls"]), (9, "late"))

    def test_desync(self):
        text = HIT_IN + req(1.28, 107, 4, 7, 1, 4, end=108)
        c = hc.classify(stamp(1.02), "attack", stamp(5.0), hc.reqs(text), hc.modes(text), client_starts=1)
        self.assertEqual((c["cls"], c["desync"]), ("lost", True))

    def test_death(self):
        self.assertIsNone(hc.death(hc.reqs(HIT_IN), hc.modes(HIT_IN)))
        self.assertIn("mode 4 -> 0", hc.death([], hc.modes(mode(0.5, 90, -1, 1) + mode(1, 100, 4, 0))))
        self.assertIn("0x0", hc.death(hc.reqs(mode(0.5, 90, -1, 1) + req(1, 100, 4, 0, 0, 0)), []))


class UnitTest(unittest.TestCase):
    def test_dead_bystanders_are_ignored(self):
        text = (mode(1, 2, -1, 0).replace("hitclick: mode", "hitclick: mode unit aa")
                + mode(1, 2, -1, 5).replace("hitclick: mode", "hitclick: mode unit bb"))
        self.assertEqual([m["unit"] for m in hc.modes(text)], ["bb"])
        self.assertIsNone(hc.death(hc.reqs(text), hc.modes(text)))

    def test_real_unit_death(self):
        text = (mode(1, 10, -1, 5).replace("hitclick: mode", "hitclick: mode unit bb") + mode(2, 90, 4, 0).replace("hitclick: mode", "hitclick: mode unit bb"))
        self.assertIn("4 -> 0", hc.death(hc.reqs(text), hc.modes(text)))


class VerdictTest(unittest.TestCase):
    def cs(self, n4, n9, cls="late"):
        return ([dict(cls=cls, kind="attack", mode=4, rel=[1]) for _ in range(n4)]
                + [dict(cls=cls, kind="attack", mode=9, rel=[1]) for _ in range(n9)]
                + [dict(cls="stale", kind="attack")])

    def test_enough(self):
        self.assertIn("counted clicks", hc.verdict(self.cs(18, 4), 20, 10, 3, "attack"))
        self.assertTrue(hc.enough(self.cs(18, 4), 20, 10, 3, "attack"))

    def test_too_few_fail(self):
        for cs in (self.cs(10, 4), self.cs(8, 14), self.cs(20, 1)):
            with self.assertRaises(AssertionError):
                hc.verdict(cs, 20, 10, 3, "attack")

    def test_classes_are_not_asserted(self):
        hc.verdict(self.cs(18, 4, cls="lost"), 20, 10, 3, "attack")


if __name__ == "__main__":
    unittest.main()
