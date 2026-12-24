"""Game check for the monsters' attack rating (#367): in every difficulty an Enslaved (minion1) hits as often as 1.09d's formula
says against a known defense. Stock D2R uses the rating once, not 4 times, and hits far less.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module monster_ar_checks run monster-ar --slot N

One check per difficulty (monster-ar-normal, -nightmare, -hell). Each starts the game with `artrace` in the 09-rules off-file,
turns god mode and invincibility off, spawns Enslaved round the standing character and reads the levels from the first rolls.
It then sets the defense (`cheat stat armorclass`) at which 1.09d's chance is about 50%, and collects ROLLS rolls. The hit is
the return value of D2R's own roll. `monster_ar.verdict` gives the pass criteria.
"""
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, str(Path(game_checks.__file__).resolve().parents[1]))  # toolkit root

import monster_ar  # noqa: E402
from ai_harness import DIFF_BUTTON  # noqa: E402
from check_helpers import plugin_log  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from skeleton_checks import CHAR, PLUGIN, save_edit, unlock_hell  # noqa: E402

MONSTER = "minion1"  # melee only
RATINGS = {"normal": (95, 102), "nightmare": (290, 314), "hell": (542, 587)}  # its 1.09d A1TH, A2TH
ROLLS = 300
MAX_SECONDS = 180
MAX_LIFE, LIFE = 100000, 50000


def _run(ctx, difficulty: str) -> str:
    ctx.game.stop()
    unlock_hell(ctx)  # skips when the character is missing
    save_edit.unlock_difficulties(Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s", current=difficulty)
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " artrace", encoding="utf-8")
    try:
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(15)
        ctx.game.click(*PLAY)
        time.sleep(4)
        ctx.game.click(*DIFF_BUTTON[difficulty])
        time.sleep(16)
        ctx.shot(f"entered-{difficulty}")
        log = plugin_log(ctx, PLUGIN)
        assert f"{PLUGIN}: monsterar on" in log and "tracing rolls" in log, "09-rules' monsterar part is not on and tracing"
        for cmd in ("debug_mode", "cheat god 0", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}"):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(1)
        end, mark, picked = time.time() + MAX_SECONDS, len(log), False
        rs: list[dict] = []
        ctx.game.console(f"cheat mspawn {MONSTER},8")
        while time.time() < end:
            ctx.game.console(f"cheat stat hitpoints,{LIFE}")
            time.sleep(3)
            rs = [r for r in monster_ar.rolls(plugin_log(ctx, PLUGIN)[mark:]) if r["target"] == 0 and r["rating"] in RATINGS[difficulty]]
            if rs and not picked:
                assert ctx.game.console(f"cheat stat armorclass,{monster_ar.pick_defense(rs[-1])}"), "console refused armorclass"
                time.sleep(2)
                mark, picked, rs = len(plugin_log(ctx, PLUGIN)), True, []
            if len(rs) >= ROLLS:
                break
        ctx.shot(f"fought-{difficulty}")
        assert picked, f"no {MONSTER} attacked the character"
        return f"{difficulty}: " + monster_ar.verdict(rs, RATINGS[difficulty], ROLLS)
    finally:
        ctx.game.stop()
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


@check("monster-ar-normal", tags=["monster-ar", "game"])
def monster_ar_normal(ctx):
    """Normal: the hit rate is 1.09d's."""
    return _run(ctx, "normal")


@check("monster-ar-nightmare", tags=["monster-ar", "game"])
def monster_ar_nightmare(ctx):
    """Nightmare: the hit rate is 1.09d's."""
    return _run(ctx, "nightmare")


@check("monster-ar-hell", tags=["monster-ar", "game"])
def monster_ar_hell(ctx):
    """Hell: the hit rate is 1.09d's."""
    return _run(ctx, "hell")
