"""Game checks for #128 and #134: D2R's built-in Loot Filter is gone from a Reign of the Warlock character.

`loot-filter-pause-menu` (#128): the button is gone from the pause menu. It asserts that the pause menu opened (the screen differs from the in-game one) and that the slot below
Chronicle, where the Loot Filter button used to push Chronicle down to, is empty. The screenshot `<name>-pause` shows it.

`loot-filter-hotkey` (#134): D2R lists "Loot Filter Screen" in Options > Controls, unbound by default. The check binds
it to K in the character's .key file, presses K in game and asserts the screen stays as it was (the panel would dim it
and draw a 970x810 frame). The .key file is put back as it was.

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

# Pause menu, as fractions of the client size (measured on 1920x1080, D2R 3.3): Chronicle's button and the slot below
# it, where Chronicle sat before the Loot Filter row was removed (PauseTableExtra: rowHeight 140 layout units, about
# 70 px at 1080p). Turn them into pixel boxes with Image.box.
CHRONICLE_FRAC = (800 / 1920, 607 / 1080, 1120 / 1920, 657 / 1080)
BELOW_FRAC = (800 / 1920, 680 / 1080, 1120 / 1920, 730 / 1080)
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
    chronicle_box = paused.box(*CHRONICLE_FRAC)
    below_box = paused.box(*BELOW_FRAC)
    _, chronicle = paused.stats(chronicle_box)
    if chronicle < BUTTON_MIN_SD:
        ctx.fail(f"no Chronicle button at {chronicle_box}: deviation {chronicle:.1f}")
    _, below = paused.stats(below_box)
    if below > chronicle * EMPTY_MAX_RATIO:
        ctx.fail(f"something is in the slot below Chronicle {below_box}: deviation {below:.1f} against "
                 f"{chronicle:.1f} for Chronicle's button")
    return f"pause menu open (distance {away:.1f}); Chronicle deviation {chronicle:.1f}, slot below {below:.1f}"


KEY_OFFSET = 1366  # D2R 3.3 .key file (1382 bytes): "Loot Filter Screen" key 1, a 16-bit key code, 0xFFFF unbound
KEY_K = (0x4B, 0x00)
UNBOUND = (0xFF, 0xFF)
HOTKEY_MAX_DISTANCE = 2.0  # in-game vs after K: the open panel dims the scene (a pause menu is over 4 away)
PANEL_FRAC = (480 / 1920, 70 / 1080, 1440 / 1920, 880 / 1080)  # where the panel's frame is


@check("loot-filter-hotkey", tags=["loot-filter", "game"])
def hotkey(ctx):
    """RotW character with the Loot Filter Screen bound to K: pressing K must not show the panel."""
    ctx.game.stop()
    keyfile = _save(ctx)[:-4] + ".key"
    with open(keyfile, "rb") as f:
        original = f.read()
    if tuple(original[KEY_OFFSET:KEY_OFFSET + 2]) != UNBOUND:
        ctx.skip(f"{CHAR}.key does not have Loot Filter Screen unbound at {KEY_OFFSET}")
    patched = original[:KEY_OFFSET] + bytes(KEY_K) + original[KEY_OFFSET + 2:]
    now = time.time()
    try:
        with open(keyfile, "wb") as f:
            f.write(patched)
        for ext in (".d2s", ".d2rl", ".ctl", ".key", ".ma0", ".map"):
            p = _save(ctx)[:-4] + ext
            if os.path.isfile(p):
                os.utime(p, (now + 60, now + 60))
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(8)
        ctx.game.click(ROW_X, ROW_Y)
        time.sleep(1)
        ctx.game.click(*PLAY)
        time.sleep(14)
        ctx.shot("hotkey-in-game")
        scene = ctx.game.screenshot()
        ctx.game.key("k")
        time.sleep(2)
        ctx.shot("hotkey-after-k")
        after = ctx.game.screenshot()
        ctx.game.key("esc")  # whatever K left open
        time.sleep(1)
    finally:
        ctx.game.stop()
        with open(keyfile, "wb") as f:
            f.write(original)
    box = scene.box(*PANEL_FRAC)
    away = signature_distance(scene.signature(), after.signature())
    inside = signature_distance(scene.signature(box), after.signature(box))
    ctx.log(f"in-game vs after K: distance {away:.2f}, panel area {inside:.2f}")
    if away > HOTKEY_MAX_DISTANCE or inside > HOTKEY_MAX_DISTANCE:
        ctx.fail(f"pressing K changed the screen (distance {away:.1f}, panel area {inside:.1f}): the Loot Filter "
                 "panel is showing")
    return f"K shows nothing (distance {away:.2f}, panel area {inside:.2f})"
