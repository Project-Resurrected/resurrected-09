"""Game check for the Cursed unique mod (#179): its hit handler curses 50% of the time with Amplify Damage at level clvl/4, as 1.09d.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module cursed_amplify_checks run cursed-amplify --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module cursed_amplify_checks run cursed-amplify-baseline --slot N

The test words of the cursed part and of umodtimer's trace (09-rules-off.txt) do the work (see cursed_amplify.cpp):
  umodtrace    adds `umod-force 7`: the next unique the creator makes also gets the Cursed mod (id 7);
  cursedtrace  logs every call of Cursed's hit handler with the roll it took, the monster's level and the Amplify Damage level
               handed to the apply function, and adds `curse-sample <n>`: that next unique has the handler rolled n times at once, on
               the game thread, right after its mods are set. The unique is also left alive for a while, and its real hits are logged
               the same way and checked with the rest.
The check enters Hell, spawns a Cursed unique (cheat monster player unique:5, the route of the umod-timer check) and checks every
logged roll against the model in cursed_amplify.py:
  cursed-amplify           (cursed part on) a roll of 50 or more curses and a roll below 50 does not, 400 samples, about 50% cursed, and
                           every curse hands over Amplify Damage level clvl >> 2 (1 at the least);
  cursed-amplify-baseline  (`cursedbaseline` added: the patch is not written) D2R as shipped: curses for rolls below one table value v,
                           at level clvl / 5 + 1. The check reports v and the rate: 400 samples tell a 50% chance from any other
                           chance by more than 3 standard deviations (cursed_amplify.rate_band) when v is more than 7 from 50.
"""
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import cursed_amplify  # noqa: E402
from crushing_blow_checks import HELL  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

MAX_LIFE, LIFE = 100000, 50000
UNIQUE_ROW = 5  # monstats row of zombie1
SAMPLES = 400
MAX_SPAWNS = 3
REAL_HIT_SECONDS = 45  # the unique stays next to the character this long; its real hits are logged and checked too


def _spawn_cursed(ctx) -> int:
    """Arms umod-force 7 and curse-sample, spawns a unique until the samples ran. Returns the log mark before the spawn."""
    toggle = False  # `cheat champions` toggles and cannot be read back; flipped when the force did not take
    for _ in range(MAX_SPAWNS):
        mark = len(plugin_log(ctx, PLUGIN))
        ctx.game.console("umod-force 7")
        ctx.game.console(f"curse-sample {SAMPLES}")
        ctx.game.console(f"cheat stat hitpoints,{LIFE}")
        if toggle:
            ctx.game.console("cheat champions")
        ctx.game.console(f"cheat monster player unique:{UNIQUE_ROW}")
        for _ in range(10):
            time.sleep(1)
            if cursed_amplify.sampled(plugin_log(ctx, PLUGIN)[mark:]):
                return mark
        toggle = True
    raise AssertionError(f"no unique took the forced Cursed mod and the samples in {MAX_SPAWNS} spawns:\n" + "\n".join(
        re.findall(r"(?:cursedtrace|umodtrace): [^\n]*", plugin_log(ctx, PLUGIN))[-20:]))


@check("cursed-amplify", tags=["cursed-amplify", "game"])
def cursed_amplify_patched(ctx):
    """Patched: Cursed curses at 50% with Amplify Damage at level clvl/4, as 1.09d."""
    return _with_words(ctx, "umodtrace cursedtrace", patched=True)


@check("cursed-amplify-baseline", tags=["cursed-amplify", "game"])
def cursed_amplify_baseline(ctx):
    """Control: without the patch, D2R's table chance and clvl/5+1."""
    return _with_words(ctx, "umodtrace cursedtrace cursedbaseline", patched=False)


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
        assert re.search(rf"{PLUGIN}: cursed on: ", log), "the cursed part is not on: " + "; ".join(re.findall(rf"{PLUGIN}: cursed [^\n]*", log))
    else:
        assert f"{PLUGIN}: cursed off: cursedbaseline" in log, "the cursed part did not take cursedbaseline: " + "; ".join(
            re.findall(rf"{PLUGIN}: cursed [^\n]*", log))
    hooks = "; ".join(re.findall(r"(?:umodtrace|cursedtrace): [^\n]*(?:wrapped|registered)[^\n]*", log))
    assert "cursedtrace: slot 3 of mod 7 wrapped, apply slot wrapped, stat getter found, curse-sample registered" in log, "cursedtrace hooks failed: " + hooks
    assert "umodtrace: " in log and "creator hook in" in log and "umod-force registered" in log, "umodtrace hooks failed: " + hooks
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    ctx.game.console("cheat nominions 1")
    try:
        mark = _spawn_cursed(ctx)
        ctx.shot("spawned-cursed")
        sampled_at = len(plugin_log(ctx, PLUGIN))
        time.sleep(REAL_HIT_SECONDS)
        ctx.shot("after-real-hits")
    finally:
        ctx.game.console("umod-force 0")
        ctx.game.console("cheat resetnominions")
    tail = plugin_log(ctx, PLUGIN)[mark:]
    events = cursed_amplify.casts(tail)
    skipped = cursed_amplify.skips(tail)
    sample_events = cursed_amplify.casts(plugin_log(ctx, PLUGIN)[mark:sampled_at])
    real = len(events) - len(sample_events)
    assert len(sample_events) >= SAMPLES * 3 // 4, (
        f"{len(sample_events)} of {SAMPLES} samples took a roll ({skipped} skipped: monster flags 0x410 skip the handler):\n"
        + "\n".join(re.findall(r"cursedtrace: [^\n]*", tail)[-12:]))
    if patched:
        out = cursed_amplify.verify_patched(events)
        return (f"patched: {out['cursed']} of {out['rolls']} rolls cursed ({100 * out['cursed'] / out['rolls']:.1f}%), every curse at level "
                f"clvl>>2 (monster level {out['clvls']}, Amplify Damage level {out['levels']}); {real} of the rolls were real hits, "
                f"{skipped} skipped; every roll follows 'roll >= 50 curses'")
    out = cursed_amplify.verify_baseline(events)
    rate = out["cursed"] / out["rolls"]
    lo, hi = cursed_amplify.rate_band(out["rolls"])
    clear = "clearly not 50%" if not lo <= rate <= hi else "within the 50% band (same chance as 1.09d)"
    return (f"baseline: {out['cursed']} of {out['rolls']} rolls cursed ({100 * rate:.1f}%, {clear}), threshold v in {out['v_low']}..{out['v_high']}, "
            f"every curse at level clvl/5+1 (monster level {out['clvls']}, Amplify Damage level {out['levels']}); {real} real hits, {skipped} skipped")
