"""Offline tests of #389: the characters expansion_only_checks.py makes, and what patches/389-expansion-only.json builds."""
import json
import struct
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import test_skill_batch_checks  # puts the toolkit on the path

if test_skill_batch_checks.c:
    import expansion_only_checks as e
    import slot_character as sc
    from modkit import save_fixture, saves

REPO = Path(__file__).resolve().parents[2]


@unittest.skipIf(test_skill_batch_checks.c is None, "toolkit not found")
class MadeCharacters(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        data = bytearray(0x300) + sc.MERC_AND_GOLEM
        struct.pack_into("<II", data, 0, 0xAA55AA55, 0x44520005)
        data[sc.VERSION] = sc.EXPANSION
        d2s, _ = saves.seal(data, None)
        (self.folder / "lodcheck.d2s").write_bytes(d2s)
        (self.folder / "lodcheck.d2rl").write_bytes(save_fixture.sidecar(d2s))
        (self.folder / "lodcheck.key").write_bytes(b"keys")

    def test_each_version_is_a_whole_save_and_the_original_stays(self):
        before = e.files(self.folder, "lodcheck")
        made = ((e.EXPANSION, sc.EXPANSION, False), (e.WARLOCK, sc.WARLOCK, True), (e.CLASSIC, sc.CLASSIC, False))
        with mock.patch.object(e.time, "sleep") as slept:
            rows = e.make_rows(self.folder, *made)
        self.assertEqual(slept.call_args_list, [mock.call(e.WRITE_GAP)] * 2)
        self.assertEqual([rows[name] for name in (e.CLASSIC, e.WARLOCK, e.EXPANSION)], [e._row(i) for i in range(3)])  # the newest first
        for name, version, all_open in made:
            data = (self.folder / f"{name}.d2s").read_bytes()
            self.assertEqual((data[sc.VERSION], data.endswith(sc.BOUND_DEMON)), (version, version == sc.WARLOCK))
            self.assertEqual((data[0x15], data[0x98:0x9b]), (0x0f, b"\0\0\x80") if all_open else (0, b"\x80\0\0"))
            self.assertEqual(struct.unpack_from("<II", data, 8), (len(data), saves.checksum(data)))
            self.assertTrue(saves._pair_ok(data, (self.folder / f"{name}.d2rl").read_bytes()))
            self.assertEqual(set(e.files(self.folder, name)), {f"{name}.d2s", f"{name}.d2rl", f"{name}.key"})
        e.remove(self.folder, e.CLASSIC, e.WARLOCK, e.EXPANSION)
        self.assertEqual(e.files(self.folder, "lodcheck"), before)
        self.assertEqual(len(list(self.folder.iterdir())), len(before))

    def test_a_changed_or_new_file_is_seen(self):
        before = e.files(self.folder, "lodcheck")
        (self.folder / "lodcheck.map").write_bytes(b"new")
        self.assertEqual(e.changed(before, e.files(self.folder, "lodcheck")), ["lodcheck.map"])
        self.assertEqual(e.changed(before, before), [])


@unittest.skipIf(test_skill_batch_checks.c is None, "toolkit not found")
class ConvertButton(unittest.TestCase):
    def test_both_layouts_lose_the_button(self):
        """The mouse layout has the only rect; the controller one is based on it and sets none."""
        from modkit.layouts import get_field
        from modkit.project import Build
        import shutil
        with tempfile.TemporaryDirectory() as tmp:
            shutil.copy(REPO / "mod.json", tmp)
            (Path(tmp) / "patches").mkdir()
            shutil.copy(REPO / "patches" / "389-expansion-only.json", Path(tmp) / "patches")
            try:
                build = Build(tmp)
                build.run()
            except OSError as why:
                self.skipTest(f"no D2R files to build on: {why}")
            data = Path(tmp) / "out" / "data"
            text = (data / "global" / "ui" / "layouts" / "characterselectpanelhd.json").read_text("utf-8-sig")
            self.assertEqual(get_field(text, "ConvertCharacter", "rect"), {"x": -5000, "y": -5000})
            controller = build.base.text("data/global/ui/layouts/controller/characterselectpanelhd.json")
            self.assertIn('"basedOn": "CharacterSelectPanelHD.json"', controller)
            self.assertIsNone(get_field(controller, "ConvertCharacter", "rect"))
            tutorial = (data / "global" / "ui" / "layouts" / "tutorialtooltiphd.json").read_text("utf-8-sig")
            self.assertNotIn('"TutorialTooltipConvert"', tutorial)
            self.assertIn('"TutorialTooltipDelete"', tutorial)
            strings = json.loads((data / "local" / "lng" / "strings" / "ui.json").read_text("utf-8-sig"))
            (said,) = [s for s in strings if s["Key"] == "MissingEntitlement"]
            self.assertIn("Lord of Destruction (1.09d) characters only", said["enUS"])
            self.assertEqual(said["deDE"], said["enUS"])


if __name__ == "__main__":
    unittest.main()
