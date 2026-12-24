"""Game check for the Mana Burn unique mod (#354): a hit drains 4 times the attack's physical damage in mana, as 1.09d.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module mana_burn_checks run mana-burn --slot N

The test words umodtrace (its command `umod-force 25` gives the next unique the mod) and manaburntrace (mana_burn.cpp) go into
09-rules-off.txt. The check enters Hell, spawns such a unique beside the character and lets it hit; mana_burn.py checks every
logged attack against 1.09d's rule (66% in Hell) and every hit's drain against the mana the character lost.
"""
import re
import time
from pathlib import Path

from game_checks import check

import mana_burn
from crushing_blow_checks import HELL
from skeleton_checks import PLUGIN, unlock_hell
from menu_layout import PLAY
from check_helpers import plugin_log

UNIQUE_ROW = 5  # monstats row of zombie1
MAX_SPAWNS = 3
HIT_SECONDS = 45
HELL_PERCENT = 66
# god is remembered between sessions and makes mana free, so no drain would show
SETUP = ("debug_mode", "cheat god 0", "cheat invincible 0", "cheat goto 2", "cheat stat maxhp,100000", "cheat stat hitpoints,50000",
         "cheat stat maxmana,8000", "cheat stat mana,8000")


@check("mana-burn", tags=["mana-burn", "game"])
def mana_burn_drain(ctx):
    """A Mana Burn unique's attacks carry 1.09d's drain and the character loses it."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " umodtrace manaburntrace", encoding="utf-8")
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
    log = plugin_log(ctx, PLUGIN)
    assert re.search(rf"{PLUGIN}: manaburn on: [^\n]*tracing", log), "the manaburn part is not on: " + "; ".join(
        re.findall(rf"{PLUGIN}: manaburn [^\n]*", log))
    assert "hits are not traced" not in log, "the hit trace did not install"
    for cmd in SETUP:
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    mark = len(plugin_log(ctx, PLUGIN))
    ctx.game.console("cheat nominions 1")
    try:
        for _ in range(MAX_SPAWNS):
            ctx.game.console("umod-force 25")
            ctx.game.console(f"cheat monster player unique:{UNIQUE_ROW}")
            time.sleep(HIT_SECONDS)
            if mana_burn.HIT.search(plugin_log(ctx, PLUGIN)[mark:]):
                break
            ctx.game.console("cheat champions")  # a toggle that cannot be read back: flipped when no unique took the mod
        ctx.shot("after-hits")
    finally:
        ctx.game.console("umod-force 0")
        ctx.game.console("cheat resetnominions")
    out = mana_burn.verify(plugin_log(ctx, PLUGIN)[mark:], HELL_PERCENT)
    lost = ", ".join(f"{m / 256:.0f} mana / {h / 256:.0f} life" for m, h, _ in out["hits"][:8])
    return f"{out['attacks']} attacks carry 4 x damage x 66%; {len(out['hits'])} hits on the character, {out['full']} with mana to spare: {lost}"
