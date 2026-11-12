import json
import tempfile
import unittest
from pathlib import Path

import guest_tc as g

CLS = 53
TC = 557  # the id the game gave goatman1's Hell TC (a stand-in; the judge compares logged ids with each other)
LATER = [66, 68, 69, 71, 73, 74, 76, 77, 79, 80, 82, 83, 85]  # "Act 1 (H) H2H A" (63) and the 13 rows after it
EXPECT = g.Expect(63, LATER)


def line(cls=CLS, level=70, flags=0x0f, asked=0, row=0, group=7, row_level=63, end=13, diff=2, unit=1, data=0, tc=TC,
         regular=None):
    return (f"tcdrop: unit type {unit} class {cls} data {data} difficulty {diff} flags 0x{flags:x} level {level} tc {tc} "
            f"regular {tc if regular is None else regular} "
            f"asked {asked} -> row +{row} (group {group}, row level {row_level}); the group ends at row +{end}")


NO_LOOKUP = f"tcdrop: unit type 1 class {CLS} data 0 difficulty 2 flags 0xf level 70 tc {TC} regular {TC} no lookup"


def many(n=4, **kw):
    return "\n".join(line(**kw) for _ in range(n))


def gated(n=4, **kw):
    return many(n, **kw)


def control(n=4, **kw):
    base = dict(level=67, flags=0x0b, asked=67, row=1, row_level=66)
    base.update(kw)
    return many(n, **base)


def run(log, gated=True):
    return g.judge(log, CLS, EXPECT, gated)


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

    def test_fails_when_the_unit_level_is_not_70(self):
        with self.assertRaises(AssertionError):
            run(gated(level=40))
        with self.assertRaises(AssertionError):
            run(gated(level=67))

    def test_fails_on_a_drop_without_a_lookup(self):
        with self.assertRaises(AssertionError):
            run(gated() + "\n" + NO_LOOKUP)

    def test_one_bad_drop_among_good_ones_fails(self):
        with self.assertRaises(AssertionError):
            run(gated() + "\n" + line(asked=70))

    # The false passes of the cycle-2 review of #183.
    def test_fails_on_a_tc_of_the_right_shape_with_another_id(self):
        # 11 TCs of the merged table have goatman1's shape (63, 13 rows after); only the id tells them apart
        with self.assertRaises(AssertionError):
            run(gated(group=13, tc=9999, regular=557))
        with self.assertRaises(AssertionError):
            run(gated(regular=-1))  # no record to compare with

    def test_fails_on_more_than_one_tc(self):
        with self.assertRaises(AssertionError):
            run(gated(n=3) + "\n" + line(tc=558, regular=558))

    def test_fails_on_data_set_1(self):
        # a lookup at 0 comes from data set 1 as well, not only from noRatio
        with self.assertRaises(AssertionError):
            run(gated(data=1))

    def test_fails_on_more_than_one_data_set(self):
        with self.assertRaises(AssertionError):
            run(gated(n=3) + "\n" + line(data=2))

    def test_fails_on_the_boss_bit(self):
        with self.assertRaises(AssertionError):
            run(gated(flags=0x4f))


class JudgeControlTest(unittest.TestCase):
    def test_passes_when_the_upgrade_shows(self):
        self.assertIn("control", run(control(), gated=False))

    def test_fails_when_nothing_moved(self):
        with self.assertRaises(AssertionError):
            run(control(row=0, row_level=63), gated=False)

    def test_fails_when_asked_at_zero(self):
        with self.assertRaises(AssertionError):
            run(control(asked=0), gated=False)

    def test_fails_on_an_empty_log(self):
        with self.assertRaises(AssertionError):
            run("", gated=False)

    def test_fails_on_an_overshoot(self):
        # asked 67, came back on row +13 (row level 85)
        with self.assertRaises(AssertionError):
            run(control(row=13, row_level=85), gated=False)

    def test_fails_when_the_row_is_not_the_last_one_at_or_below_the_level(self):
        with self.assertRaises(AssertionError):
            run(control(row=2, row_level=68), gated=False)  # past 67
        with self.assertRaises(AssertionError):
            run(control(row=0, row_level=63), gated=False)  # short of 66

    def test_fails_with_no_ratio_still_set(self):
        with self.assertRaises(AssertionError):
            run(control(flags=0x0f), gated=False)

    def test_fails_with_the_boss_bit(self):
        with self.assertRaises(AssertionError):
            run(control(flags=0x4b), gated=False)

    def test_fails_on_another_tc_id(self):
        with self.assertRaises(AssertionError):
            run(control(group=99, tc=9999, regular=557), gated=False)

    def test_fails_on_data_set_1(self):
        with self.assertRaises(AssertionError):
            run(control(data=1), gated=False)

    def test_fails_on_another_unit_level(self):
        with self.assertRaises(AssertionError):
            run(control(level=70, asked=70, row=1, row_level=66), gated=False)

    def test_fails_when_asked_differs_from_the_level(self):
        with self.assertRaises(AssertionError):
            run(control(asked=66), gated=False)

    def test_fails_on_a_group_of_another_shape(self):
        with self.assertRaises(AssertionError):
            run(control(end=11), gated=False)

    def test_fails_on_too_few_kills(self):
        with self.assertRaises(AssertionError):
            run(control(n=2), gated=False)


class SameTraceTest(unittest.TestCase):
    def test_same_id_and_data_set_passes(self):
        g.same_trace(g.ids(gated(), CLS), g.ids(control(), CLS))

    def test_another_id_fails(self):
        with self.assertRaises(AssertionError):
            g.same_trace(g.ids(gated(), CLS), g.ids(control(tc=558), CLS))

    def test_another_data_set_fails(self):
        with self.assertRaises(AssertionError):
            g.same_trace(g.ids(gated(), CLS), g.ids(control(data=3), CLS))


class GatedRecordTest(unittest.TestCase):
    """The control's comparison with the gated run (compare_gated), keyed by slot and DLL."""
    SHA = "a" * 64
    PAIRS = {(557, 2)}

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        self.path = Path(self.dir.name) / "guest_tc_ids.json"

    def test_matching_pair_passes(self):
        g.save_gated(self.path, 10, self.SHA, "pr196", self.PAIRS)
        note = g.compare_gated(self.path, 10, self.SHA, self.PAIRS)
        self.assertIn("pr196", note)

    def test_missing_file_fails(self):
        with self.assertRaisesRegex(AssertionError, "no gated record"):
            g.compare_gated(self.path, 10, self.SHA, self.PAIRS)

    def test_unreadable_or_old_format_file_fails(self):
        self.path.write_text('{"gated": [[557, 2]], "control": [[557, 2]]}', encoding="utf-8")
        with self.assertRaisesRegex(AssertionError, "no gated record"):
            g.compare_gated(self.path, 10, self.SHA, self.PAIRS)
        self.path.write_text("not json", encoding="utf-8")
        with self.assertRaisesRegex(AssertionError, "no gated record"):
            g.compare_gated(self.path, 10, self.SHA, self.PAIRS)

    def test_other_slot_fails(self):
        g.save_gated(self.path, 9, self.SHA, "pr196", self.PAIRS)
        with self.assertRaisesRegex(AssertionError, "no gated record for slot 10"):
            g.compare_gated(self.path, 10, self.SHA, self.PAIRS)

    def test_other_sha256_fails(self):
        g.save_gated(self.path, 10, self.SHA, "pr196", self.PAIRS)
        with self.assertRaisesRegex(AssertionError, "another 09-rules.dll"):
            g.compare_gated(self.path, 10, "b" * 64, self.PAIRS)

    def test_other_ids_fail(self):
        g.save_gated(self.path, 10, self.SHA, "pr196", self.PAIRS)
        with self.assertRaisesRegex(AssertionError, "not on the same TC id"):
            g.compare_gated(self.path, 10, self.SHA, {(558, 2)})

    def test_stale_entry_after_a_failed_gated_run_is_gone(self):
        g.save_gated(self.path, 10, self.SHA, "old", self.PAIRS)
        g.clear_gated(self.path, 10)  # the gated run clears first; it then fails and writes nothing
        with self.assertRaisesRegex(AssertionError, "no gated record"):
            g.compare_gated(self.path, 10, self.SHA, self.PAIRS)

    def test_clearing_one_slot_keeps_the_other(self):
        g.save_gated(self.path, 9, self.SHA, "a", self.PAIRS)
        g.save_gated(self.path, 10, self.SHA, "b", self.PAIRS)
        g.clear_gated(self.path, 10)
        g.compare_gated(self.path, 9, self.SHA, self.PAIRS)

    def test_clear_with_no_file_is_fine(self):
        g.clear_gated(self.path, 10)
        with self.assertRaises(AssertionError):
            g.compare_gated(self.path, 10, self.SHA, self.PAIRS)

    def test_record_holds_sha_run_id_and_time(self):
        g.save_gated(self.path, 10, self.SHA, "pr196", self.PAIRS, now=123.0)
        rec = json.loads(self.path.read_text(encoding="utf-8"))["gated"]["10"]
        self.assertEqual(rec, {"sha256": self.SHA, "run_id": "pr196", "time": 123.0, "ids": [[557, 2]]})


class ExpectTest(unittest.TestCase):
    def test_row_for(self):
        self.assertEqual(EXPECT.row_for(67), (1, 66))
        self.assertEqual(EXPECT.row_for(0), (0, 63))
        self.assertEqual(EXPECT.row_for(70), (3, 69))
        self.assertEqual(EXPECT.row_for(255), (13, 85))
        self.assertEqual(EXPECT.next_level, 66)


class ParseTest(unittest.TestCase):
    def test_drops(self):
        d = g.drops(f"x\n{line()}\n{NO_LOOKUP}\n")
        self.assertEqual(len(d), 2)
        self.assertTrue(d[0].lookup)
        self.assertEqual((d[0].cls, d[0].asked, d[0].group, d[0].row_level, d[0].group_end), (CLS, 0, 7, 63, 13))
        self.assertEqual((d[0].tc, d[0].regular), (TC, TC))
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

    def test_reads_group_level_and_later_rows(self):
        p = self.tables([("A", 7, 0), ("B", 7, 63), ("C", 7, 63), ("D", 7, 66), ("E", 8, 70)])
        e = g.expected_tc(p, "x1")
        self.assertEqual((e.base_level, e.later, e.rows_after, e.next_level), (63, [63, 66], 2, 66))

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
