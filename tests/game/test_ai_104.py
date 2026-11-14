import unittest

import ai_104 as a


def log(*rows):
    return "\n".join(f"ai104: {r}" for r in rows)


def ev(ai, what, unit, frame, dist=1, mode=0, count=0, t0=0):
    return f"{ai} {what} unit={unit} frame={frame} dist={dist} mode={mode} count={count} t0={t0}"


class Judge(unittest.TestCase):
    def test_bone_wall(self):
        rows = [ev("bonewall", "init", "A", 100, t0=1300)] + [ev("bonewall", "think", "A", f, t0=1300) for f in range(110, 1311, 10)]
        u = a.by_unit(a.events(log(*rows)), "bonewall")["A"]
        self.assertIsNone(a.bone_wall(u))
        rows[0] = ev("bonewall", "init", "A", 100, t0=100)
        self.assertIn("lifetime", a.bone_wall(a.by_unit(a.events(log(*rows)), "bonewall")["A"]))

    def test_inviso_burst_and_d2r_spacing(self):
        def run(step):
            rows = [ev("inviso", "init", "A", 0, count=4, t0=125)]
            f = 130
            for c in (4, 3, 2, 1, 0):
                rows.append(ev("inviso", "think", "A", f, count=c, t0=125))
                f += step
            return a.by_unit(a.events(log(*rows)), "inviso")["A"]
        self.assertIsNone(a.inviso(run(10)))
        self.assertIn("spawn gaps", a.inviso(run(124)))

    def test_nest(self):
        rows = [ev("nest", "init", "A", 0, count=0, t0=199)]
        f, c = 20, 0
        while f < 700:
            rows.append(ev("nest", "think", "A", f, count=c))
            if f in (200, 400, 600):
                c += 1
                f += 30
            else:
                f += 20
        self.assertIsNone(a.nest(a.by_unit(a.events(log(*rows)), "nest")["A"]))

    def test_evil_hole_open_distance(self):
        t = [ev("evilhole", "think", "A", 10 * i, dist=8, mode=m, count=10) for i, m in enumerate((1, 10, 11, 11, 11, 11))]
        self.assertIsNone(a.evil_hole(a.by_unit(a.events(log(*t)), "evilhole")["A"]))
        t = [ev("evilhole", "think", "A", 10 * i, dist=8, mode=m, count=10) for i, m in enumerate((1, 1, 1, 1, 1, 1))]
        self.assertIn("did not open", a.evil_hole(a.by_unit(a.events(log(*t)), "evilhole")["A"]))


class MinionAndSettle(unittest.TestCase):
    def test_minion(self):
        def run(step, first=100):
            rows = [ev("minion", "init", "A", 0, t0=100)]
            f, c = first, 0
            for _ in range(6):
                rows.append(ev("minion", "think", "A", f, count=c, dist=5))
                c += 1
                f += step
            return a.by_unit(a.events(log(*rows)), "minion")["A"]
        self.assertIsNone(a.minion(run(120)))
        self.assertIn("spawn gaps", a.minion(run(60)))
        self.assertIn("first spawn", a.minion(run(120, first=40)))
        self.assertTrue(a.minion(run(120)[:3]).startswith(a.THIN))

    def test_settle(self):
        req = {"bonewall", "minion"}
        ok, thin, bad = None, "fewer than 6 thinks", "lifetime 5 frames"
        self.assertEqual(a.settle({"bonewall": {"u": ok}, "minion": {"u": ok}, "nest": {}}, req), (["bonewall", "minion"], ["nest"], None))
        # a required case with only thin units, or none, fails
        self.assertIn("minion", a.settle({"bonewall": {"u": ok}, "minion": {"u": thin}}, req)[2])
        self.assertIn("minion", a.settle({"bonewall": {"u": ok}, "minion": {}}, req)[2])
        # one good unit is enough when the others are thin, a real verdict anywhere fails
        self.assertIsNone(a.settle({"bonewall": {"u": ok, "v": thin}, "minion": {"u": ok}}, req)[2])
        self.assertIn("not 1.09d's", a.settle({"bonewall": {"u": ok, "v": bad}, "minion": {"u": ok}}, req)[2])
        # a case that is not required may be empty
        self.assertIsNone(a.settle({"bonewall": {"u": ok}, "minion": {"u": ok}, "nest": {}}, req)[2])


if __name__ == "__main__":
    unittest.main()
