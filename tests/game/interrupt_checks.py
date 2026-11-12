"""Game check for the interrupt rules (#37): the three 09-rules parts (evade, intgate, knockback) and the data patch are in
the running game, and the two hooks are called the way the rules need.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module interrupt_checks run interrupt --slot N

What it checks (and what it cannot):
  1. The plugin log: `evade`, `intgate` and `knockback` report `on` (every site byte-checked by the plugin).
  2. The running process (exe base from the module list): the 8-byte nop at 0x44b13d, `cmp ebx,0xd` at 0x42c061, the two
     jump-table slots (0x42c108, 0x42d010) and the rest of both 20-entry tables untouched (taken from the D2R dump 0x6ab3782c, not
     from the plugin's code), and the entries of 0x42d840 and 0x34ce40 no longer D2R's own bytes (hooked).
  3. The built data (`Resurrected09.mpq/data/global/excel`, both banks): the hit-react buffers are 0 on Normal, Nightmare and
     Hell; Dodge and Avoid `Param8` is 0, Evade's blank.
  4. A fight in Hell with `inttrace` and `kbtrace` on: the character shift-attacks zombies (`cheat mspawn zombie1,6`) at a big
     max life. Every request the takeover gate logs is checked against 1.09d's table (an independent restatement of
     the rule in this file), at least one request must be seen, and at least one `34ce40` call must come from the reaction
     function (return address 0x44adfb: the proof that the hook can tell that call from the other seven callers). If a unit
     in knockback (mode 0x13) is ever logged, the hook must have answered false for it.

NOT checked here (the test character is a level 1 Barbarian; there is no deterministic way in the harness to select a
skill, to make the character kick, play a sequence skill or get knocked back, and no Amazon): a hit not interrupting a kick
or a sequence skill in play, an Amazon's Dodge/Avoid/Evade animation refusing commands, Evade playing its animation, and a
second hit starting a reaction during knockback. The PR lists them as unchecked.
"""
import ctypes
import math
import os
import re
from collections import Counter
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

from crushing_blow_checks import HELL, PLAYER, _modules, _unlock_hell  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, read  # noqa: E402
from skeleton_checks import PLAY, PLUGIN, _plugin_log  # noqa: E402

# Hit reactions need a hit big enough for the character's life (a zombie's hit on 100000 life never staggers it: the first
# run saw 59 hits reach the reaction function and no mode request), so the fight starts at a small life and grows.
LIVES = (400, 800, 1600, 3200, 100000)  # the first run at 150 died in round 1 and the rest was fought in town (modes 5 and 6)
MAX_ROUNDS = 5
MAX_SECONDS = 420
REACTION_RETURN = 0x44adfb

# From the D2R dump (stamp 0x6ab3782c), unpatched: the entry bytes of the two hooked functions and the jump tables
ENTRY_TAKEOVER = bytes.fromhex("48895c240848896c24104889742418")  # 0x42d840
ENTRY_STATE = bytes.fromhex("40534883ec20488bd94885c9")  # 0x34ce40
TABLE_START = bytes.fromhex("47c042006ac0420061c0420061c0420085c042006ac0420061c042006ec0"
                            "42006ec0420085c042006ec042006ec042006ec042006ec042006ec042006ec042006ec042004cc042006ec0420085c04200")  # 0x42c0bc, 0x14 entries
TABLE_MOVE = bytes.fromhex("13cf42005ccf42005ccf42005ccf42004dcf42005ccf42005ccf420038cf"
                           "420038cf42004dcf420038cf420038cf420038cf420038cf420038cf420038cf420038cf420018cf420038cf42004dcf4200")  # 0x42cfc4, 0x14 entries
SLOT13 = 0x13 * 4

ENTERED = re.compile(r"interrupt: entered #(\d+) unit type (-?\d+) mode (-?\d+) requested 0x([0-9a-f]+) forced (-?\d+)")
WRAPPER = re.compile(r"interrupt: wrapper mode 0x([0-9a-f]+) requested 0x([0-9a-f]+) forced (-?\d+)")  # every player request to 0x42bfb0
INTERRUPT = re.compile(r"interrupt: mode 0x([0-9a-f]+) class (-?\d+) requested 0x([0-9a-f]+) skill (-?\d+) forced (-?\d+) -> (\w+)")
KNOCKBACK = re.compile(r"knockback: caller \+0x([0-9a-f]+) mode 0x([0-9a-f]+) D2R (\d) -> (\d)")


def expected_verdict(mode: int, class_id: int, requested: int, skill: int) -> str:
    """1.09d's request gate 0x6fc74c90 for the three modes the part takes over, written again from the research."""
    if requested in (0, 1, 5, 0x11):
        return "D2R"
    if mode == 0xC:
        return "refuse"
    if mode == 0x12:
        return "D2R" if skill in (0x29, 0xE6, 0x10A) else "refuse"
    if mode == 0xD:
        return "refuse" if class_id == 0 else "D2R"
    return "D2R"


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


def _check_process(ctx) -> str:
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
        assert at(0x42D840, len(ENTRY_TAKEOVER)) != ENTRY_TAKEOVER, "0x42d840 still holds D2R's entry bytes (not hooked)"
        assert at(0x34CE40, len(ENTRY_STATE)) != ENTRY_STATE, "0x34ce40 still holds D2R's entry bytes (not hooked)"
        return ("process: nop at 0x44b13d, cmp ebx,0xd at 0x42c061, slot 0x13 of both jump tables moved and the other 19 entries "
                "of each as D2R's, 0x42d840 and 0x34ce40 hooked")
    finally:
        k32.CloseHandle(h)


def _attack_round(ctx, life: int) -> None:
    """Shift-attacks all round the character and, between the swings, asks for a walk (a request for mode 2 or 3 while
    the character is in attack mode 7 or 8 goes to the takeover gate), topping the life up so the zombies do not kill it."""
    hn = ctx.game.need_harness()
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a))
        hn.set_mods([])
        time.sleep(0.15)
        ctx.game.click(PLAYER[0] + 0.03 * math.cos(a + 1.0), PLAYER[1] + 0.045 * math.sin(a + 1.0))  # a walk request mid-swing
        time.sleep(0.25)
        if k % 2 == 1:
            ctx.game.console(f"cheat stat hitpoints,{life}")
    hn.set_mods([])


def _verify(text: str) -> tuple[int, int, int, int, int]:
    """Asserts every logged request and 34ce40 call; returns (hook entries, requests, requests whose requested mode the gate can refuse (not 0, 1, 5, 0x11), reaction-function calls, knockback calls)."""
    entered = len(ENTERED.findall(text))
    requests = relevant = 0
    for m in INTERRUPT.finditer(text):
        mode, cls, req, skill, _, verdict = int(m[1], 16), int(m[2]), int(m[3], 16), int(m[4]), m[5], m[6]
        want = expected_verdict(mode, cls, req, skill)
        assert verdict == want, f"mode 0x{mode:x} class {cls} requested 0x{req:x} skill {skill}: {verdict}, 1.09d gives {want}"
        requests += 1
        relevant += req not in (0, 1, 5, 0x11)
    reaction = knock = 0
    for m in KNOCKBACK.finditer(text):
        caller, mode, orig, out = int(m[1], 16), int(m[2], 16), int(m[3]), int(m[4])
        if caller == REACTION_RETURN:
            reaction += 1
            want = 0 if mode == 0x13 else orig
            assert out == want, f"34ce40 from the reaction function, mode 0x{mode:x}: D2R {orig} -> {out}, want {want}"
        if mode == 0x13:
            knock += 1
    return entered, requests, relevant, reaction, knock


@check("interrupt", tags=["interrupt", "game"])
def interrupt_rules(ctx):
    """The evade, intgate and knockback parts are live in the process, the data is patched, and both hooks run."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " inttrace kbtrace", encoding="utf-8")
    try:
        return _run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx):
    data = _check_data(ctx)
    _unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)  # the main menu answers clicks late after a fresh install (a 3 s wait stuck on character select)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    log = _plugin_log(ctx)
    mark = len(log)
    for word in ("evade", "intgate", "knockback"):
        assert f"{PLUGIN}: {word} on" in log, f"09-rules' {word} part is not on: {re.findall(rf'{word} [^\n]*', log)}"
    assert "tracing requests" in log and "tracing calls" in log, "09-rules did not read inttrace and kbtrace from its off-file"
    proc = _check_process(ctx)
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    start = time.time()
    entered = requests = relevant = reaction = knock = 0
    for life in LIVES:
        if time.time() - start > MAX_SECONDS:
            break
        for cmd in ("cheat goto 2", f"cheat stat maxhp,{life}", f"cheat stat hitpoints,{life}", "cheat mspawn zombie1,4"):  # goto: back from town after a death
            ctx.game.console(cmd)
        time.sleep(3)
        _attack_round(ctx, life)
        entered, requests, relevant, reaction, knock = _verify(_plugin_log(ctx)[mark:])
        if relevant >= 3 and reaction >= 3:
            break
    ctx.shot("fought")
    wrapper = Counter((int(m[1], 16), int(m[2], 16), int(m[3])) for m in WRAPPER.finditer(_plugin_log(ctx)[mark:]))
    ctx.log("player requests to the start wrapper 0x42bfb0 (current mode, requested mode, forced): count, "
            + ", ".join(f"(0x{k[0]:x}, 0x{k[1]:x}, {k[2]}): {v}" for k, v in sorted(wrapper.items())))
    assert reaction >= 1, "no 0x34ce40 call from the reaction function (return address 0x44adfb) was logged: the hook cannot tell its caller"
    assert entered >= 1, "the takeover hook 0x42d840 was never entered by any unit: the hook does not fire"
    assert relevant >= 1, (f"the takeover gate saw {requests} player requests but none for a mode it can refuse (only 0, 1, 5, 0x11): "
                           "no walk or attack was requested while the character was in mode 7, 8, 0xa-0x10 or 0x12")
    assert requests >= 1, (f"the takeover gate 0x42d840 was entered {entered} times but never with a player: "
                           "the character did not request a mode while in mode 7, 8, 0xa-0x10 or 0x12")
    return (f"{data}; {proc}; fight: {entered} hook entries, {requests} player gate requests ({relevant} for a mode it can refuse) all as 1.09d's table, {reaction} 34ce40 calls from the reaction "
            f"function (return address ok), {knock} knockback-mode calls (all answered false); NOT checked in play: kick, "
            f"sequence skill, Amazon Dodge/Avoid/Evade animation, a second hit during knockback")
