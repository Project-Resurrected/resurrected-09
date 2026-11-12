import unittest

import hire

LOG = """09-rules: hirelevel: row 0 level 5 player 60 (version 1 type 0 difficulty 0)
09-rules: hirelevel: row 9 level 33 player 60 (version 1 type 1 difficulty 1)
09-rules: hirelevel: row 30 level 45 player 60 (version 1 type 1 difficulty 1)
09-rules: hiregear: probe class 560 -> 4 (target the cave)
09-rules: hiregear: probe class 271 -> 8 (target the cave)
"""
LEVELS = {(100, 0): [3, 25, 49], (100, 9): [31, 55], (100, 30): [43, 75]}
D2R = "0x3473d0, D2R's"


class HireTest(unittest.TestCase):
    def test_parse(self):
        h = hire.hirings(LOG)
        self.assertEqual([(x["row"], x["level"], x["version"]) for x in h], [(0, 5, 100), (9, 33, 100), (30, 45, 100)])
        self.assertEqual(hire.gear_answers(LOG), {560: (4, "the cave"), 271: (8, "the cave")})

    def test_patched_window_is_exact(self):
        h = hire.hirings(LOG)
        self.assertEqual(hire.allowed_levels(h[0], LEVELS, True), {3, 4, 5, 6, 7})
        self.assertEqual(hire.allowed_levels(h[1], LEVELS, True), {31, 32, 33, 34, 35})  # Act 2 Nightmare, not D2R's 43..47
        self.assertEqual(hire.allowed_levels({**h[0], "player": 4}, LEVELS, True), {3, 4})
        self.assertEqual(hire.verify_levels(h[:2], LEVELS, True)["hirings"], 2)

    def test_patched_rejects_d2r_only_row_and_level(self):
        h = hire.hirings(LOG)
        with self.assertRaises(AssertionError):  # row 30 (Level 43) is D2R's, its levels 43..47 are outside 31..35
            hire.verify_levels(h[2:], LEVELS, True)
        with self.assertRaises(AssertionError):
            hire.verify_levels([{**h[1], "level": 36}], LEVELS, True)
        with self.assertRaises(AssertionError):  # a level of D2R's window only: the rules are not told apart
            hire.verify_levels([{"row": 9, "level": 59, "player": 60, "version": 100, "type": 1, "difficulty": 1}], LEVELS, True)

    def test_d2r_rule(self):
        h = hire.hirings(LOG)
        self.assertEqual(hire.allowed_levels({**h[1], "version": 0}, LEVELS, False), {55, 56, 57, 58, 59})
        self.assertEqual(hire.allowed_levels(h[0], LEVELS, False), {59})
        self.assertEqual(hire.allowed_levels({**h[1], "player": 3}, LEVELS, False), {2})
        with self.assertRaises(AssertionError):
            hire.verify_levels(h[:1], LEVELS, False)

    def test_gear(self):
        self.assertEqual(hire.verify_gear({560: (4, "the cave"), 561: (4, "the cave"), 271: (8, "the cave")}, True)["barbarian"], [4, 4])
        base = {560: (4, D2R), 561: (4, D2R), 271: (0, D2R), 559: (8, D2R), 338: (3, D2R), 359: (1, D2R)}
        self.assertEqual(hire.verify_gear(base, False)["classes"], 6)
        with self.assertRaises(AssertionError):  # a blank class column (8) on 338 or 359: the merge did not write pal / sor
            hire.verify_gear({**base, 338: (8, D2R)}, False)
        with self.assertRaises(AssertionError):  # a blank read as Amazon (0)
            hire.verify_gear({**base, 359: (0, D2R)}, False)
        with self.assertRaises(AssertionError):
            hire.verify_gear({k: v for k, v in base.items() if k != 359}, False)
        patched = {560: (4, "the cave"), 561: (4, "the cave"), 271: (8, "the cave"), 338: (8, "the cave"), 359: (8, "the cave")}
        self.assertEqual(hire.verify_gear(patched, True)["classes"], 5)
        with self.assertRaises(AssertionError):  # the cave must hide pal / sor from the gear check
            hire.verify_gear({**patched, 338: (3, "the cave")}, True)
        with self.assertRaises(AssertionError):  # the Rogue's ama must show
            hire.verify_gear({**base, 271: (8, D2R)}, False)
        with self.assertRaises(AssertionError):
            hire.verify_gear({k: v for k, v in base.items() if k != 271}, False)
        with self.assertRaises(AssertionError):
            hire.verify_gear(base, True)
        with self.assertRaises(AssertionError):
            hire.verify_gear({560: (4, "the cave"), 561: (4, "the cave")}, False)
        with self.assertRaises(AssertionError):
            hire.verify_gear({560: (4, "the cave"), 271: (4, "the cave")}, True)


ARM_LOG = """09-rules: hirearm: class 338 right 105 left 1
09-rules: hirearm: item class 7 right 1 left 0
09-rules: hirearm: item class 8 right 1 left 0
09-rules: hirearm: item class 9 right 0 left 0
09-rules: hirearm: class 338 probed 3 items
"""
CLASSES = {"spr": 7, "bar": 8, "lsd": 9, "hax": 1}


class ArmTest(unittest.TestCase):
    def test_parse(self):
        self.assertEqual(hire.arm_types(ARM_LOG), {338: (105, 1)})
        self.assertEqual(hire.arm_items(ARM_LOG), [(7, True, False), (8, True, False), (9, False, False)])

    def test_spear_and_polearm_pass_and_sword_does_not(self):
        got = hire.verify_arm(ARM_LOG, CLASSES, 338, 105, 1)
        self.assertEqual(got["items"], {"bar": (True, False), "lsd": (False, False), "spr": (True, False)})

    def test_the_old_merge_fails(self):  # spear and polearm under mele, not sppl: the type test says no
        log = ARM_LOG.replace("class 7 right 1", "class 7 right 0").replace("class 8 right 1", "class 8 right 0")
        with self.assertRaises(AssertionError):
            hire.verify_arm(log, CLASSES, 338, 105, 1)

    def test_a_sword_that_passes_fails(self):
        with self.assertRaises(AssertionError):
            hire.verify_arm(ARM_LOG.replace("class 9 right 0", "class 9 right 1"), CLASSES, 338, 105, 1)

    def test_a_wrong_arm_type_or_a_missing_item_fails(self):
        with self.assertRaises(AssertionError):
            hire.verify_arm(ARM_LOG, CLASSES, 338, 104, 1)
        with self.assertRaises(AssertionError):
            hire.verify_arm(ARM_LOG.replace("hirearm: item class 9 right 0 left 0\n", ""), CLASSES, 338, 105, 1)
        with self.assertRaises(AssertionError):  # a leftover item the check did not spawn
            hire.verify_arm(ARM_LOG + "hirearm: item class 1 right 0 left 0\n", CLASSES, 338, 105, 1)


MERC_CLASSES = {"spr": 1, "lsd": 2, "pa1": 3, "qui": 4, "cap": 5, "buc": 6, "ob1": 7}


def merc_log(cls, right, left, answers):
    lines = [f"09-rules: hirearm: class {cls} right {right} left {left}"]
    lines += [f"09-rules: hirearm: item class {MERC_CLASSES[code]} right {r} left {l} body {b}" for code, (r, l, b) in answers.items()]
    return "\n".join(lines) + "\n"


class MercGearTest(unittest.TestCase):
    ACT2 = merc_log(338, 105, 1, hire.MERC_GEAR[338])
    ACT3 = merc_log(359, 40, 41, hire.MERC_GEAR[359])

    def test_parse(self):
        self.assertEqual(hire.arm_body_items(self.ACT2)[0], (1, 1, 0, 0))
        self.assertEqual(hire.arm_body_items(self.ACT2)[-1], (5, 0, 0, 1))

    def test_act2_and_act3_pass_where_1_09d_does_and_refuse_the_paladin_shield_and_the_orb(self):
        self.assertEqual(hire.verify_merc_gear(self.ACT2, MERC_CLASSES, 338, 105, 1)["items"]["pa1"], (0, 0, 0))
        self.assertEqual(hire.verify_merc_gear(self.ACT3, MERC_CLASSES, 359, 40, 41)["items"]["ob1"], (0, 0, 0))

    def test_an_orb_or_a_paladin_shield_that_passes_fails(self):
        for log, cls, code, right, left in ((self.ACT3, 359, "ob1", 40, 41), (self.ACT3, 359, "pa1", 40, 41),
                                            (self.ACT2, 338, "pa1", 105, 1)):
            for col in ("right", "left", "body"):
                bad = log.replace(f"item class {MERC_CLASSES[code]} right 0 left 0 body 0",
                                  f"item class {MERC_CLASSES[code]} right {int(col == 'right')} left {int(col == 'left')} body {int(col == 'body')}")
                with self.assertRaises(AssertionError, msg=f"{code} {col}"):
                    hire.verify_merc_gear(bad, MERC_CLASSES, cls, right, left)

    def test_a_missing_item_or_a_wrong_arm_type_fails(self):
        with self.assertRaises(AssertionError):
            hire.verify_merc_gear(self.ACT3.replace(f"item class {MERC_CLASSES['ob1']} ", "item class 99 "), MERC_CLASSES, 359, 40, 41)
        with self.assertRaises(AssertionError):
            hire.verify_merc_gear(self.ACT2, MERC_CLASSES, 338, 104, 1)


if __name__ == "__main__":
    unittest.main()
