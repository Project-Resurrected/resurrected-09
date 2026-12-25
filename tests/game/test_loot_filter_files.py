"""Offline test of the loot filter's files: the DLLs are the pinned builds and there is one filter, the filters and the settings fit together,
and no filter that comes with the mod hides anything of value:  python -m unittest discover -s tests/game -p "test_loot_filter*.py" """
import hashlib
import json
import shutil
import sys
import tempfile
import tomllib
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
try:
    import toolkit_boot
    sys.path.insert(0, str(toolkit_boot.find(Path(__file__).parent) / "release"))
    import companions
except Exception:  # no toolkit here
    companions = None
CONFIG = REPO / "companions/config"
FILTERS = {p.name: json.loads(p.read_text("utf-8")) for p in (CONFIG / "filter").glob("*.json")}
WORTHLESS = [{"code": ["hp1", "hp2", "mp1", "mp2", "vps", "yps", "wms"]}, {"rarity": "inferior"}]  # all a filter here may hide


def hides(name: str) -> list[dict]:
    return [r["hide"]["conditions"] for r in FILTERS[name]["rules"] if "hide" in r]


class LootFilterFiles(unittest.TestCase):
    def test_the_dlls_are_the_pinned_builds(self):
        pin = json.loads((REPO / "plugin/loot-filter/pin.json").read_text("utf-8"))
        have = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in (REPO / "plugin/loot-filter").glob("*.dll")}
        self.assertEqual(have, {name: p["sha256"] for name, p in pin["plugins"].items()})
        self.assertEqual((pin["loader"], pin["image_timestamp"]), ("1.3.1-beta", "0x6ab3782c"))

    def test_the_mod_loads_one_filter(self):
        plugins = json.loads((REPO / "mod.json").read_text("utf-8"))["plugins"]
        self.assertEqual([p for p in plugins if "filter" in p.lower()], ["plugin/build/Release/loot-filter.dll"])

    def test_the_selected_filter_is_there_and_hides_nothing(self):
        # the filter loads no other file when the selected one is missing
        settings = tomllib.loads((CONFIG / "loot-filter.toml").read_text("utf-8"))["loot-filter"]
        self.assertEqual(settings["selected_filter"], "filter/lod-default.json")
        self.assertIs(settings["expansion_items"], True)  # without it the filter knows no rune, charm or other expansion item
        self.assertEqual(hides("lod-default.json"), [])

    def test_only_worthless_items_are_hidden(self):
        for name, data in FILTERS.items():
            with self.subTest(filter=name):
                self.assertEqual(data["version"], 3)
                self.assertLessEqual(len(data["name"]), 24)  # the list on the page cuts longer names
                for conditions in hides(name):
                    self.assertIn(conditions, WORTHLESS)

    @unittest.skipIf(companions is None, "toolkit not found")
    def test_an_install_and_a_release_carry_the_filters(self):
        # the two steps of the toolkit's companions.py install and of its release stage.py
        with tempfile.TemporaryDirectory() as tmp:
            root, mod = Path(tmp, "repo"), Path(tmp, "mod")
            shutil.copytree(REPO / "companions", root / "companions")
            companions.fetch(root)
            companions.overlay(root, mod)
            got = {p.relative_to(mod / "d2rloader/config").as_posix(): p.read_bytes() for p in mod.rglob("*") if p.is_file()
                   and p.is_relative_to(mod / "d2rloader/config")}
        self.assertEqual(got, {p.relative_to(CONFIG).as_posix(): p.read_bytes() for p in CONFIG.rglob("*") if p.is_file()})


if __name__ == "__main__":
    unittest.main()
