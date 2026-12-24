"""Game check for #49: skills already cast keep dealing damage after their caster goes to town, as in 1.09d.

One run, after the skeleton checks (README.md "Game checks"), one slot lock:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module absentee_checks run absentee --slot N

It plays the slot's level 99 Sorceress (slot_character.py) with Fire Wall, Blizzard, Meteor and Hydra on F1-F4. It finds
the town gate (walks from the Rogue Encampment toward the Blood Moor, keeping the last spot inside town), and per skill
stands just outside, spawns zombies (tough enough in Hell to live through a few hits), casts, and jumps back to the kept
town spot, so the rooms stay active. It runs twice, with the game restarted between: the control (`absenteetrace
absenteebaseline` in the off-file: D2R's answer, the life must not move) and the part (`absenteetrace`: Fire Wall,
Blizzard and Meteor must each take life; Hydra is reported, since whether D2R keeps the pet itself is not read).
"""
import os
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import absentee  # noqa: E402
import slot_character  # noqa: E402
from check_helpers import plugin_log, read_position  # noqa: E402
from crushing_blow_checks import HELL  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from unit_probe import aim  # noqa: E402

SKILLS = ("Fire Wall", "Blizzard", "Meteor", "Hydra")  # F1-F4
REQUIRED = SKILLS[:3]
SKILL_LEVEL = 20
TOWN, MOOR = 1, 2  # level ids
MAX_STEPS = 60


def _console(ctx, *cmds: str) -> None:
    for cmd in cmds:
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.8)


def _warp(ctx, level: int, spot=None) -> tuple[int, int]:
    _console(ctx, f"cheat goto {level}" + (f",{spot[0]},{spot[1]}" if spot else ""))
    time.sleep(2)
    x, y, got = read_position(ctx.game)
    assert got == level, f"goto {level} {spot or ''} left the character on level {got} at {x},{y}"
    return x, y


def _gate(ctx) -> tuple[tuple[int, int], tuple[int, int]]:
    """(last spot in town, first spot a little outside): walk from town toward the Blood Moor, turning aside at walls."""
    far = _warp(ctx, MOOR)
    x, y = _warp(ctx, TOWN)
    heading = (far[0] - x, far[1] - y)
    scale = 8 / max(abs(heading[0]), abs(heading[1]), 1)
    ahead = (heading[0] * scale, heading[1] * scale)
    left, right = (-ahead[1], ahead[0]), (ahead[1], -ahead[0])
    inside, turn = (x, y), 0
    for _ in range(MAX_STEPS):
        dx, dy = (ahead, left, right)[turn]
        ctx.game.click(*aim((x, y), (x + int(dx), y + int(dy))))
        time.sleep(1.2)
        nx, ny, level = read_position(ctx.game)
        if level == MOOR:
            for _ in range(2):  # clear of the gate, still in the rooms beside town
                ctx.game.click(*aim((nx, ny), (nx + int(ahead[0]), ny + int(ahead[1]))))
                time.sleep(1.2)
            ox, oy, level = read_position(ctx.game)
            assert level == MOOR, f"walked back off level {MOOR} (level {level})"
            return inside, (ox, oy)
        inside = (nx, ny)
        moved = abs(nx - x) + abs(ny - y) > 2
        turn = 0 if moved else (turn + 1) % 3
        x, y = nx, ny
    ctx.shot("no-gate")
    raise AssertionError(f"no way from town to the Blood Moor in {MAX_STEPS} steps, last at {x},{y}")


def _round(ctx, name: str, key: str, inside, outside) -> list[absentee.Hit]:
    x, y = _warp(ctx, MOOR, outside)
    _console(ctx, "cheat setmana 2000", "cheat mspawn zombie1,6")
    time.sleep(1)
    ctx.game.key(key)
    time.sleep(0.5)
    mark = len(plugin_log(ctx, PLUGIN))
    ctx.game.click(*aim((x, y), (x + 5, y + 5)), button="right")  # mspawn puts them 5 subtiles off
    time.sleep(0.7)  # the cast animation
    _warp(ctx, TOWN, inside)
    time.sleep(8)
    ctx.shot(name.replace(" ", "-").lower())
    return absentee.hits(plugin_log(ctx, PLUGIN)[mark:])


def _run(ctx, words: str) -> dict[str, list[absentee.Hit]]:
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text(f"{before or ''} {words}", encoding="utf-8")
    try:
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(5)
        ctx.game.click(*PLAY)
        time.sleep(3)
        ctx.game.click(*HELL)
        time.sleep(14)
        log = plugin_log(ctx, PLUGIN)
        assert f"{PLUGIN}: absentee on:" in log, "09-rules' absentee part is not on (image or bytes?)"
        _console(ctx, "debug_mode", "cheat god 1", "cheat nogethit 1", "cheat setmaxmana 2000")
        inside, outside = _gate(ctx)
        return {name: _round(ctx, name, f"f{i + 1}", inside, outside) for i, name in enumerate(SKILLS)}
    finally:
        ctx.game.stop()
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _summary(got) -> str:
    return ", ".join(f"{name} {len(absentee.damaging(h))}/{len(h)}" for name, h in got.items())


@check("absentee", tags=["absentee", "game"])
def absentee_skills(ctx):
    """A cast skill keeps taking monsters' life while its caster is in town; D2R's rule (the control) does not."""
    with slot_character.borrowed(ctx, "sorceress", dict.fromkeys(SKILLS, SKILL_LEVEL)):
        control = _run(ctx, "absenteetrace absenteebaseline")
        part = _run(ctx, "absenteetrace")
    ctx.log(f"damaging/all hits with the owner in town: control {_summary(control)}; part {_summary(part)}")
    took = [name for name, h in control.items() if absentee.damaging(h)]
    assert not took, f"control (D2R's rule) still took life: {took}"
    assert any(control.values()), "control: no hit with the owner in town at all, the rooms went inactive or nothing hit"
    missing = [name for name in REQUIRED if not absentee.damaging(part[name])]
    assert not missing, f"no life taken with the caster in town by {missing}: {_summary(part)}"
    return f"control {_summary(control)}; part {_summary(part)} (damaging/all hits)"
