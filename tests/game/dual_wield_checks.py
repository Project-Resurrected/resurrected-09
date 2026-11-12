"""Game check for the dual-wield attack rate (#30): a Barbarian with a Hand Axe in the right hand (speed 0) and a Club (speed -10) in
the left gets 1.09d's rate on every attack, not only on the skills D2R sends to its dual-wield step.

1.09d: every attack of a unit holding two weapons runs `v_swing - A + trunc((A + B) / 2)` (A, B the right and left weapon's stat 0x44).
D2R only reaches that step for skills whose weapsel byte (skills.txt, [skill+0x208]) is above 1 (Double Swing, Frenzy, ...); a plain
Attack (weapsel 0) kept its single-hand rate. 09-rules' dualwield part opens that gate (`ja` -> `jmp` at 0x3512a3) and replaces the
average at 0x3513ff.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module dual_wield_checks run dual-wield --slot N

The check closes the game, turns on `dwtrace` in the 09-rules off-file, makes a new Lord of Destruction Barbarian `dwcheck`, closes the
game and edits the save (one point in Double Swing and Frenzy, F1 and F2 on them), enters the Blood Moor in Normal and puts a normal
(white) Club in the left hand in place of the shield (inventory clicks). The setup is requirement-free (#211): no level, strength or
dexterity cheats (a Hand Axe and a Club need none), no magic affix on the Club, and every swing is made in place at Hell zombies
spawned at the character at the start of each round (a shift-click at empty ground made the Barbarian run: runs dw211-r2, r6, dwbis5
and dwbis7 left the Blood Moor, once through the Den of Evil door). God mode keeps the Barbarian alive. 09-rules logs every dual-wield rate: the swinging hand, the used
skill's weapsel and id, A, B, v1, v2, D2R's average, the rate before the step (base), the result and the rate stored in the unit.
  1. plain Attack (left button, shift-click): Attack (mode 7/8, weapsel 0) and Left Hand Swing (mode 15, weapsel 1) lines, each
     `out = v_swing - A + trunc((A + B) / 2)`, and `out` differs from D2R's (`base`) because A and B differ.
  2. `dw-baseline 1`, plain Attack: `out == base == v_swing`, D2R's unchanged rate.
  3. Double Swing (F1, right button, shift-click), baseline: `out == trunc((v1 + v2) / 2)`, D2R's average.
  4. `dw-baseline 0`, Double Swing: mode 18 lines, each the 1.09d rule. No attack line in round 1 fails at once ("no cast"). At least
     one `swing=second` line must carry the rule's value (115), not the average (105): for the first hand the rule's value equals the
     average in this setup, so only a second-hand line tells the rule from D2R. If D2R never reports the second hand for mode 18, the
     stage fails and is not a pass (the deviation rows say so).
  5. Frenzy (F2): the same, in its own window.
A swing counts as a miss only when it is persistent: the unit's last rate line in a burst (lines up to 150 ms apart) is a "no averaging
step" line. A miss followed by a reached line of the same unit in the same burst is the server's equip re-check (0x470ca0), which marks
worn items 0x4000 for one round (run dw211-r3); it is reported, not failed, and it does not mean a lost item or a lost swing.
A second check, `dual-wield-control`, swings Double Swing 15 or more times in one session under `dw-baseline 1`: D2R itself sends
that skill to the step, so if the step stops being reached there, the cause is the session and not the opened gate. When the step is
missed, 09-rules logs the two hand slots (`dualwield: slots:` lines: the item, whether it is usable and a weapon, flags, GUID, and the
inventory's current-weapon GUID).
Both runs are judged by dual_wield.verify, and dual_wield.final_is_function_of_out runs over all lines together: the same (mode, out)
must store the same final rate whether the rule or the baseline made it. The stored rate for plain Attack must be higher under the
rule (the Club is the faster weapon) than in the baseline.
"""
import math
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit import saves  # noqa: E402
from modkit.tsv import Table  # noqa: E402

import dual_wield as dw  # noqa: E402
import game_ctl  # noqa: E402
import lod_checks  # noqa: E402
from skeleton_checks import PLAY, PLUGIN, _plugin_log  # noqa: E402

CHAR = "dwcheck"  # letters only; deleted and made again on every run
BARBARIAN = 4  # the class byte of the save (0x18)
FIRST_BARBARIAN_SKILL = 126  # class skill slot = skill id - 126 (Bash is 126)
HOTKEYS = 0x28  # F1-F16 in the save: u32 skill ids
DOUBLE_SWING, FRENZY = 133, 147
WEAPSEL = 3  # skills.txt weapsel of both
PLAYER = (0.5, 0.45)  # the character on screen
# the inventory (1920x1080, measured on D2R 3.3): the shield in the left hand slot, the first free cell, a free spot for the shield
LEFT_HAND = (0.885, 0.30)
FIRST_CELL = (0.673, 0.60)
SHIELD_SPOT = (0.74, 0.64)
MAX_LIFE = 100000
WANT = 6  # trace lines wanted per stage
ZOMBIES = 3  # Hell zombies (zombie4), spawned at the character at the start of each round: a target for every swing (docs/research/test-spawns.md)
MAX_ROUNDS = 8
# A plain Attack alternates two skills: Attack (skill 0, weapsel 0, mode 7/8, right hand) and Left Hand Swing (skill 5, weapsel 1,
# mode 15, left hand). D2R's gate (weapsel above 1) kept both out of the dual-wield step.
ATTACK_MODES = (7, 8, 15)
ATTACK_WEAPSEL = (0, 1)
SEQUENCE_MODE = 18
# stat 0x44 of the weapons as the trace reports them: the Hand Axe 0, the Club +10 (the faster weapon)
A_STAT, B_STAT = 0, 10


def _give_skills(ctx) -> None:
    """With the game closed: one point in Double Swing and Frenzy, F1 and F2 on them."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)  # an extended save: 16-bit stat ids
    assert s.data[0x18] == BARBARIAN, f"{CHAR} is class {s.data[0x18]}, want a Barbarian ({BARBARIAN})"
    for i, skill in enumerate((DOUBLE_SWING, FRENZY)):
        s.set_class_skill(skill - FIRST_BARBARIAN_SKILL, 1)
        s.data[HOTKEYS + 4 * i:HOTKEYS + 4 * i + 4] = skill.to_bytes(4, "little")
    s.save()
    got = s.class_skills()
    assert all(got[skill - FIRST_BARBARIAN_SKILL] == 1 for skill in (DOUBLE_SWING, FRENZY)), got.hex()


def _equip_club(ctx) -> None:
    """A Club in the left hand in place of the starting shield. The Barbarian already holds a Hand Axe in the right hand."""
    # a plain level-1 Club (a high item level makes a magic one with a level requirement: run dw211-r1 left the Club on the cursor, "I can't
    # use this yet", and the step was never reached); no level/strength/dexterity cheats
    for cmd in ("cheat itemspawnlevel 1", "cheat spawn clb,inv 0"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.8)
    time.sleep(1.5)
    for _ in range(2):
        ctx.game.console("cheat idall")  # an unidentified item cannot be equipped ("I can't use this yet")
        time.sleep(1)
    ctx.game.console("cheat durability 999")  # clamped to the item's maximum: a broken weapon is no weapon to the rate function
    time.sleep(1)
    ctx.game.key("i")
    time.sleep(1.5)
    ctx.game.click(*FIRST_CELL, move_only=True)  # the tooltip: names the requirement or the broken state if the Club is shown red
    time.sleep(1)
    ctx.shot("inventory-before")
    ctx.game.click(*LEFT_HAND)  # the shield onto the cursor
    time.sleep(0.8)
    ctx.game.click(*SHIELD_SPOT)  # down into the inventory
    time.sleep(0.8)
    ctx.game.click(*FIRST_CELL)  # the club onto the cursor
    time.sleep(0.8)
    ctx.game.click(*LEFT_HAND)  # into the left hand
    time.sleep(1)
    ctx.game.console("cheat durability 999")  # again with the Club equipped: the cheat may repair only what is worn
    time.sleep(1)
    ctx.shot("inventory-after")
    ctx.game.key("i")
    time.sleep(1)


HOLD_SECONDS = 10  # one round of held swings
REPRESS = 0.4  # seconds between presses of the button, each pass presses it anew


def _ring(ctx, k: int, radius: float = 0.045) -> tuple[int, int]:
    """Client pixels of the k-th of 8 points around the character."""
    w, h = game_ctl.client_size(ctx.game.need_window())
    a = k * math.pi / 4
    return int((PLAYER[0] + radius * math.cos(a)) * w), int((PLAYER[1] + radius * 1.5 * math.sin(a)) * h)


def _swing(ctx, button: str) -> None:
    """One round of shift plus the button held, the cursor going round the character: an attack in place at the air (no target,
    so nothing dies and there is no XP or durability loss). The button goes down anew on every pass: one press, or a held button,
    started a single swing in a minute (interrupt_checks)."""
    hn = ctx.game.need_harness()
    hwnd = ctx.game.need_window()
    hn.activate()
    hn.set_mods(["shift"])
    shift = 4  # MK_SHIFT in the mouse messages' wParam
    bit, down, up = (1, game_ctl.WM_LBUTTONDOWN, game_ctl.WM_LBUTTONUP) if button == "left" else (2, game_ctl.WM_RBUTTONDOWN, game_ctl.WM_RBUTTONUP)

    def lp(xy):
        return ((xy[1] & 0xFFFF) << 16) | (xy[0] & 0xFFFF)

    # Shift goes to the game through the harness block, and also as a key message and in the mouse messages' wParam.
    game_ctl.post(hwnd, game_ctl.WM_KEYDOWN, game_ctl.VK["shift"], game_ctl.key_lparam(game_ctl.VK["shift"], False, False))
    xy = _ring(ctx, 0)
    hn.move(*xy)
    game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, shift, lp(xy))
    time.sleep(0.3)
    start, k, last_move, n = time.monotonic(), 0, 0.0, 0
    try:
        hn.buttons(bit)
        game_ctl.post(hwnd, down, bit | shift, lp(xy))
        while time.monotonic() - start < HOLD_SECONDS:
            if time.monotonic() - last_move > 1.5:
                xy = _ring(ctx, k)
                hn.move(*xy)
                game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, bit | shift, lp(xy))
                k, last_move = k + 1, time.monotonic()
            n += 1
            # no console traffic while the button is held (#211): life and mana are topped up once per round, before the hold
            time.sleep(REPRESS)
            hn.set_mods(["shift"])  # a key press elsewhere clears it; without shift a melee skill on the ground only walks
            hn.buttons(0)
            game_ctl.post(hwnd, up, shift, lp(xy))
            time.sleep(0.05)
            hn.buttons(bit)
            game_ctl.post(hwnd, down, bit | shift, lp(xy))
    finally:
        hn.buttons(0)
        game_ctl.post(hwnd, up, 0, lp(xy))
        game_ctl.post(hwnd, game_ctl.WM_KEYUP, game_ctl.VK["shift"], game_ctl.key_lparam(game_ctl.VK["shift"], False, True))
        hn.set_mods([])


def _lines(ctx, mark: int) -> list[dict]:
    return [e for e in dw.events(_plugin_log(ctx)[mark:]) if e["type"] == 0]


def _miss_report(log: str, mark: int, unit: str | None = None) -> str:
    """The 'no averaging step' count (for `unit` when given) and the last slots line, for a failure message."""
    text = log[mark:]
    misses = [m for m in dw.NO_STEP.findall(text) if unit is None or m[0] == unit]
    slots = [ln for ln in text.splitlines() if "dualwield: slots:" in ln]
    return f"{len(misses)} 'no averaging step' lines" + (f"; last slots line: {slots[-1].strip()}" if slots else "")


def _main_unit_lines(evs: list[dict]) -> list[dict]:
    """The lines of the unit with most lines (the character is two type 0 units in the game)."""
    counts: dict[str, int] = {}
    for e in evs:
        counts[e["unit"]] = counts.get(e["unit"], 0) + 1
    if not counts:
        return []
    unit = max(counts, key=counts.get)
    return [e for e in evs if e["unit"] == unit]


def _main_unit_swings(evs: list[dict]) -> int:
    """The swings of the unit that carries nearly every line (the character is two type 0 units in the game)."""
    units = {e["unit"] for e in evs}
    return max((dw.swing_count(evs, u) for u in units), default=0)


def _stage(ctx, name: str, button: str, modes: tuple[int, ...], wss: tuple[int, ...], want: int = WANT, skill_key: str | None = None,
           second_hand: bool = False, swings: int = 0) -> list[dict]:
    """Swings until `want` trace lines of the player with one of `modes` and a weapsel in `wss` are logged; returns those lines.

    Round 1 that logs no attack line at all (reached or missed, any unit of type 0) fails at once: "no cast".
    With `second_hand`, rounds go on until at least one swing=second line carries the rule's value for the second hand (not the
    average, which the first hand's rule value equals in this setup), and the stage fails if none does.
    With `swings`, rounds go on until the main unit has that many swings (bursts of lines), not lines: one swing is two to five lines."""
    mark = len(_plugin_log(ctx))
    evs: list[dict] = []
    for rnd in range(MAX_ROUNDS):
        if skill_key:
            ctx.game.key(skill_key)  # the skill on the right button again each round: run dw211-r2 lost the casting in its fourth stage
            time.sleep(0.5)
        # Life, mana and the round's targets, once per round and never while the button is held. Without a monster next to the
        # character a shift-click on the ground made it run (runs dw211-r2, r6, dwbis5, dwbis7): it left the Blood Moor, once through the
        # Den of Evil door (a loading screen, the unit made anew, an empty inventory for a moment, 'no averaging step'), and the
        # Fallen came. Zombies spawned at the character give every swing a target, so it stays where it is.
        # The left button (plain Attack) is left as it was in runs dw211-r2 and r6, which swung 36 lines: with zombies beside the character
        # runs dw211-dw9 and dw10 swung twice in ten seconds and not at all (the left click on the ground is not the right button's cast).
        cmds = [f"cheat stat hitpoints,{MAX_LIFE}", "cheat setmana 1000"]
        if button == "right":
            cmds.append(f"cheat mspawn zombie4,{ZOMBIES}")
        for cmd in cmds:
            ctx.game.console(cmd)
        time.sleep(2)
        _swing(ctx, button)
        if rnd < 2:
            ctx.shot(f"{name}-round{rnd + 1}")
        evs = _lines(ctx, mark)
        if rnd == 0:
            text = _plugin_log(ctx)[mark:]
            tried = [e for e in evs if e["mode"] in modes] + [m for m in dw.NO_STEP.findall(text) if m[1] == "0" and int(m[2]) in modes]
            assert tried, (f"{name}: no cast: round 1 logged no attack line (modes {modes}) of a type 0 unit, reached or missed "
                           f"(mode, weapsel) seen: {sorted({(e['mode'], e['ws']) for e in evs})}; see {name}-round1")
        got_now = [e for e in evs if e["mode"] in modes and e["ws"] in wss]
        main_now = _main_unit_lines(got_now)  # the lines of the unit that carries most: the other type 0 unit's few lines must not end the rounds
        if len(main_now) >= want and _main_unit_swings(got_now) >= swings and (not second_hand or dw.second_hand_rule_lines(main_now)):
            break
    ctx.shot(name)
    got = [e for e in evs if e["mode"] in modes and e["ws"] in wss]
    modes_seen = sorted({(e["mode"], e["ws"]) for e in evs})
    assert len(got) >= want, (f"{name}: {len(got)} dualwield lines with mode {modes} and weapsel {wss} after {MAX_ROUNDS} rounds "
                             f"(want {want}); (mode, weapsel) seen: {modes_seen}; {_miss_report(_plugin_log(ctx), mark)}")
    # The character is two type 0 units in the game; the one that carries nearly every swing is the one judged. A swing of that unit
    # that skipped the step ('no averaging step') is a miss.
    counts: dict[str, int] = {}
    for e in got:
        counts[e["unit"]] = counts.get(e["unit"], 0) + 1
    unit = max(counts, key=counts.get)
    got = [e for e in got if e["unit"] == unit]
    assert len(got) >= want, f"{name}: only {len(got)} lines for the main unit {unit} (units {counts}); {_miss_report(_plugin_log(ctx), mark, unit)}"
    assert dw.swing_count(got, unit) >= swings, (f"{name}: only {dw.swing_count(got, unit)} swings of the main unit {unit} after {MAX_ROUNDS} "
                                                 f"rounds (want {swings}; {len(got)} lines)")
    # A miss counts only when it is persistent: the last rate line of its burst for the unit (lines up to 150 ms apart) is a miss. A miss
    # followed by a reached line in the same burst is the server's equip re-check (0x470ca0) marking worn items 0x4000 for one round
    # (run dw211-r3): reported, not failed.
    persistent, transient = dw.burst_misses(_plugin_log(ctx)[mark:], unit)
    if transient:
        ctx.log(f"{name}: {len(transient)} transient misses of unit {unit} (a reached line followed in the same burst), not failed")
    assert not persistent, (f"{name}: {len(persistent)} persistent misses of unit {unit} among {len(got)} lines that reached the step, "
                            f"{_miss_report(_plugin_log(ctx), mark, unit)}")
    if second_hand:
        rule = dw.second_hand_rule_lines(got)
        assert rule, (f"{name}: no swing=second line with the rule's value ({sorted({(e['swing'], e['out'], e['avg']) for e in got})} "
                      f"as (swing, out, avg)): D2R never reported the second hand for mode {modes}, so the rule cannot be told from D2R's "
                      f"average in this setup; not a pass")
    return got


def _the_weapons(name: str, evs: list[dict]) -> None:
    for e in evs:
        assert (e["A"], e["B"]) == (A_STAT, B_STAT), (
            f"{name}: line {e['n']} has A={e['A']} B={e['B']}, want the Hand Axe ({A_STAT}) and the Club ({B_STAT}): "
            f"was the club equipped?")


def _with_trace(ctx, run):
    """Turns `dwtrace` on in the 09-rules off-file around `run(ctx)` and puts the file back."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " dwtrace", encoding="utf-8")
    try:
        return run(ctx)
    finally:
        ctx.game.stop()
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


@check("dual-wield", tags=["dual-wield", "game"])
def dual_wield_rate(ctx):
    """Every attack of a dual-wielding Barbarian runs 1.09d's rate (plain Attack, Double Swing, Frenzy); the baseline is D2R's."""
    return _with_trace(ctx, _run)


CONTROL_SWINGS = 15  # swings (bursts of lines), not lines
SEQUENCE_SWINGS = 15


@check("dual-wield-control", tags=["dual-wield", "game"])
def dual_wield_control(ctx):
    """Control for the session effect (#211): Double Swing, which D2R itself sends to the step, CONTROL_SWINGS or more times in one
    session under `dw-baseline 1`. Every one must reach the step; if some do not, the step stopping is the session or the test state,
    not the opened gate (the failure message carries the slot lines)."""
    return _with_trace(ctx, _control)


@check("dual-wield-sequence", tags=["dual-wield", "game"])
def dual_wield_sequence(ctx):
    """Double Swing and Frenzy (mode 18) under the rule, without the plain-attack stages (#211). What it proves: every swing of the main
    unit reaches the step (none missed) and carries the rule's value for the hand D2R reports. What it cannot prove: the rule's value
    for the second hand, because D2R reports swing=first for every mode 18 line (the hand chooser runs at frame 0); `dual-wield` keeps
    that requirement."""
    return _with_trace(ctx, _sequence)


def _sequence(ctx):
    _setup(ctx)
    assert ctx.game.console("dw-baseline 0"), "console refused dw-baseline"
    out = []
    for key, name in (("f1", "double-swing"), ("f2", "frenzy")):
        ctx.game.key(key)
        time.sleep(1)
        got = _stage(ctx, name, "right", (SEQUENCE_MODE,), (WEAPSEL,), skill_key=key, swings=SEQUENCE_SWINGS)
        _the_weapons(name, got)
        dw.verify(got, True)
        assert all(e["out"] == dw.classic(e["v1"] if e["swing"] == "first" else e["v2"], e["A"], e["B"]) for e in got), (
            f"{name}: out is not the rule's value for the reported hand")
        out.append((name, got, {e["swing"] for e in got}, {e["skill"] for e in got}))
    assert out[0][3] == {DOUBLE_SWING} and out[1][3] == {FRENZY}, f"used skill ids: {[o[3] for o in out]}"
    unit = {n: dw.swing_count(g, max({e['unit'] for e in g}, key=lambda u: sum(1 for e in g if e['unit'] == u))) for n, g, _, _ in out}
    return "; ".join(f"{n}: {len(g)} lines, {unit[n]} swings of the main unit, hands reported {sorted(h)}, out = the rule, none missed"
                     for n, g, h, _ in out)


def _setup(ctx) -> None:
    """A new Barbarian in the Blood Moor holding a Hand Axe and a normal Club, with the trace on."""
    ctx.ensure_running()
    made = lod_checks.create_save_reload(ctx, CHAR, "barbarian")
    ctx.log(made)
    ctx.game.stop()
    _give_skills(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(14)
    log = _plugin_log(ctx)
    assert "dualwield: trace on" in log, "09-rules' dualwield part did not read dwtrace from its off-file"
    assert "dualwield on:" in log, "09-rules' dualwield part is not on (image or bytes?)"
    assert "gate opened at exe+0x3512a3" in log, "09-rules did not open the weapsel gate"
    for cmd in ("debug_mode", "cheat god 1", f"cheat stat maxhp,{MAX_LIFE}", "cheat setmaxmana 1000", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    time.sleep(4)  # the Blood Moor: attacks are not allowed in town
    _equip_club(ctx)
    ctx.shot("armed")


def _control(ctx):
    _setup(ctx)
    assert ctx.game.console("dw-baseline 1"), "console refused dw-baseline"
    ctx.game.key("f1")
    time.sleep(1)
    swings = _stage(ctx, "double-swing-control", "right", (SEQUENCE_MODE,), (WEAPSEL,), want=1, skill_key="f1", swings=CONTROL_SWINGS)
    _the_weapons("Double Swing control", swings)
    dw.verify(swings, False)
    assert all(e["out"] == e["avg"] for e in swings), "baseline Double Swing: D2R's average"
    unit = swings[0]["unit"]
    return (f"Double Swing under dw-baseline 1: {dw.swing_count(swings, unit)} swings ({len(swings)} lines) of one unit in one session, "
            f"none missed the step, each the average")


def _run(ctx):
    _setup(ctx)

    assert ctx.game.console("dw-baseline 0"), "console refused dw-baseline"
    plain = _stage(ctx, "plain-attack", "left", ATTACK_MODES, ATTACK_WEAPSEL)
    _the_weapons("plain Attack", plain)
    dw.verify(plain, True)
    hand = {0: "first", 1: "second"}  # Attack swings the right hand, Left Hand Swing the left
    assert all(e["swing"] == hand[e["ws"]] for e in plain), (
        f"plain Attack: hands {sorted({(e['ws'], e['swing']) for e in plain})}, want weapsel 0 -> first, weapsel 1 -> second")
    assert all(e["base"] == (e["v1"] if e["swing"] == "first" else e["v2"]) for e in plain), (
        "plain Attack: the rate before the step is not the swinging hand's v (is r15d passed?)")
    assert any(e["ws"] == 0 for e in plain), "plain Attack: no Attack (weapsel 0) line, only Left Hand Swing"
    assert all(e["out"] != e["base"] for e in plain), "plain Attack under the rule must differ from D2R's unchanged rate (A != B)"

    assert ctx.game.console("dw-baseline 1"), "console refused dw-baseline"
    plain_base = _stage(ctx, "plain-attack-baseline", "left", ATTACK_MODES, ATTACK_WEAPSEL)
    _the_weapons("plain Attack baseline", plain_base)
    dw.verify(plain_base, False)
    assert all(e["out"] == e["base"] == (e["v1"] if e["swing"] == "first" else e["v2"]) for e in plain_base), (
        "baseline plain Attack: D2R's own value is its unchanged rate, the swinging hand's v")

    ctx.game.key("f1")
    time.sleep(1)
    swing_base = _stage(ctx, "double-swing-baseline", "right", (SEQUENCE_MODE,), (WEAPSEL,), skill_key="f1")
    _the_weapons("Double Swing baseline", swing_base)
    dw.verify(swing_base, False)
    assert all(e["out"] == e["avg"] for e in swing_base), "baseline Double Swing: D2R's average"

    assert ctx.game.console("dw-baseline 0"), "console refused dw-baseline"
    swing = _stage(ctx, "double-swing", "right", (SEQUENCE_MODE,), (WEAPSEL,), skill_key="f1", second_hand=True)
    _the_weapons("Double Swing", swing)
    dw.verify(swing, True)

    ctx.game.key("f2")
    time.sleep(1)
    frenzy = _stage(ctx, "frenzy", "right", (SEQUENCE_MODE,), (WEAPSEL,), skill_key="f2", second_hand=True)
    _the_weapons("Frenzy", frenzy)
    dw.verify(frenzy, True)

    everything = plain + plain_base + swing_base + swing + frenzy
    dw.final_is_function_of_out(everything)
    # the rule and D2R's unchanged rate differ by trunc(s/2) - A (+5) for the right hand; the stored rate follows out
    final = {k: [e["final"] for e in v if e["final"] is not None and e["ws"] == 0] for k, v in (("rule", plain), ("baseline", plain_base))}
    assert final["rule"] and final["baseline"], f"no final rate logged for plain Attack: {final}"
    assert {e["v1"] for e in plain} == {e["v1"] for e in plain_base}, "plain Attack: v1 differs between the two runs"
    step = dw.trunc_half(A_STAT + B_STAT) - A_STAT
    assert step > 0 and min(final["rule"]) > max(final["baseline"]), (
        f"plain Attack: the stored rate under the rule {sorted(set(final['rule']))} must be above the baseline's "
        f"{sorted(set(final['baseline']))} for the same v1 (out is {step} higher)")
    ids = {"plain Attack": {e["skill"] for e in plain}, "Double Swing": {e["skill"] for e in swing},
           "Frenzy": {e["skill"] for e in frenzy}}
    assert ids["Double Swing"] == {DOUBLE_SWING} and ids["Frenzy"] == {FRENZY} and ids["plain Attack"] == {0, 5}, f"used skill ids: {ids}"
    a, b = A_STAT, B_STAT
    sample = next(e for e in plain if e["ws"] == 0)
    return (f"A={a} B={b}; plain Attack {len(plain)} lines out = v1 - A + trunc(s/2) (v1 {sample['v1']} -> {sample['out']}, final "
            f"{sorted(set(final['rule']))}), baseline {len(plain_base)} lines out == v1 (final {sorted(set(final['baseline']))}); "
            f"Double Swing {len(swing)} lines (baseline {len(swing_base)} = average); Frenzy {len(frenzy)} lines; skill ids {ids}")
