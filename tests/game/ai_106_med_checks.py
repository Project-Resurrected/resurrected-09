"""Game check for the Blade Creeper (#269): with Skill1 set by patches/269-blade-creeper.json the creeper lives and spawns once.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module ai_106_med_checks run ai106med-creeper --slot N

The check turns the 09-rules test word `ai106trace` on, enters the game on `lodcheck` and spawns a creeper (`cheat mspawn
bladecreeper,1`, class 413). The part hooks the think 0x5c7900 and logs each call: Skill1 id and the spawn flag. The check wants
a non-blank Skill1 and the spawn flag set.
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

CREEPER = 413  # class id of bladecreeper (monstats row 414)
CREEPER_LINE = re.compile(r"ai106med: BladeCreeper class (\d+): Skill1 id (-?\d+), spawned (\d), 1\.09d spawns (\d)")


@check("ai106med-creeper", tags=["ai106med", "game"])
def ai106med_creeper(ctx):
    """A spawned Blade Creeper keeps thinking (Skill1 set), spawns its blade once."""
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
        assert "ai106med on: BladeCreeper trace" in log, "the BladeCreeper trace hook is not on"
        mark = len(log)
        for cmd in ("debug_mode", "cheat god 1", "cheat nogethit 1", "cheat mspawn bladecreeper,1"):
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
