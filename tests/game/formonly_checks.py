"""Game check for the form-only Druid skills (#188): Feral Rage works in werewolf form only and Maul in werebear form only.

1.09d's skills.txt `State1`..`State3` on these skills are form codes (1 wolf, 2 bear). The merge once read them as states.txt
row numbers, so the merged rows needed the freeze or poison state (`restrict` 2 asks for one of the listed states on the
caster) and the skills could not be used in a form at all. the toolkit's from_109d.py now writes the form's state (`wolf`, `bear`).

Run in a slot you locked (docs/game-checks.md):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module formonly_checks run formonly --slot N

The check makes a new Lord of Destruction Druid `formonly`, closes the game and edits the save: one point in Werewolf (223),
Werebear (228), Feral Rage (232) and Maul (233) on F1 to F4. In Normal it enters the Blood Moor, makes the character invincible
with plenty of mana, spawns zombies around the standing character (`cheat mspawn zombie1,6`) and shift-attacks around it with the
skill. No plugin takes part: the client's state bits of the local player are read from the game's memory (read-only, as
shapeshift_checks): the form (`wolf`, `bear`) and the state each skill puts on the caster when it works (`feralrage`, `maul`).
Each attempt is a few rounds of attacks with the skill selected; the skill worked when its state shows. Order:
  human: Feral Rage and Maul give no state;
  wolf:  Feral Rage gives `feralrage`, Maul gives none;
  human again (Werewolf recast): no `feralrage` is left;
  bear:  Maul gives `maul`, Feral Rage gives none.
A form ends by itself about 40 s after it was cast (run i188), so the skill that should work is tried first.
"""
import math
import os
import struct
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit import saves  # noqa: E402
from modkit.tsv import Table  # noqa: E402

import lod_checks  # noqa: E402
import shapeshift as ss  # noqa: E402
import shapeshift_checks as sc  # noqa: E402
import unit_probe  # noqa: E402
from pets_checks import DRUID, DRUID_PORTRAIT, FIRST_DRUID_SKILL, HOTKEYS  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from unit_probe import UnitProbe  # noqa: E402

CHAR = "formonly"
PLAYER = (0.5, 0.45)  # the character on screen
KEYS = {ss.WEREWOLF_SKILL: "f1", ss.WEREBEAR_SKILL: "f2", ss.FERAL_RAGE_SKILL: "f3", ss.MAUL_SKILL: "f4"}
ROUNDS = 2         # attack rounds of an attempt that is expected to give no state
SPAWN = "cheat mspawn zombie1,6"
LOCK = 3.0         # seconds between form casts: the cast delay is 25 frames
FORM_SINCE = [time.monotonic()]  # when the current form was last entered (a note for a failure message)


def _give_skills(ctx) -> None:
    """With the game closed: one skill level in each of the four skills, F1 to F4 on them."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)  # an extended save: 16-bit stat ids
    assert s.data[0x18] == DRUID, f"{CHAR} is class {s.data[0x18]}, want a Druid ({DRUID})"
    for i, skill in enumerate(KEYS):
        s.set_class_skill(skill - FIRST_DRUID_SKILL, 1)
        s.data[HOTKEYS + 4 * i:HOTKEYS + 4 * i + 4] = skill.to_bytes(4, "little")
    s.save()
    got = s.class_skills()
    assert all(got[skill - FIRST_DRUID_SKILL] == 1 for skill in KEYS), got.hex()


def _states(ctx) -> dict[int, str]:
    return sc._state_names(ctx)


def _dwords(probe) -> list[int]:
    """The state dwords of the local player's unit (id 1, a Druid) on the client."""
    for unit in struct.unpack(f"<{unit_probe.BUCKETS}Q", probe.read(unit_probe.table_address(probe.base, unit_probe.PLAYER),
                                                                      unit_probe.BUCKETS * 8)):
        for _ in range(unit_probe.MAX_LIST):
            if not unit:
                break
            kind, cls, uid, _mode = struct.unpack("<IIII", probe.read(unit, 16))
            stats = struct.unpack("<Q", probe.read(unit + sc.UNIT_STATS, 8))[0]
            if kind == unit_probe.PLAYER and uid == sc.LOCAL_ID and cls == DRUID and stats:
                return list(struct.unpack(f"<{sc.STATE_DWORDS}I", probe.read(stats + sc.STATE_BITS, 4 * sc.STATE_DWORDS)))
            unit = struct.unpack("<Q", probe.read(unit + unit_probe.UNIT_NEXT, 8))[0]
    raise AssertionError("no local Druid unit on the client")


def _form(probe) -> str:
    return ss.form(_dwords(probe))


def _has(probe, state: int) -> bool:
    return ss.has_state(_dwords(probe), state)


def _round(ctx, skill: int, probe, state: int, form: str) -> bool:
    """One lap of shift-attacks around the character with `skill` selected; whether `state` showed during it."""
    ctx.game.console("cheat setmana 500")
    ctx.game.key(KEYS[skill])
    time.sleep(0.5)
    hn = ctx.game.need_harness()
    seen = False
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a), button="right")
        time.sleep(0.3)
        if _has(probe, state):
            seen = True
            break
        now = _form(probe)
        assert now == form, (f"the form changed from {form} to {now} at click {k} of a round with skill {skill}, "
                             f"{time.monotonic() - FORM_SINCE[0]:.1f} s after the form was entered")
    hn.set_mods([])
    return seen


def _attempt(ctx, probe, trail: list[str], label: str, skill: int, form: str) -> None:
    """Attack with `skill` in `form`: the state it puts on the caster shows when 1.09d lets the skill be used."""
    state, want = ss.STATE_OF_SKILL[skill], ss.usable(skill, form)
    assert _form(probe) == form, f"{label}: the form is {_form(probe)}, want {form}"
    assert not _has(probe, state), f"{label}: state {state} is set before the attempt"
    ctx.game.console("cheat stat hitpoints,5000")
    ctx.game.console(SPAWN)
    time.sleep(1.5)
    seen = False
    for _ in range(ROUNDS * 2 if want else ROUNDS):
        if _round(ctx, skill, probe, state, form):
            seen = True
            break
        ctx.game.console("cheat stat hitpoints,5000")
        if not want:
            continue
        ctx.game.console(SPAWN)
    ctx.shot(label)
    assert _form(probe) == form, f"{label}: the form changed to {_form(probe)} during the attempt"
    assert seen == want, (f"{label}: skill {skill} in {form} form {'gave' if seen else 'gave no'} state {state}, 1.09d "
                          f"{'gives' if want else 'gives none'}")
    trail.append(f"{form}: skill {skill} {'works' if seen else 'refused'}")


def _form_cast(ctx, probe, skill: int, before: str, want: str) -> None:
    """One cast of a form skill from `before`. A form that has already ended by itself (about 40 s) needs no revert."""
    now = _form(probe)
    if now == want:
        return
    assert now == before, f"cast {skill}: the form is {now}, want {before} before the cast"
    ctx.game.console("cheat setmana 500")
    ctx.game.key(KEYS[skill])
    time.sleep(0.5)
    ctx.game.click(*sc.CAST_AT, button="right")
    end = time.monotonic() + sc.CAST_WAIT
    while _form(probe) != want and time.monotonic() < end:
        time.sleep(0.1)
    time.sleep(sc.SETTLE)
    assert _form(probe) == want, f"cast {skill} from {before} gives {_form(probe)}, want {want}"
    FORM_SINCE[0] = time.monotonic()
    time.sleep(LOCK)


@check("formonly", tags=["shapeshift", "game"])
def formonly(ctx):
    """Feral Rage works as a werewolf and not as a human or a werebear; Maul the other way round."""
    for n, name in ((ss.WOLF, "wolf"), (ss.BEAR, "bear"), (ss.FERAL_RAGE, "feralrage"), (ss.MAUL, "maul")):
        got = _states(ctx).get(n)
        assert got == name, f"states.txt record {n} is {got!r} in the installed build, want {name!r}"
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
    wolf, bear, fr, maul = ss.WEREWOLF_SKILL, ss.WEREBEAR_SKILL, ss.FERAL_RAGE_SKILL, ss.MAUL_SKILL
    trail: list[str] = []
    try:
        with UnitProbe.for_slot(ctx.cfg, ctx.slot) as probe:
            _attempt(ctx, probe, trail, "1-human-feral-rage", fr, ss.HUMAN)
            _attempt(ctx, probe, trail, "2-human-maul", maul, ss.HUMAN)
            _form_cast(ctx, probe, wolf, ss.HUMAN, "wolf")
            _attempt(ctx, probe, trail, "3-wolf-feral-rage", fr, "wolf")  # first: the form lasts about 40 s
            _attempt(ctx, probe, trail, "4-wolf-maul", maul, "wolf")
            _form_cast(ctx, probe, wolf, "wolf", ss.HUMAN)
            assert not _has(probe, ss.FERAL_RAGE), "feralrage is still set after the form ended"
            _form_cast(ctx, probe, bear, ss.HUMAN, "bear")
            _attempt(ctx, probe, trail, "5-bear-maul", maul, "bear")
            _attempt(ctx, probe, trail, "6-bear-feral-rage", fr, "bear")
    finally:
        sc._save_log(ctx)
    return "; ".join(trail)
