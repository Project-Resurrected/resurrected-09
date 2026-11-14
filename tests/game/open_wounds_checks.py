"""Game check for open wounds (#27): the wound is 1.09d's. A target gets a timed life regen of -(9 * clvl + 40) (stock
D2R: a five-segment level curve), halved on a boss, with state 62.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module open_wounds_checks run open-wounds --slot N

The check closes the game, turns on `owtrace` in the 09-rules off-file, enters Hell on `lodcheck`, sets open wounds 100%
(the roll is D2R's own, so a certain proc makes every hit a sample) and a big max life, spawns zombies and shift-attacks.
09-rules' open_wounds part logs every wound: the attacker's level, the target's type, boss, the amount fed to the timed
stat. Every logged wound is checked exactly against the model. The check also reads the running process: D2RCore's stamp
and the patched curve (D2R's own event 15 at 0x584170 is dead code in this install: D2RCore runs its own copy).

Boss case: after the zombies the check turns minions off, spawns a unique with `cheat nominions 1` / `cheat monster player
unique:N` (docs/research/test-spawns.md) and attacks it. The trace logs the monster's type flags; the check tests the bits
(2 / 4 / 8, never an equality: a unique also carries bit 1, and may roll a champion bit 4) and asserts that a monster with
one of them is a boss and takes the halved amount, and one without is not. No boss wound logged fails the check.

Duration (100 frames, D2R 200): the check cannot read the timed stat's end frame (the trace logs the amount, and the stat
block is built on D2RCore's stack), so it asserts the running process holds the patched bytes, which include the store of 100
over the block's duration, and that the .rdata block it overrides is untouched.
"""
import ctypes
import math
import re
import struct
import sys
import time
from pathlib import Path

from game_checks import check

import os
import game_checks

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import open_wounds  # noqa: E402
from crushing_blow_checks import HELL, PLAYER, _modules  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, read  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

CHANCE = 100
MAX_LIFE, LIFE = 100000, 50000
WANT_NORMAL = 5
MAX_SECONDS = 540  # hard wall-clock cap for the fights
MAX_ROUNDS = 4
ZOMBIE_ROW = 5  # monstats row of zombie1 (a plain land monster) for unique:<row>
CORE_STAMP = 0x6ab37824  # D2RCore.dll of D2RLoader 1.3.1
BODY, CURVE, NEG, RESUME, SLOT, BLOCK = 0x3ce6c0, 0x3ce753, 0x3ce7ea, 0x3ce802, 0x3ce878, 0x630160
FRAMES = 100  # 1.09d's duration; D2R's block says 200
BOSS_BITS = 0x2 | 0x4 | 0x8  # Super Unique, Champion, Unique
LINE = re.compile(r"openwounds: level (\d+) target (-?\d+) boss (\d) types (\d+) amount (-?\d+) ")


def _wounds(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in LINE.finditer(plugin_log(ctx, PLUGIN)[mark:])]


def _attack_round(ctx) -> None:
    hn = ctx.game.need_harness()
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a))
        time.sleep(0.4)
    hn.set_mods([])


def expected_patch() -> bytes:
    """The 50 bytes at CURVE, built from the disassembly (not from the plugin's code)."""
    def rel(target: int, at: int, length: int) -> bytes:
        return struct.pack("<i", target - (at + length))

    out = bytes.fromhex("89c1" "4889fa" "ff15") + rel(SLOT, CURVE + 5, 6)  # mov ecx,eax / mov rdx,rdi / call [slot]
    out += bytes.fromhex("89c3" "f7db")  # mov ebx,eax / neg ebx
    out += bytes.fromhex("4889742420" "48897c2428")  # mov [rsp+0x20],rsi / mov [rsp+0x28],rdi
    out += bytes.fromhex("0f2805") + rel(BLOCK, CURVE + len(out), 7)  # movaps xmm0,[block]
    out += bytes.fromhex("0f11442430")  # movups [rsp+0x30],xmm0
    out += bytes.fromhex("c7442438") + struct.pack("<i", FRAMES)  # mov dword [rsp+0x38],100
    out += b"\xe9" + rel(RESUME, CURVE + len(out), 5)  # jmp 0x3ce802
    assert len(out) == 50
    return out


def _check_patch(ctx) -> str:
    """The running process holds the patched body where D2RCore's event 15 reads it."""
    h = k32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, ctx.game.pids()[0])
    assert h, f"OpenProcess failed ({ctypes.get_last_error()})"
    try:
        mods = _modules(h)
        core, _ = mods["d2rcore.dll"]
        rules, rules_size = mods["09-rules.dll"]
        head = read(h, core, 0x400)
        stamp = struct.unpack_from("<I", head, struct.unpack_from("<I", head, 0x3C)[0] + 8)[0]
        assert stamp == CORE_STAMP, f"D2RCore stamp 0x{stamp:x}, expected 0x{CORE_STAMP:x}"
        want = expected_patch()
        code = read(h, core + CURVE, len(want) + 16)
        assert code[:len(want)] == want, f"patch is {code[:len(want)].hex()}, expected {want.hex()}"
        assert set(code[len(want):]) == {0x90}, f"bytes behind the patch are {code[len(want):].hex()}, not nop"
        assert read(h, core + NEG, 2) == b"\xf7\xdb", "the kept code at 0x3ce7ea is gone"
        assert read(h, core + BLOCK, 16) == struct.pack("<4I", 0, 1, 200, 74), ".rdata block was written"
        target = struct.unpack("<Q", read(h, core + SLOT, 8))[0]
        assert rules <= target < rules + rules_size, f"slot holds 0x{target:x}, outside 09-rules.dll"
        return (f"D2RCore stamp ok, 50-byte patch at 0x{CURVE:x} as disassembled (calls 09-rules through the slot at "
                f"0x{SLOT:x}, stores {FRAMES} at [rsp+0x38], jmp 0x{RESUME:x}), .rdata block untouched")
    finally:
        k32.CloseHandle(h)


def _verify(wounds) -> tuple[int, int]:
    """Asserts each wound on a monster is 1.09d's. Returns (normal wounds, boss wounds).

    The boss flag must agree with the type bits (tested, not compared: a unique is 1 | 8, a champion 1 | 4 | 8), and the
    test monsters (zombie rows) are not bosses otherwise."""
    normal = boss = 0
    for level, target, is_boss, types, amount in wounds:
        if target != 1:
            continue
        assert bool(is_boss) == bool(types & BOSS_BITS), f"level {level}: boss {is_boss} with type bits 0x{types:x}"
        want = open_wounds.classic(level, boss=bool(is_boss))
        stock = open_wounds.d2r(level, champion_or_unique=bool(is_boss))
        assert amount == want, f"level {level} boss {is_boss}: wound {amount}, 1.09d gives {want}, stock D2R {stock}"
        normal += not is_boss
        boss += bool(is_boss)
    return normal, boss


@check("open-wounds", tags=["open-wounds", "game"])
def open_wounds_amount(ctx):
    """An open wound is -(9 * clvl + 40) life regen on a monster, halved on a boss (stock D2R: its level curve)."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " owtrace", encoding="utf-8")
    try:
        return _run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _fight(ctx, mark, spawn, done, start):
    for _ in range(MAX_ROUNDS):
        if time.time() - start > MAX_SECONDS:
            break
        for cmd in (f"cheat stat hitpoints,{LIFE}", spawn):
            ctx.game.console(cmd)
        time.sleep(3)
        _attack_round(ctx)
        if done(*_verify(_wounds(ctx, mark))):
            break


def _run(ctx):
    unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(3)
    ctx.game.click(*HELL)
    time.sleep(14)
    mark = len(plugin_log(ctx, PLUGIN))
    log = plugin_log(ctx, PLUGIN)
    assert f"{PLUGIN}: openwounds on" in log, "09-rules' openwounds part is not on (off-file or image?)"
    assert "tracing wounds" in log, "09-rules did not read owtrace from its off-file"
    patch = _check_patch(ctx)
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}",
                f"cheat stat item_openwounds,{CHANCE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    start = time.time()
    _fight(ctx, mark, "cheat mspawn zombie1,6", lambda n, b: n >= WANT_NORMAL, start)
    wounds = _wounds(ctx, mark)
    assert wounds, "no wound logged by 09-rules' openwounds part"
    normal, _ = _verify(wounds)
    assert normal >= WANT_NORMAL, f"{normal} normal-monster wounds of {len(wounds)} logged, want {WANT_NORMAL}"
    # boss case: a unique (bits 1 | 8, maybe a champion's 4), no minions
    assert ctx.game.console("cheat nominions 1"), "console refused nominions"
    try:
        _fight(ctx, mark, f"cheat monster player unique:{ZOMBIE_ROW}", lambda n, b: b >= 1, start)
    finally:
        ctx.game.console("cheat resetnominions")
    ctx.shot("fought")
    wounds = _wounds(ctx, mark)
    normal, boss = _verify(wounds)
    assert boss >= 1, (f"no boss wound in {len(wounds)} logged ({normal} normal): the unique from `cheat monster player "
                       f"unique:{ZOMBIE_ROW}` was not spawned or never hit")
    flagged = sorted({types for _, t, _, types, _ in wounds if t == 1 and types & BOSS_BITS})
    return (f"{len(wounds)} wounds logged: {normal} normal-monster wounds all -(9*clvl+40), {boss} boss wounds all halved "
            f"(type bits seen {', '.join(f'0x{t:x}' for t in flagged)}, tested with & 0x{BOSS_BITS:x}); {patch}; the "
            f"duration is read from the patched bytes, not from the stat's end frame")
