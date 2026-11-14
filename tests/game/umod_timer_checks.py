"""Game check for unique mod timers (#40): a timer started by one unique mod also runs the other mods' slot 2 handlers, as in
1.09d (docs/research/umod-trigger-40.md, "Test (one game)").

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module umod_timer_checks run umod-timer --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module umod_timer_checks run umod-timer-baseline --slot N

The console cannot pick a unique's mods, so the umodtimer part's test words do it: `umodtrace` (09-rules-off.txt) wraps the slot 2
entries of the table and hooks the dispatcher, logging every timer (its mod id and the unit's mod bytes) and every slot 2 call
after it, and adds the console command `umod-force 9,17`, which gives the next unique that gets a mod those mods too. The
check turns that on, enters Hell, and fights two uniques, hit by hit:
  A. Fire (9) + Lightning (17): hit recoveries start Lightning's timer, the kill starts Fire's.
  B. Fire (9) + Cold (18): the kill starts both death timers.
Every logged timer is checked exactly against umod_timer.expected_slot2: patched, a timer runs the slot 2 of every traced mod below
40 the unit has (Lightning's timer also runs Fire's explosion, and each death timer runs both); `umod-timer-baseline` adds
`umodbaseline` (the cave is not installed) and checks D2R as shipped: a timer runs its own mod's slot 2 only. Both
kills must start the death timers (Fire, and Cold on the second unit); the Lightning hit-recovery timer is checked when it occurs.
"""
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import umod_timer  # noqa: E402
from crushing_blow_checks import HELL, _attack_round  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

MAX_LIFE, LIFE = 100000, 50000
UNIQUE_ROW = 5  # monstats row of zombie1
MAX_SPAWNS = 3
KILL_ROUNDS = 6  # attack rounds before the kill assert; the damage is raised first, the assert stays
MAX_SECONDS = 540


def _wait_forced(ctx, mark: int) -> bool:
    for _ in range(10):
        time.sleep(1)
        if umod_timer.forced(plugin_log(ctx, PLUGIN)[mark:]):
            return True
    return False


def _spawn(ctx, force: str) -> int:
    """Arms umod-force and spawns a unique until the force took effect. Returns the log mark before the spawn."""
    toggle = False  # `cheat champions` toggles and cannot be read back; flipped when the force did not take
    for _ in range(MAX_SPAWNS):
        mark = len(plugin_log(ctx, PLUGIN))
        ctx.game.console(f"umod-force {force}")
        ctx.game.console(f"cheat stat hitpoints,{LIFE}")
        if toggle:
            ctx.game.console("cheat champions")
        ctx.game.console(f"cheat monster player unique:{UNIQUE_ROW}")
        if _wait_forced(ctx, mark):
            return mark
        toggle = True
    raise AssertionError(f"umod-force {force}: no unique took the forced mods in {MAX_SPAWNS} spawns")


@check("umod-timer", tags=["umod-timer", "game"])
def umod_timer_chain(ctx):
    """Patched: a unique mod's timer runs the slot 2 of the monster's other mods, as in 1.09d."""
    return _with_words(ctx, "umodtrace", patched=True)


@check("umod-timer-baseline", tags=["umod-timer", "game"])
def umod_timer_baseline(ctx):
    """Control: without the cave, D2R runs only the starting mod's slot 2."""
    return _with_words(ctx, "umodtrace umodbaseline", patched=False)


def _with_words(ctx, words: str, patched: bool):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " " + words, encoding="utf-8")
    try:
        return _run(ctx, patched)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx, patched: bool):
    begin = time.time()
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
    if patched:
        assert re.search(rf"{PLUGIN}: umodtimer on: ", log), "the umodtimer part is not on: " + "; ".join(re.findall(rf"{PLUGIN}: umodtimer [^\n]*", log))
    else:
        assert f"{PLUGIN}: umodtimer off: umodbaseline" in log, "the umodtimer part did not take umodbaseline"
    assert "umodtrace: " in log and "FAILED" not in "".join(re.findall(r"umodtrace: [^\n]*wrapped[^\n]*", log)), (
        "umodtrace hooks failed: " + "; ".join(re.findall(r"umodtrace: [^\n]*", log)))
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    ctx.game.console("cheat nominions 1")
    results = {}
    try:
        # A: Fire + Lightning. Hit recoveries first (Lightning's timer), then the kill (Fire's).
        markA = _spawn(ctx, "9,17")
        ctx.shot("spawned-fire-lightning")
        for _ in range(3):
            _attack_round(ctx)
        results["recovery"] = umod_timer.timers(plugin_log(ctx, PLUGIN)[markA:])
        for cmd in ("cheat stat mindamage,200000", "cheat stat maxdamage,200000"):
            ctx.game.console(cmd)
        for _ in range(KILL_ROUNDS):
            if any(e["id"] == 9 for e in umod_timer.timers(plugin_log(ctx, PLUGIN)[markA:])) or time.time() - begin > MAX_SECONDS:
                break
            _attack_round(ctx)
        time.sleep(6)
        ctx.shot("killed-fire-lightning")
        results["A"] = umod_timer.timers(plugin_log(ctx, PLUGIN)[markA:])
        # B: Fire + Cold, the kill starts both death timers.
        markB = _spawn(ctx, "9,18")
        ctx.shot("spawned-fire-cold")
        for _ in range(KILL_ROUNDS):
            if any(e["id"] == 9 for e in umod_timer.timers(plugin_log(ctx, PLUGIN)[markB:])) or time.time() - begin > MAX_SECONDS:
                break
            _attack_round(ctx)
        time.sleep(6)
        ctx.shot("killed-fire-cold")
        results["B"] = umod_timer.timers(plugin_log(ctx, PLUGIN)[markB:])
    finally:
        ctx.game.console("umod-force 0")
        ctx.game.console("cheat resetnominions")
    tail = plugin_log(ctx, PLUGIN)
    a, b = results.get("A", []), results.get("B", [])
    # the lines belong to the forced units: their mod bytes name 9 and 17 / 18
    a = [e for e in a if 9 in e["mods"] and 17 in e["mods"]]
    b = [e for e in b if 9 in e["mods"] and 18 in e["mods"]]
    assert a, "no timer logged on the Fire + Lightning unique:\n" + "\n".join(re.findall(r"umodtrace: [^\n]*", tail)[-30:])
    count_a = umod_timer.verify(a, patched)
    light = [e for e in a if e["id"] == 17]
    fire_a = [e for e in a if e["id"] == 9]
    # a hit recovery (Lightning timer) is not guaranteed: the unit may die before it recovers from a hit
    assert fire_a, "no Fire timer (the death) on the Fire + Lightning unique"
    assert b, "no timer logged on the Fire + Cold unique:\n" + "\n".join(re.findall(r"umodtrace: [^\n]*", tail)[-30:])
    count_b = umod_timer.verify(b, patched)
    death_b = [e for e in b if e["id"] in (9, 18)]
    assert {e["id"] for e in death_b} == {9, 18}, f"the Fire + Cold kill started timers {[e['id'] for e in death_b]}, wanted 9 and 18"
    summary = (f"{'patched' if patched else 'baseline'}: Fire + Lightning unique: {len(light)} Lightning timer(s){' ran slot 2 of ' + str(light[0]['slot2']) if light else ''}, "
               f"{len(fire_a)} Fire timer(s) ran {fire_a[0]['slot2']}; Fire + Cold unique: timers {[(e['id'], e['slot2']) for e in death_b]}; "
               f"{count_a['timers'] + count_b['timers']} timers checked exactly against the model")
    return summary
