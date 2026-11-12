"""Game check for the treasure class of guest monsters (#46): a monster whose level is above its TC group's next upgrade
level drops from the TC monstats names, not from a later row of the group (1.09d; D2R 3.3 upgrades by monster level).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module guest_tc_checks run guest-tc --slot N
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module guest_tc_checks run guest-tc-control --slot N

D2R's TC lookup (0x397290) is given the monster's level and walks forward through the rows of the TC's `group` to the last
row whose `level` is at or below it. The TC step of a drop, 0x441300, gives it 0 when the monster's monstats noRatio flag is
set, which the `monlevel` part (#59) does on every record. There is no code for #46: these checks are the proof.

The 09-rules part `tcdrop` (off-file word `tctrace`) hooks 0x441300 and logs, per call, the unit it is called for, the
monstats flag byte of its class, the level the lookup was given and the row it returned (plugin/09-rules/tc_drop.cpp). The
class under test is goatman1, whose merged monstats names "Act 1 (H) H2H A" in Hell (group 7, level 63; the group goes on at
66, 68, 69, 71 and nine rows more), at Level(H) 70, in the Blood Moor (area level 67 in Hell). The number of rows after the
TC in its group, the TC's level and the next level are read from the merged monstats.txt and treasureclassex.txt in the slot,
not written down here. The game numbers the groups itself (the file's group 7 is 12 in game, seen in run pr183), so the
judge identifies the TC by its level and the rows its group has after it, not by the group number.

`guest-tc` (monlevel on): step 0 the report lines of `monlevel` and `tcdrop` say "on"; then goatman1 is spawned in Hell and
killed. Every drop of goatman1 seen by the hook must have noRatio set, ask the lookup at level 0 and get the TC's own row
(level 63) back, at a monster level of 66 or more.
`guest-tc-control` (the `monlevel` word on, so D2R's own rules run): the same kills must ask at the monster's level and come
back from a later row of the group. This is the positive control: without it a quiet trace proves nothing.
The judging is `guest_tc.judge`, unit-tested on log lines.
"""
import os
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

from guest_tc import expected_tc, judge  # noqa: E402
from monster_level_checks import _enter_hell, _restore  # noqa: E402
from skeleton_checks import PLUGIN, _plugin_log  # noqa: E402

MONSTER = "goatman1"
MONSTER_CLASS = 53  # monstats row of goatman1 (before the Expansion separator row, so row = class)


def _excel(ctx) -> Path:
    """The folder with the merged monstats.txt and treasureclassex.txt the slot's mod has."""
    mod = Path(ctx.cfg.mod_dir(ctx.slot))
    for p in sorted(mod.rglob("treasureclassex.txt")):
        if (p.parent / "monstats.txt").is_file() and p.parent.name != "base":
            return p.parent
    raise AssertionError(f"no merged monstats.txt and treasureclassex.txt under {mod}: install the mod into the slot first")


def _kill_goatmen(ctx) -> str:
    log = _plugin_log(ctx)
    mark = len(log)
    for _ in range(2):
        ctx.game.console(f"cheat mspawn {MONSTER},6")
        time.sleep(3)
        for _ in range(8):
            ctx.game.console("cheat killmonster")
            time.sleep(1.5)
    ctx.shot("killed")
    return _plugin_log(ctx)[mark:]


def _run(ctx, gated: bool) -> str:
    rows_after, base_level, next_level = expected_tc(_excel(ctx), MONSTER)
    off, before = _enter_hell(ctx, ("mltrace", "tctrace") if gated else ("tctrace", "monlevel"), monlevel=gated)
    try:
        log = _plugin_log(ctx)
        drop = [ln for ln in log.splitlines() if f"{PLUGIN}: tcdrop " in ln]
        assert drop and "tracing the treasure class step" in drop[-1], f"step 0: the tcdrop trace is not in: {drop[-1:]}"
        if not gated:
            assert not any(f"{PLUGIN}: monlevel on" in ln for ln in log.splitlines()), "the control has monlevel on"
        return judge(_kill_goatmen(ctx), MONSTER_CLASS, rows_after, base_level, next_level, gated)
    finally:
        _restore(off, before)


@check("guest-tc", tags=["monster-level", "game"])
def guest_tc(ctx):
    """A Hell monster above its TC group's next upgrade level drops from the TC the table names, not from a later row."""
    return _run(ctx, gated=True)


@check("guest-tc-control", tags=["monster-level", "game"])
def guest_tc_control(ctx):
    """Positive control: with monlevel off the same monster's drop is asked at its level and moves up the group."""
    return _run(ctx, gated=False)
