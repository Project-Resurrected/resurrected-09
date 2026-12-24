"""Game check for the trap and tower AIs (#105): Trap-RightArrow, Trap-LeftArrow, Trap-Poison, Trap-Nova, ArcaneTower and
DesertTurret think as 1.09d's (plugin/09-rules/ai_105.cpp, patches/105-trap-modes.json, merge/ai-slot-map.tsv).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module ai_105_checks run ai-105 --slot N

The check closes the game, turns on `ai105trace` and `aictrace` in the 09-rules off-file, enters Hell on `lodcheck`, goes to
the Blood Moor and spawns each monster around the player with `cheat mspawn <Id>,<count>`. The logged lines it needs:
  poison cloud  one cast, mode 4 (A1) skill 192; nova  one cast, mode 8 (S1) skill 48
  arrows        a cast in mode 8 (S1) of skill 200 (the special pick), on class trap-horzmissile or trap-vertmissile
  ArcaneTower   the 1.09d cycle: cast, rest 150, attack, rest 150
  FireTower     first cast then idle P5, then the delay P5 after each think (turret1-3 keep D2R's think, not checked)
"""
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from check_helpers import plugin_log
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import skeleton_checks  # noqa: E402,F401  (puts the toolkit on sys.path)
from crushing_blow_checks import HELL  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from pets_checks import _monstats_rows  # noqa: E402
from skeleton_checks import CHAR, PLUGIN, unlock_hell  # noqa: E402

WORDS = " ai105trace aictrace"
SETTLE = 14.0
WALK_STEPS = 8
# the arrows' pick is a per-level roll (0 below level id 40, else rand % 3; 1 is the special cast): Act 2 levels, until one rolls 1
ARROW_LEVELS = (41, 42, 43, 44, 45, 46, 47, 48)
# screen points the character runs to along one world axis: up-right is +y/-y (the Right arrow compares x), up-left is x
WALK = {"trap-horzmissile": ((0.9, 0.15), (0.1, 0.85)), "trap-vertmissile": ((0.1, 0.15), (0.9, 0.85))}


def _lines(ctx, mark: int, pattern: str) -> list[str]:
    return [m for m in plugin_log(ctx, PLUGIN)[mark:].splitlines() if re.search(pattern, m)]


def _spawn(ctx, monster: str, count: int, wait: float = SETTLE) -> int:
    mark = len(plugin_log(ctx, PLUGIN))
    assert ctx.game.console(f"cheat mspawn {monster},{count}"), f"console refused mspawn {monster}"
    time.sleep(wait)
    return mark


@check("ai-105", tags=["ai-105", "game"])
def ai_105(ctx):
    """Poison cloud, nova, ArcaneTower and DesertTurret show 1.09d's branches in the plugin log."""
    return _with_words(ctx, arrows=False)


@check("ai-105-arrows", tags=["ai-105", "game"])
def ai_105_arrows(ctx):
    """The arrow traps cast the special shot (mode 8, skill 200) with a 200 frame lockout (in an Act 2 level that rolled 1)."""
    return _with_words(ctx, arrows=True)


def _with_words(ctx, arrows):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + WORDS, encoding="utf-8")
    try:
        return _run(ctx, arrows)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx, arrows):
    rows = _monstats_rows(ctx)
    unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    log = plugin_log(ctx, PLUGIN)
    assert "ai105 on: arrows ok/ok, poison/nova ok, ArcaneTower ok, DesertTurret ok" in log, \
        "09-rules' ai105 part is not fully on: " + "; ".join(l for l in log.splitlines() if "ai105" in l)[-400:]
    for cmd in ("debug_mode", "cheat god 1", "cheat nogethit 1", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    time.sleep(4)
    seen = []

    def cls(name):
        assert name in rows, f"no monstats row {name!r}"
        return rows[name]

    if arrows:
        return _arrows(ctx, cls, seen)
    mark = _spawn(ctx, "trap-poisoncloud", 3)
    got = _lines(ctx, mark, rf"aicast: cast class {cls('trap-poisoncloud')} mode 4 skill 192 ")
    seen.append(f"poison cloud: {len(got)} casts mode 4 skill 192")
    assert got, "trap-poisoncloud never cast mode 4 skill 192"

    mark = _spawn(ctx, "trap-nova", 3)
    got = _lines(ctx, mark, rf"aicast: cast class {cls('trap-nova')} mode 8 skill 48 ")
    seen.append(f"nova: {len(got)} casts mode 8 skill 48")
    assert got, "trap-nova never cast mode 8 skill 48"

    mark = _spawn(ctx, "lightningspire", 1)
    tower = [re.sub(r"^.*ai105: ArcaneTower class \d+: ", "", l) for l in _lines(ctx, mark, r"ai105: ArcaneTower")]
    words = [t.split(" (")[0] for t in tower]
    seen.append("tower: " + ", ".join(words[:8]))
    assert words[:4] == ["cast", "rest 150", "attack", "rest 150"], f"tower cycle: {words[:8]}"
    assert _lines(ctx, mark, r"aicast: cast class %d mode \d+ skill 204 " % cls("lightningspire")), "no skill 204 cast"

    mark = _spawn(ctx, "firetower", 1)
    turret = [re.sub(r"^.*ai105: DesertTurret class \d+: ", "", l) for l in _lines(ctx, mark, r"ai105: DesertTurret")]
    words = [t.split(" (")[0] for t in turret]
    seen.append("firetower: " + ", ".join(words[:5]))
    assert words and words[0] == "first cast, idle P5" and "think, delay P5" in words[1:], f"turret: {words[:6]}"
    assert _lines(ctx, mark, r"aicast: cast class %d mode \d+ skill 203 " % cls("firetower")), "no skill 203 cast"

    ctx.shot("done")
    return "; ".join(seen)


def _arrows(ctx, cls, seen):
    # mspawn puts a trap 5 away from the player and the arrows fire for 5 < dist < 15 in line with the player (|dx| for the
    # Right arrow, |dy| for the Left, <= 2), so the player runs along that axis away from the batch while the traps think
    for level in ARROW_LEVELS:
        assert ctx.game.console(f"cheat goto {level}"), f"console refused goto {level}"
        time.sleep(6)
        for name in ("trap-horzmissile", "trap-vertmissile"):
            mark = _spawn(ctx, name, 20, wait=1.0)
            casts = []
            for step in range(WALK_STEPS):
                ctx.game.click(*WALK[name][(step // 4) % 2])
                time.sleep(2.0)
                casts = _lines(ctx, mark, rf"aicast: cast class {cls(name)} mode 8 skill 200 ")
                if casts:
                    break
            if casts:
                after = [int(g) for g in re.findall(rf"Trap-Arrow class {cls(name)}: after: dist, gate \(-?\d+, (-?\d+)\)",
                                                    plugin_log(ctx, PLUGIN)[mark:])]
                assert max(after, default=0) >= 150, f"{name}: no gate left of 150 frames or more after the cast: {after[-5:]}"
                seen.append(f"{name} in level {level}: {len(casts)} casts mode 8 skill 200, gate left {max(after)} frames after")
                ctx.shot("arrows")
                return "; ".join(seen)
        seen.append(f"level {level}: no special cast")
    raise AssertionError("no arrow trap cast mode 8 skill 200 in levels %s: %s" % (ARROW_LEVELS, "; ".join(seen)))
