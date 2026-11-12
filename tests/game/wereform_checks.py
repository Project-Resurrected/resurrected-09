"""Game check for the were-form attack speed (#31): a Druid in Werewolf and Werebear form attacks at 1.09d's speed, and the rate cap is
1.09d's 175, not D2R's 250.

1.09d: speed = ((W << 8) / N) * R / 100 with N the Druid's attack frames with the swing weapon (its stat 0x44 and 93 in N; 19 with
empty hands), R the rate clamped to 15..175. D2R 3.3: Q = R * DS / 100, speed = W * Q / DF, R clamped to 15..250. 09-rules' wereform part
(wereform.cpp) replaces the ratio block and lowers the cap byte; its `wftrace` off-word logs every were-form speed, and `wfbaseline` makes
it return D2R's own value at cap 250. The two runs differ where this check looks: R above 175 (the cap) and empty hands (N 19, not D2R's DF).

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module wereform_checks run wereform --slot N
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module wereform_checks run wereform-baseline --slot N
    the same judgement with the part's `wfbaseline` off-word: this run must FAIL (it shows the check can tell the two apart).

The check closes the game, turns on `wftrace` (and `wfbaseline` in wereform-baseline) in the 09-rules off-file, makes a new Lord of
Destruction Druid `wfcheck`, closes the game and edits the save (one point in Werewolf and Werebear, 20 in Shape Shifting so the form outlasts the check, F1 and F2 on them), enters the Blood
Moor, then in each stage shift-clicks (an attack in place) around the character: Werewolf with the starting weapon, Werewolf with +500
faster attack rate (R reaches the cap), Werewolf with empty hands, Werebear with empty hands. Every trace line is judged by wereform.verify
against 1.09d's rule, whatever the line says about being a baseline.
"""
import math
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
from shapeshift_checks import LOCAL_ID, _players  # noqa: E402
from unit_probe import UnitProbe  # noqa: E402
import wereform as wf  # noqa: E402
from pets_checks import CAST_AT, DRUID, DRUID_PORTRAIT, FIRST_DRUID_SKILL, HOTKEYS  # noqa: E402
from skeleton_checks import PLAY, PLUGIN, _plugin_log  # noqa: E402

CHAR = "wfcheck"  # letters only; deleted and made again on every run
WEREWOLF, WEREBEAR = 223, 228
KEYS = ((WEREWOLF, "f1"), (WEREBEAR, "f2"))
PLAYER = (0.5, 0.45)
WANT = 6  # trace lines wanted per stage
MAX_ROUNDS = 8
LOCK = 3.0  # the cast delay is 25 frames
MAX_LIFE = 100000


def _give_skills(ctx) -> None:
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)  # an extended save: 16-bit stat ids
    assert s.data[0x18] == DRUID, f"{CHAR} is class {s.data[0x18]}, want a Druid ({DRUID})"
    for i, (skill, _key) in enumerate(KEYS):
        s.set_class_skill(skill - FIRST_DRUID_SKILL, 1)
        s.data[HOTKEYS + 4 * i:HOTKEYS + 4 * i + 4] = skill.to_bytes(4, "little")
    s.set_class_skill(SHAPE_SHIFTING - FIRST_DRUID_SKILL, 20)
    s.save()
    got = s.class_skills()
    assert all(got[skill - FIRST_DRUID_SKILL] == 1 for skill, _k in KEYS), got.hex()
    assert got[SHAPE_SHIFTING - FIRST_DRUID_SKILL] == 20, got.hex()


def _cast(ctx, key: str) -> None:
    ctx.game.console("cheat setmana 500")
    ctx.game.key(key)
    time.sleep(0.5)
    ctx.game.click(*CAST_AT, button="right")
    time.sleep(LOCK)


SHAPE_SHIFTING = 224  # its points lengthen the form: ln12 = 1000 + 19 * 500 frames at level 20 (7.7 min); with none the form lasts 40 s
ATTACK_MODES = (7, 8)  # the were-form attack modes; only their trace lines count
NEUTRAL = 1


def _me(probe) -> dict:
    me = [u for u in _players(probe) if u["id"] == LOCAL_ID and u["class"] == DRUID]
    assert len(me) == 1, f"want one local Druid unit on the client: {_players(probe)}"
    return me[0]


def _be(ctx, probe, key: str, want: str) -> None:
    """Casts with `key` until the client's state bits say the local Druid is in the form `want` (from the other form it takes two casts)."""
    for _ in range(5):
        if _me(probe)["form"] == want:
            return
        _cast(ctx, key)
    ctx.shot(f"no-{want}")
    raise AssertionError(f"the Druid is not a {want} after 5 casts with {key}")


def _swing(ctx, probe) -> None:
    """Shift-clicks (an attack in place) around the character, each one only from the neutral mode so that it starts a new swing (a
    click during a swing does not run the mode init again)."""
    hn = ctx.game.need_harness()
    hn.set_mods(["shift"])
    try:
        for k in range(8):
            end = time.monotonic() + 3.0
            while _me(probe)["mode"] != NEUTRAL and time.monotonic() < end:
                time.sleep(0.05)
            a = k * math.pi / 4
            ctx.game.click(PLAYER[0] + 0.02 * math.cos(a), PLAYER[1] + 0.03 * math.sin(a), button="left")
            time.sleep(0.5)
    finally:
        hn.set_mods([])


def _stage(ctx, probe, name: str, key: str, form: str) -> list[dict]:
    """Rounds of (be in the form, spawn a zombie, swing) until WANT mode 7 or 8 trace lines of one unit are logged since the stage began."""
    mark = len(_plugin_log(ctx))
    evs: list[dict] = []
    now = {}
    for _ in range(MAX_ROUNDS):
        _be(ctx, probe, key, form)  # the form can end between rounds
        ctx.game.console(f"cheat stat hitpoints,{MAX_LIFE}")
        ctx.game.console("cheat mspawn zombie1,1")  # a swing at the air logged nothing: one target a round
        time.sleep(2)
        _swing(ctx, probe)
        evs = [e for e in wf.events(_plugin_log(ctx)[mark:]) if e["mode"] in ATTACK_MODES]
        if len(evs) >= WANT:
            break
        now = _me(probe)
    ctx.shot(name)
    reason = ("the form ended" if now.get("form") != form else "in the form, but no swing logged a mode 7/8 line") if now else ""
    assert len(evs) >= WANT, (f"{name}: {len(evs)} mode 7/8 wereform lines after {MAX_ROUNDS} rounds (want {WANT}); last state {now}: {reason}")
    counts: dict[str, int] = {}
    for e in evs:
        counts[e["unit"]] = counts.get(e["unit"], 0) + 1
    unit = max(counts, key=counts.get)
    return [e for e in evs if e["unit"] == unit]


@check("wereform", tags=["wereform", "game"])
def wereform(ctx):
    """Werewolf and Werebear attack speed is 1.09d's, with the 175 cap."""
    return _with_off_words(ctx, False)


@check("wereform-baseline", tags=["wereform-baseline", "game"])
def wereform_baseline(ctx):
    """The same judgement with the part's `wfbaseline` off-word (D2R's own value, cap 250): this check MUST FAIL. It shows that
    `wereform` can tell the two apart."""
    return _with_off_words(ctx, True)


def _with_off_words(ctx, baseline: bool):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " wftrace" + (" wfbaseline" if baseline else ""), encoding="utf-8")
    try:
        return _run(ctx, baseline)
    finally:
        ctx.game.stop()
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx, baseline: bool):
    ctx.ensure_running()
    made = lod_checks.create_save_reload(ctx, CHAR, "druid", class_pos=DRUID_PORTRAIT, class_id=DRUID)
    ctx.log(made)
    ctx.game.stop()
    _give_skills(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(14)
    log = _plugin_log(ctx)
    assert "wereform on:" in log, "09-rules' wereform part is not on (image or bytes?)"
    assert ("left at 0xfa" in log) == baseline, f"the cap byte state does not match the run (baseline {baseline})"
    for cmd in ("debug_mode", "cheat god 1", f"cheat stat maxhp,{MAX_LIFE}", "cheat setmaxmana 500", "cheat stat level,30", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    time.sleep(4)
    ctx.shot("blood-moor")
    stages: dict[str, list[dict]] = {}

    with UnitProbe.for_slot(ctx.cfg, ctx.slot) as probe:
        stages["wolf-start-weapon"] = _stage(ctx, probe, "wolf-start-weapon", "f1", "wolf")

        assert ctx.game.console("cheat stat item_fasterattackrate,500"), "console refused the faster attack rate stat"
        time.sleep(1)
        stages["wolf-ias"] = _stage(ctx, probe, "wolf-ias", "f1", "wolf")

        assert ctx.game.console("cheat clearinventory"), "console refused clearinventory"
        time.sleep(1.5)
        stages["wolf-fists"] = _stage(ctx, probe, "wolf-fists", "f1", "wolf")

        stages["bear-fists"] = _stage(ctx, probe, "bear-fists", "f2", "bear")

    everything = [e for evs in stages.values() for e in evs]
    summary = {k: sorted({(e["W"], e["R"], e["N"], e["out"], e["d2r"], e["prevrate"]) for e in v}) for k, v in stages.items()}
    ctx.log(f"stages (W, R, N, out, d2r, prevrate): {summary}")
    # The 1.09d rule, whatever the lines say about being a baseline: this is what fails when the part is off.
    wf.verify(everything, True, marker=False)
    assert any(e["R"] == wf.CAP_1_09D for e in stages["wolf-ias"]), f"wolf-ias: R never reached the cap {wf.CAP_1_09D}: {summary['wolf-ias']}"
    assert any(not e["weapon"] and e["out"] != e["d2r"] for e in stages["wolf-fists"]), "wolf-fists: no empty-hand line differs from D2R"
    assert len({e["W"] for e in everything}) == 2, f"want both forms (two W values), got {sorted({e['W'] for e in everything})}"
    assert not any(e["baseline"] for e in everything) or baseline
    return f"{len(everything)} lines judged by the 1.09d rule; {summary}"
