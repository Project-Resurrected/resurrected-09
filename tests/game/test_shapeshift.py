import unittest

import shapeshift as ss


def bits(*states, n=16):
    out = [0] * n
    for s in states:
        out[s >> 5] |= 1 << (s & 31)
    return out


class ShapeshiftTest(unittest.TestCase):
    def test_form_from_state_bits(self):
        self.assertEqual(ss.form(bits()), "human")
        self.assertEqual(ss.form(bits(ss.WOLF)), "wolf")
        self.assertEqual(ss.form(bits(ss.BEAR)), "bear")
        self.assertEqual(ss.form(bits(ss.WOLF, ss.BEAR)), "both")
        self.assertEqual(ss.form(bits(138, 141, 3)), "human")  # the neighbours are not forms

    def test_bit_positions(self):
        self.assertEqual(bits(ss.WOLF)[4], 1 << 11)
        self.assertEqual(bits(ss.BEAR)[4], 1 << 12)

    def test_switch_differs_between_builds(self):
        self.assertEqual(ss.classic("wolf", ss.WEREBEAR_SKILL), "human")
        self.assertEqual(ss.d2r("wolf", ss.WEREBEAR_SKILL), "bear")
        self.assertEqual(ss.classic("bear", ss.WEREWOLF_SKILL), "human")
        self.assertEqual(ss.d2r("bear", ss.WEREWOLF_SKILL), "wolf")

    def test_morph_and_revert_agree(self):
        for skill, f in ((ss.WEREWOLF_SKILL, "wolf"), (ss.WEREBEAR_SKILL, "bear")):
            self.assertEqual(ss.classic("human", skill), f)
            self.assertEqual(ss.d2r("human", skill), f)
            self.assertEqual(ss.classic(f, skill), "human")
            self.assertEqual(ss.d2r(f, skill), "human")


if __name__ == "__main__":
    unittest.main()
