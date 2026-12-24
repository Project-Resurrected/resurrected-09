"""Game check for the spawner and nest AIs (#104): a bone wall, an Inviso spawner, a minion spawner, a mosquito nest and an Evil Hole think and spawn
on 1.09d's timers, not D2R's.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module ai_104_checks run ai104 --slot N

The check closes the game, unlocks Hell on `lodcheck`, turns on the `ai104trace` word of the 09-rules off-file, enters Hell, goes to
the Blood Moor with god mode and spawns each monster at the character (`cheat mspawn <MonStats.Id>,<count>`). The part logs one
line per init and per think (tests/game/ai_104.py). Each unit's trace is judged against 1.09d:
  - BoneWall (`bonewall`): lifetime 1200 frames (skill 78 Param2), thinks 10 frames apart, dies on the first think past it (D2R: dead at once);
  - InvisoSpawner (`invisospawner`): count 4, first spawn 125 frames after init, then a spawn on every think, 10 frames apart (D2R: one at once, then 124 apart);
  - MosquitoNest (`suckernest1`): first cast 200 frames after init, casts 200 apart, 20 frames between failed tries (D2R: at once, 25);
  - MinionSpawner (`minionspawner1`): first spawn 100 frames after init, then one each 100 to 200 frames, from 20 or nearer (D2R: at once, aip1 0 never);
  - EvilHole (`evilhole1`): opens at distance 10 or less and not beyond, spawns every 50 frames (D2R: opens at 5, every 100).
Every unit with enough thinks must pass; at least one unit of each required AI (all but the nests, which `cheat mspawn` cannot make:
monstats `enabled` is blank) must have enough, else the check fails; the log line lists the skipped ones.
"""
import os
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import ai_104 as ai  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

HELL = (0.5, 0.542)  # in the Select Difficulty dialog after Play
# trace name, MonStats.Id, count, seconds to watch, judge
CASES = (
    ("bonewall", "bonewall", 2, 70, ai.bone_wall),
    ("inviso", "invisospawner", 2, 25, ai.inviso),
    ("minion", "minionspawner1", 1, 70, ai.minion),
    ("evilhole", "evilhole1", 3, 45, ai.evil_hole),
    ("nest", "suckernest1", 2, 45, ai.nest),  # `enabled` is blank in monstats: mspawn makes none, and no level or map has one, so this case is skipped (#294)
)
REQUIRED = {"bonewall", "inviso", "minion", "evilhole"}  # a run that judged none of one of these fails; nests cannot be spawned


@check("ai104", tags=["ai104", "game"])
def ai104(ctx):
    """The spawner and nest AIs keep 1.09d's timers (frame gaps read from the part's trace)."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " ai104trace", encoding="utf-8")
    try:
        return _run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx):
    unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    log = plugin_log(ctx, PLUGIN)
    assert f"{PLUGIN}: ai104 on:" in log and "tracing" in log, "09-rules' ai104 part is not on, or did not read ai104trace: " + \
        "; ".join(l for l in log.splitlines() if "ai104" in l)[-400:]
    for cmd in ("debug_mode", "cheat god 1", "cheat nogethit 1", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    time.sleep(4)
    results = {}
    for name, mon_id, count, seconds, judge in CASES:
        mark = len(plugin_log(ctx, PLUGIN))
        assert ctx.game.console(f"cheat mspawn {mon_id},{count}"), f"console refused mspawn {mon_id}"
        time.sleep(seconds)
        ctx.shot(name)
        evs = ai.events(plugin_log(ctx, PLUGIN)[mark:])
        units = ai.by_unit(evs, name)
        results[name] = {u: judge(e) for u, e in units.items()}
        ctx.log(f"{name}: {len(units)} unit(s), verdicts {results[name]}")
    passed, skipped, why = ai.settle(results, REQUIRED)
    ctx.log(f"ai104: passed {passed}, skipped (no unit judged) {skipped}")
    assert why is None, why
