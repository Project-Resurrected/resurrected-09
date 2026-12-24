"""Game check for shapeshift switching (#32): casting Werebear while a werewolf (and Werewolf while a werebear) goes through
human form, as in 1.09d, instead of switching in one cast as stock D2R does.

1.09d: the cast removes the current form, starts the cast delay and does not morph; a second cast, after the delay, morphs
from human form. Stock D2R switches in the same cast: skills.txt `Param12` ("Allow Instant Direct Transformation") is 1 on
Wearwolf and Wearbear, and D2R's 0x5775b0 then morphs after clearing the old form's states. The merged build sets `Param12`
to 0 on skill rows 223 and 228 (merge/merge_109d.py, docs/research/shapeshift-switch-32.md), which takes D2R's remove-only
branch. The switch cast is the case where the builds differ: after it the character is human in 1.09d and a bear (or a
wolf) in stock D2R, so the check asserts "human" and a stock-D2R bear or wolf fails it.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module shapeshift_checks run shapeshift --slot N

The check makes a new Lord of Destruction Druid `formcheck`, closes the game and edits the save: one point in Werewolf (id 223,
class skill slot 2) and Werebear (228, slot 7) with F1 and F2 bound to them. In Normal it enters the Blood Moor, makes the
character invincible with plenty of mana and casts with the F key and a right click. No plugin takes part: the form is read
from the game's memory (read-only, as pets_checks): the player unit's state bits (shapeshift.py) for the states `wolf` and
`bear`. The sequence, each cast after waiting out the 25-frame cast delay:
  human -> Werewolf: wolf;  Werebear: human (1.09d; stock gives bear);  still human after the delay;  Werebear: bear;
  Werewolf: human (stock gives wolf);  still human;  Werewolf: wolf;  Werewolf again: human (revert, the same in both builds).
"""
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
import unit_probe  # noqa: E402
from pets_checks import CAST_AT, DRUID, DRUID_PORTRAIT, FIRST_DRUID_SKILL, HOTKEYS  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from unit_probe import UnitProbe  # noqa: E402

CHAR = "formcheck"
LOCAL_ID = 1           # the local player's unit id
UNIT_STATS = 0x88      # unit -> StatListEx (rva 0x34b870)
STATE_BITS = 0xaf0     # StatListEx -> state dword array (UnitHasState, rva 0x2f6220)
STATE_DWORDS = 16      # (511 + 31) >> 5 blocks; only the first five are used
LOCK = 3.0             # seconds between casts: the cast delay is 25 frames (1 s)
SETTLE = 0.6           # seconds for a form change to reach the client before it is read
CAST_WAIT = 4.0        # seconds a cast has to take effect
KEYS = {ss.WEREWOLF_SKILL: "f1", ss.WEREBEAR_SKILL: "f2"}


def _give_skills(ctx) -> None:
    """With the game closed: one skill level in Werewolf and Werebear, F1 and F2 on them."""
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


def _state_names(ctx) -> dict[int, str]:
    """states.txt record number -> Id, from the installed mod: the two form rows must be where shapeshift.py has them."""
    path = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel" / "states.txt"
    return {n: line.split("\t")[0] for n, line in enumerate(path.read_text("latin-1").split("\n")[1:]) if line}


def _players(probe) -> list[dict]:
    """Every player-type unit in the client's table with its stat list's state dwords."""
    found = []
    for unit in struct.unpack(f"<{unit_probe.BUCKETS}Q", probe.read(unit_probe.table_address(probe.base, unit_probe.PLAYER),
                                                                      unit_probe.BUCKETS * 8)):
        for _ in range(unit_probe.MAX_LIST):
            if not unit:
                break
            kind, cls, uid, mode = struct.unpack("<IIII", probe.read(unit, 16))
            stats = struct.unpack("<Q", probe.read(unit + UNIT_STATS, 8))[0]
            if kind == unit_probe.PLAYER and stats:
                dwords = list(struct.unpack(f"<{STATE_DWORDS}I", probe.read(stats + STATE_BITS, 4 * STATE_DWORDS)))
                found.append({"unit": hex(unit), "id": uid, "class": cls, "mode": mode, "form": ss.form(dwords)})
            unit = struct.unpack("<Q", probe.read(unit + unit_probe.UNIT_NEXT, 8))[0]
    return found


def _form(probe) -> str:
    """The local player's form, from the client's state bits for `wolf` and `bear`. The client table holds four Druid units
    (run pr32b: ids 1 to 4, only id 1 in a mode other than 0, the others stayed human while id 1 changed); the local player is
    unit id 1."""
    me = [u for u in _players(probe) if u["id"] == LOCAL_ID and u["class"] == DRUID]
    assert len(me) == 1, f"want one Druid unit with id {LOCAL_ID} on the client: {_players(probe)}"
    return me[0]["form"]


def _cast(ctx, skill: int) -> None:
    ctx.game.console("cheat setmana 500")
    ctx.game.key(KEYS[skill])
    time.sleep(0.5)
    ctx.game.click(*CAST_AT, button="right")


def _wait_form(probe, pred, seconds: float) -> str:
    end = time.monotonic() + seconds
    while True:
        now = _form(probe)
        if pred(now) or time.monotonic() > end:
            return now
        time.sleep(0.1)


def _step(ctx, probe, trail: list[str], label: str, skill: int, before: str, want: str) -> str:
    """One cast of `skill` from the form `before`; asserts the form the cast leads to is `want` and stays so."""
    assert _form(probe) == before, f"{label}: the form before the cast is {_form(probe)}, want {before}"
    _cast(ctx, skill)
    after = _wait_form(probe, lambda f: f != before, CAST_WAIT)
    time.sleep(SETTLE)  # a stock-D2R switch removes the old form and sets the new one in the same cast: give it a moment
    after = _form(probe)
    ctx.shot(label)
    assert after == want, (f"{label}: cast {skill} from {before} gives {after}, 1.09d gives {want}"
                           + (f" (stock D2R gives {ss.d2r(before, skill)})" if after == ss.d2r(before, skill) != want else ""))
    time.sleep(LOCK)
    assert _form(probe) == want, f"{label}: the form changed again to {_form(probe)} with no cast, want it to stay {want}"
    trail.append(f"{before}+{ss.FORM_OF_SKILL[skill]} cast -> {after}")
    return after


@check("shapeshift", tags=["shapeshift", "game"])
def shapeshift(ctx):
    """Werewolf to Werebear and back go through human form; a cast of the form you are in reverts."""
    for n, name in ((ss.WOLF, "wolf"), (ss.BEAR, "bear")):
        got = _state_names(ctx).get(n)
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
    with UnitProbe.for_slot(ctx.cfg, ctx.slot) as probe:
        ctx.log(f"player units on the client: {_players(probe)}")
    wolf, bear = ss.WEREWOLF_SKILL, ss.WEREBEAR_SKILL
    trail: list[str] = []
    try:
        with UnitProbe.for_slot(ctx.cfg, ctx.slot) as probe:
            _step(ctx, probe, trail, "1-wolf", wolf, ss.HUMAN, "wolf")
            _step(ctx, probe, trail, "2-wolf-to-bear", bear, "wolf", ss.classic("wolf", bear))
            _step(ctx, probe, trail, "3-bear-second-cast", bear, ss.HUMAN, "bear")
            _step(ctx, probe, trail, "4-bear-to-wolf", wolf, "bear", ss.classic("bear", wolf))
            _step(ctx, probe, trail, "5-wolf-second-cast", wolf, ss.HUMAN, "wolf")
            _step(ctx, probe, trail, "6-wolf-revert", wolf, "wolf", ss.classic("wolf", wolf))
    finally:
        _save_log(ctx)
    return "; ".join(trail)


def _save_log(ctx) -> None:
    import shutil
    path = os.path.join(ctx.cfg.mod_dir(ctx.slot), "d2rloader", "logs", f"{PLUGIN}.log")
    os.makedirs(ctx.run_dir, exist_ok=True)
    if os.path.isfile(path):
        shutil.copyfile(path, os.path.join(ctx.run_dir, f"{PLUGIN}.log"))
