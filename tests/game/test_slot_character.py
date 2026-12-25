import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import test_skill_batch_checks  # puts the toolkit on the path

if test_skill_batch_checks.c:
    import slot_character

SKILLS = 0x200  # where the made-up save keeps its 30 skill levels


class FakeSave:
    """Stands in for modkit's Save, whose real files are not in the repo."""

    def __init__(self, path, _bits, _id_bits):
        self.path, self.data = path, bytearray(path.read_bytes())

    def set_class_skill(self, slot, level):
        self.data[SKILLS + slot] = level

    def save(self):
        self.path.write_bytes(self.data)


@unittest.skipIf(test_skill_batch_checks.c is None, "toolkit not found")
class BorrowedTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.saves, self.copy = root / "saves", root / "runs" / "borrowed" / "saves" / "testbar"
        excel = root / "mod" / "Resurrected09.mpq" / "data" / "global" / "excel"
        for d in (self.saves, excel):
            d.mkdir(parents=True)
        (excel / "itemstatcost.txt").write_text("")
        data = bytearray(0x300)
        data[0x18], data[0x1b], data[SKILLS:SKILLS + 30] = 4, 99, bytes([20] * 30)
        data[slot_character.VERSION] = slot_character.WARLOCK
        data += slot_character.BOUND_DEMON
        self.save = self.saves / "testbar.d2s"
        self.save.write_bytes(data)
        (self.saves / "testbar.d2rl").write_bytes(b"side")
        (self.saves / "other.d2s").write_bytes(b"other")
        self.before = self.files()
        self.stop = mock.Mock()
        self.ctx = SimpleNamespace(slot=6, log=lambda _text: None, game=SimpleNamespace(stop=self.stop), cfg=SimpleNamespace(
            runs_dir=str(root / "runs"), save_dir=lambda _slot: str(self.saves), mod_dir=lambda _slot: str(root / "mod")))
        for target, name, new in ((slot_character, "saves", SimpleNamespace(Save=FakeSave, stat_bits=lambda _t: {})),
                                  (slot_character, "Table", mock.Mock()), (slot_character, "save_edit", mock.Mock()),
                                  (slot_character, "_skill_row", lambda _ctx, _name: (139, 13))):
            patch = mock.patch.object(target, name, new)
            patch.start()
            self.addCleanup(patch.stop)

    def files(self):
        return {f.name: f.read_bytes() for f in self.saves.iterdir()}

    def borrow(self):
        return slot_character.borrowed(self.ctx, "barbarian", {"Stun": 7})

    def test_only_the_asked_skills_and_all_put_back_after_a_failure(self):
        with self.assertRaises(RuntimeError), self.borrow() as class_id:
            self.assertEqual(class_id, 4)
            self.assertEqual(list(self.save.read_bytes()[SKILLS:SKILLS + 30]), [0] * 13 + [7] + [0] * 16)
            self.assertEqual((self.save.read_bytes()[slot_character.VERSION], len(self.save.read_bytes())), (slot_character.EXPANSION, 0x300))
            (self.saves / "testbar.d2rl").unlink()
            (self.saves / "testbar.map").write_bytes(b"new")
            raise RuntimeError
        self.assertEqual(self.files(), self.before)
        self.assertFalse(self.copy.exists())

    def test_the_next_check_puts_back_what_a_killed_one_left(self):
        slot_character.keep(self.save, self.copy)  # then the run was killed, with the save edited
        self.save.write_bytes(bytes(0x300))  # not even a save: only the copy counts
        with self.borrow():
            pass
        self.assertEqual(self.files(), self.before)

    def test_a_game_that_does_not_stop_keeps_the_copy(self):
        self.stop.side_effect = [None, RuntimeError("still running")]
        with self.assertRaisesRegex(RuntimeError, "still running"), self.borrow():
            pass
        self.assertEqual((self.copy / "testbar.d2s").read_bytes(), self.before["testbar.d2s"])

    def test_a_delete_that_stops_half_way_loses_nothing(self):
        def half(folder, ignore_errors=False):
            if Path(folder).is_dir():
                next(Path(folder).glob("*.d2s")).unlink()
                raise PermissionError("in use")
        with mock.patch.object(slot_character.shutil, "rmtree", half), self.assertRaises(PermissionError), self.borrow():
            pass
        self.assertEqual(self.files(), self.before)
        with self.borrow():
            pass
        self.assertEqual(self.files(), self.before)

    def test_no_mercenary(self):
        data = bytearray(self.save.read_bytes())
        data[0xa3] = 1
        self.save.write_bytes(data)
        with self.assertRaisesRegex(AssertionError, "mercenary"), self.borrow():
            pass


@unittest.skipIf(test_skill_batch_checks.c is None, "toolkit not found")
class VersionTest(unittest.TestCase):
    def test_round_trip(self):
        warlock = bytes(0xf8) + b"\x03" + bytes(64) + b"kf\0" + slot_character.BOUND_DEMON
        data = bytearray(warlock)
        slot_character.set_version(data, slot_character.EXPANSION)
        self.assertEqual(bytes(data), bytes(0xf8) + b"\x02" + bytes(64) + b"kf\0")
        slot_character.set_version(data, slot_character.WARLOCK)
        self.assertEqual(bytes(data), warlock)

    def test_a_classic_save_ends_before_the_mercenary(self):
        expansion = bytes(0xf8) + b"\x02" + bytes(64) + b"jfkf\0"
        data = bytearray(expansion)
        slot_character.set_version(data, slot_character.CLASSIC)
        self.assertEqual(bytes(data), bytes(0xf8) + b"\x01" + bytes(64))
        slot_character.set_version(data, slot_character.EXPANSION)
        self.assertEqual(bytes(data), expansion)
        with self.assertRaisesRegex(AssertionError, "mercenary"):
            slot_character.set_version(bytearray(expansion[:-5] + b"jfJM\0\0kf\0"), slot_character.CLASSIC)

    def test_a_save_it_does_not_understand_is_refused(self):
        for data in (bytes(0xf8) + b"\x03" + bytes(64), bytes(0x200)):  # a bound demon or another end; no version
            with self.assertRaises(AssertionError):
                slot_character.set_version(bytearray(data), slot_character.EXPANSION)


if __name__ == "__main__":
    unittest.main()
