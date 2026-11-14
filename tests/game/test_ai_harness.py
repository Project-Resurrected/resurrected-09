import json
import shutil
import tempfile
import unittest
from pathlib import Path

import ai_harness as h

SPECS = Path(__file__).resolve().parent / "ai_specs"


def mon(**kw):
    return {"part": "p", "trace_word": "ptrace", "monsters": [{"spawn": "zombie1", "patterns": ["a"], **kw}]}


class SpecTest(unittest.TestCase):
    def test_example_specs_parse(self):
        for f in SPECS.glob("*.json"):
            s = h.parse_spec(json.loads(f.read_text("utf-8")))
            self.assertTrue(s["monsters"], f.name)

    def test_defaults(self):
        m = h.parse_spec(mon())["monsters"][0]
        self.assertEqual((m["difficulty"], m["warp"], m["count"], m["name"]), ("hell", "2", 3, "zombie1"))
        self.assertEqual([(r.pattern, n) for r, n in m["patterns"]], [("a", 1)])

    def test_min_and_bad_input(self):
        m = h.parse_spec(mon(patterns=[{"regex": "x", "min": 4}]))["monsters"][0]
        self.assertEqual(m["patterns"][0][1], 4)
        for bad in (mon(difficulty="easy"), mon(warp="a b"), mon(patterns=["("]), mon(patterns=[{"regex": "x", "min": 0}]),
                    mon(patterns=[]), {"part": "p", "trace_word": "t", "monsters": []}, {"part": "P", "trace_word": "t"}):
            with self.assertRaises(h.SpecError):
                h.parse_spec(bad)
        h.parse_spec(mon(patterns=[], skip="why"))


class JudgeTest(unittest.TestCase):
    LOG = "x: a\nnoise\nx: a again\nb"

    def monster(self, **kw):
        return h.parse_spec(mon(**kw))["monsters"][0]

    def test_pass_fail_skip(self):
        self.assertEqual(h.judge(self.monster(patterns=["x: a"]), self.LOG)["status"], "passed")
        r = h.judge(self.monster(patterns=[{"regex": "x: a", "min": 3}]), self.LOG)
        self.assertEqual((r["status"], r["matches"][0]["count"]), ("failed", 2))
        self.assertIn("2/3", r["message"])
        self.assertEqual(h.judge(self.monster(patterns=["zzz"]), self.LOG)["status"], "failed")
        self.assertEqual(h.judge(self.monster(patterns=[], skip="no hook"), "")["status"], "skipped")

    def test_every_pattern_must_match(self):
        self.assertEqual(h.judge(self.monster(patterns=["x: a", "zzz"]), self.LOG)["status"], "failed")

    def test_exit_code(self):
        p, f, s = ({"status": x} for x in ("passed", "failed", "skipped"))
        self.assertEqual(h.exit_code([p, s], True), 0)
        self.assertEqual(h.exit_code([p, f], True), 1)
        self.assertEqual(h.exit_code([s], True), 1)  # nothing proved
        self.assertEqual(h.exit_code([p], False), 1)  # restore not verified


class RestoreTest(unittest.TestCase):
    def test_restore_after_changes(self):
        with tempfile.TemporaryDirectory() as t:
            saves, bak = Path(t, "saves"), Path(t, "bak")
            (saves / "sub").mkdir(parents=True)
            (saves / "a.d2s").write_bytes(b"one")
            (saves / "sub" / "b.key").write_bytes(b"two")
            snap = h.snapshot(saves)
            shutil.copytree(saves, bak)
            self.assertEqual(h.verify(saves, snap), [])
            (saves / "a.d2s").write_bytes(b"edited")
            (saves / "sub" / "b.key").unlink()
            (saves / "new.d2s").write_bytes(b"new")
            self.assertEqual(sorted(h.verify(saves, snap)), ["changed a.d2s", "extra new.d2s", "missing sub/b.key"])
            self.assertEqual(h.restore(saves, bak, snap), [])
            self.assertEqual(h.snapshot(saves), snap)

    def test_restore_reports_a_bad_backup(self):
        with tempfile.TemporaryDirectory() as t:
            saves, bak = Path(t, "saves"), Path(t, "bak")
            saves.mkdir()
            bak.mkdir()
            (saves / "a").write_bytes(b"one")
            snap = h.snapshot(saves)
            (bak / "a").write_bytes(b"corrupt")
            (saves / "a").write_bytes(b"edited")
            self.assertEqual(h.restore(saves, bak, snap), ["changed a"])


if __name__ == "__main__":
    unittest.main()
