"""Game check for #128: D2R's built-in Loot Filter button is gone from the pause menu of a Reign of the Warlock
character. It asserts that the pause menu opened (the screen differs from the in-game one) and that the slot below
Chronicle, where the Loot Filter button used to push Chronicle down to, is empty. The screenshot `<name>-pause` shows it.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module loot_filter_checks run loot-filter --slot N

Needs a RotW character named `rotwchk` in the slot's save folder (see conveniences_checks in #58).
"""
import os
import time

import game_checks
from game_checks import check
from game_ctl import signature_distance

from skeleton_checks import PLAY  # noqa: E402  (also puts the toolkit on sys.path)

CHAR = "rotwchk"
ROW_X = 0.89
ROW_Y = 95 / 1080  # first row of the character list; the character is touched first so it is the newest save

# Pause menu on a 1920x1080 client (D2R 3.3): Chronicle's button and the slot below it, where Chronicle sat before the
# Loot Filter row was removed (PauseTableExtra: rowHeight 140 layout units, about 70 px).
CHRONICLE_BOX = (800, 607, 1120, 657)
BELOW_BOX = (800, 680, 1120, 730)
PAUSE_MIN_DISTANCE = 4.0  # signature distance in-game vs paused: the dimmed menu is far from the plain scene
BUTTON_MIN_SD = 15.0  # grey standard deviation of a PauseButton: bevel, stone and text
EMPTY_MAX_RATIO = 0.4  # an empty slot shows the dimmed scene only: its deviation is a fraction of a button's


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
    scene = ctx.game.screenshot()
    ctx.game.key("esc")
    time.sleep(2)
    ctx.shot("pause")
    paused = ctx.game.screenshot()
    ctx.game.stop()  # the character is left as it was: nothing here needs a save
    away = signature_distance(scene.signature(), paused.signature())
    if away < PAUSE_MIN_DISTANCE:
        ctx.fail(f"the pause menu did not open: the screen is only {away:.1f} from the in-game one")
    _, chronicle = paused.stats(CHRONICLE_BOX)
    if chronicle < BUTTON_MIN_SD:
        ctx.fail(f"no Chronicle button at {CHRONICLE_BOX}: deviation {chronicle:.1f}")
    _, below = paused.stats(BELOW_BOX)
    if below > chronicle * EMPTY_MAX_RATIO:
        ctx.fail(f"something is in the slot below Chronicle {BELOW_BOX}: deviation {below:.1f} against "
                 f"{chronicle:.1f} for Chronicle's button")
    return f"pause menu open (distance {away:.1f}); Chronicle deviation {chronicle:.1f}, slot below {below:.1f}"
