import unittest

import mana_burn as mb

MODE = "09-rules: manaburntrace: mode class=5 damage=10..20 strong=0 percent=90 drain={}\n"
HIT = "09-rules: manaburntrace: hit target=0 physical=3840 drain={} mana=256000->{} life=512000->508160\n"


class ManaBurnTest(unittest.TestCase):
    def test_drain(self):
        self.assertEqual([mb.drain_109d(10, False, p) for p in (90, 75, 66)], [36, 30, 26])
        self.assertEqual(mb.drain_109d(10, True, 90), 64)

    def test_hell_penalty_doubles_the_roll(self):
        self.assertEqual([mb.on_player(1000, p) for p in (90, 75, 66)], [1000, 1400, 2000])
        mode = "09-rules: manaburntrace: mode class=5 damage=58..91 strong=0 percent=66 drain=153..240\n"
        hit = "09-rules: manaburntrace: hit target=0 physical=31090 drain={} mana=2048000->{} life=12800000->12682362\n"
        self.assertEqual(mb.verify(mode + hit.format(104482, 1943518), 66)["full"], 1)  # a recorded Hell hit
        with self.assertRaisesRegex(AssertionError, "outside"):
            mb.verify(mode + hit.format(52241, 1995759), 66)  # the bare roll

    def test_mana_stops_at_zero(self):
        self.assertEqual([mb.mana_after(m, 1000) for m in (5000, 1256, 1255, 10)], [4000, 256, 0, 0])

    def test_1_09d_passes(self):
        out = mb.verify(MODE.format("36..72") + HIT.format(12800, 243200), 90)
        self.assertEqual((out["attacks"], out["full"], out["hits"]), (1, 1, [(12800, 3840, 3840)]))

    def test_d2r_drain_fails(self):
        with self.assertRaisesRegex(AssertionError, "1.09d gives 36..72"):
            mb.verify(MODE.format("9..18") + HIT.format(2560, 253440), 90)

    def test_a_hit_outside_the_range_or_not_taken_off_fails(self):
        with self.assertRaisesRegex(AssertionError, "outside"):
            mb.verify(MODE.format("36..72") + HIT.format(2560, 253440), 90)
        with self.assertRaisesRegex(AssertionError, "want 243200"):
            mb.verify(MODE.format("36..72") + HIT.format(12800, 256000), 90)

    def test_no_hit_fails(self):
        with self.assertRaisesRegex(AssertionError, "no hit"):
            mb.verify(MODE.format("36..72"), 90)
        with self.assertRaisesRegex(AssertionError, "no manaburntrace"):
            mb.verify("", 90)


if __name__ == "__main__":
    unittest.main()
