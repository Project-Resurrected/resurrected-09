import unittest

import wereform as wf


def line(**kw):
    d = dict(unit="0x1", mode=7, W=13, DF=16, DS=100, R=175, weapon=0, s93=0, s44=0, N=19, out=0, d2r=0, prevrate=0, base="")
    d.update(kw)
    return ("wereform: unit={unit} mode={mode} W={W} DF={DF} DS={DS} R={R} weapon={weapon} s93={s93} s44={s44} N={N} out={out} "
            "d2r={d2r} prevrate={prevrate}{base}").format(**d)


class Model(unittest.TestCase):
    def test_frames(self):
        self.assertEqual(wf.weapon_frames(16, 100, False, 0, 0), 19)
        self.assertEqual(wf.weapon_frames(16, 100, True, 0, 0), 40)
        self.assertEqual(wf.weapon_frames(16, 100, True, 30, 0), 31)
        self.assertEqual(wf.weapon_frames(16, 0, True, 0, 0), 0)
        self.assertEqual(wf.weapon_frames(16, 100, True, -100, 0), 0)

    def test_speed(self):
        self.assertEqual(wf.classic_speed(13, 16, 100, 175, False, 0, 0), (13 * 256 // 19) * 175 // 100)
        self.assertEqual(wf.classic_speed(13, 0, 100, 175, True, 0, 0), 0)  # falls back to D2R's value
        self.assertGreater(wf.d2r_speed(13, 16, 100, 250), wf.d2r_speed(13, 16, 100, 175))

    def test_fists_differ_from_d2r(self):
        self.assertNotEqual(wf.classic_speed(13, 16, 100, 175, False, 0, 0), wf.d2r_speed(13, 16, 100, 175))

    def test_parse_and_verify(self):
        out = wf.classic_speed(13, 16, 100, 175, False, 0, 0)
        d2r = wf.d2r_speed(13, 16, 100, 175)
        evs = wf.events("noise\n" + line(out=out, d2r=d2r))
        self.assertEqual(len(evs), 1)
        wf.verify(evs, True)
        with self.assertRaises(AssertionError):
            wf.verify(evs, False)  # not a baseline line
        with self.assertRaises(AssertionError):
            wf.verify(wf.events(line(out=d2r, d2r=d2r)), True)  # D2R's value under the rule
        big = wf.d2r_speed(13, 16, 100, 250)
        base = wf.events(line(R=250, out=big, d2r=big, base=" baseline"))
        wf.verify(base, False)
        over = wf.events(line(R=250, out=wf.classic_speed(13, 16, 100, 250, False, 0, 0), d2r=big))
        with self.assertRaises(AssertionError):
            wf.verify(over, True)  # R above 175: the cap byte was not patched


if __name__ == "__main__":
    unittest.main()
