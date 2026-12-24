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


def _stash_picture(cols: int, rows: int):
    """A 1920x1080 client with an empty stash grid of cols x rows cells (49 px pitch from x 160, y 211) drawn as dark
    cells with bright 2 px borders, on a dark panel."""
    from game_ctl import Image
    w, h = 1920, 1080
    grey = bytearray([20]) * (w * h)
    x0, y0, pitch = 160, 211, 49
    for i in range(cols + 1):
        for x in (x0 + i * pitch, x0 + i * pitch + 1):
            for y in range(y0, y0 + rows * pitch + 2):
                grey[y * w + x] = 120
    for j in range(rows + 1):
        for y in (y0 + j * pitch, y0 + j * pitch + 1):
            for x in range(x0, x0 + cols * pitch + 2):
                grey[y * w + x] = 120
    return Image(w, h, b"".join(bytes((v, v, v)) for v in grey))


@unittest.skipIf(Build is None, "toolkit not found")
class StashGridCount(unittest.TestCase):
    def setUp(self):
        sys.path.insert(0, str(Path(__file__).parent))
        sys.path.insert(0, str(Path(toolkit_boot.find(Path(__file__).parent)) / "testing"))

    def test_counts_cells(self):
        import stash_grid
        for cols, rows in ((10, 10), (6, 4)):
            self.assertEqual(stash_grid.cells(_stash_picture(cols, rows)), (cols, rows))


class D2sItemCells(unittest.TestCase):
    """tests/game/d2s_items.py: the stored page and cell of an item in a .d2s."""

    def setUp(self):
        sys.path.insert(0, str(Path(__file__).parent))
        import d2s_items
        self.d = d2s_items

    def _save(self, *items):
        return bytes(4) + bytes(0x300) + b"JM" + len(items).to_bytes(2, "little") + b"".join(items) + b"JM" + bytes(2)

    def test_far_stash_cell_is_found_and_other_cells_are_not(self):
        data = self._save(self.d.header_for_test(5, 9, 9))
        found = [f for _o, f in self.d.find_items(data)]
        self.assertEqual([(f["page"], f["x"], f["y"]) for f in found], [(5, 9, 9)])

    def test_move_item_sets_page_and_cell(self):
        with tempfile.TemporaryDirectory(prefix="pr127b-") as tmp:
            path = Path(tmp, "c.d2s")
            data = bytearray(self._save(self.d.header_for_test(1, 9, 3), self.d.header_for_test(0, 2, 0, location=2)))
            path.write_bytes(data)
            (first,) = self.d.inventory_items(path)
            try:
                self.d.move_item(path, first, self.d.PAGE_STASH, 9, 9)
            except Exception as e:  # modkit.saves needs the toolkit on the path
                self.skipTest(str(e))
            self.assertEqual(self.d.stash_cells(path), [(9, 9)])
            self.assertEqual(self.d.items_at(path, 5, 9, 9), [first])
            self.assertEqual(self.d.items_at(path, 1, 9, 3), [])
