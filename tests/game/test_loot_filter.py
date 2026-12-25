"""Offline test of the pause menu's Loot Filter button (#128): build the patches and look at the layouts (needs the toolkit and its cache of D2R's files;
skipped without them):  python -m unittest discover -s tests/game"""
import json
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
    from modkit.layouts import get_field, widget_names, widget_span
    from modkit.project import Build
except Exception:  # no toolkit here
    Build = None


def sent_by(folder: Path) -> set[str]:
    """Layouts under folder (relative paths) that send the open-Loot-Filter message."""
    if not folder.exists():
        return set()
    return {p.relative_to(folder).as_posix() for p in folder.rglob("*.json") if BUTTON in p.read_text("utf-8-sig")}


@unittest.skipIf(Build is None, "toolkit not found")
class LootFilterButton(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="loot-filter-")
        shutil.copy(REPO / "mod.json", cls.tmp)
        shutil.copytree(REPO / "patches", Path(cls.tmp) / "patches",
                        ignore=shutil.ignore_patterns("00-require-merge.json", "365-*"))  # no generated/ here; 365 names merged rows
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

    def test_only_the_expansion_pause_menu_has_the_button(self):
        """One button each for mouse and controller. The Reign of the Warlock menu's own ones, which open D2R's screen, are gone."""
        self.assertEqual(sent_by(self.built), {"pauselayouthd.json", "controller/pauselayouthd.json"})
        for name in sent_by(self.built):
            text = (self.built / name).read_text("utf-8-sig")
            self.assertEqual((text.count(BUTTON), widget_names(text).count("LootFilter")), (1, 1), name)

    def test_the_button_has_focus_and_moves_no_other(self):
        """The mouse and keyboard menu links its table's rows itself, so the button must be the last row in it."""
        text = (self.built / "pauselayouthd.json").read_text("utf-8-sig")
        table = text[slice(*widget_span(text, "PauseTable"))]
        self.assertTrue(get_field(text, "PauseTable", "generateFocusLinks"))
        rows = [n for n in widget_names(table) if n.startswith("Row ")]
        self.assertEqual(rows, ["Row Options", "Row Save and Exit Game", "Row Return to Game", "Row Loot Filter"])
        text = (self.built / "controller/pauselayouthd.json").read_text("utf-8-sig")
        places = [get_field(text, n, "rect")["y"] for n in ("MessageLog", "Settings", "Help", "Exit", "LootFilter")]
        self.assertEqual(places, [353, 503, 653, 803, 953])

    def test_the_page_is_in_the_mod_with_its_plugin(self):
        """A button without its page or the plugin that opens it would do nothing."""
        page = (REPO / "files" / Path(*LAYOUTS) / "aa-settings-host/lootfilterhd.json").read_text("utf-8")
        self.assertEqual(json.loads(page)["name"], "aa-settings-host/LootFilter")
        for control in ("power", "reload", "loot-filter_auto_reload"):
            self.assertIn(f'"PanelManager:OpenPanel:aa-settings-host/loot-filter/{control}"', page)
        self.assertIn("plugin/build/Release/aa-settings-host.dll", json.loads((REPO / "mod.json").read_text("utf-8"))["plugins"])

    def test_every_layout_that_had_the_button_is_in_the_build(self):
        """D2R's own layouts with the button (pause menu, HD and controller) are all rebuilt, so none ships as is.
        A D2R update that adds the button to another layout fails here."""
        had = sent_by(self.build.base.root.joinpath(*LAYOUTS))
        self.assertTrue(had, "the cache has no layout with the button; the test would pass for nothing")
        built = {p.relative_to(self.built).as_posix() for p in self.built.rglob("*.json")}
        self.assertEqual(had - built, set())
