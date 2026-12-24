"""Game check for the Warlock backstop (#76): 09-rules sets the Warlock's minimum game version in D2R's class map to
0, so IsClassAvailable is false for every version, and the character create screen looks as it does without the
backstop (seven classes, the Barbarian in the centre, no Warlock; the layout patch #75 hides the widget).

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <this repo>/tests/game --module warlock_checks run warlock --slot <N>

The screenshot is for a person to look at (the run's shots folder); the pass/fail part is the plugin's log line.
"""
import time

import game_checks
import game_ctl
from game_checks import check

from skeleton_checks import PLUGIN
from menu_layout import CREATE_NEW  # noqa: E402
from check_helpers import plugin_log  # noqa: E402


def _warlock_line(ctx) -> str:
    return next((ln.strip() for ln in plugin_log(ctx, PLUGIN).splitlines() if "09-rules: warlock" in ln and "waiting" not in ln), "")


@check("warlock-hidden", tags=["warlock", "game"])
def warlock_hidden(ctx):
    """09-rules logs that it set the Warlock's minimum version to 0; the create screen is shot afterwards."""
    ctx.ensure_running()
    ctx.require_harness()
    try:
        game_ctl.wait_for(lambda: _warlock_line(ctx) != "", 120, 2.0, "09-rules' warlock line")
    except game_ctl.WaitTimeout:
        raise AssertionError("no final '09-rules: warlock' line in the plugin log: " + plugin_log(ctx, PLUGIN)[-600:])
    line = _warlock_line(ctx)
    applied = "warlock on: write applied" in line and "minimum version 3 -> 0" in line
    already = "warlock on: already hidden, nothing written" in line
    assert applied or already, line
    time.sleep(5)  # the menu takes input a little after the window shows
    ctx.game.click(*CREATE_NEW)
    time.sleep(3)
    ctx.shot("create-screen")
    return line
