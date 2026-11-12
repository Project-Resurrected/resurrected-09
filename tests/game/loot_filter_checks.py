"""Game check for #128: D2R's built-in Loot Filter button is gone from the pause menu of a Reign of the Warlock
character. The pass/fail part is that the game reaches the pause menu; the screenshot
`<name>-pause` is what a person reads (Options, Save and Exit, Chronicle: no "Loot Filter" button).

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module loot_filter_checks run loot-filter --slot N

Needs a RotW character named `rotwchk` in the slot's save folder (see conveniences_checks in #58).
"""
import os
import time

import game_checks
from game_checks import check

from skeleton_checks import PLAY  # noqa: E402  (also puts the toolkit on sys.path)

CHAR = "rotwchk"
ROW_X = 0.89
ROW_Y = 95 / 1080  # first row of the character list; the character is touched first so it is the newest save


def _save(ctx) -> str:
    return os.path.join(ctx.cfg.save_dir(ctx.slot), CHAR + ".d2s")


@check("loot-filter-pause-menu", tags=["loot-filter", "game"])
def pause_menu(ctx):
    """RotW character: open the pause menu and shoot it. The Loot Filter button must not be there."""
    ctx.game.stop()
    now = time.time()
    for ext in (".d2s", ".d2rl", ".ctl", ".key", ".ma0", ".map"):
        p = _save(ctx)[:-4] + ext
        if os.path.isfile(p):
            os.utime(p, (now + 60, now + 60))
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(8)
    ctx.shot("select")
    ctx.game.click(ROW_X, ROW_Y)
    time.sleep(1)
    ctx.game.click(*PLAY)
    time.sleep(14)
    ctx.shot("in-game")
    ctx.game.key("esc")
    time.sleep(2)
    ctx.shot("pause")
    ctx.game.stop()  # the character is left as it was: nothing here needs a save
    return "pause menu shot; read it for the Loot Filter button"
