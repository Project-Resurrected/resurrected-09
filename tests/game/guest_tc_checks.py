"""Game check for the treasure class of guest monsters (#46): a monster whose level is above its TC group's next upgrade
level drops from the TC monstats names, not from a later row of the group (1.09d; D2R 3.3 upgrades by monster level).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module guest_tc_checks run guest-tc --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module guest_tc_checks run guest-tc-control --slot N

D2R's TC lookup (0x397290) is given the monster's level and walks forward through the rows of the TC's `group` to the last
row whose `level` is at or below it. The TC step of a drop, 0x441300, gives it 0 when the monster's monstats noRatio flag is
set, which the `monlevel` part (#59) does on every record. There is no code for #46: these checks are the proof.

The 09-rules part `tcdrop` (off-file word `tctrace`) hooks 0x441300 and logs, per call, the unit it is called for, the
monstats flag byte of its class, the TC id the step got (`tc`), the monster's own regular TC id (`regular`: monstats record
+0xc0 + difficulty*0x10, +0xe0 in Hell, the column D2R's pick 0x447070 reads), the level the lookup was given and the row it
returned (plugin/09-rules/tc_drop.cpp). The
class under test is goatman1, whose merged monstats names "Act 1 (H) H2H A" in Hell (group 7, level 63; the group goes on at
66, 68, 69, 71 and nine rows more), at Level(H) 70, in the Blood Moor (area level 67 in Hell). The rows of the TC's group are read
from the merged monstats.txt and treasureclassex.txt in the slot, not written down here. The shape of a group does not
identify a TC (11 TCs of the merged table have goatman1's), so the judge requires the logged `tc` to equal `regular`, on
every drop, in both modes, and on one data set that is not 1; the control also has to be on the gated run's id and data set.
The gated run keeps its ids in a file in the temp directory: one record per slot, with the sha256 of the installed
09-rules.dll, its run id and the time. It clears its slot's record before it judges and writes it only on a pass. The control
fails when the slot has no record, when the record is for another DLL, or when the ids differ.

`guest-tc` (monlevel on): step 0 the report lines of `monlevel` and `tcdrop` say "on"; then goatman1 is spawned in Hell and
killed. At least 3 Hell drops of goatman1, all with noRatio set and the boss bit clear, unit level 70, asked 0 and the TC's own
row (+0, row level 63) back; data set not 1.
`guest-tc-control` (the `monlevel` word off, so D2R's own rules run): the same kills, with noRatio and the boss bit clear,
must ask at the unit's level (67, the Blood Moor's) and come back on row +1 (row level 66, the last row at or below 67) of
the group, which ends at row +13, on the gated run's TC id and data set. This is the positive control: without it a quiet
trace proves nothing.
The judging is `guest_tc.judge`, unit-tested on log lines.
"""
import hashlib
import os
import sys
import tempfile
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

from guest_tc import clear_gated, compare_gated, expected_tc, ids, judge, save_gated  # noqa: E402
from monster_level_checks import _enter_hell, _restore  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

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
    log = plugin_log(ctx, PLUGIN)
    mark = len(log)
    for _ in range(2):
        ctx.game.console(f"cheat mspawn {MONSTER},6")
        time.sleep(3)
        for _ in range(8):
            ctx.game.console("cheat killmonster")
            time.sleep(1.5)
    ctx.shot("killed")
    return plugin_log(ctx, PLUGIN)[mark:]


def _record_path() -> Path:
    return Path(tempfile.gettempdir()) / "guest_tc_ids.json"


def _dll_sha256(ctx) -> str:
    """sha256 of the 09-rules.dll installed in the slot."""
    dll = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}.dll"  # the mod-scoped plugin, as plugin_log's log
    assert dll.is_file(), f"no {dll}: install the mod into the slot first"
    return hashlib.sha256(dll.read_bytes()).hexdigest()


def _compare(ctx, gated: bool, kills: str, sha256: str) -> str:
    """The gated run records its (tc id, data set) pairs for its slot and DLL; the control requires that record."""
    mine = ids(kills, MONSTER_CLASS)
    if gated:
        save_gated(_record_path(), ctx.slot, sha256, os.path.basename(os.path.normpath(ctx.run_dir)), mine)
        return "; recorded for the control"
    return compare_gated(_record_path(), ctx.slot, sha256, mine)


def _run(ctx, gated: bool) -> str:
    expect = expected_tc(_excel(ctx), MONSTER)
    sha256 = _dll_sha256(ctx)
    if gated:
        clear_gated(_record_path(), ctx.slot)  # before anything is judged: a failed gated run leaves no record
    off, before = _enter_hell(ctx, ("mltrace", "tctrace") if gated else ("tctrace", "monlevel"), monlevel=gated)
    try:
        log = plugin_log(ctx, PLUGIN)
        drop = [ln for ln in log.splitlines() if f"{PLUGIN}: tcdrop " in ln]
        assert drop and "tracing the treasure class step" in drop[-1], f"step 0: the tcdrop trace is not in: {drop[-1:]}"
        if not gated:
            assert not any(f"{PLUGIN}: monlevel on" in ln for ln in log.splitlines()), "the control has monlevel on"
        kills = _kill_goatmen(ctx)
        summary = judge(kills, MONSTER_CLASS, expect, gated)
        return summary + _compare(ctx, gated, kills, sha256)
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
