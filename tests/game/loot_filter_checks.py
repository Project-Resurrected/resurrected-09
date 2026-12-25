"""Game check for #134: D2R's built-in Loot Filter cannot be opened by its hotkey. (Its button in the pause menu, #128, is a Reign of the
Warlock one, which the mod no longer plays: tests/game/test_loot_filter.py covers the layouts.)

`loot-filter-hotkey` (#134): D2R lists "Loot Filter Screen" in Options > Controls, unbound by default. The check binds
it to K in the character's .key file, presses K in game and asserts the panel does NOT appear (the 09-rules `lootfilter`
part swallows the action: the scene stays as it was and the plugin logs it), then presses Esc and asserts the pause menu
opens (the game still takes input; nothing modal is left open). The .key file is backed up in the run folder and put
back as it was.

Run in a slot you locked (docs/game-checks.md):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <this repo>/tests/game --module loot_filter_checks run loot-filter --slot N

Needs `lodcheck` in the slot's save folder (skeleton checks). Passed on a Reign of the Warlock character; not run on an Expansion one yet.
"""
import os
import time

import game_checks
from game_checks import check
from game_ctl import signature_distance

from skeleton_checks import CHAR, PLUGIN  # noqa: E402  (also puts the toolkit on sys.path)
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

ROW_X = 0.89
ROW_Y = 95 / 1080  # first row of the character list; the character is touched first so it is the newest save

PAUSE_MIN_DISTANCE = 4.0  # signature distance in-game vs paused: the dimmed menu is far from the plain scene


def _save(ctx) -> str:
    return os.path.join(ctx.cfg.save_dir(ctx.slot), CHAR + ".d2s")


KEY_SIZE = 1382  # D2R 3.3 .key file
KEY_OFFSET = 1366  # "Loot Filter Screen" key 1, a 16-bit key code, 0xFFFF unbound
KEY_K = (0x4B, 0x00)
UNBOUND = (0xFF, 0xFF)
SAME_MAX_DISTANCE = 2.0  # in-game vs after K: the scene is as it was, so no panel opened (an open panel measured 16.9)
PANEL_FRAC = (480 / 1920, 70 / 1080, 1440 / 1920, 880 / 1080)  # where the panel's frame is


def _stop_and_confirm(ctx):
    """Stop the game; True when its process is gone. Never raises."""
    try:
        ctx.game.stop()
    except Exception as e:  # noqa: BLE001  (the .key file must be restored whatever happens)
        ctx.log(f"game.stop() raised: {e!r}")
    return not ctx.game.is_running()


@check("loot-filter-hotkey", tags=["loot-filter", "game"])
def hotkey(ctx):
    """An Expansion character with the Loot Filter Screen bound to K (#134, plugin route): K opens nothing (the scene is as it
    was and the part logged the swallowed action), and Esc still opens the pause menu (no modal is stuck open)."""
    if not _stop_and_confirm(ctx):
        ctx.fail("the game is still running: not touching the .key file")
    keyfile = _save(ctx)[:-4] + ".key"
    with open(keyfile, "rb") as f:
        original = f.read()
    if len(original) != KEY_SIZE:
        ctx.fail(f"{keyfile} is {len(original)} bytes, not {KEY_SIZE}: the layout of the offset is not known")
    if tuple(original[KEY_OFFSET:KEY_OFFSET + 2]) != UNBOUND:
        ctx.skip(f"{CHAR}.key does not have Loot Filter Screen unbound at {KEY_OFFSET}")
    backup = os.path.join(ctx.run_dir, CHAR + ".key.bak")  # on disk, in case the run is killed
    with open(backup, "wb") as f:
        f.write(original)
    patched = original[:KEY_OFFSET] + bytes(KEY_K) + original[KEY_OFFSET + 2:]
    now = time.time()
    stopped = False
    try:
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
            after_k = ctx.game.screenshot()
            log = plugin_log(ctx, PLUGIN)
            ctx.game.key("esc")
            time.sleep(2)
            ctx.shot("hotkey-after-esc")
            after_esc = ctx.game.screenshot()
        finally:
            stopped = _stop_and_confirm(ctx)  # D2R writes the .key on exit: restore only after it is gone
    finally:
        if stopped:
            with open(keyfile, "wb") as f:
                f.write(original)
            with open(keyfile, "rb") as f:
                restored = f.read()
            if restored == original:
                os.remove(backup)
            else:
                ctx.log(f"{keyfile} differs from the original after the restore; the backup is {backup}")
        else:
            ctx.log(f"the game did not exit: {keyfile} was NOT restored; the original is in {backup}")
    if not stopped:
        ctx.fail("the game did not exit; the .key file was not restored (backup kept in the run folder)")
    box = scene.box(*PANEL_FRAC)
    opened = signature_distance(scene.signature(), after_k.signature())
    opened_box = signature_distance(scene.signature(box), after_k.signature(box))
    paused = signature_distance(scene.signature(), after_esc.signature())
    lines = [ln for ln in log.splitlines() if f"{PLUGIN}: lootfilter " in ln]
    swallowed = "lootfilter: Loot Filter Screen hotkey swallowed" in log
    ctx.log(f"in-game vs after K: {opened:.2f} (panel area {opened_box:.2f}); vs after Esc: {paused:.2f}; "
            f"swallowed logged: {swallowed}; part: {lines[-1] if lines else 'no status line'}")
    if not lines or ": lootfilter on" not in lines[-1]:
        ctx.fail(f"09-rules' lootfilter part is not on ({lines[-1] if lines else 'no status line'}): this check tests it")
    if opened > SAME_MAX_DISTANCE or opened_box > SAME_MAX_DISTANCE:
        ctx.fail(f"pressing K changed the screen (distance {opened:.1f}, panel area {opened_box:.1f}): the Loot Filter "
                 "panel (or something) opened")
    if not swallowed:
        ctx.fail("the screen did not change but the plugin did not log the swallowed action: K never reached the Loot "
                 "Filter Screen binding, so this run proves nothing")
    if paused < PAUSE_MIN_DISTANCE:
        ctx.fail(f"after Esc the screen is only {paused:.1f} from the in-game one: the pause menu did not open (the "
                 "game is stuck, or a modal is open)")
    return (f"K opens nothing (distance {opened:.2f}, panel area {opened_box:.2f}; the part logged the swallowed "
            f"action); Esc opens the pause menu (distance {paused:.2f})")
