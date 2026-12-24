"""Game check for #49: skills already cast keep dealing damage after their caster goes to town, as in 1.09d.

One run, after the skeleton checks (README.md "Game checks"), one slot lock:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module absentee_checks run absentee --slot N

It plays the slot's level 99 Sorceress (slot_character.py) with Fire Wall, Blizzard, Meteor and Hydra on F1-F4. It finds
the border between the Rogue Encampment and the Blood Moor (halving the line between their entries), and per skill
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
import server_units as su  # noqa: E402
import slot_character  # noqa: E402
from check_helpers import plugin_log  # noqa: E402
from crushing_blow_checks import HELL  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from pets_checks import _monstats_rows  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from unit_probe import DEFAULT_LAYOUT, UnitProbe, aim  # noqa: E402

SKILLS = ("Fire Wall", "Blizzard", "Meteor", "Hydra")  # F1-F4
REQUIRED = SKILLS[:3]
SKILL_LEVEL = 20
TOWN, MOOR = 1, 2  # level ids
GATE_STEP = 4  # subtiles between the last spot in town and the first outside
TARGET = "zombie2"  # in Hell zombie1 is immune to cold and the area's Fallen to fire
OUTSIDE = 12  # and from there to where the skills are cast


def _console(ctx, *cmds: str) -> None:
    for cmd in cmds:
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.8)


def _where(probe) -> tuple[int, int, int]:
    """(x, y, level) of the character, from the server's units: the harness plugin offers no position."""
    game = su.find_game(probe.read, probe.base)
    assert game, "no running game on the server side"
    # the game also holds player units that stand nowhere, at (0, 0)
    for u in su.units(probe.read, game, su.PLAYER).values():
        if (at := su.position(probe.read, u)) not in (None, (0, 0)):
            return *at, su.level(probe.read, u)
    raise AssertionError("no player on the server side")


def _warp(ctx, probe, level: int, spot=None) -> tuple[int, int]:
    _console(ctx, f"cheat goto {level}" + (f",{spot[0]},{spot[1]}" if spot else ""))
    time.sleep(2)
    x, y, got = _where(probe)
    assert got == level, f"goto {level} {spot or ''} left the character on level {got} at {x},{y}"
    return x, y


def _gate(ctx, probe) -> tuple[tuple[int, int], tuple[int, int]]:
    """(last spot in town, first spot a little outside), halving the line from the town's entry to the Blood Moor's: a goto to a spot lands
    there, in whichever level holds it."""
    outside, inside = _warp(ctx, probe, MOOR), _warp(ctx, probe, TOWN)
    beyond = outside
    while max(abs(outside[0] - inside[0]), abs(outside[1] - inside[1])) > GATE_STEP:
        _console(ctx, f"cheat goto {TOWN},{(inside[0] + outside[0]) // 2},{(inside[1] + outside[1]) // 2}")
        time.sleep(1)
        x, y, level = _where(probe)
        assert level in (TOWN, MOOR), f"level {level} at {x},{y}, between the town and the Blood Moor"
        assert (x, y) not in (inside, outside), f"the goto did not move the character off {x},{y}"
        if level == TOWN:
            inside = x, y
        else:
            outside = x, y
    # clear of the gate, still in the rooms beside town
    far = max(abs(beyond[0] - outside[0]), abs(beyond[1] - outside[1]), 1)
    ox, oy = (o + (b - o) * min(OUTSIDE, far) // far for o, b in zip(outside, beyond))
    return inside, _warp(ctx, probe, MOOR, (ox, oy))


def _nearest(ctx, probe, x: int, y: int) -> tuple[int, int]:
    """Where the living TARGET nearest to x,y stands."""
    row, game = _monstats_rows(ctx)[TARGET], su.find_game(probe.read, probe.base)
    spots = [su.position(probe.read, u) for u in su.units(probe.read, game, su.MONSTER).values() if u.cls == row and u.mode not in su.DEAD]
    assert any(spots), f"no {TARGET} beside the character"
    return min(filter(None, spots), key=lambda at: max(abs(at[0] - x), abs(at[1] - y)))


def _round(ctx, probe, name: str, key: str, inside, outside) -> list[absentee.Hit]:
    x, y = _warp(ctx, probe, MOOR, outside)
    _console(ctx, "cheat setmana 2000", f"cheat mspawn {TARGET},6")
    time.sleep(1)
    ctx.game.key(key)
    time.sleep(0.5)
    mark = len(plugin_log(ctx, PLUGIN))
    ctx.game.click(*aim((x, y), _nearest(ctx, probe, x, y)), button="right")
    time.sleep(0.7)  # the cast animation
    _warp(ctx, probe, TOWN, inside)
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
        _console(ctx, "debug_mode", "cheat god 1", "cheat nogethit 1", "cheat easykill 0", "cheat setmaxmana 2000")
        with UnitProbe.for_slot(ctx.cfg, ctx.slot, layout=DEFAULT_LAYOUT) as probe:
            inside, outside = _gate(ctx, probe)
            return {name: _round(ctx, probe, name, f"f{i + 1}", inside, outside) for i, name in enumerate(SKILLS)}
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
