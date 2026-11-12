"""Game check for open wounds (#27): the wound is 1.09d's. A target gets a timed life regen of -(9 * clvl + 40) (stock
D2R: a five-segment level curve), halved on a boss, with state 62.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module open_wounds_checks run open-wounds --slot N

The check closes the game, turns on `owtrace` in the 09-rules off-file, enters Hell on `lodcheck`, sets open wounds 100%
(the roll is D2R's own, so a certain proc makes every hit a sample) and a big max life, spawns zombies and shift-attacks.
09-rules' open_wounds part logs every wound: the attacker's level, the target's type, boss, the amount fed to the timed
stat. Every logged wound is checked exactly against the model. The check also reads the running process: D2RCore's stamp
and the patched curve (D2R's own event 15 at 0x584170 is dead code in this install: D2RCore runs its own copy).

Boss case (optional): after the zombies the check turns minions off, spawns a unique with `cheat monster player unique:N`
(docs/research/test-spawns.md; untested in game when written) and attacks it. If no boss wound is logged the case is
skipped and said so; the halving itself is also in the C++ unit test.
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
from crushing_blow_checks import HELL, PLAYER, _modules, _unlock_hell  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, read  # noqa: E402
from skeleton_checks import PLAY, PLUGIN, _plugin_log

CHANCE = 100
MAX_LIFE, LIFE = 100000, 50000
WANT_NORMAL = 5
MAX_SECONDS = 540  # hard wall-clock cap for the fights
MAX_ROUNDS = 4
ZOMBIE_ROW = 5  # monstats row of zombie1 (a plain land monster) for unique:<row>
CORE_STAMP = 0x6ab37824  # D2RCore.dll of D2RLoader 1.3.1
BODY, CURVE, SLOT = 0x3ce6c0, 0x3ce753, 0x3ce878
LINE = re.compile(r"openwounds: level (\d+) target (-?\d+) boss (\d) amount (-?\d+) ")


def _wounds(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in LINE.finditer(_plugin_log(ctx)[mark:])]


def _attack_round(ctx) -> None:
    hn = ctx.game.need_harness()
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a))
        time.sleep(0.4)
    hn.set_mods([])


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
        code = read(h, core + CURVE, 18)
        assert code[:7] == bytes.fromhex("89c14889faff15") and code[11:14] == bytes.fromhex("89c3e9"), (
            f"curve code is {code.hex()}, not mov ecx,eax / mov rdx,rdi / call [slot] / mov ebx,eax / jmp")
        disp = struct.unpack_from("<i", code, 7)[0]
        assert CURVE + 11 + disp == SLOT, f"the call reads 0x{CURVE + 11 + disp:x}, not the slot 0x{SLOT:x}"
        target = struct.unpack("<Q", read(h, core + SLOT, 8))[0]
        assert rules <= target < rules + rules_size, f"slot holds 0x{target:x}, outside 09-rules.dll"
        return f"D2RCore stamp ok, curve 0x{CURVE:x} calls into 09-rules through the slot at 0x{SLOT:x}"
    finally:
        k32.CloseHandle(h)


def _verify(wounds) -> tuple[int, int]:
    """Asserts each wound on a monster is 1.09d's. Returns (normal wounds, boss wounds)."""
    normal = boss = 0
    for level, target, is_boss, amount in wounds:
        if target != 1:
            continue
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
    _unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(3)
    ctx.game.click(*HELL)
    time.sleep(14)
    mark = len(_plugin_log(ctx))
    log = _plugin_log(ctx)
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
    # boss case: a unique (bit 8), no minions
    ctx.game.console("cheat nominions 1")
    _fight(ctx, mark, f"cheat monster player unique:{ZOMBIE_ROW}", lambda n, b: b >= 1, start)
    ctx.game.console("cheat resetnominions")
    ctx.shot("fought")
    wounds = _wounds(ctx, mark)
    normal, boss = _verify(wounds)
    note = (f"{boss} boss wounds all halved" if boss
            else "boss case skipped: no unique spawned or hit (spawn method untested in game)")
    return f"{len(wounds)} wounds logged: {normal} normal-monster wounds all -(9*clvl+40), {note}; {patch}"
