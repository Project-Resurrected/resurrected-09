"""The mercenary patch's cells, and merc_checks.py's rows against a made-up game (these need the toolkit)."""
import json
import struct
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import server_units as su
import test_skill_batch_checks  # puts the toolkit on the path

if test_skill_batch_checks.c:
    import merc_checks as mc
    import slot_character

PATCH = Path(__file__).resolve().parents[2] / "patches" / "354-merc-attack.json"


class PatchTest(unittest.TestCase):
    def test_cells(self):
        """What D2R's think (0x5beac0) needs to attack as 1.09d's: its kind (aip1), the skill (aip2) or else the mode (aip3) of the plain attack."""
        all3 = lambda **k: {f"{c}{d}": v for c, v in k.items() for d in ("", "(N)", "(H)")}  # noqa: E731
        melee = all3(aip1="2", aip3="4")
        self.assertEqual({op["key"]: op["set"] for op in json.loads(PATCH.read_text("utf-8"))["ops"] if op["table"] == "monstats"},
                         {"roguehire": {**all3(aip1="1", aip2="1"), "Skill1": "RogueMissile"}, "act2hire": melee, "act3hire": all3(aip3="4"),
                          "act5hire1": melee, "act5hire2": melee})


@unittest.skipIf(test_skill_batch_checks.c is None, "toolkit not found")
class RowTest(unittest.TestCase):
    def run_row(self, name, mode=1, arrow=None, hits_at=1.0):
        """A mercenary in `mode` from the first second on, a missile of row `arrow` in the air, and zombies that lose life at `hits_at`."""
        clock = [0.0]

        class Fake(mc.sbc.Session):
            def __init__(s): s.zombies = {}
            def fresh(s): self.assertEqual(mc.sbc.AREAS[s.area], 4)
            def alive(s, monster): return [su.Unit(1, 1, 9, 1)]
            def life(s, unit): return 500 if clock[0] >= hits_at else 1000

            def spawn(s, monster, count):
                s.zombies = {n: su.Unit(n, n, 5, 1) for n in range(2, 2 + count)}
                return list(s.zombies.values())

            def units(s, kind):
                if kind == su.MISSILE:
                    return {} if arrow is None else {50: su.Unit(50, 50, arrow, 0)}
                return {1: su.Unit(1, 1, 9, mode if clock[0] >= 1 else 1), **s.zombies}
        fake_time = SimpleNamespace(monotonic=lambda: clock[0], sleep=lambda n: clock.__setitem__(0, clock[0] + max(n, 0.1)))
        with mock.patch.object(mc.sbc, "time", fake_time):
            return mc._attacks(name)(Fake())

    def fails(self, why, *args, **kwargs):
        with self.assertRaisesRegex(AssertionError, why):
            self.run_row(*args, **kwargs)

    def test_good(self):
        self.assertIn("1 rogue1", self.run_row("rogue", mode=4, arrow=120))
        for name in ("desert-mercenary", "barbarian"):
            self.assertIn("modes [1, 4]", self.run_row(name, mode=4))
        self.assertIn("modes [1, 7]", self.run_row("iron-wolf", mode=7))

    def test_before_the_fix(self):
        self.fails("no plain attack", "rogue", mode=4, arrow=27)  # only her Fire Arrow
        self.fails("no plain attack", "desert-mercenary", mode=14)
        for name in mc.MERCS:
            self.fails("it died", name, mode=0)

    def test_no_or_late_hit(self):
        self.fails("lost life", "iron-wolf", mode=7, hits_at=99)
        self.fails("lost life", "barbarian", mode=4, hits_at=20)

    def test_hire(self):
        data = bytearray(0x300) + b"JM\0\0JM\0\0jfkf\0\1\0lf\0\0"
        slot_character.hire(data, 35, 123456)
        self.assertEqual(struct.unpack_from("<HIHHI", data, 0xa1), (0, 1, 0, 35, 123456))
        self.assertTrue(any(data[slot_character.MERCENARY]))
        self.assertTrue(data.endswith(b"jfJM\0\0kf\0\1\0lf\0\0"))
        with self.assertRaisesRegex(AssertionError, "no empty mercenary"):
            slot_character.hire(data, 35, 1)


if __name__ == "__main__":
    unittest.main()
