"""Cleanup paths of ai_harness.run() with a fake toolkit, game and lock (no game, no slot)."""
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

import ai_harness as h

SPEC = h.parse_spec({"part": "p", "trace_word": "ptrace", "monsters": [{"spawn": "zombie1", "patterns": ["x"]}]})


class Fake:
    """Cfg, lock table, game and install in one: records what run() did."""

    def __init__(self, tmp, running=False, install_error=None, lock_owner=None, session=None):
        self.tmp = Path(tmp)
        (self.tmp / "saves").mkdir()
        (self.tmp / "saves" / "lodcheck.d2s").write_bytes(b"char")
        self.running, self.install_error, self.owner, self.stops, self.releases = running, install_error, lock_owner, 0, []
        self.session = session or (lambda game, results: results.append({"name": "m", "status": "passed", "message": "", "matches": []}))
        fake = self
        self.cfg = SimpleNamespace(check_slot_number=lambda n: n, save_dir=lambda n: str(fake.tmp / "saves"),
                                   mod_dir=lambda n: str(fake.tmp / "mod"), run_dir=lambda lane: str(fake.tmp / "runs" / lane))

        class Game:
            def __init__(g, *a, **k): pass
            def is_running(g): return fake.running
            def start(g): fake.running = True
            def stop(g): fake.stops += 1; fake.running = False

        def install(cfg, slot, project, lane):
            if fake.install_error:
                raise RuntimeError(fake.install_error)
            return "installed"

        gs = SimpleNamespace(
            lock_info=lambda cfg, n: SimpleNamespace(owner=fake.owner) if fake.owner else None,
            acquire=lambda cfg, n, lane, **k: (fake.__setattr__("owner", lane) or True, "ok"),
            release=lambda cfg, n, lane, manual=False: fake.releases.append(lane))
        self.tk = (self.tmp, dict(game_slots=gs, slot_registry=SimpleNamespace(load=lambda: None),
                                  game_ctl=SimpleNamespace(Game=Game), slot_install=SimpleNamespace(install=install)))
        self._real = h._session

        def session(tk, cfg, slot, game, group, spec, results, ctx):
            game.start()
            self.session(game, results)
        h._session = session

    def run(self, lane="lane"):
        out = []
        try:
            return h.run(SPEC, self.cfg, 9, lane, "p", save_set=False, out=out.append, toolkit=self.tk), out
        finally:
            h._session = self._real


class RunCleanupTest(unittest.TestCase):
    def setUp(self):
        self._t = tempfile.TemporaryDirectory()
        self.tmp = self._t.name

    def tearDown(self):
        self._t.cleanup()

    def off(self):
        return Path(self.tmp, "mod", "d2rloader", "plugins", "09-rules-off.txt")

    def test_clean_run_restores_and_unlocks(self):
        f = Fake(self.tmp)
        (code, results, line), _ = f.run()
        self.assertEqual(code, 0)
        self.assertIn("restore verified", line)
        self.assertEqual((f.stops, f.releases, f.owner), (1, ["lane"], "lane"))
        self.assertFalse(self.off().exists())  # absent stays absent

    def test_game_already_running_is_not_stopped(self):
        f = Fake(self.tmp, running=True)
        (code, results, _), _ = f.run()
        self.assertEqual((code, f.stops, f.running), (1, 0, True))
        self.assertIn("already runs", results[0]["message"])
        self.assertEqual(f.releases, ["lane"])

    def test_install_failure_keeps_existing_off_file_untouched(self):
        off = self.off()
        off.parent.mkdir(parents=True)
        off.write_bytes(b"keepme  \r\n")
        f = Fake(self.tmp, install_error="boom")
        (code, results, _), _ = f.run()
        self.assertEqual(code, 1)
        self.assertEqual(off.read_bytes(), b"keepme  \r\n")
        self.assertEqual(f.stops, 0)

    def test_off_file_put_back_byte_for_byte_after_a_run(self):
        off = self.off()
        off.parent.mkdir(parents=True)
        off.write_bytes(b"old words\r\n")
        seen = []
        f = Fake(self.tmp, session=lambda game, results: (seen.append(off.read_bytes()), results.append(
            {"name": "m", "status": "passed", "message": "", "matches": []})))
        f.run()
        self.assertTrue(seen[0].endswith(b" ptrace"))
        self.assertEqual(off.read_bytes(), b"old words\r\n")

    def test_failed_restore_keeps_lock_and_rerun_is_refused(self):
        def damage(game, results):  # the "game" leaves a corrupted backup behind the snapshot: restore cannot fix it
            (Path(self.tmp, "runs", "lane", "ai-save-backup", "lodcheck.d2s")).write_bytes(b"bad")
            (Path(self.tmp, "saves", "lodcheck.d2s")).write_bytes(b"edited")
            results.append({"name": "m", "status": "passed", "message": "", "matches": []})
        f = Fake(self.tmp, session=damage)
        (code, _, line), out = f.run()
        self.assertEqual(code, 1)
        self.assertIn("RESTORE NOT VERIFIED", line)
        self.assertEqual(f.releases, [])
        self.assertTrue(Path(self.tmp, "runs", "lane", "ai-save-backup").exists())
        (code2, results2, _), out2 = f.run()
        self.assertEqual((code2, results2, f.stops), (2, [], 1))
        self.assertTrue(any("refused" in line for line in out2))

    def test_lock_held_before_is_not_released(self):
        f = Fake(self.tmp, lock_owner="lane")
        (code, _, _), _ = f.run()
        self.assertEqual((code, f.releases), (0, []))


if __name__ == "__main__":
    unittest.main()
