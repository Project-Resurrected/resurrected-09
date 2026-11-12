"""Game checks for the interrupt rules (#37): the 09-rules parts (evade, intgate, knockback) and the data patch are in the
running game, and a hit does not interrupt a kick or a sequence skill, as in 1.09d (D12).

Run after the skeleton checks (README.md "Game checks"), in a slot you locked:
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module interrupt_checks run interrupt --slot N
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module interrupt_checks run interrupt-control --slot N

Both checks make two Lord of Destruction characters like pets_checks does (a new character through the create screen, the
game closed, the save edited): Assassin `intkick` with Dragon Talon (255, a kick: mode 0xc) on F1, and Amazon `intjab` with
Jab (10, a sequence skill: mode 0x12) on F1 and Dodge (13) at level 20. Each fights in Hell: `cheat goto 2`, `cheat mspawn
zombie1,8` each round, max life 150 topped up every ~0.4 s (no `god`, no `invincible`: they stop the damage that sets the get-hit
flag; `nokillbydamage` so a hit cannot kill), F1, and shift plus the right button held for 12 s a round with the cursor going round the character (a melee skill
on the ground only walks without shift). A hit on a player makes the server ask
the start wrapper 0x42bfb0 for mode 4 (get-hit) or 9 (block); with the character in mode 0xc or 0x12, D2R's gate follows the
skill's `interrupt` column (1 on all of these, so D2R accepts: the hit interrupts), and 1.09d's refuses.

The verdict asserted is D2R's own answer, not the plugin's: the part `intwrap` (the word `wraptrace` in the off-file) logs
every player request to 0x42bfb0 with the return value, current mode, class, current skill and the mode after it.
  interrupt          `intgate` on. At least 3 requests for mode 4 or 9 with the Assassin in mode 0xc (class 6) and 3 with
                     the Amazon in mode 0x12 on Jab (class 0, skill 10); every such request returns 1 and leaves the mode as it was.
                     Also: the plugin log, the process bytes (nop at 0x44b13d, `cmp ebx,0xd` at 0x42c061, jump tables, the
                     two hooked entries), the built data, and a 0x34ce40 call from the reaction function (return 0x44adfb).
  interrupt-control  `intgate` in the off-file, wrapper trace still on: the same requests are made (at least 3 each) and
                     every one returns 0, the way D2R alone answers.

Tried and recorded, never counted as a pass: the Amazon's mode-0xd frame (a walk click during the Dodge animation: D2R
makes no request from a hit during Dodge, so only a client command reaches it, and none is sent while an animation plays)
and knockback (mode 0x13; zombies do not knock back, `cheat mspawnwithstats zombie1;item_knockback=1` is tried). If a
mode-0xd request or a mode-0x13 knockback is seen, it is checked (0xd: refused for class 0; 0x34ce40 answered false).
Not checked here: Evade playing its animation, the optional Sorceress Inferno control.
"""
import ctypes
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
from crushing_blow_checks import HELL, PLAYER, _modules  # noqa: E402
from modkit import saves  # noqa: E402
from modkit.tsv import Table  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, read  # noqa: E402
from skeleton_checks import PLAY, PLUGIN, _plugin_log  # noqa: E402

REACTION_RETURN = 0x44adfb
HOTKEYS = 0x28  # F1-F16 in the save: u32 skill ids
SKILL_LEVEL = 20
MAX_LIFE = 150
ROUND_SECONDS = 12
MAX_ROUNDS = 8
ZOMBIES = 8  # per round
NEED = 3  # requests per character, in the hooked run and in the control
TOPUP = 0.4  # seconds between life and mana top-ups

# name, class name, portrait on the create screen (measured from a screenshot at 1920x1080: Amazon x 490 px, Assassin 605 px; the
# portraits are not evenly spaced), class byte, first class skill id, [(skill id, level)], F1
KICK = dict(name="intkick", cls="assassin", pos=(0.315, 0.46), class_id=6, first=251, skills=((255, SKILL_LEVEL),), f1=255)
JAB = dict(name="intjab", cls="amazon", pos=(0.250, 0.46), class_id=0, first=6, skills=((10, SKILL_LEVEL), (13, SKILL_LEVEL)), f1=10)

# From the D2R dump (stamp 0x6ab3782c), unpatched: the entry bytes of the two hooked functions and the jump tables
ENTRY_TAKEOVER = bytes.fromhex("48895c240848896c24104889742418")  # 0x42d840
ENTRY_STATE = bytes.fromhex("40534883ec20488bd94885c9")  # 0x34ce40
TABLE_START = bytes.fromhex("47c042006ac0420061c0420061c0420085c042006ac0420061c042006ec0"
                            "42006ec0420085c042006ec042006ec042006ec042006ec042006ec042006ec042006ec042004cc042006ec0420085c04200")  # 0x42c0bc, 0x14 entries
TABLE_MOVE = bytes.fromhex("13cf42005ccf42005ccf42005ccf42004dcf42005ccf42005ccf420038cf"
                           "420038cf42004dcf420038cf420038cf420038cf420038cf420038cf420038cf420038cf420018cf420038cf42004dcf4200")  # 0x42cfc4, 0x14 entries
SLOT13 = 0x13 * 4

# interrupt: wrapper mode 0xC class 6 requested 0x4 skill -1 forced 0 -> ret 1 mode after 0xc
WRAPPER = re.compile(r"interrupt: wrapper mode 0x([0-9a-f]+) class (-?\d+) requested 0x([0-9a-f]+) skill (-?\d+) forced (-?\d+) "
                     r"-> ret (-?\d+) mode after 0x([0-9a-f]+)")
KNOCKBACK = re.compile(r"knockback: caller \+0x([0-9a-f]+) mode 0x([0-9a-f]+) D2R (\d) -> (\d)")
HIT_REQUESTS = (4, 9)  # get-hit, block


def _table(path: Path, row: str, cols: list[str]) -> list[str]:
    lines = path.read_text(encoding="latin-1").splitlines()
    head = lines[0].split("\t")
    for line in lines[1:]:
        cells = line.split("\t")
        if cells[0] == row:
            return [cells[head.index(c)] for c in cols]
    raise AssertionError(f"{path}: no row {row!r}")


def _check_data(ctx) -> str:
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    for bank in (excel, excel / "base"):
        for row in ("Normal", "Nightmare", "Hell"):
            got = _table(bank / "difficultylevels.txt", row, ["PlayerHitReactBufferVSPlayer", "PlayerHitReactBufferVSMonster"])
            assert got == ["0", "0"], f"{bank.name}/difficultylevels {row}: buffers {got}, want 0 and 0"
        for row, want in (("Dodge", "0"), ("Avoid", "0"), ("Evade", "")):
            got = _table(bank / "skills.txt", row, ["Param8"])[0]
            assert got == want, f"{bank.name}/skills {row}: Param8 {got!r}, want {want!r}"
    return "built data (both banks): hit-react buffers 0 on three rows, Dodge/Avoid Param8 0, Evade blank"


def _check_process(ctx, hooked: bool) -> str:
    h = k32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, ctx.game.pids()[0])
    assert h, f"OpenProcess failed ({ctypes.get_last_error()})"
    try:
        mods = _modules(h)
        exe = next(v for k, v in mods.items() if k.startswith("d2r") and k.endswith(".exe"))[0]

        def at(rva: int, n: int) -> bytes:
            return read(h, exe + rva, n)

        assert at(0x44B13D, 8) == bytes.fromhex("ba440000000f1f00"), f"0x44b13d is {at(0x44B13D, 8).hex()}"
        assert at(0x42C061, 9) == bytes.fromhex("83fb0d740484d27531"), f"0x42c061 is {at(0x42C061, 9).hex()}"
        for rva, original in ((0x42C0BC, TABLE_START), (0x42CFC4, TABLE_MOVE)):
            got = at(rva, len(original))
            assert got[:SLOT13] == original[:SLOT13] and got[SLOT13 + 4:] == original[SLOT13 + 4:], (
                f"table at 0x{rva:x}: an entry besides 0x13 changed: {got.hex()}")
        assert at(0x42C0BC + SLOT13, 4) == bytes.fromhex("6ac04200"), "0x42c108 is not 0x42c06a"
        assert at(0x42D010, 4) == bytes.fromhex("5ccf4200"), "0x42d010 is not 0x42cf5c"
        if hooked:
            assert at(0x42D840, len(ENTRY_TAKEOVER)) != ENTRY_TAKEOVER, "0x42d840 still holds D2R's entry bytes (not hooked)"
        else:
            assert at(0x42D840, len(ENTRY_TAKEOVER)) == ENTRY_TAKEOVER, "0x42d840 is hooked although intgate is off"
        assert at(0x34CE40, len(ENTRY_STATE)) != ENTRY_STATE, "0x34ce40 still holds D2R's entry bytes (not hooked)"
        return ("process: nop at 0x44b13d, cmp ebx,0xd at 0x42c061, slot 0x13 of both jump tables moved and the other 19 entries "
                "of each as D2R's, 0x42d840 " + ("hooked" if hooked else "D2R's own (intgate off)") + " and 0x34ce40 hooked")
    finally:
        k32.CloseHandle(h)




def _wrapper_lines(text: str) -> list[tuple[int, int, int, int, int, int, int]]:
    """(mode, class, requested, skill, forced, return value, mode after) of every logged player request to 0x42bfb0."""
    return [(int(m[1], 16), int(m[2]), int(m[3], 16), int(m[4]), int(m[5]), int(m[6]), int(m[7], 16))
            for m in WRAPPER.finditer(text)]


def _hit_requests(lines, mode: int, cls: int, skill: int | None = None) -> list[tuple[int, ...]]:
    """The requests for get-hit or block made while the player is in `mode` (and on `skill` when given)."""
    return [w for w in lines if w[0] == mode and w[1] == cls and w[2] in HIT_REQUESTS and (skill is None or w[3] == skill)]


def _give_skills(ctx, who: dict) -> None:
    """With the game closed: the character's class skills at SKILL_LEVEL, F1 on the attack skill, Hell open and current."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{who['name']}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)  # an extended save: 16-bit stat ids
    assert s.data[0x18] == who["class_id"], f"{who['name']} is class {s.data[0x18]}, want a {who['cls']} ({who['class_id']})"
    for skill, level in who["skills"]:
        s.set_class_skill(skill - who["first"], level)
    s.data[HOTKEYS:HOTKEYS + 4] = who["f1"].to_bytes(4, "little")
    s.data[0x15] = 0x0f  # progression: every difficulty done
    s.data[0x98:0x9b] = b"\x00\x00\x80"  # Normal, Nightmare, Hell: Hell current, act 1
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


def _hold_round(ctx, seconds: float) -> None:
    """Shift and the right button held (a melee skill goes off at the cursor) with the cursor going round the character,
    topping life and mana up every TOPUP seconds. The button goes down as a window message and in the harness block."""
    hn = ctx.game.need_harness()
    hwnd = ctx.game.need_window()
    hn.activate()
    hn.set_mods(["shift"])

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


def _walk_round(ctx, seconds: float) -> None:
    """Walk clicks every 0.1 s round the character (the client commands that reach a Dodge animation, if any do)."""
    hn = ctx.game.need_harness()
    hn.activate()
    start, k, last_top = time.monotonic(), 0, 0.0
    while time.monotonic() - start < seconds:
        hn.move(*_ring(ctx, k, 0.03))
        hn.buttons(1)
        time.sleep(0.05)
        hn.buttons(0)
        time.sleep(0.05)
        k += 1
        if time.monotonic() - last_top > TOPUP:
            _topup(ctx, True)
            last_top = time.monotonic()


def _enter(ctx) -> None:
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)  # the main menu answers clicks late after a fresh install (a 3 s wait stuck on character select)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)


def _spawn(ctx, zombies: bool = True) -> None:
    for cmd in ("cheat goto 2", "cheat setmaxmana 500", f"cheat stat maxhp,{MAX_LIFE}", f"cheat stat hitpoints,{MAX_LIFE}",
                "cheat setmana 500") + ((f"cheat mspawn zombie1,{ZOMBIES}",) if zombies else ()):  # goto first: back from town after a death
        ctx.game.console(cmd)
        time.sleep(0.5)
    time.sleep(3)


def _play(ctx, who: dict, hooked: bool, mark_text: dict) -> dict:
    """Makes the character, edits the save, fights in Hell until `NEED` hit requests arrive in the character's attack mode
    (or MAX_ROUNDS). Returns the evidence: the log text of the whole session."""
    ctx.ensure_running()  # create_save_reload wants the harness first, then restarts the game itself
    made = lod_checks.create_save_reload(ctx, who["name"], who["cls"], class_pos=who["pos"], class_id=who["class_id"])
    ctx.log(made)
    ctx.game.stop()
    _give_skills(ctx, who)
    _enter(ctx)
    ctx.shot(f"{who['name']}-entered")
    log0 = _plugin_log(ctx)
    for word in ("evade", "intgate", "knockback", "intwrap"):
        assert f"{PLUGIN}: {word} " in log0, f"09-rules logged nothing for {word}: the plugin is not loaded?"
    for word in ("evade", "knockback", "intwrap"):
        assert f"{PLUGIN}: {word} on" in log0, f"09-rules' {word} part is not on: {re.findall(rf'{word} [^\n]*', log0)}"
    if hooked:
        assert f"{PLUGIN}: intgate on" in log0, f"09-rules' intgate part is not on: {re.findall(r'intgate [^\n]*', log0)}"
    else:
        assert f"{PLUGIN}: intgate off" in log0, f"09-rules' intgate part is not off: {re.findall(r'intgate [^\n]*', log0)}"
    if who is KICK:
        mark_text["proc"] = _check_process(ctx, hooked)
    for cmd in ("debug_mode", "cheat invincible 0", "cheat god 0", "cheat nokillbydamage 1"):
        ctx.game.console(cmd)
        time.sleep(0.5)
    mode, cls, skill = (0xc, 6, None) if who is KICK else (0x12, 0, 10)
    start = len(log0)
    for rnd in range(MAX_ROUNDS):
        _spawn(ctx)  # hits come while a new batch walks up: the character kills the ones next to it
        ctx.game.key("f1")
        time.sleep(0.5)
        _hold_round(ctx, ROUND_SECONDS)
        lines = _wrapper_lines(_plugin_log(ctx)[start:])
        got = _hit_requests(lines, mode, cls, skill)
        ctx.log(f"{who['name']} round {rnd + 1}: {len(lines)} player requests, {len(got)} hit requests in mode 0x{mode:x}, "
                f"returns {sorted({w[5] for w in got})}")
        if len(got) >= NEED:
            break
    ctx.shot(f"{who['name']}-fought")
    if who is JAB:  # the Amazon's mode-0xd frame and knockback: tried, recorded
        for _ in range(2):
            _spawn(ctx)
            _walk_round(ctx, 10)
        ctx.game.console("cheat mspawnwithstats zombie1;item_knockback=1")
        ctx.game.console("cheat mspawnwithstats zombie1;item_knockback=1")
        time.sleep(1)
        ctx.game.key("f1")
        _hold_round(ctx, 8)
    return {"text": _plugin_log(ctx)[start:], "log": _plugin_log(ctx)}


def _verify_char(who: dict, text: str, hooked: bool) -> str:
    lines = _wrapper_lines(text)
    mode, cls, skill = (0xc, 6, None) if who is KICK else (0x12, 0, 10)
    got = _hit_requests(lines, mode, cls, skill)
    where = f"{who['name']} (class {cls}, mode 0x{mode:x}" + (f", skill {skill}" if skill is not None else "") + ")"
    dist = {}
    for w in lines:
        dist[(w[0], w[2], w[5])] = dist.get((w[0], w[2], w[5]), 0) + 1
    seen = ", ".join(f"(0x{k[0]:x}->0x{k[1]:x} ret {k[2]}): {v}" for k, v in sorted(dist.items()))
    want = 1 if hooked else 0
    wrong = [w for w in got if w[5] != want]
    assert len(got) >= NEED, (f"{where}: {len(got)} requests for get-hit (4) or block (9) in {NEED} needed, {len(lines)} player "
                              f"requests seen; (current mode -> requested, return): count: {seen}")
    assert not wrong, (f"{where}: {len(wrong)} of {len(got)} hit requests returned {sorted({w[5] for w in wrong})}, "
                       f"{'refused (1)' if hooked else 'accepted (0)'} was needed: {wrong[:3]}")
    if hooked:
        moved = [w for w in got if w[6] != mode]
        assert not moved, f"{where}: a refused request still changed the mode: {moved[:3]}"
    return f"{where}: {len(got)} hit requests, all returned {want}"


def _arms(text: str) -> str:
    """The two arms the harness may not reach: recorded, and checked when they do appear. Never counts as a pass."""
    lines = _wrapper_lines(text)
    anim = [w for w in lines if w[0] == 0xd and w[1] == 0 and w[2] in (2, 3, 7)]
    anim_any = [w for w in lines if w[0] == 0xd]
    knock = [(int(m[1], 16), int(m[2], 16), int(m[3]), int(m[4])) for m in KNOCKBACK.finditer(text) if int(m[2], 16) == 0x13]
    kb_req = [w for w in lines if w[0] == 0x13]
    return (f"mode 0xd: {len(anim_any)} player requests made in Dodge, {len(anim)} for walk/run (returns {sorted({w[5] for w in anim})}); "
            f"mode 0x13: {len(knock)} 0x34ce40 calls in knockback (answers {sorted({k[3] for k in knock})}), {len(kb_req)} "
            f"wrapper requests from it (returns {sorted({w[5] for w in kb_req})})")


def _run(ctx, hooked: bool):
    data = _check_data(ctx)
    texts = {}
    done = []
    full = ""
    proc = {}
    problems = []
    for who in (KICK, JAB):
        ctx.game.stop()
        ev = _play(ctx, who, hooked, proc)
        texts[who["name"]] = ev["text"]
        full = ev["log"]
        try:
            done.append(_verify_char(who, ev["text"], hooked))
        except AssertionError as e:  # the other character is still played: one run shows both
            problems.append(str(e))
            done.append(f"{who['name']}: FAILED")
    if hooked:
        reaction = [(int(m[2], 16), int(m[3]), int(m[4])) for m in KNOCKBACK.finditer(full) if int(m[1], 16) == REACTION_RETURN]
        if not reaction:
            problems.append("no 0x34ce40 call from the reaction function (return address 0x44adfb) was logged: the hook cannot tell its caller")
        for mode, orig, out in reaction:
            want = 0 if mode == 0x13 else orig
            if out != want:
                problems.append(f"34ce40 from the reaction function, mode 0x{mode:x}: D2R {orig} -> {out}, want {want}")
    arms = _arms(texts[JAB["name"]])
    anim = [w for w in _wrapper_lines(texts[JAB["name"]]) if w[0] == 0xd and w[1] == 0 and w[2] in (2, 3, 7)]
    if hooked and not all(w[5] == 1 for w in anim):
        problems.append(f"a walk/run request in mode 0xd for class 0 was not refused: {anim[:3]}")
    for m in KNOCKBACK.finditer(texts[JAB["name"]]):
        if int(m[2], 16) == 0x13 and int(m[1], 16) == REACTION_RETURN and int(m[4]) != 0:
            problems.append(f"34ce40 in knockback answered {m[4]}, want 0")
    summary = f"{data}; {proc['proc']}; " + "; ".join(done) + f"; tried, not counted: {arms}"
    ctx.log(summary)
    assert not problems, " | ".join(problems) + " || " + summary
    return summary


def _with_off_words(ctx, words: str, fn):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " " + words, encoding="utf-8")
    try:
        return fn()
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


@check("interrupt", tags=["interrupt", "game"])
def interrupt_rules(ctx):
    """With intgate on, a hit's get-hit or block request in a kick (mode 0xc) or Jab (mode 0x12) is refused by D2R's wrapper."""
    return _with_off_words(ctx, "inttrace kbtrace wraptrace", lambda: _run(ctx, True))


@check("interrupt-control", tags=["interrupt", "game"])
def interrupt_control(ctx):
    """The same fights with intgate off: D2R accepts those requests (the hit interrupts the kick and the Jab)."""
    return _with_off_words(ctx, "intgate inttrace kbtrace wraptrace", lambda: _run(ctx, False))
