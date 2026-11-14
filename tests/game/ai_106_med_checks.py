"""Game check for the GoodNpcRanged think (#269): the Rogue Scout attacks as 1.09d (plain mode 4 attack, no D2R gate).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module ai_106_med_checks run ai106med-ranged --slot N

The check turns the 09-rules test word `ai106trace` on, enters the game on `lodcheck` (Act 1, Normal) and spawns two Rogue Scouts
(`cheat mspawn rogue2,2`, class 270). The part hooks the think 0x5be000 and logs every call: the gate bit of the unit flags
(+0x124 bit 9, set on a hireling), aip2, aip3, the mode D2R would pick and the mode 1.09d takes. The check wants the part's
report line (`ai106med on: GoodNpcRanged plain attack as 1.09d`, so the gate `je` at 0x5be0e8 is patched) and trace lines for class 270
whose 1.09d mode is 4. A spawned Scout is no hireling (gate bit 0), so this does not show the patched branch itself: that needs a
hired Rogue Scout (the gate bit set), which the check cannot hire (no console command; Kashya's dialog is a hand-driven click).
"""
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

from skeleton_checks import PLUGIN  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

LINE = re.compile(r"ai106med: GoodNpcRanged class (\d+): gate bit (\d) aip2 (-?\d+) aip3 (-?\d+), D2R mode (-?\d+), 1\.09d mode (\d+)")
SCOUT = 270  # monstats row of rogue2
CREEPER = 413  # class id of bladecreeper (monstats row 414)
CREEPER_LINE = re.compile(r"ai106med: BladeCreeper class (\d+): Skill1 id (-?\d+), spawned (\d), 1\.09d spawns (\d)")


@check("ai106med-ranged", tags=["ai106med", "game"])
def ai106med_ranged(ctx):
    """A Rogue Scout's think runs through the part's hook and the part reports the gate patch on."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    have = (before or "").split()
    off.write_text((before or "") + ("" if "ai106trace" in have else " ai106trace"), encoding="utf-8")
    try:
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(12)
        ctx.game.click(*PLAY)
        time.sleep(10)
        log = plugin_log(ctx, PLUGIN)
        assert f"{PLUGIN}: ai106med on: GoodNpcRanged plain attack as 1.09d" in log, "ai106med is not on (patch or hook failed)"
        mark = len(log)
        for cmd in ("debug_mode", "cheat god 1", "cheat mspawn rogue2,2"):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(0.5)
        time.sleep(6)
        ctx.shot("scouts")
        lines = [tuple(int(v) for v in m.groups()) for m in LINE.finditer(plugin_log(ctx, PLUGIN)[mark:])]
        assert lines, "no GoodNpcRanged trace line after the Scouts were spawned"
        assert all(ln[0] == SCOUT for ln in lines), f"a trace line for another class: {lines[:3]}"
        assert all(ln[5] == 4 for ln in lines), f"1.09d mode is not 4 in {lines[:3]}"
        gated = [ln for ln in lines if ln[1]]
        return (f"{len(lines)} think calls of class {SCOUT} traced, 1.09d mode 4 every time; {len(gated)} with the gate bit set "
                f"(a hireling; a spawned Scout has none), aip2/aip3 {lines[0][2]}/{lines[0][3]}")
    finally:
        if before is None:
            if off.is_file():
                off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


@check("ai106med-creeper", tags=["ai106med", "game"])
def ai106med_creeper(ctx):
    """A spawned Blade Creeper keeps thinking (Skill1 set), spawns its blade once and the part reports the count gate patched."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    have = (before or "").split()
    off.write_text((before or "") + ("" if "ai106trace" in have else " ai106trace"), encoding="utf-8")
    try:
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(12)
        ctx.game.click(*PLAY)
        time.sleep(10)
        log = plugin_log(ctx, PLUGIN)
        assert "BladeCreeper spawns once, no count gate" in log, "the BladeCreeper count gate patch is not on"
        mark = len(log)
        for cmd in ("debug_mode", "cheat god 1", "cheat mspawn bladecreeper,1"):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(0.5)
        time.sleep(10)
        ctx.shot("creeper")
        lines = [tuple(int(v) for v in m.groups()) for m in CREEPER_LINE.finditer(plugin_log(ctx, PLUGIN)[mark:])]
        assert lines, "no BladeCreeper trace line after the spawn"
        assert all(ln[0] == CREEPER and ln[1] > 0 for ln in lines), f"wrong class or blank Skill1 in {lines[:3]}"
        assert any(ln[2] == 1 for ln in lines), "the creeper never reached the spawned state"
        return f"{len(lines)} think calls, Skill1 id {lines[0][1]}, spawned flag set in {sum(1 for ln in lines if ln[2])}, 1.09d spawns once"
    finally:
        if before is None:
            if off.is_file():
                off.unlink()
        else:
            off.write_text(before, encoding="utf-8")
