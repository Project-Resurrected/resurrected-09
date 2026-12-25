"""Offline test of #127: build the patches and check a Classic character's stash is 10x10 (needs the toolkit and its
cache of D2R's files; skipped without them):  python -m unittest discover -s tests/game"""
import csv
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
try:
    import toolkit_boot
    sys.path.insert(0, str(toolkit_boot.find(Path(__file__).parent)))
    from modkit.layouts import get_field
    from modkit.project import Build
except Exception:  # no toolkit here
    Build = None


@unittest.skipIf(Build is None, "toolkit not found")
class ClassicStash10x10(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="classic-stash-")
        shutil.copy(REPO / "mod.json", cls.tmp)
        shutil.copytree(REPO / "patches", Path(cls.tmp) / "patches",
                        ignore=shutil.ignore_patterns("00-require-merge.json", "365-*"))  # no generated/ here; 365 names merged rows
        try:
            cls.build = Build(cls.tmp)
            cls.build.run()
        except OSError as e:  # no game and no cache of its files
            shutil.rmtree(cls.tmp, ignore_errors=True)
            raise unittest.SkipTest(f"no D2R files to build on: {e}")
        cls.out = Path(cls.tmp, "out", "data", "global")

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_bank_pages_are_10x10_in_both_banks(self):
        for bank in ("excel", "excel/base"):
            with open(self.out / bank / "inventory.txt", encoding="utf-8", newline="") as f:
                rows = {r["class"]: r for r in csv.DictReader(f, delimiter="\t")}
            for name in ("Bank Page 1", "Bank Page2", "Big Bank Page 1", "Big Bank Page2"):
                self.assertEqual((rows[name]["gridX"], rows[name]["gridY"]), ("10", "10"), f"{bank} {name}")

    LEGACY_WIDGETS = (("background", "filename"), ("grid", "rect"), ("grid", "cellCount"), ("gold_max", "rect"),
                      ("gold_amount", "rect"), ("gold_withdraw", "rect"), ("close", "rect"))

    def _legacy(self, name):
        return (self.out / "ui" / "layouts" / name).read_text("utf-8-sig")

    def test_legacy_graphics_layout_draws_a_10x10_grid(self):
        """bankoriginallayout.json (legacy graphics) is not left at 6x4 over 10x10 inventory rows."""
        text = self._legacy("bankoriginallayout.json")
        self.assertEqual(get_field(text, "grid", "cellCount"), {"x": 10, "y": 10})
        self.assertEqual(get_field(text, "grid", "rect"), {"x": 15, "y": 63})
        self.assertEqual(get_field(text, "background", "filename"), "PANEL\\expandedstash")

    def test_legacy_classic_layout_equals_the_expansion_one(self):
        """Every value set on the legacy Classic layout is the one bankexpansionlayout.json (based on it) already has,
        so a LoD or RotW character's legacy stash resolves to the same values as before, and the patch does not touch
        bankexpansionlayout.json itself."""
        classic = self._legacy("bankoriginallayout.json")
        expansion = self.build.base.text("data/global/ui/layouts/bankexpansionlayout.json")
        for widget, field in self.LEGACY_WIDGETS:
            self.assertEqual(get_field(classic, widget, field), get_field(expansion, widget, field), f"{widget}.{field}")
        self.assertFalse((self.out / "ui" / "layouts" / "bankexpansionlayout.json").exists())

    def test_classic_layout_draws_a_10x10_grid(self):
        """The controller layout is based on this one and sets no cellCount of its own."""
        text = (self.out / "ui" / "layouts" / "bankoriginallayouthd.json").read_text("utf-8-sig")
        self.assertEqual(get_field(text, "grid", "cellCount"), {"x": 10, "y": 10})
        ctl = (self.out / "ui" / "layouts" / "controller" / "bankoriginallayouthd.json").read_text("utf-8-sig")
        self.assertIn('"basedOn": "BankOriginalLayoutHD.json"', ctl)
        self.assertNotIn("cellCount", ctl)
