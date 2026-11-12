"""column_map: the affix .bin check on synthetic records, and the committed map against a fresh build."""
import json
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import column_map as M  # noqa: E402


def rec(head: bytes, types: list[int], tail: bytes, wide: bool, pad: bytes = b"") -> bytes:
    return head + pad + (struct.pack(f"<{len(types)}H", *types) if wide else bytes(types)) + tail


class WidenTests(unittest.TestCase):
    def test_accepts_the_same_record_with_types_widened(self):
        old = rec(b"name", [50, 45, 0, 0xFF], b"\x03\x00", wide=False)
        new = rec(b"name", [50, 45, 0, 0xFFFF], b"\x03\x00", wide=True, pad=b"\x00")
        self.assertTrue(M.widened(old, new + b"\x00\x00", 4, 5, 4))

    def test_rejects_data_where_the_padding_should_be(self):
        old = rec(b"name", [50, 45], b"\x03", wide=False)
        new = rec(b"name", [50, 45], b"\x03", wide=True, pad=b"\x01")
        self.assertFalse(M.widened(old, new, 4, 5, 2))

    def test_rejects_a_changed_value(self):
        old = rec(b"name", [50, 45], b"\x03", wide=False)
        new = rec(b"name", [50, 45], b"\x04", wide=True)
        self.assertFalse(M.widened(old, new, 4, 4, 2))

    def test_rejects_a_changed_type(self):
        old = rec(b"name", [50, 45], b"\x03", wide=False)
        new = rec(b"name", [50, 46], b"\x03", wide=True)
        self.assertFalse(M.widened(old, new, 4, 4, 2))


@unittest.skipUnless(M.installs_present(), "1.09d reference install, 1.13c patch or MPQ reader not on this machine")
class CommittedMapTests(unittest.TestCase):
    def test_committed_map_is_what_the_installs_build(self):
        doc, tsv = M.build(M.extract())
        self.assertEqual(json.loads(M.JSON_OUT.read_text(encoding="utf-8")), doc)
        self.assertEqual(M.TSV_OUT.read_text(encoding="utf-8"), tsv)


if __name__ == "__main__":
    unittest.main()
