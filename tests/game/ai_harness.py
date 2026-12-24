"""Shared in-game check for monster AI parts (#286): proves "this monster's 1.09d branch fired" with one command.

  python tests/game/ai_harness.py --config <testing config> --slot <N> --lane <lane> tests/game/ai_specs/ai107small.json [more specs]

One slot lock (one attempt, no waiting: a taken slot exits 3, "slot busy"), on a slot the machine's slot registry gives this project. In that lock it installs the
current build (build first, README.md "Build"), snapshots the slot's save folder (SHA256 of every file), `modkit save-set`s the
character, adds the part's trace word to 09-rules-off.txt, starts the game, and for each monster warps, spawns it
(`cheat mspawn <id>,<count>`) and waits for its trace lines in the plugin log. A monster passes when every pattern matches
at least `min` lines of the log written since its spawn. Cleanup runs always: the game is stopped (only the game this run
started), the off file and the save folder are put back and every file verified by SHA256, then the lock is released. The lock and the save backup are kept, loudly, when
the save folder or the off file did not come back, the game could not be stopped, the run was interrupted or the install
stopped part way.

Several specs run as one batch: one lock, install, save backup and restore, all trace words on together, one game per
difficulty. A crash or a refused console command fails the monster it happened on, the rest of that spec is skipped and the
game is restarted for the next one. A spec with no passed monster is a failure. The table is also written to <runs.dir>/<lane>/ai-harness-results.json.

Spec (JSON): {"part": "ai107small", "trace_word": "ai107trace", "monsters": [{"name": "FrozenHorror", "spawn": "frozenhorror1",
"difficulty": "hell", "warp": "2", "count": 3, "wait": 30, "patterns": ["regex", {"regex": "regex", "min": 2}]}]}.
A monster may name its own "part" (the status line that must be on), default the spec's. It may carry "pre": ["cheat ...", ...], console commands run (4 s apart) after the warp and before the spawn.
`"move": true` keeps the character running back and forth during the wait, for a branch that needs the target to leave melee range.
`warp` is a `cheat goto` argument (`level` or `level,x,y`, default 2, the Blood Moor); a monster with `"skip": "why"` is
reported skipped; a monster whose part is not on is failed. Exit: 0 every monster passed or skipped, every spec has a pass
and the slot was put back; 1 otherwise (a failure, an interrupt, a lock kept); 2 bad usage; 3 slot busy.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path
from types import SimpleNamespace

PLUGIN = "09-rules"
CHAR = "lodcheck"  # the slot's test character (the skeleton checks make it)
STATS = ("level=99", "experience=3520485254", "statpts=490", "newskills=98")  # the test character rule (d2r-in-game-testing)
DEFAULT_WARP, DEFAULT_COUNT, DEFAULT_WAIT = "2", 3, 30
DIFFICULTIES = ("normal", "nightmare", "hell")
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


class SpecError(ValueError):
    pass


# ---------------------------------------------------------------- spec, matching (offline)


def parse_spec(obj, name=None) -> dict:
    """Validates a spec dict and returns it normalised: each monster gets its defaults and patterns as (regex, min)."""
    if not isinstance(obj, dict):
        raise SpecError("the spec must be an object")
    part = obj.get("part")
    if not isinstance(part, str) or not re.fullmatch(r"[a-z0-9]+", part):
        raise SpecError("spec.part must be the part word, lower case letters and digits")
    word = obj.get("trace_word")
    if not isinstance(word, str) or not re.fullmatch(r"[a-z0-9-]+", word):
        raise SpecError("spec.trace_word must be the test word that turns the part's tracing on")
    monsters = obj.get("monsters")
    if not isinstance(monsters, list) or not monsters:
        raise SpecError("spec.monsters must be a non-empty list")
    out = []
    for i, m in enumerate(monsters):
        where = f"monsters[{i}]"
        if not isinstance(m, dict):
            raise SpecError(f"{where} must be an object")
        if not isinstance(m.get("spawn"), str) or not re.fullmatch(r"[A-Za-z0-9_]+", m["spawn"]):
            raise SpecError(f"{where}.spawn must be a monstats Id or row number")
        diff = m.get("difficulty", "hell")
        if diff not in DIFFICULTIES:
            raise SpecError(f"{where}.difficulty must be one of {', '.join(DIFFICULTIES)}")
        warp = str(m.get("warp", DEFAULT_WARP))
        if not re.fullmatch(r"\d+(,\d+,\d+)?", warp):
            raise SpecError(f"{where}.warp must be 'level' or 'level,x,y'")
        pre = m.get("pre", [])
        if not isinstance(pre, list) or not all(isinstance(c, str) and re.fullmatch(r"cheat [A-Za-z0-9_ ,]+", c) for c in pre):
            raise SpecError(f"{where}.pre must be a list of 'cheat ...' console commands")
        if not isinstance(m.get("move", False), bool):
            raise SpecError(f"{where}.move must be true or false")
        skip = m.get("skip")
        mpart = m.get("part", part)
        if not isinstance(mpart, str) or not re.fullmatch(r"[a-z0-9]+", mpart):
            raise SpecError(f"{where}.part must be a part word, lower case letters and digits")
        pats = []
        for p in m.get("patterns", []):
            rx, mn = (p, 1) if isinstance(p, str) else (p.get("regex"), p.get("min", 1))
            if not isinstance(rx, str) or not isinstance(mn, int) or mn < 1:
                raise SpecError(f"{where}.patterns: each is a regex string or {{regex, min >= 1}}")
            try:
                pats.append((re.compile(rx), mn))
            except re.error as e:
                raise SpecError(f"{where}.patterns: bad regex {rx!r}: {e}") from None
        if not pats and not skip:
            raise SpecError(f"{where} needs patterns (or skip: why)")
        out.append({"spec": name or part, "part": mpart, "name": m.get("name", m["spawn"]), "spawn": m["spawn"], "difficulty": diff, "warp": warp,
                    "count": int(m.get("count", DEFAULT_COUNT)), "wait": float(m.get("wait", DEFAULT_WAIT)),
                    "patterns": pats, "skip": skip, "pre": pre, "move": m.get("move", False)})
    return {"name": name or part, "part": part, "trace_word": word, "plugin": obj.get("plugin", PLUGIN), "monsters": out}


def match_lines(log: str, patterns) -> list:
    """Per pattern: {"regex", "min", "count", "lines"} over the log's lines (lines holds up to 3 samples)."""
    lines = log.splitlines()
    res = []
    for rx, mn in patterns:
        hits = [ln for ln in lines if rx.search(ln)]
        res.append({"regex": rx.pattern, "min": mn, "count": len(hits), "lines": hits[:3]})
    return res


def _row(monster: dict, status: str, message: str, matches=()) -> dict:
    return {"spec": monster.get("spec", monster["part"]), "part": monster["part"], "name": monster["name"], "status": status, "message": message, "matches": list(matches)}


def judge(monster: dict, log: str) -> dict:
    """{"part", "name", "status": passed|failed|skipped, "message", "matches"} for one monster and the log text since its spawn."""
    if monster["skip"]:
        return _row(monster, "skipped", monster["skip"])
    matches = match_lines(log, monster["patterns"])
    short = [f"{m['regex']!r} {m['count']}/{m['min']}" for m in matches if m["count"] < m["min"]]
    return _row(monster, "failed" if short else "passed", ("too few lines: " + "; ".join(short)) if short else "", matches)


def exit_code(results: list, restore_ok: bool) -> int:
    failed = any(r["status"] == "failed" for r in results)
    return 0 if restore_ok and not failed and any(r["status"] == "passed" for r in results) else 1


def table(results: list) -> str:
    rows = ["| part | monster | result | evidence |", "|---|---|---|---|"]
    for r in results:
        ev = ("; ".join(f"{m['count']} x {m['regex']}" for m in r["matches"]) or r["message"]).replace("|", "\\|")
        rows.append(f"| {r['part']} | {r['name']} | {r['status'].upper()} | {ev or '-'} |")
    for r in results:
        for m in r["matches"]:
            rows += [f"  {r['name']}: {ln.strip()}" for ln in m["lines"]]
    rows.append(", ".join(f"{sum(r['status'] == s for r in results)} {s}" for s in ("passed", "failed", "skipped")))
    return "\n".join(rows)


# ---------------------------------------------------------------- save snapshot, restore, verify (offline)


def snapshot(folder) -> dict:
    """{relative path (forward slashes): sha256} of every file under folder."""
    folder = Path(folder)
    return {p.relative_to(folder).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(folder.rglob("*")) if p.is_file()}


def verify(folder, snap: dict) -> list:
    """Problems between the folder and the snapshot: missing, changed or extra files. [] means identical."""
    now = snapshot(folder)
    return ([f"missing {k}" for k in snap if k not in now] + [f"changed {k}" for k in snap if k in now and now[k] != snap[k]]
            + [f"extra {k}" for k in now if k not in snap])


def restore(folder, backup, snap: dict) -> list:
    """Puts the folder back from the backup copy (files only: extras are deleted, changed or missing ones copied).
    Returns verify()'s problems afterwards."""
    folder, backup = Path(folder), Path(backup)
    for p in sorted(folder.rglob("*"), reverse=True):
        if p.is_file() and p.relative_to(folder).as_posix() not in snap:
            p.unlink()
    for rel in snap:
        dst = folder / rel
        if not dst.is_file() or hashlib.sha256(dst.read_bytes()).hexdigest() != snap[rel]:
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(backup / rel, dst)
    return verify(folder, snap)


# ---------------------------------------------------------------- the game run


def _toolkit():
    """Puts the toolkit's testing/ and root on sys.path (the finder in toolkit_boot) and returns its root and modules."""
    sys.path.insert(0, str(ROOT))
    import toolkit_boot
    root = toolkit_boot.find(HERE)
    sys.path[:0] = [str(root / "testing"), str(root)]
    import check_helpers, game_ctl, game_slots, save_edit, slot_install, slot_registry, testing_config  # noqa: E401
    from menu_layout import PLAY
    return root, dict(check_helpers=check_helpers, game_ctl=game_ctl, game_slots=game_slots, save_edit=save_edit,
                      slot_install=slot_install, slot_registry=slot_registry, tc=testing_config, PLAY=PLAY)


# Select Difficulty buttons after Play (fractions of the client). Hell is measured (the other checks use it); the others
# are the same column, one button step above: not yet measured in game.
DIFF_BUTTON = {"hell": (0.5, 0.542), "nightmare": (0.5, 0.49), "normal": (0.5, 0.438)}


def _crashed(game, before) -> str:
    """"" while the game is fine, else the new crash reports (or that there are none)."""
    files = game.new_crash_files(before)
    return "" if game.is_running() and not files else ", ".join(files) or "no crash report"


def _session(tk, cfg, slot, game, diff, specs, results, ctx):
    """One difficulty: every spec's monsters of it, in one game that is restarted after a crash or an error."""
    ch = tk["check_helpers"]
    plugin = specs[0]["plugin"]
    up, crashes = False, []
    for spec in specs:
        group = [m for m in spec["monsters"] if m["difficulty"] == diff]
        if group and up and (died := _crashed(game, crashes)):  # died between two specs
            results.append(_row({"spec": spec["name"], "part": spec["part"], "name": "(crash)"}, "failed", f"the game crashed: {died}"))
            game.stop()
            up = False
        done = len(results)  # each monster adds exactly one row
        try:
            for m in group:
                if m["skip"]:
                    results.append(judge(m, ""))
                    continue
                if not up:
                    tk["save_edit"].unlock_difficulties(Path(cfg.save_dir(slot)) / f"{CHAR}.d2s", current=diff)
                    crashes = game.crash_files()
                    game.start()
                    time.sleep(15)
                    game.click(*tk["PLAY"])
                    time.sleep(4)
                    game.click(*DIFF_BUTTON[diff])
                    time.sleep(16)
                    for cmd in ("debug_mode", "cheat god 1", "cheat nogethit 1"):
                        _console(game, cmd)
                    up = True
                r = _monster(ch, game, ctx, plugin, m)
                if died := _crashed(game, crashes):
                    r = _row(m, "failed", f"the game crashed: {died}", r["matches"])
                results.append(r)
                if died:
                    break
            else:
                continue
            why = "not run: the game crashed earlier in this spec"
        except Exception as e:  # this spec is over; the next one gets a fresh game
            m = group[len(results) - done]
            died = _crashed(game, crashes) if up else ""
            results.append(_row(m, "failed", f"the game crashed: {died}" if died else f"{type(e).__name__}: {e}"))
            why = "not run: an error earlier in this spec"
        results += [_row(m, "skipped", why) for m in group[len(results) - done:]]
        game.stop()
        up = False


def _console(game, cmd):
    if not game.console(cmd):  # frozen, or not in a game: nothing after this can be trusted
        raise RuntimeError(f"console refused {cmd!r}")


def _monster(ch, game, ctx, plugin, m) -> dict:
    """Warps, spawns and waits for one monster's trace lines."""
    part = m["part"]
    log = ch.plugin_log(ctx, plugin)
    if not re.search(rf"{re.escape(plugin)}: {part} on\b", log):
        why = "; ".join(re.findall(rf"{re.escape(plugin)}: {part}\b[^\n]*", log)) or "no status line"
        return _row(m, "failed", f"part {part} is not on: {why}")
    _console(game, f"cheat goto {m['warp']}")  # the same level is not reset: earlier spawns can pile up (patterns name the monster)
    time.sleep(4)
    for cmd in m["pre"]:  # setup before the spawn, e.g. fodder to kill for corpses
        _console(game, cmd)
        time.sleep(4)
    mark = len(ch.plugin_log(ctx, plugin))
    _console(game, f"cheat mspawn {m['spawn']},{m['count']}")
    end, side = time.time() + m["wait"], 0.2
    while True:
        r = judge(m, ch.plugin_log(ctx, plugin)[mark:])
        if r["status"] == "passed" or time.time() > end or not game.is_running():
            return r
        if m["move"]:
            side = 1 - side
            game.click(side, 0.45)
            time.sleep(1.2)  # still running when the next click turns it round
        else:
            time.sleep(2)


def _sha(data):
    return None if data is None else hashlib.sha256(data).hexdigest()


def run(specs, cfg, slot, lane, project, save_set=True, out=print, toolkit=None) -> tuple:
    """Returns (exit code, results, restore line). `toolkit` is (root, modules) for tests; default the real toolkit."""
    root, tk = toolkit or _toolkit()
    gs = tk["game_slots"]
    slot = cfg.check_slot_number(slot)
    saves = Path(cfg.save_dir(slot))
    backup = Path(cfg.run_dir(lane)) / "ai-save-backup"
    report = Path(cfg.run_dir(lane)) / "ai-harness-results.json"
    if backup.exists():  # a failed restore of an earlier run of this lane: the snapshot copy is the only good one
        out(f"refused: {backup} exists, a restore did not verify earlier. Copy its files over {saves} (delete files "
            f"that are not in it), check the plugin's -off.txt holds no trace word, delete {backup}, then unlock slot "
            f"{slot}: game_slots.py unlock {slot} {lane}")
        return 2, [], ""
    info = gs.lock_info(cfg, slot)
    held_before = info is not None and info.owner == lane  # a lock this lane already held is not ours to free
    ok, msg = gs.acquire(cfg, slot, lane, pid=0, registry=tk["slot_registry"].load(), project=project)  # pid 0: Game.stop() keeps it
    if not ok:
        out(f"slot busy: {msg}")
        return 3, [], ""
    report.unlink(missing_ok=True)  # an earlier run's report must not pass for this one (a refused run keeps it)
    results, restore_line, restore_ok, started = [], "restore: not needed (nothing was changed)", True, False
    game, off, off_before, wrote_off, off_ok = None, None, None, False, True
    snap, installing = None, False
    hold = ""  # why the lock and backup stay even when the files verify
    try:  # from the lock on: whatever raises, the finally below frees it
        game = tk["game_ctl"].Game(cfg, slot, owner=lane, log=lambda s: None)
        ctx = SimpleNamespace(cfg=cfg, slot=slot, skip=lambda why: None)
        off = Path(cfg.mod_dir(slot)) / "d2rloader" / "plugins" / f"{specs[0]['plugin']}-off.txt"
        off_before = off.read_bytes() if off.is_file() else None  # None: the file did not exist
        if game.is_running():
            raise RuntimeError(f"a game already runs in slot {slot}; not ours to stop")
        installing = True
        out(tk["slot_install"].install(cfg, slot, str(ROOT), lane))
        installing = False
        taken = snapshot(saves)
        part = backup.with_name(backup.name + ".part")  # a killed copy must not look like a backup
        shutil.rmtree(part, ignore_errors=True)
        shutil.copytree(saves, part)
        snap = taken  # before the rename: an interrupt from here on keeps the lock
        part.rename(backup)
        if not (saves / f"{CHAR}.d2s").is_file():
            raise RuntimeError(f"no {CHAR}.d2s in {saves}: run the skeleton checks first (README.md Game checks)")
        if save_set:
            subprocess.run([sys.executable, "-m", "modkit", "save-set", "--extended", "--project", str(ROOT),
                            str(saves / f"{CHAR}.d2s"), *STATS], cwd=root, check=True)  # this mod's mod.json: extendedSaves
        wrote_off = True
        off.parent.mkdir(parents=True, exist_ok=True)
        words = " ".join(dict.fromkeys(spec["trace_word"] for spec in specs))
        off.write_bytes((off_before or b"") + b" " + words.encode())
        for diff in DIFFICULTIES:
            if any(m["difficulty"] == diff for spec in specs for m in spec["monsters"]):
                started = True  # from here a game of this run may be up
                _session(tk, cfg, slot, game, diff, specs, results, ctx)
                game.stop()
                started = False
    except BaseException as e:  # Ctrl-C too: report what ran; cleanup below
        results.append(_row({"part": "-", "name": "(run)"}, "failed", f"{type(e).__name__}: {e}"))
        interrupted = not isinstance(e, Exception)
        if installing and (interrupted or "stays locked" in str(e)):  # the toolkit's words for a part-done install
            hold = "the install stopped part way"
        elif interrupted and snap is not None:
            hold = "the run was interrupted"
    finally:
        # Each step catches BaseException: a second Ctrl-C while the game stops is logged and the steps after it still run
        # (the restore then reports any file the game still held); a third interrupt can still cut the cleanup short.
        try:
            if started:  # only a game this run started
                game.stop()
        except BaseException as e:
            hold = "the game could not be stopped"
            out(f"could not stop the game: {type(e).__name__}: {e}")
        if wrote_off:
            try:
                if off_before is None:
                    off.unlink(missing_ok=True)
                else:
                    off.write_bytes(off_before)
                if _sha(off.read_bytes() if off.is_file() else None) != _sha(off_before):
                    raise OSError("content differs after the restore")
            except BaseException as e:
                off_ok = False
                out(f"could not put {off.name} back exactly: {type(e).__name__}: {e}. Recover: "
                    + (f"delete {off}" if off_before is None else f"write exactly {off_before!r} to {off}"))
        if snap is not None:
            try:
                problems = restore(saves, backup, snap)
            except BaseException as e:  # a file the game still holds
                problems = [f"{type(e).__name__}: {e}"]
            restore_ok = not problems
            restore_line = (f"restore verified: {len(snap)} files in {saves.name}, every SHA256 matches the snapshot" if restore_ok
                            else f"RESTORE NOT VERIFIED ({'; '.join(problems[:5])}); backup kept in {backup}")
            if restore_ok and off_ok and not hold and backup.exists():  # a kept backup also makes a rerun refuse
                try:  # renamed first: a delete that stops part way must not leave a partial backup a rerun would trust
                    part = backup.with_name(backup.name + ".part")
                    shutil.rmtree(part, ignore_errors=True)
                    backup.rename(part)
                    shutil.rmtree(part, ignore_errors=True)
                except BaseException as e:
                    hold = f"the backup was not removed ({type(e).__name__})"
        if not off_ok:
            restore_line += f"; {off.name} NOT RESTORED"
        safe = restore_ok and off_ok and not hold
        if hold:
            restore_line += f"; {hold}: lock and backup kept"
        if not safe:
            todo = []
            if hold:
                todo.append(f"({hold}) close the game if it still runs" + ("" if snap is not None else ", run slot_install.py again"))
            if backup.exists():
                todo.append(f"copy the files of {backup} over {saves} (delete files that are not in it), then delete {backup}")
            if not off_ok:
                todo.append(f"fix {off.name} (above)")
            out(f"slot {slot} stays locked by {lane}: {'; '.join(todo)}; then game_slots.py unlock {slot} {lane}")
        elif not held_before:
            gs.release(cfg, slot, lane, manual=True)
    for spec in specs:
        if not any(r.get("spec") == spec["name"] and r["status"] == "passed" for r in results):
            results.append(_row({"spec": spec["name"], "part": spec["part"], "name": f"(spec {spec['name']})"},
                                "failed", "nothing passed: this spec did not count as run"))
    code = exit_code(results, safe)
    try:
        report.parent.mkdir(parents=True, exist_ok=True)
        report.write_text(json.dumps({"exit": code, "restore": restore_line, "results": results}, indent=2), "utf-8")
    except OSError as e:
        out(f"could not write {report}: {e}")
        code = 1
    return code, results, restore_line


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("spec", nargs="+", help="spec JSON files, run as one batch")
    ap.add_argument("--slot", type=int, required=True, help="a slot this project owns in the slot registry")
    ap.add_argument("--config", default=os.environ.get("MODKIT_TESTING_CONFIG"))
    ap.add_argument("--lane", default=os.environ.get("MODKIT_RUN"), help="lock owner and run name (default MODKIT_RUN)")
    ap.add_argument("--project", help="slot table owner name (default MODKIT_PROJECT, else .d2r-project.toml)")
    ap.add_argument("--no-save-set", action="store_true", help="leave the character's stats alone")
    a = ap.parse_args(argv)
    if not a.lane:
        print("error: --lane (or MODKIT_RUN) is required", file=sys.stderr)
        return 2
    try:
        specs = [parse_spec(json.loads(Path(f).read_text(encoding="utf-8")), Path(f).stem) for f in a.spec]  # all, before any write
        if len({spec["plugin"] for spec in specs}) > 1:
            raise SpecError("the specs of one run must be for one plugin")
        _, tk = _toolkit()
        cfg = tk["tc"].load(a.config)
        code, results, restore_line = run(specs, cfg, a.slot, a.lane, a.project or tk["slot_registry"].env_project(start=ROOT), not a.no_save_set)
    except (SpecError, OSError, json.JSONDecodeError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 2
    if results:
        print(f"\n{', '.join(dict.fromkeys(s['part'] for s in specs))} on slot {a.slot}\n{table(results)}\n{restore_line}")
    return code


if __name__ == "__main__":
    sys.exit(main())
