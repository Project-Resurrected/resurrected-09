import random
import unittest

import monster_ar as ar


def roll(rating=542, ac=2000, hit=0, level=90, tlevel=90, used=None, kept=0):
    used = 3 * rating if used is None else used
    return (f"09-rules: monsterar: class 453 level {level} rating {rating} base 0 dex 0 bonus 0 -> {used} missile 0 kept {kept} "
            f"target 0 level {tlevel} defense {ac} dex 20 hit {hit}\n")


def swings(chance_of, n=300, **kw):
    rnd = random.Random(367)
    one = ar.rolls(roll(**kw))[0]
    return ar.rolls("".join(roll(hit=int(rnd.randrange(100) < chance_of(one)), **kw) for _ in range(n)))


class MonsterArTest(unittest.TestCase):
    def test_chances(self):
        r = ar.rolls(roll())[0]
        self.assertEqual(ar.classic(r), 51)  # 2168 against 2005
        self.assertEqual(ar.stock(r), 21)  # 542 against 2005
        self.assertEqual(ar.chance(3, 5000, 1, 99), 5)
        self.assertEqual(ar.chance(9999, 1, 90, 1), 95)

    def test_picked_defense_tells_the_builds_apart(self):
        for rating, level in ((95, 31), (290, 64), (542, 90)):
            for tlevel in (1, 30, 60, 99):
                r = ar.rolls(roll(rating=rating, level=level, tlevel=tlevel))[0]
                r["ac"] = ar.pick_defense(r)
                self.assertGreaterEqual(ar.classic(r), 22)
                self.assertLessEqual(ar.classic(r), 50)
                self.assertGreater(ar.classic(r) - ar.stock(r), 9)

    def test_classic_rate_passes_and_stock_rate_fails(self):
        self.assertIn("300 rolls", ar.verdict(swings(ar.classic), (542, 587), 200))
        with self.assertRaisesRegex(AssertionError, "not 1.09d's hit rate"):
            ar.verdict(swings(ar.stock), (542, 587), 200)

    def test_refuses_bad_evidence(self):
        with self.assertRaisesRegex(AssertionError, "want 200"):
            ar.verdict(swings(ar.classic, n=199), (542,), 200)
        with self.assertRaisesRegex(AssertionError, "not a table value"):
            ar.verdict(swings(ar.classic), (95,), 200)
        with self.assertRaisesRegex(AssertionError, "not 1.09d's bonus"):
            ar.verdict(swings(ar.classic, used=0), (542,), 200)
        with self.assertRaisesRegex(AssertionError, "cannot tell"):
            ar.verdict(swings(ar.classic, ac=0), (542,), 200)

    def test_kept_summon(self):
        good = ar.rolls(roll(used=0, kept=1).replace("base 0", "base 529") * 5)
        self.assertIn("5 rolls", ar.kept_summon(good, 453, 5))
        for bad in (good[:4], ar.rolls(roll().replace("base 0", "base 529") * 5), ar.rolls(roll(used=0, kept=1) * 5)):
            with self.assertRaises(AssertionError):
                ar.kept_summon(bad, 453, 5)


if __name__ == "__main__":
    unittest.main()
