"""Game check for the treasure class of guest monsters (#46): a monster whose level is above its TC group's upgrade level
drops from the TC monstats names, not from a later row of the group (1.09d; D2R 3.3 upgrades by monster level).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module guest_tc_checks run guest-tc --slot N

D2R's TC lookup (0x397290) is given the monster's level and walks forward through the rows of the TC's `group` to the last
row whose `level` is at or below it. It is given 0 when the monster's monstats noRatio flag is set, which the `monlevel`
part (#59) does on every record. There is no code for #46: this check is the proof.

Step 0: the report line of `monlevel` says "on" (else the upgrade is live and nothing below counts as a pass).
Then, in Hell with the `tctrace` word (monlevel logs every TC lookup: the TC id, the level asked, the row returned, who
called), fetish1 (Level(H) 76 in the merged monstats) is spawned with `cheat mspawn` and killed with `cheat killmonster`.
Every monster-drop lookup must ask at level 0 and get the TC's own row back, and no lookup may come back from a later row.
The TC those drops ask for is group 12 level 68 ("Act 1 (H) Cpot C"), whose group goes on at levels 69, 71, 72, 74, 75, so
a lookup at the monster's level would have moved to the row at 75. The judging is `guest_tc.judge`, unit-tested on log lines.
"""
import os
import sys
import time

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

from guest_tc import judge  # noqa: E402
from monster_level_checks import ZOMBIE, ZOMBIE_ROW, _enter_hell, _restore  # noqa: E402
from skeleton_checks import _plugin_log  # noqa: E402

ZOMBIE_CLASS = ZOMBIE_ROW  # fetish1: 141 is the class id and the monstats row (before the Expansion separator row)


@check("guest-tc", tags=["monster-level", "game"])
def guest_tc(ctx):
    """A Hell monster above its TC group's upgrade level drops from the TC the table names, not from a later row."""
    off, before = _enter_hell(ctx, ("mltrace", "tctrace"))
    try:
        log = _plugin_log(ctx)
        reports = [ln for ln in log.splitlines() if "monlevel on" in ln]
        assert reports, "step 0: no 'monlevel on' report line (FAILED or off: the TC upgrade is live)"
        assert "tracing TC lookups" in reports[-1], f"step 0: the TC hook is not in: {reports[-1]}"
        mark = len(log)
        for _ in range(2):
            ctx.game.console(f"cheat mspawn {ZOMBIE},6")
            time.sleep(3)
            for _ in range(8):
                ctx.game.console("cheat killmonster")
                time.sleep(1.5)
        ctx.shot("killed")
        return judge(_plugin_log(ctx)[mark:], ZOMBIE_CLASS)
    finally:
        _restore(off, before)
