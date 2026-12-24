"""Game check for the wolf-family summons (#43): Summon Spirit Wolf, Summon Fenris and Summon Grizzly keep one type at a
time, as 1.09d does. 1.09d's three handlers each kill the other two types' pets right after making their own; D2R does
it through the `group` column of pettype.txt, which is blank on every stock row. patches/43-pet-groups.json gives the
three rows group 1, so D2R's add (0x501550) removes the pets of the other two types.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module pets_checks run pets --slot N

The check makes a new Lord of Destruction Druid `petcheck` (the create screen's seventh portrait), closes the game and
edits the save: one point in each of the three skills (class skill slots 6, 16 and 26 of skill ids 227, 237 and 247) and
F1-F3 bound to them. In Normal it enters the Blood Moor, raises max mana (the pool is refilled before each cast) and casts
with the F key and a right click. The client's units are read from the game's memory (unit_probe.py, read-only): the pets are
counted by their monstats row (spiritwolf, fenris, druidbear, found by Id in the installed monstats.txt). After each
summon the new type must be out and each other type gone; Spirit Wolf, then Fenris, then Grizzly.
"""
import os
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit import saves  # noqa: E402
from modkit.tsv import Table  # noqa: E402

import lod_checks  # noqa: E402
import menu_layout as ml  # noqa: E402
import skeleton_checks  # noqa: E402,F401  (puts the toolkit on sys.path)
from menu_layout import PLAY  # noqa: E402
from unit_probe import MONSTER, UnitProbe  # noqa: E402

CHAR = "petcheck"
DRUID = 5  # the class byte of the save (0x18): Amazon 0, Sorceress 1, Necromancer 2, Paladin 3, Barbarian 4, Druid 5, Assassin 6
DRUID_PORTRAIT = (0.805, 0.46)  # the seventh portrait on the create screen (Amazon, Assassin, Necromancer, Barbarian, Paladin, Sorceress, Druid)
FIRST_DRUID_SKILL = 221  # class skill slot = skill id - 221 (Raven is 221)
HOTKEYS = 0x28  # F1-F16 in the save: u32 skill ids
# (skill id, F key, monstats Id of the pet it makes)
SUMMONS = ((227, "f1", "spiritwolf"), (237, "f2", "fenris"), (247, "f3", "druidbear"))
SKILL_LEVEL = 3
CAST_AT = (0.56, 0.5)  # a right click here, next to the character (0.5, 0.45)
SETTLE = 12.0  # seconds for the old pets to go after the new one is out
CASTS = 4


def _monstats_rows(ctx) -> dict[str, int]:
    """monstats Id -> class id (the number the client holds the monster by), from the installed mod's table. The class
    is the record number without the `Expansion` separator row (Putriddefiler1 is class 546 on record 547)."""
    path = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel" / "monstats.txt"
    rows, n = {}, 0
    for line in path.read_text("latin-1").split("\n")[1:]:
        name = line.split("\t")[0].lower()
        if not name or name == "expansion":
            continue
        rows.setdefault(name, n)
        n += 1
    return rows


def _give_skills(ctx) -> None:
    """With the game closed: one skill level in each wolf-family summon and F1-F3 on them."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)  # an extended save: 16-bit stat ids
    assert s.data[0x18] == DRUID, f"{CHAR} is class {s.data[0x18]}, want a Druid ({DRUID})"
    for i, (skill, _key, _pet) in enumerate(SUMMONS):
        s.set_class_skill(skill - FIRST_DRUID_SKILL, SKILL_LEVEL)
        s.data[HOTKEYS + 4 * i:HOTKEYS + 4 * i + 4] = skill.to_bytes(4, "little")
    s.save()
    got = s.class_skills()
    assert all(got[skill - FIRST_DRUID_SKILL] == SKILL_LEVEL for skill, _k, _p in SUMMONS), got.hex()


def _count(probe, rows: dict[str, int]) -> dict[str, int]:
    alive = list(probe.units(MONSTER).values())
    return {pet: alive.count(rows[pet]) for _s, _k, pet in SUMMONS}


def _cast(ctx, probe, rows, key: str, pet: str) -> dict[str, int]:
    """Select the skill with its F key, right-click until the pet is out; the counts then."""
    for _ in range(CASTS):
        ctx.game.console("cheat setmana 500")  # `god` did not keep the mana up: Grizzly said "Not enough mana"
        ctx.game.key(key)
        time.sleep(0.5)
        ctx.game.click(*CAST_AT, button="right")
        time.sleep(2.5)
        counts = _count(probe, rows)
        if counts[pet] > 0:
            return counts
    ctx.shot(f"no-{pet}")
    raise AssertionError(f"no {pet} out after {CASTS} casts with {key}: {counts}; client monster classes "
                         f"{sorted(set(probe.units(MONSTER).values()))}")


@check("wolf-family-cull", tags=["pets", "game"])
def wolf_family_cull(ctx):
    """Each of Summon Spirit Wolf, Summon Fenris and Summon Grizzly, in that order, removes the pets of the other two."""
    rows = _monstats_rows(ctx)
    for _s, _k, pet in SUMMONS:
        assert pet in rows, f"no monstats row {pet!r} in the installed build"
    ctx.ensure_running()  # create_save_reload wants the harness first, then restarts the game itself
    made = lod_checks.create_save_reload(ctx, CHAR, "druid", class_pos=DRUID_PORTRAIT, class_id=DRUID)
    ctx.log(made)
    ctx.game.stop()
    _give_skills(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(14)
    ctx.shot("entered")
    for cmd in ("debug_mode", "cheat god 1", "cheat nogethit 1", "cheat setmaxmana 500", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    time.sleep(4)
    ctx.shot("blood-moor")
    seen = []
    with UnitProbe.for_slot(ctx.cfg, ctx.slot) as probe:
        before = _count(probe, rows)
        assert not any(before.values()), f"pets out before the first cast: {before}"
        for n, (skill, key, pet) in enumerate(SUMMONS):
            if n:  # the cull needs the last type to be out before this cast
                prev = SUMMONS[n - 1][2]
                assert _count(probe, rows)[prev] > 0, f"{prev} is not out before the {pet} cast"
            counts = _cast(ctx, probe, rows, key, pet)
            others = [p for _s, _k, p in SUMMONS if p != pet]
            # the other types' pets are removed when the new one is added: allow the removal a moment
            deadline = time.monotonic() + SETTLE
            while any(counts[p] for p in others) and time.monotonic() < deadline:
                time.sleep(1.0)
                counts = _count(probe, rows)
            ctx.shot(f"after-{pet}")
            seen.append(f"{pet} {counts[pet]} {'/'.join(f'{p} {counts[p]}' for p in others)}")
            assert counts[pet] > 0, f"{pet} gone again after skill {skill}: {counts}"
            assert not any(counts[p] for p in others), (
                f"skill {skill} made {pet} but pets of {[p for p in others if counts[p]]} are still out: {counts}")
    return "; ".join(seen)
