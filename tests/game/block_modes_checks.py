"""Game checks for block lock's mode refusals (#204, part of #36): a block does not cut a kick, a sequence skill, an Amazon's
skill-1 or a Druid's skill-3 action short, as in 1.09d (gate FUN_6fc74c90), and does cut Blade Fury, Inferno and Arctic Blast
short (the sequence-mode exception). D2R has no such refusals (its takeover test 0x42d840 allows the block when the skill's
`interrupt` column is 1, and it is 1 on all of these); 09-rules' `blocklock` part puts a hook in front of the takeover test.

Run in a slot you locked (README.md "Game checks"), after the skeleton checks:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module block_modes_checks run block-modes --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module block_modes_checks run block-modes-control --slot N

Both checks make five Lord of Destruction characters like pets_checks and interrupt_checks (#37) do: a new character through
the create screen, the game closed, the save edited (class skills at SKILL_LEVEL, F-keys on them, Hell open):
  Assassin   `blkassa` F1 Dragon Talon (255, a kick: mode 0xc), F2 Blade Fury (266, a sequence skill: mode 0x12, an exception)
  Amazon     `blkama`  Dodge, Avoid and Evade (13 to 15, passive: Dodge is the Amazon's skill-1 mode 0xd), no weapon
  Amazon     `blkjav`  F1 Jab (10, a sequence skill: mode 0x12, not an exception) with a one-handed javelin (`jav`: type `jave`, Equiv2
                       `spea`, so Jab works; weapons.txt gives it no 2handed) and a tower shield
  Sorceress  `blksor`  F1 Lightning (49, a sequence skill, not an exception), F2 Inferno (41, a sequence skill, an exception)
  Druid      `blkdru`  F1 Arctic Blast (230, a sequence skill, an exception), F2 Wearwolf (223), F3 Rabies (238, skill-3: mode 0xf);
                       Shape Shifting (224) at SKILL_LEVEL so the form outlasts the rounds. The wolf form is read from the client's
                       state bits (state 0x8b, shapeshift.WOLF) before the Rabies rounds, not inferred from a blocked roll.
Each fights in Hell: `cheat goto 2`, a batch of plain zombies a round, `invincible` with life topped up, a block chance of
75 and a tower shield (a player has no block chance without a type 0x33 item, D2R 0x347da0 via 0x385be0), and shift plus the right button held with the cursor going round the character.

The verdict is read from the part's own trace (word `bltrace`): every hit roll that came out blocked (flag 0x10) logs the unit's
mode before and after D2R's hit reaction and its current skill. A block that cut the action short leaves the unit in block
mode (9); a refused one leaves the mode as it was. `started` is 0 when the part's cave refused the block before D2R's stat write
(block_lock itself; a later gate, such as #37's `intgate`, leaves it 1), so a "not cut short" case also wants every roll
`started 0`, and each case reports how many of its rolls are.
  block-modes          `blocklock` on. At least NEED blocked rolls on every required arm. Not cut short: Assassin kick 0xc, Amazon Jab 0x12,
                       Sorceress Lightning 0x12, Amazon Dodge 0xd, and Druid Rabies 0xf when the wolf form (state 0x8b) was confirmed
                       (otherwise the Rabies row says `not yet` and why). Cut short: Blade Fury, Arctic Blast, Inferno.
  block-modes-control  `blplain intgate` (all three jumps NOPed, no hook; `intgate`, #37's hook at 0x42d840, is switched off too:
                       on main it refuses the same blocks in 0xc, 0x12 and 0xd, so the control would see no block cut short): the same fights; at least NEED blocked rolls in the Assassin's
                       kick and at least one is cut short, and the same for Jab or Lightning (at least one of them cut short), which shows what the hook prevents.
                       Dodge and Rabies are only recorded there.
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

import game_ctl  # noqa: E402
import lod_checks  # noqa: E402
import save_edit  # noqa: E402
from modkit import saves  # noqa: E402
from modkit.tsv import Table  # noqa: E402

import block_lock  # noqa: E402
import build_stamp  # noqa: E402
from block_lock_checks import _run_with_words  # noqa: E402
from crushing_blow_checks import HELL, PLAYER  # noqa: E402
from shapeshift_checks import LOCAL_ID, _players  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402
from unit_probe import UnitProbe  # noqa: E402

HOTKEYS = 0x28  # F1-F16 in the save: u32 skill ids
SKILL_LEVEL = 20
MAX_LIFE = 100000
ROUND_SECONDS = 12
MAX_ROUNDS = 8
ZOMBIES = 8   # per round
AMA_ROUNDS = 12  # the Amazon's 0xd rolls come only after a dodge
NEED = 3      # blocked rolls per case
TOPUP = 0.4   # seconds between life and mana top-ups
BLOCK_CHANCE, STRENGTH, DEXTERITY = 75, 300, 1000
INVENTORY_CELL = (1318 / 1920, 600 / 1080)  # the first inventory cell, where a spawned item lands (1920x1080 client)
SHIELD_SLOT = (1700 / 1920, 320 / 1080)     # the right-hand weapon slot, the shield's
WEAPON_SLOT = (1325 / 1920, 320 / 1080)     # the left-hand weapon slot, the javelin's

MODE_KICK, MODE_SKILL1, MODE_SKILL3, MODE_SEQUENCE = 0xc, 0xd, 0xf, 0x12
BLADE_FURY, ARCTIC_BLAST, RABIES, WEARWOLF = 266, 230, 238, 223
JAB, LIGHTNING, INFERNO, SHAPE_SHIFTING = 10, 49, 41, 224

SORC_PORTRAIT = (0.695, 0.46)  # the sixth portrait on the create screen (pets_checks lists the order); a probe click at 0.68 selected her

# name, class name, portrait on the create screen (pets_checks, interrupt_checks), class byte, first class skill id,
# [(skill id, level)], [F1, F2, ...]
CLS_AMA, CLS_SOR, CLS_DRU, CLS_ASSA = 0, 1, 5, 6
ASSA = dict(name="blkassa", cls="assassin", pos=(0.315, 0.46), class_id=6, first=251, skills=((255, SKILL_LEVEL), (266, SKILL_LEVEL)),
            keys=(255, 266))
AMA = dict(name="blkama", cls="amazon", pos=(0.250, 0.46), class_id=0, first=6,
           skills=((13, SKILL_LEVEL), (14, SKILL_LEVEL), (15, SKILL_LEVEL)), keys=())
JAV = dict(name="blkjav", cls="amazon", pos=(0.250, 0.46), class_id=0, first=6, skills=((JAB, SKILL_LEVEL),), keys=(JAB,), weapon="jav")
SORC = dict(name="blksor", cls="sorceress", pos=SORC_PORTRAIT, class_id=1, first=36, skills=((LIGHTNING, SKILL_LEVEL), (INFERNO, SKILL_LEVEL)),
            keys=(LIGHTNING, INFERNO))
DRU = dict(name="blkdru", cls="druid", pos=(0.805, 0.46), class_id=5, first=221,
           skills=((230, SKILL_LEVEL), (223, SKILL_LEVEL), (238, SKILL_LEVEL), (SHAPE_SHIFTING, SKILL_LEVEL)), keys=(230, 223, 238))


def _give_skills(ctx, who: dict) -> None:
    """With the game closed: the character's class skills at SKILL_LEVEL, F1.. on the attack skills, Hell open and current."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{who['name']}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)  # an extended save: 16-bit stat ids
    assert s.data[0x18] == who["class_id"], f"{who['name']} is class {s.data[0x18]}, want a {who['cls']} ({who['class_id']})"
    for skill, level in who["skills"]:
        s.set_class_skill(skill - who["first"], level)
    for i, skill in enumerate(who["keys"]):
        s.data[HOTKEYS + 4 * i:HOTKEYS + 4 * i + 4] = skill.to_bytes(4, "little")
    s.data[:] = save_edit.unlocked(bytes(s.data))  # every difficulty done, Hell current, act 1
    s.save()
    got = s.class_skills()
    assert all(got[skill - who["first"]] == level for skill, level in who["skills"]), got.hex()


def _ring(ctx, k: int, radius: float = 0.05) -> tuple[int, int]:
    """Client pixels of the k-th of 8 points around the character: the cursor goes round the adjacent zombies."""
    w, h = game_ctl.client_size(ctx.game.need_window())
    a = k * math.pi / 4
    return int((PLAYER[0] + radius * math.cos(a)) * w), int((PLAYER[1] + radius * 1.5 * math.sin(a)) * h)


def _topup(ctx, mana: bool = False) -> None:
    ctx.game.console(f"cheat stat hitpoints,{MAX_LIFE}", timeout=2.0)
    if mana:
        ctx.game.console("cheat setmana 500", timeout=2.0)


def _hold_round(ctx, seconds: float, shift: bool = True) -> None:
    """The right button held (with shift: a melee skill goes off at the cursor) with the cursor going round the character,
    topping life and mana up every TOPUP seconds. The button goes down as a window message and in the harness block."""
    hn = ctx.game.need_harness()
    hwnd = ctx.game.need_window()
    hn.activate()
    hn.set_mods(["shift"] if shift else [])

    def lp(xy):
        return ((xy[1] & 0xFFFF) << 16) | (xy[0] & 0xFFFF)

    xy = _ring(ctx, 0)
    hn.move(*xy)
    game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, 0, lp(xy))
    time.sleep(0.3)
    start, k, last_move, n = time.monotonic(), 0, 0.0, 0
    try:
        hn.buttons(2)
        game_ctl.post(hwnd, game_ctl.WM_RBUTTONDOWN, 2, lp(xy))
        while time.monotonic() - start < seconds:
            if time.monotonic() - last_move > 1.5:
                xy = _ring(ctx, k)
                hn.move(*xy)
                game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, 2, lp(xy))
                k, last_move = k + 1, time.monotonic()
            n += 1
            _topup(ctx, n % 4 == 0)
            time.sleep(TOPUP)
            hn.buttons(0)  # a new press every pass: one press (or a held button) started a single kick in 60 s
            game_ctl.post(hwnd, game_ctl.WM_RBUTTONUP, 0, lp(xy))
            time.sleep(0.05)
            hn.buttons(2)
            game_ctl.post(hwnd, game_ctl.WM_RBUTTONDOWN, 2, lp(xy))
    finally:
        hn.buttons(0)
        game_ctl.post(hwnd, game_ctl.WM_RBUTTONUP, 0, lp(xy))
        hn.set_mods([])


def _enter(ctx) -> None:
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)  # the main menu answers clicks late after a fresh install
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)


def _equip(ctx, who: dict) -> None:
    """Clear the inventory (the equipped items too), spawn a plain level-1 tower shield at full durability and put it in the
    right hand with the cursor; a character with a `weapon` code (the javelin) then gets it in the left hand (the spawned item
    lands in the first free cell, which the shield has just left)."""
    for cmd in (f"cheat stat strength,{STRENGTH}", f"cheat stat dexterity,{DEXTERITY}"):  # first, with time to land: run pr204h's
        assert ctx.game.console(cmd), f"console refused {cmd!r}"  # Assassin got "I can't use this yet" for the shield otherwise
        time.sleep(2)
    for cmd in ("cheat clearinventory", "cheat itemspawnlevel 1", "cheat spawn tow,inv 0", "cheat idall", "cheat durability 999"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    ctx.game.key("i")
    time.sleep(2)
    ctx.game.click(*INVENTORY_CELL)
    time.sleep(1)
    ctx.game.click(*SHIELD_SLOT)
    time.sleep(1)
    if who.get("weapon"):
        for cmd in (f"cheat spawn {who['weapon']},inv 0", "cheat idall", "cheat durability 999"):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(1)
        ctx.game.click(*INVENTORY_CELL)
        time.sleep(1)
        ctx.game.click(*WEAPON_SLOT)
        time.sleep(1)
    ctx.shot(f"{who['name']}-equipped")
    ctx.game.key("i")
    time.sleep(1)


def _spawn(ctx) -> None:
    for cmd in ("cheat goto 2", "cheat setmaxmana 500", f"cheat stat maxhp,{MAX_LIFE}", f"cheat stat hitpoints,{MAX_LIFE}",
                "cheat setmana 500", f"cheat mspawn zombie1,{ZOMBIES}"):  # goto first: back from town after a death
        ctx.game.console(cmd)
        time.sleep(0.5)
    time.sleep(3)


def _rolls(ctx, start: int) -> list[dict]:
    return block_lock.rolls(plugin_log(ctx, PLUGIN)[start:])


def _stand(ctx, seconds: float) -> None:
    """The character stands still (no attack: the zombies are not killed and keep hitting), life and mana topped up."""
    end = time.monotonic() + seconds
    n = 0
    while time.monotonic() < end:
        n += 1
        _topup(ctx, n % 4 == 0)
        time.sleep(TOPUP)


def _fight(ctx, start: int, key: str, mode: int, cls: int, skill: int | None, shift: bool = True, stand: bool = False,
           rounds: int = MAX_ROUNDS) -> list[dict]:
    """Rounds with `key` selected until NEED blocked rolls in `mode` (on `skill`) are logged, or `rounds`. `stand`: no attack at all."""
    for rnd in range(rounds):
        _spawn(ctx)  # a new batch walks up while the character kills the ones next to it
        ctx.game.key(key)
        time.sleep(0.5)
        if stand:
            _stand(ctx, ROUND_SECONDS)
        else:
            _hold_round(ctx, ROUND_SECONDS, shift)
        rs = _rolls(ctx, start)
        if rnd == 0 and not any(r["flags"] & 0x10 for r in rs):  # no blocked roll in a whole round: a setup fault (pr204h: no shield)
            raise AssertionError(f"no blocked roll (flag 0x10) in round 1 ({len(rs)} roll lines logged): "
                                 "the shield or the block chance did not take")
        got = [r for r in block_lock.block_rolls(rs, mode, skill) if r["cls"] == cls]
        ctx.log(f"{key} round {rnd + 1}: {len(rs)} rolls, {len(got)} blocked in mode 0x{mode:x}"
                f"{'' if skill is None else f' on skill {skill}'}, cut short {sum(block_lock.interrupted(r) for r in got)}")
        if len(got) >= NEED:
            break
    return rs


def _play(ctx, who: dict, state: str, drive) -> dict:
    """Makes the character, edits the save, equips it and lets `drive(start)` fight; returns the character's trace lines."""
    ctx.ensure_running()  # create_save_reload wants the harness first, then restarts the game itself
    made = lod_checks.create_save_reload(ctx, who["name"], who["cls"], class_pos=who["pos"], class_id=who["class_id"])
    ctx.log(made)
    ctx.game.stop()
    _give_skills(ctx, who)
    _enter(ctx)
    ctx.shot(f"{who['name']}-entered")
    log0 = plugin_log(ctx, PLUGIN)
    assert f"{PLUGIN}: blocklock {state}" in log0, (
        f"09-rules' blocklock part is not {state}: {[l for l in log0.splitlines() if 'blocklock' in l][:3]}")
    assert "tracing block rolls" in log0, "09-rules did not read bltrace from its off-file (or the entry hook failed)"
    for cmd in ("debug_mode", "cheat invincible 1", "cheat goto 2", f"cheat stat toblock,{BLOCK_CHANCE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    _equip(ctx, who)
    ctx.game.click(*PLAYER)  # `goto` leaves the player in town-neutral mode 5; a click walks, which puts it in the field's modes
    time.sleep(3)
    start = len(log0)
    drive(start)
    ctx.shot(f"{who['name']}-fought")
    text = plugin_log(ctx, PLUGIN)  # the plugin log restarts with every launch, so each character's own is kept in the run folder
    os.makedirs(ctx.run_dir, exist_ok=True)
    with open(os.path.join(ctx.run_dir, f"09-rules-{who['name']}-{state}.log"), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return {"rolls": _rolls(ctx, start), "text": text[start:]}


def _summ(rs: list[dict], mode: int, skill: int | None = None) -> str:
    got = block_lock.block_rolls(rs, mode, skill)
    short = sum(block_lock.interrupted(r) for r in got)
    return f"mode 0x{mode:x}{'' if skill is None else f' skill {skill}'}: {len(got)} blocked rolls, {short} cut short"


def _modes_seen(rs: list[dict]) -> str:
    seen: dict[tuple[int, int], int] = {}
    for r in rs:
        if r["flags"] & 0x10:
            seen[(r["mode"], r["skill"])] = seen.get((r["mode"], r["skill"]), 0) + 1
    return ", ".join(f"0x{m:x}/{s}: {n}" for (m, s), n in sorted(seen.items(), key=lambda kv: (kv[0][0], kv[0][1] or 0)))


def _case(problems: list[str], done: list[str], rs, label: str, mode: int, skill: int | None, cls: int, cut: bool | None,
          required: bool = True) -> None:
    """One case: `cut` True wants every blocked roll cut short, False none of them, None at least one (the control). A required
    case also needs NEED rolls; an optional one is checked only when it was seen. The result says how many rolls are `started 0`
    (the part's cave refused before D2R's stat write) next to those cut short."""
    got = [r for r in block_lock.block_rolls(rs, mode, skill) if r["cls"] == cls]
    n_cut = sum(block_lock.interrupted(r) for r in got)
    n0 = sum(1 for r in got if not r["started"])
    text = f"{label} ({_summ(rs, mode, skill)})"
    if len(got) < (NEED if required else 1):
        if required:
            problems.append(f"{text}: only {len(got)} blocked rolls, want {NEED}; blocked (mode/skill: count) {_modes_seen(rs)}")
            done.append(f"{label}: FAILED")
        else:
            done.append(f"{label}: not reached ({len(got)} blocked rolls), recorded only")
        return
    bad = block_lock.bad_rolls(got, cut)
    if bad:
        want = "refused by the part (not cut short, started 0)" if cut is False else "cut short"
        problems.append(f"{text}: {want} was needed: {bad[:2]}")
        done.append(f"{label}: FAILED")
    else:
        done.append(f"{label}: {len(got)} blocked rolls, {n_cut} cut short, {n0} started 0" + ("" if required else " (optional, seen)"))


def _cut(rs: list[dict], mode: int, skill: int, cls: int) -> tuple[int, int]:
    """(blocked rolls, of them cut short) for a skill's mode."""
    got = [r for r in block_lock.block_rolls(rs, mode, skill) if r["cls"] == cls]
    return len(got), sum(block_lock.interrupted(r) for r in got)


def _form(probe) -> str:
    """The local Druid's form from the client's state bits (state 0x8b is `wolf`, shapeshift.WOLF): 'wolf', 'bear' or 'human'."""
    me = [u for u in _players(probe) if u["id"] == LOCAL_ID and u["class"] == CLS_DRU]
    assert len(me) == 1, f"want one local Druid unit on the client: {_players(probe)}"
    return me[0]["form"]


def _run(ctx, state: str, hooked: bool):
    stamp = build_stamp.stamp(ctx)
    ctx.log(stamp)
    problems: list[str] = []
    done: list[str] = []
    seq: dict[str, tuple[int, int]] = {}  # the control: Jab and Lightning, (blocked, cut short)
    wolf = {"form": "?"}

    def assa(start):
        _fight(ctx, start, "f1", MODE_KICK, CLS_ASSA, None)
        _fight(ctx, start, "f2", MODE_SEQUENCE, CLS_ASSA, BLADE_FURY)

    def ama(start):
        # Dodge, Avoid and Evade are passive and work while standing still or attacking; run blk224r1 (the plain attack killed the
        # zombies: 37 blocked rolls in 8 rounds, none in 0xd) so the Amazon now stands and the zombies keep hitting
        _fight(ctx, start, "f1", MODE_SKILL1, CLS_AMA, None, stand=True, rounds=AMA_ROUNDS)

    def jav(start):
        _fight(ctx, start, "f1", MODE_SEQUENCE, CLS_AMA, JAB)

    def sor(start):
        _fight(ctx, start, "f1", MODE_SEQUENCE, CLS_SOR, LIGHTNING)
        _fight(ctx, start, "f2", MODE_SEQUENCE, CLS_SOR, INFERNO)

    def dru(start):
        _fight(ctx, start, "f1", MODE_SEQUENCE, CLS_DRU, ARCTIC_BLAST)
        # the wolf form: Wearwolf (F2) on the ground until the client's state bits say wolf (0x8b), then Rabies (F3), a skill-3 action
        with UnitProbe.for_slot(ctx.cfg, ctx.slot) as probe:
            for _ in range(4):
                if _form(probe) == "wolf":
                    break
                ctx.game.console("cheat setmana 500")
                ctx.game.key("f2")
                time.sleep(0.5)
                ctx.game.click(0.56, 0.5, button="right")
                time.sleep(4)
            wolf["form"] = _form(probe)
            ctx.shot("druid-form")
            ctx.log(f"Druid after Wearwolf: form {wolf['form']} (state 0x8b); blocked rolls so far (mode/skill: count) {_modes_seen(_rolls(ctx, start))}")
            if wolf["form"] == "wolf":
                _fight(ctx, start, "f3", MODE_SKILL3, CLS_DRU, RABIES)
                ctx.log(f"Druid form after the Rabies rounds: {_form(probe)}")

    for who, drive in ((ASSA, assa), (AMA, ama), (JAV, jav), (SORC, sor), (DRU, dru)):
        ctx.game.stop()
        ev = _play(ctx, who, state, drive)
        rs = ev["rolls"]
        ctx.log(f"{who['name']}: blocked rolls (mode/skill: count) {_modes_seen(rs)}")
        if who is ASSA:
            _case(problems, done, rs, "Assassin kick (Dragon Talon)", MODE_KICK, None, CLS_ASSA, False if hooked else None)
            _case(problems, done, rs, "Assassin sequence exception (Blade Fury)", MODE_SEQUENCE, BLADE_FURY, CLS_ASSA, True)
        elif who is AMA:
            if hooked:
                _case(problems, done, rs, "Amazon skill-1 (Dodge)", MODE_SKILL1, None, CLS_AMA, False)
            else:
                done.append(f"control, recorded only: Dodge {_summ(rs, MODE_SKILL1)}")
        elif who is JAV:
            if hooked:
                _case(problems, done, rs, "Amazon sequence non-exception (Jab, javelin and shield)", MODE_SEQUENCE, JAB, CLS_AMA, False)
            else:
                seq["Jab"] = _cut(rs, MODE_SEQUENCE, JAB, CLS_AMA)
        elif who is SORC:
            if hooked:
                _case(problems, done, rs, "Sorceress sequence non-exception (Lightning)", MODE_SEQUENCE, LIGHTNING, CLS_SOR, False)
            else:
                seq["Lightning"] = _cut(rs, MODE_SEQUENCE, LIGHTNING, CLS_SOR)
            _case(problems, done, rs, "Sorceress sequence exception (Inferno)", MODE_SEQUENCE, INFERNO, CLS_SOR, True)
        else:
            _case(problems, done, rs, "Druid sequence exception (Arctic Blast)", MODE_SEQUENCE, ARCTIC_BLAST, CLS_DRU, True)
            if wolf["form"] == "wolf" and hooked:
                _case(problems, done, rs, "Druid skill-3 (Rabies, wolf form 0x8b confirmed)", MODE_SKILL3, None, CLS_DRU, False)
            elif wolf["form"] == "wolf":
                done.append(f"control, recorded only: Rabies {_summ(rs, MODE_SKILL3)}")
            else:
                done.append(f"Druid skill-3 (Rabies): not yet, the wolf form (state 0x8b) was not confirmed (form {wolf['form']})")
                if hooked:
                    problems.append(f"Druid wolf form (state 0x8b) not confirmed after 4 Wearwolf casts (form {wolf['form']}): Rabies not reached")
    if not hooked:
        # the control: at least one of Jab and Lightning is cut short at least once (the kick was judged above)
        done.append("control, Jab / Lightning (blocked, cut short): " + ", ".join(f"{k} {v}" for k, v in seq.items()))
        if not any(n >= NEED and c >= 1 for n, c in seq.values()):
            problems.append(f"neither Jab nor Lightning had {NEED} blocked rolls with at least one cut short: {seq}")
    summary = f"{stamp}; " + "; ".join(done)
    ctx.log(summary)
    assert not problems, " | ".join(problems) + " || " + summary
    return summary


@check("block-modes", tags=["block-lock", "game"])
def block_modes(ctx):
    """With the part on, a block does not cut a kick, Jab, Lightning, Dodge or Rabies short, and does cut Blade Fury, Arctic Blast and Inferno short."""
    return _run_with_words(ctx, "bltrace", lambda c: _run(c, "on", True))


@check("block-modes-control", tags=["block-lock", "game"])
def block_modes_control(ctx):
    """The plain-NOP control (`blplain`, no hook): a block does cut the kick short, which shows what the hook prevents."""
    return _run_with_words(ctx, "bltrace blplain intgate", lambda c: _run(c, "plain", False))
