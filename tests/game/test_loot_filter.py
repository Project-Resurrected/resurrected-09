"""Offline test of #128: build the patches and look at the layouts (needs the toolkit and its cache of D2R's files;
skipped without them):  python -m unittest discover -s tests/game"""
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
BUTTON = "PausePanelMessage:OpenLootFilter"
LAYOUTS = ("data", "global", "ui", "layouts")

sys.path.insert(0, str(REPO))
try:
    import toolkit_boot
    sys.path.insert(0, str(toolkit_boot.find(Path(__file__).parent)))
    from modkit.project import Build
except Exception:  # no toolkit here
    Build = None


def sent_by(folder: Path) -> set[str]:
    """Layouts under folder (relative paths) that send the open-Loot-Filter message."""
    if not folder.exists():
        return set()
    return {p.relative_to(folder).as_posix() for p in folder.rglob("*.json") if BUTTON in p.read_text("utf-8-sig")}


@unittest.skipIf(Build is None, "toolkit not found")
class NoLootFilterButton(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="loot-filter-")
        shutil.copy(REPO / "mod.json", cls.tmp)
        shutil.copytree(REPO / "patches", Path(cls.tmp) / "patches")
        try:
            cls.build = Build(cls.tmp)
            cls.build.run()
        except OSError as e:  # no game and no cache of its files
            shutil.rmtree(cls.tmp, ignore_errors=True)
            raise unittest.SkipTest(f"no D2R files to build on: {e}")
        cls.built = Path(cls.tmp, "out", *LAYOUTS)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_no_built_layout_sends_open_loot_filter(self):
        self.assertEqual(sent_by(self.built), set())

    def test_every_layout_that_had_the_button_is_in_the_build(self):
        """D2R's own layouts with the button (pause menu, HD and controller) are all rebuilt, so none ships as is.
        A D2R update that adds the button to another layout fails here."""
        had = sent_by(self.build.base.root.joinpath(*LAYOUTS))
        self.assertTrue(had, "the cache has no layout with the button; the test would pass for nothing")
        built = {p.relative_to(self.built).as_posix() for p in self.built.rglob("*.json")}
        self.assertEqual(had - built, set())

    def test_the_hotkey_panel_is_off_screen_and_catches_no_clicks(self):
        """#134: the Controls entry "Loot Filter Screen" still opens the panel, so it is moved off screen and its click
        catchers and dimming background are gone. (Esc still closes it; checked in game by loot-filter-hotkey.)"""
        layouts = self.built
        for name in ("lootfilteroptionspanelhd", "lootfilterprofilepanelhd", "lootfilterruledetailspanelhd",
                     "lootfilteritempanelhd"):
            text = (layouts / f"{name}.json").read_text("utf-8-sig")
            self.assertIn("-20000", text, name)
            self.assertNotIn("$LootFilterOptionsPanelRect", text, name)
        options = (layouts / "lootfilteroptionspanelhd.json").read_text("utf-8-sig")
        self.assertNotIn("ClickCatcherWidget", options)
        self.assertNotIn("fitToScreen", options)
