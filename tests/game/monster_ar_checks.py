"""Game check for the monsters' attack rating (#367): in every difficulty an Enslaved (minion1) hits as often as 1.09d's formula
says against a known defense. Stock D2R uses the rating once, not 4 times, and hits far less.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module monster_ar_checks run monster-ar --slot N

One check per difficulty (monster-ar-normal, -nightmare, -hell). Each starts the game with `artrace` in the 09-rules off-file,
turns god mode and invincibility off, spawns Enslaved round the standing character and reads the levels from the first rolls.
It then sets the defense (`cheat stat armorclass`) at which 1.09d's chance is about 50%, and collects ROLLS rolls. The hit is
the return value of D2R's own roll. `monster_ar.verdict` gives the pass criteria.

monster-ar-summon: a Grizzly keeps D2R's rating (docs/differences.md). It needs the Druid `petcheck` with the Grizzly on F3, which
the check `wolf-family-cull` (pets_checks.py) makes; run that first. No mercenary is covered: no check hires one.
"""
import sys
import time
from contextlib import contextmanager
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, str(Path(game_checks.__file__).resolve().parents[1]))  # toolkit root

import monster_ar  # noqa: E402
import pets_checks  # noqa: E402
from ai_harness import DIFF_BUTTON  # noqa: E402
from check_helpers import plugin_log  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from skeleton_checks import CHAR, PLUGIN, save_edit, unlock_hell  # noqa: E402
from unit_probe import UnitProbe  # noqa: E402

MONSTER = "minion1"  # melee only
RATINGS = {"normal": (95, 102), "nightmare": (290, 314), "hell": (542, 587)}  # its 1.09d A1TH, A2TH
ROLLS = 300
MAX_SECONDS = 180
MAX_LIFE, LIFE = 100000, 50000


@contextmanager
def _traced(ctx):
    """The game closed before and after, with `artrace` in the off-file in between."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " artrace", encoding="utf-8")
    try:
        yield
    finally:
        ctx.game.stop()
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _assert_on(ctx) -> None:
    log = plugin_log(ctx, PLUGIN)
    assert f"{PLUGIN}: monsterar on" in log and "tracing rolls" in log, "09-rules' monsterar part is not on and tracing"


def _run(ctx, difficulty: str) -> str:
    with _traced(ctx):
        unlock_hell(ctx)  # skips when the character is missing
        save_edit.unlock_difficulties(Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s", current=difficulty)
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(15)
        ctx.game.click(*PLAY)
        time.sleep(4)
        ctx.game.click(*DIFF_BUTTON[difficulty])
        time.sleep(16)
        ctx.shot(f"entered-{difficulty}")
        _assert_on(ctx)
        for cmd in ("debug_mode", "cheat god 0", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}"):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(1)
        end, mark, picked = time.time() + MAX_SECONDS, len(plugin_log(ctx, PLUGIN)), False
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


@check("monster-ar-summon", tags=["monster-ar", "game"])
def monster_ar_summon(ctx):
    """A Grizzly, which D2R rates from monlvl, keeps D2R's attack rating."""
    if not (Path(ctx.cfg.save_dir(ctx.slot)) / f"{pets_checks.CHAR}.d2s").is_file():
        ctx.skip(f"no {pets_checks.CHAR}.d2s in the slot's saves: run wolf-family-cull (pets_checks) first")
    rows = pets_checks._monstats_rows(ctx)
    _skill, key, pet = pets_checks.SUMMONS[2]
    with _traced(ctx):
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(15)
        ctx.game.click(*PLAY)  # the last played character; a Normal-only one enters without a difficulty dialog
        time.sleep(14)
        _assert_on(ctx)
        for cmd in ("debug_mode", "cheat god 1", "cheat nogethit 1", "cheat setmaxmana 500", "cheat goto 2"):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(1)
        with UnitProbe.for_slot(ctx.cfg, ctx.slot) as probe:
            pets_checks._cast(ctx, probe, rows, key, pet)
        mark, end = len(plugin_log(ctx, PLUGIN)), time.time() + 60
        while True:
            ctx.game.console(f"cheat mspawn {MONSTER},3")
            time.sleep(5)
            rs = monster_ar.rolls(plugin_log(ctx, PLUGIN)[mark:])
            if sum(r["cls"] == rows[pet] for r in rs) >= 5 or time.time() > end:
                return monster_ar.kept_summon(rs, rows[pet], 5)
