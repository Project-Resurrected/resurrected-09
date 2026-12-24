"""column_map: the committed map against a fresh build."""
import json
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import column_map as M  # noqa: E402


@unittest.skipUnless(M.installs_present(), "1.09d reference install, 1.13c patch or MPQ reader not on this machine")
class CommittedMapTests(unittest.TestCase):
    def test_committed_map_is_what_the_installs_build(self):
        doc, tsv = M.build(M.extract())
        self.assertEqual(json.loads(M.JSON_OUT.read_text(encoding="utf-8")), doc)
        self.assertEqual(M.TSV_OUT.read_text(encoding="utf-8"), tsv)


if __name__ == "__main__":
    unittest.main()
