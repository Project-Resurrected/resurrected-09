"""Cleanup paths of ai_harness.run() with a fake toolkit, game and lock (no game, no slot)."""
import tempfile
import json
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import ai_harness as h

SPEC = h.parse_spec({"part": "p", "trace_word": "ptrace", "monsters": [{"spawn": "zombie1", "patterns": ["x"]}]})


PASSED = {"spec": "p", "part": "p", "name": "m", "status": "passed", "message": "", "matches": []}


class Fake:
    """Cfg, lock table, game and install in one: records what run() did."""

    def __init__(self, tmp, running=False, install_error=None, lock_owner=None, session=None):
        self.tmp = Path(tmp)
        (self.tmp / "saves").mkdir()
        (self.tmp / "saves" / "lodcheck.d2s").write_bytes(b"char")
        self.running, self.install_error, self.owner, self.stops, self.releases = running, install_error, lock_owner, 0, []
        self.session = session or (lambda game, results: results.append(PASSED))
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
    def fake_session(self, tk, cfg, slot, game, diff, specs, results, ctx):
        game.start()
        self.session(game, results)

    def run(self, lane="lane"):
        out = []
        with mock.patch.object(h, "_session", self.fake_session):
            return h.run([SPEC], self.cfg, 9, lane, "p", save_set=False, out=out.append, toolkit=self.tk), out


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
        f = Fake(self.tmp, session=lambda game, results: (seen.append(off.read_bytes()), results.append(PASSED)))
        f.run()
        self.assertTrue(seen[0].endswith(b" ptrace"))
        self.assertEqual(off.read_bytes(), b"old words\r\n")

    def test_failed_restore_keeps_lock_and_rerun_is_refused(self):
        def damage(game, results):  # the "game" leaves a corrupted backup behind the snapshot: restore cannot fix it
            (Path(self.tmp, "runs", "lane", "ai-save-backup", "lodcheck.d2s")).write_bytes(b"bad")
            (Path(self.tmp, "saves", "lodcheck.d2s")).write_bytes(b"edited")
            results.append(PASSED)
        f = Fake(self.tmp, session=damage)
        (code, _, line), out = f.run()
        self.assertEqual(code, 1)
        self.assertIn("RESTORE NOT VERIFIED", line)
        self.assertEqual(f.releases, [])
        self.assertTrue(Path(self.tmp, "runs", "lane", "ai-save-backup").exists())
        report = Path(self.tmp, "runs", "lane", "ai-harness-results.json")
        before = report.read_bytes()
        (code2, results2, _), out2 = f.run()
        self.assertEqual(report.read_bytes(), before)  # the refused rerun keeps it
        self.assertEqual((code2, results2, f.stops), (2, [], 1))
        self.assertTrue(any("refused" in line for line in out2))

    def test_lock_held_before_is_not_released(self):
        f = Fake(self.tmp, lock_owner="lane")
        (code, _, _), _ = f.run()
        self.assertEqual((code, f.releases), (0, []))

    def test_error_before_the_game_frees_the_lock(self):
        f = Fake(self.tmp)
        f.tk[1]["game_ctl"].Game = mock.Mock(side_effect=OSError("no game"))
        (code, results, _), _ = f.run()
        self.assertEqual((code, f.releases), (1, ["lane"]))
        self.assertIn("no game", results[0]["message"])

    def test_interrupt_before_the_game_frees_the_lock(self):
        f = Fake(self.tmp)
        f.tk[1]["game_ctl"].Game = mock.Mock(side_effect=KeyboardInterrupt)
        (code, _, _), _ = f.run()
        self.assertEqual((code, f.releases), (1, ["lane"]))  # nothing was changed yet

    def test_interrupt_in_the_session_keeps_lock_and_backup(self):
        def interrupt(game, results):
            (Path(self.tmp, "saves", "lodcheck.d2s")).write_bytes(b"edited")
            raise KeyboardInterrupt
        f = Fake(self.tmp, session=interrupt)
        (code, results, line), out = f.run()
        self.assertEqual((code, f.stops, f.releases), (1, 1, []))
        self.assertIn("interrupted", line)
        self.assertTrue(Path(self.tmp, "runs", "lane", "ai-save-backup", "lodcheck.d2s").exists())
        self.assertTrue(any("unlock 9 lane" in x for x in out))
        report = json.loads(Path(self.tmp, "runs", "lane", "ai-harness-results.json").read_text("utf-8"))
        self.assertEqual(report["exit"], 1)
        self.assertEqual(Path(self.tmp, "saves", "lodcheck.d2s").read_bytes(), b"char")
        self.assertFalse(self.off().exists())

    def test_off_file_not_restored_fails_and_keeps_the_lock(self):
        off = self.off()
        off.parent.mkdir(parents=True)
        off.write_bytes(b"old words")

        def block(game, results):
            off.unlink()
            off.mkdir()  # the write back cannot succeed
            results.append(PASSED)
        f = Fake(self.tmp, session=block)
        (code, _, line), out = f.run()
        self.assertEqual((code, f.releases), (1, []))
        self.assertIn("NOT RESTORED", line)
        self.assertTrue(any("b'old words'" in x for x in out))
        self.assertTrue(any(f"unlock 9 lane" in x for x in out))
        (code2, _, _), _ = f.run()
        self.assertEqual(code2, 2)

    def test_two_specs_turn_both_words_on_once(self):
        seen = []
        f = Fake(self.tmp, session=lambda game, results: (seen.append(self.off().read_bytes()), results.append(PASSED)))
        other = dict(SPEC, trace_word="qtrace")
        with mock.patch.object(h, "_session", f.fake_session):
            h.run([SPEC, other, SPEC], f.cfg, 9, "lane", "p", save_set=False, out=lambda s: None, toolkit=f.tk)
        self.assertEqual(seen, [b" ptrace qtrace"])

    def test_game_that_cannot_be_stopped_keeps_lock_and_backup(self):
        for i, error in enumerate((RuntimeError("stop failed"), KeyboardInterrupt())):
            tmp = Path(self.tmp, str(i))
            tmp.mkdir()
            f = Fake(tmp)
            f.tk[1]["game_ctl"].Game.stop = mock.Mock(side_effect=error)
            (code, _, _), out = f.run()
            self.assertEqual((code, f.releases), (1, []), error)
            self.assertTrue(Path(tmp, "runs", "lane", "ai-save-backup").exists())
            self.assertTrue(any("could not be stopped" in x for x in out))

    def test_part_done_install_keeps_the_lock(self):
        f = Fake(self.tmp, install_error="stopped part way. Slot 9 stays locked")
        (code, _, _), _ = f.run()
        self.assertEqual((code, f.releases), (1, []))

    def test_delete_that_stops_part_way_leaves_no_backup_to_trust(self):
        for i, error in enumerate((None, KeyboardInterrupt)):  # ignore_errors leaving a file; Ctrl-C
            tmp = Path(self.tmp, str(i))
            tmp.mkdir()
            f = Fake(tmp)
            (tmp / "saves" / "other.d2s").write_bytes(b"other")
            rmtree = h.shutil.rmtree

            def partial(path, **kw):
                if not Path(path, "lodcheck.d2s").is_file():
                    return rmtree(path, **kw)
                Path(path, "lodcheck.d2s").unlink()
                if error:
                    raise error
            with mock.patch.object(h.shutil, "rmtree", partial):
                (code, _, _), _ = f.run()
            self.assertEqual((code, f.releases), (1, []) if error else (0, ["lane"]))
            self.assertFalse((tmp / "runs" / "lane" / "ai-save-backup").exists())
            (code, _, _), _ = f.run()
            self.assertEqual(code, 0)  # not refused: nothing tells the user to copy a partial backup

    def test_every_spec_needs_a_pass(self):
        f = Fake(self.tmp)
        other = dict(SPEC, name="manual")
        with mock.patch.object(h, "_session", f.fake_session):
            code, results, _ = h.run([SPEC, other], f.cfg, 9, "lane", "p", save_set=False, out=lambda s: None, toolkit=f.tk)
        self.assertEqual((code, results[-1]["name"], results[-1]["status"]), (1, "(spec manual)", "failed"))

    def test_report_is_written(self):
        f = Fake(self.tmp)
        f.run()
        report = json.loads(Path(self.tmp, "runs", "lane", "ai-harness-results.json").read_text("utf-8"))
        self.assertEqual((report["exit"], report["results"]), (0, [PASSED]))


class BatchTest(unittest.TestCase):
    """_session over several specs with a fake game: the log, the crash and the restart."""

    def setUp(self):
        test = self
        self.starts, self.up, self.crash_on, self.log = 0, False, None, "09-rules: a on\n09-rules: b on\n"
        self.freeze_on, self.frozen, self.clicks = None, False, []

        class Game:
            def crash_files(g): return []
            def new_crash_files(g, before): return []
            def is_running(g): return test.up
            def start(g): test.starts += 1; test.up, test.frozen = True, False
            def stop(g): test.up = False
            def click(g, *a): test.clicks.append(a)

            def console(g, cmd):
                if test.freeze_on and test.freeze_on in cmd:
                    test.freeze_on, test.frozen = None, True
                if test.frozen:
                    return False  # alive, not answering
                if cmd.startswith("cheat mspawn "):
                    name = cmd.split()[2].split(",")[0]
                    if name == test.crash_on:
                        test.up = False
                        return False
                    test.log += f"hit {name}\n"
                return True

        self.game = Game()
        self.tk = dict(check_helpers=SimpleNamespace(plugin_log=lambda ctx, plugin: test.log), PLAY=(0, 0),
                       save_edit=SimpleNamespace(unlock_difficulties=lambda *a, **k: None))

    def spec(self, part, *names, **own):
        return h.parse_spec({"part": part, "trace_word": "t", "monsters": [
            {"spawn": n, "patterns": [f"hit {n}"], "wait": 0, **own.get(n, {})} for n in names]})

    def session(self, *specs):
        results = []
        with mock.patch.object(h.time, "sleep"):
            h._session(self.tk, SimpleNamespace(save_dir=lambda n: "."), 9, self.game, "hell", specs, results, None)
        return {r["name"]: r["status"] for r in results}

    def test_one_game_for_all_specs_and_a_monsters_own_part(self):
        got = self.session(self.spec("a", "one", "two", two={"part": "off"}), self.spec("b", "three"))
        self.assertEqual(got, {"one": "passed", "two": "failed", "three": "passed"})  # its part is not on
        self.assertEqual(self.starts, 1)

    def test_a_moving_monster_runs_both_ways(self):
        move = {"move": True, "patterns": ["never"], "wait": 0.05}
        self.session(self.spec("a", "one", one=move))
        self.assertEqual([round(a[0], 1) for a in self.clicks[2:4]], [0.8, 0.2])  # after Play and the difficulty

    def test_a_failure_does_not_stop_the_rest(self):
        got = self.session(self.spec("a", "one", "two", one={"patterns": ["never"]}))
        self.assertEqual(got, {"one": "failed", "two": "passed"})

    def test_crash_fails_and_restarts_for_the_next_spec(self):
        self.crash_on = "one"
        got = self.session(self.spec("a", "one", "two"), self.spec("b", "three"))
        self.assertEqual(got, {"one": "failed", "two": "skipped", "three": "passed"})
        self.assertEqual(self.starts, 2)

    def test_refused_command_restarts_for_the_next_spec(self):
        for cmd in ("debug_mode", "cheat god", "cheat goto", "mspawn one"):
            self.starts, self.up, self.freeze_on = 0, False, cmd
            got = self.session(self.spec("a", "one", "two"), self.spec("b", "three"))
            self.assertEqual(got, {"one": "failed", "two": "skipped", "three": "passed"}, cmd)
            self.assertEqual(self.starts, 2, cmd)

    def test_error_fails_and_the_next_spec_runs(self):
        start = self.game.start

        def fail_once():
            self.game.start = start
            raise RuntimeError("no window")
        self.game.start = fail_once
        got = self.session(self.spec("a", "one", "two"), self.spec("b", "three"))
        self.assertEqual(got, {"one": "failed", "two": "skipped", "three": "passed"})


if __name__ == "__main__":
    unittest.main()
