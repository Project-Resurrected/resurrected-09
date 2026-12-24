import unittest

import charge_up as cu

USE = "09-rules: chargeup: call unit=0A skill=259 calls=0\n"
SECOND = "09-rules: chargeup: call unit=0A skill=259 calls=1 second\n"
HIT = "09-rules: chargeup: hit unit=0A target=0B flags=0x1\n"


class ChargeUpTest(unittest.TestCase):
    def test_uses_group_the_calls_and_hits(self):
        log = HIT + SECOND + (USE + HIT + SECOND + HIT) + (USE + HIT) + "chargeup: hit unit=0C target=0B flags=0x1\n"
        self.assertEqual([(u["attacks"], u["hits"]) for u in cu.uses(log)], [(2, 2), (1, 1)])

    def test_wanted_number(self):
        self.assertEqual([cu.want(p, c) for p in (True, False) for c in (True, False)], [2, 2, 2, 1])

    def test_judge(self):
        twice = cu.uses((USE + HIT + SECOND + HIT) * 10)
        once = cu.uses((USE + HIT) * 10)
        self.assertEqual(cu.judge(twice, 259, 2), [])
        self.assertEqual(cu.judge(once, 259, 1), [])
        self.assertTrue(cu.judge(once, 259, 2))
        self.assertTrue(cu.judge(twice, 259, 1), "a second hit in the control must fail")
        self.assertTrue(cu.judge(cu.uses((USE + HIT + SECOND + HIT + SECOND) * 10), 259, 2), "three attacks must fail")
        self.assertTrue(cu.judge(twice[:3], 259, 2), "too few uses")
        self.assertTrue(cu.judge(twice, 269, 2), "another skill")


if __name__ == "__main__":
    unittest.main()
