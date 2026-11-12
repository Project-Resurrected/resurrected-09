import unittest

import umod_timer as ut

LOG = """09-rules: umodtrace: forced 2 mod(s) on unit=0000A1
09-rules: umodtrace: timer id=17 unit=0000A1 mods=4,9,17,0,0,0,0,0,0 (1)
09-rules: umodtrace: slot2 id=9 unit=0000A1
09-rules: umodtrace: slot2 id=17 unit=0000A1
09-rules: umodtrace: timer id=9 unit=0000A1 mods=4,9,17,0,0,0,0,0,0 (2)
09-rules: umodtrace: slot2 id=9 unit=0000A1
09-rules: umodtrace: slot2 id=17 unit=0000A1
"""


class UmodTimerTest(unittest.TestCase):
    def test_parse(self):
        ev = ut.timers(LOG)
        self.assertEqual([(e["id"], e["slot2"]) for e in ev], [(17, [9, 17]), (9, [9, 17])])
        self.assertEqual(ev[0]["mods"], [4, 9, 17, 0, 0, 0, 0, 0, 0])
        self.assertEqual(ut.forced(LOG), [("0000A1", 2)])

    def test_patched_chains_every_traced_mod_below_40(self):
        self.assertEqual(ut.expected_slot2(17, [4, 9, 17], True), [9, 17])
        self.assertEqual(ut.expected_slot2(9, [9, 18], True), [9, 18])
        self.assertEqual(ut.verify(ut.timers(LOG), True), {"timers": 2, "chained": 2, "alone": 0})

    def test_d2r_runs_only_the_starting_mod(self):
        self.assertEqual(ut.expected_slot2(17, [9, 17], False), [17])
        with self.assertRaises(AssertionError):
            ut.verify(ut.timers(LOG), False)

    def test_41_and_up_keep_their_own_timer(self):
        self.assertEqual(ut.expected_slot2(41, [9, 41], True), [])  # 41 has no traced slot 2; fire is not run
        self.assertEqual(ut.expected_slot2(9, [9, 41], True), [9])  # 41 is not run by fire's timer, and is not traced anyway

    def test_a_wrong_chain_is_caught(self):
        bad = LOG.replace("slot2 id=17 unit=0000A1\n09-rules: umodtrace: timer", "timer")
        with self.assertRaises(AssertionError):
            ut.verify(ut.timers(bad), True)


if __name__ == "__main__":
    unittest.main()
