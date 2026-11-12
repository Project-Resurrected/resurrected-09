import tempfile
import unittest
from pathlib import Path

import guest_tc as g

CLS = 53


def line(cls=CLS, level=70, flags=0x04, asked=0, row=0, group=7, row_level=63, end=4, diff=2, unit=1, data=1):
    return (f"tcdrop: unit type {unit} class {cls} data {data} difficulty {diff} flags 0x{flags:x} level {level} tc 559 "
            f"asked {asked} -> row +{row} (group {group}, row level {row_level}); the group ends at row +{end}")


NO_LOOKUP = f"tcdrop: unit type 1 class {CLS} data 1 difficulty 2 flags 0x4 level 70 tc 559 no lookup"


def gated(n=4, **kw):
    return "\n".join(line(**kw) for _ in range(n))


def run(log, gated=True):
    return g.judge(log, CLS, 4, 63, 66, gated)


class JudgeGatedTest(unittest.TestCase):
    def test_passes_on_drops_asked_at_level_0(self):
        self.assertIn("at level 0", run(gated()))

    def test_fails_on_an_empty_log(self):
        with self.assertRaises(AssertionError) as e:
            run("")
        self.assertIn("never fired", str(e.exception))

    def test_fails_when_no_kill_of_the_class_was_seen(self):
        with self.assertRaises(AssertionError):
            run(gated(cls=7))
        with self.assertRaises(AssertionError):
            run(gated(unit=2))  # not a monster
        with self.assertRaises(AssertionError):
            run(gated(diff=1))  # not Hell

    def test_fails_on_too_few_kills(self):
        with self.assertRaises(AssertionError):
            run(gated(n=2))

    def test_fails_on_a_lookup_at_the_monster_level_that_lands_on_the_base_row(self):
        # the false pass of the first version: asked at 76 and back on row +0 was accepted
        with self.assertRaises(AssertionError):
            run(gated(asked=70))

    def test_fails_when_the_drop_was_upgraded(self):
        with self.assertRaises(AssertionError):
            run(gated(asked=70, row=3, row_level=69))
        with self.assertRaises(AssertionError):
            run(gated(row=1, row_level=66))

    def test_fails_when_no_ratio_is_not_set(self):
        with self.assertRaises(AssertionError):
            run(gated(flags=0x00))

    def test_fails_on_a_group_of_another_shape(self):
        with self.assertRaises(AssertionError):
            run(gated(group=12, row_level=68, end=11))

    def test_fails_on_the_wrong_row_level(self):
        with self.assertRaises(AssertionError):
            run(gated(row_level=68))

    def test_fails_when_the_monster_is_too_low_to_prove_anything(self):
        with self.assertRaises(AssertionError):
            run(gated(level=40))

    def test_fails_on_a_drop_without_a_lookup(self):
        with self.assertRaises(AssertionError):
            run(gated() + "\n" + NO_LOOKUP)

    def test_one_bad_drop_among_good_ones_fails(self):
        with self.assertRaises(AssertionError):
            run(gated() + "\n" + line(asked=70))


class JudgeControlTest(unittest.TestCase):
    def control(self, **kw):
        base = dict(level=67, flags=0, asked=67, row=1, row_level=66)
        base.update(kw)
        return gated(**base)

    def test_passes_when_the_upgrade_shows(self):
        self.assertIn("control", run(self.control(), gated=False))

    def test_fails_when_nothing_moved(self):
        with self.assertRaises(AssertionError):
            run(self.control(row=0, row_level=63), gated=False)

    def test_fails_when_asked_at_zero(self):
        with self.assertRaises(AssertionError):
            run(self.control(asked=0), gated=False)

    def test_fails_on_an_empty_log(self):
        with self.assertRaises(AssertionError):
            run("", gated=False)


class ParseTest(unittest.TestCase):
    def test_drops(self):
        d = g.drops(f"x\n{line()}\n{NO_LOOKUP}\n")
        self.assertEqual(len(d), 2)
        self.assertTrue(d[0].lookup)
        self.assertEqual((d[0].cls, d[0].asked, d[0].group, d[0].row_level, d[0].group_end), (CLS, 0, 7, 63, 4))
        self.assertFalse(d[1].lookup)


class ExpectedTcTest(unittest.TestCase):
    def tables(self, tcx_rows, monster_tc="B"):
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        p = Path(d.name)
        (p / "monstats.txt").write_text(f"Id\tTreasureClass(H)\nx1\t{monster_tc}\n", encoding="utf-8")
        body = "".join(f"{n}\t{grp}\t{lv}\n" for n, grp, lv in tcx_rows)
        (p / "treasureclassex.txt").write_text("Treasure Class\tgroup\tlevel\n" + body, encoding="utf-8")
        return p

    def test_reads_group_level_and_next_level(self):
        p = self.tables([("A", 7, 0), ("B", 7, 63), ("C", 7, 63), ("D", 7, 66), ("E", 8, 70)])
        self.assertEqual(g.expected_tc(p, "x1"), (2, 63, 66))

    def test_a_tc_without_a_later_row_has_no_upgrade_to_show(self):
        with self.assertRaises(AssertionError):
            g.expected_tc(self.tables([("B", 7, 63), ("E", 8, 70)]), "x1")

    def test_a_tc_without_a_group_fails(self):
        with self.assertRaises(AssertionError):
            g.expected_tc(self.tables([("B", 0, 0), ("C", 0, 5)]), "x1")

    def test_unknown_monster_fails(self):
        with self.assertRaises(AssertionError):
            g.expected_tc(self.tables([("B", 7, 63), ("D", 7, 66)]), "nope")


if __name__ == "__main__":
    unittest.main()
