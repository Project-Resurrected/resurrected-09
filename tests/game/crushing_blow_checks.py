"""Game check for crushing blow (#28): the divisors are 1.09d's. A boss loses life / 10 (stock D2R: life / 8), any
other monster life / 4, less the target's damage resist percent.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module crushing_blow_checks run crushing-blow --slot N

The check closes the game, unlocks Hell on `lodcheck`, enters Hell, sets crushing blow 100% (the roll is D2R's own and
untouched, so a certain proc makes every hit a sample) and a big max life, spawns zombies and Andariel and
shift-attacks. 09-rules' crushing_blow part logs each blow (cbtrace in the off-file): target type, pet, boss, the base
fed to D2R's code, the life around it and the target's resist. Every logged blow is checked exactly against the model.
"""
import math
import os
import re
import sys
import time
from pathlib import Path

import game_checks
import game_ctl
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit.saves import finalize  # noqa: E402

import crushing_blow  # noqa: E402
from skeleton_checks import CHAR, PLAY, PLUGIN, _plugin_log  # noqa: E402

HELL = (0.5, 0.542)  # in the Select Difficulty dialog after Play
PLAYER = (0.5, 0.45)  # the character on screen
CHANCE = 100
MAX_LIFE, LIFE = 100000, 50000
WANT_NORMAL, WANT_BOSS = 5, 0
MAX_SECONDS = 540  # hard wall-clock cap for the fight
MAX_ROUNDS = 4  # 8 attacks each: at most 32 swings
LINE = re.compile(r"crushblow: target (-?\d+) pet (\d) boss (\d) base (-?\d+) -> (-?\d+) player (-?\d+) pet divisor "
                  r"(-?\d+) missile (-?\d+) players (-?\d+) resist (-?\d+) life (-?\d+) -> (-?\d+) result (-?\d+)")


def _unlock_hell(ctx) -> None:
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    if not path.is_file():
        ctx.skip(f"no {CHAR}.d2s in the slot's saves: run the skeleton checks first")
    data = bytearray(path.read_bytes())
    data[0x15] = 0x0f
    data[0x98:0x9b] = b"\x00\x00\x80"
    finalize(path, data)


def _blows(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in LINE.finditer(_plugin_log(ctx)[mark:])]


def _attack_round(ctx) -> None:
    hn = ctx.game.need_harness()
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a))
        time.sleep(0.4)
    hn.set_mods([])


def _verify(blows) -> tuple[int, int, int]:
    """Asserts each monster blow is 1.09d's. Returns (normal blows, boss blows, blows where stock D2R differs)."""
    normal = boss = differ = 0
    for target, pet, is_boss, base, fed, player, petdiv, missile, players, resist, l0, l1, result in blows:
        if target != 1 or pet or l0 <= 0 or players != 1:
            continue
        want = crushing_blow.classic(l0, resist, boss=bool(is_boss), missile=missile)
        stock = crushing_blow.d2r(l0, resist, boss=bool(is_boss), missile=missile)
        assert l1 == want, (f"boss {is_boss} life {l0} resist {resist} missile {missile}: life became {l1}, 1.09d "
                            f"leaves {want}, stock D2R {stock}")
        normal += not is_boss
        boss += bool(is_boss)
        differ += want != stock
    return normal, boss, differ


@check("crushing-blow", tags=["crushing-blow", "game"])
def crushing_blow_divisors(ctx):
    """A crushing blow takes life / 4 off a monster and life / 10 off a boss (stock D2R: 8), less its resist."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " cbtrace", encoding="utf-8")
    try:
        return _run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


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
    assert f"{PLUGIN}: crushblow on" in log, "09-rules' crushblow part is not on (off-file, image or D2RCore bytes?)"
    assert "tracing blows" in log, "09-rules did not read cbtrace from its off-file"
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}",
                f"cheat stat item_crushingblow,{CHANCE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    start = time.time()
    for _ in range(MAX_ROUNDS):
        if time.time() - start > MAX_SECONDS:
            break
        for cmd in (f"cheat stat hitpoints,{LIFE}", "cheat mspawn zombie1,6"):
            ctx.game.console(cmd)
        time.sleep(3)
        _attack_round(ctx)
        normal, boss, _ = _verify(_blows(ctx, mark))
        if normal >= WANT_NORMAL and boss >= WANT_BOSS:
            break
    ctx.shot("fought")
    blows = _blows(ctx, mark)
    assert blows, "no blow logged by 09-rules' crushblow part"
    normal, boss, differ = _verify(blows)
    assert normal >= WANT_NORMAL, f"{normal} normal-monster blows of {len(blows)} logged, want {WANT_NORMAL}"
    assert boss >= WANT_BOSS, f"{boss} boss blows of {len(blows)} logged, want {WANT_BOSS}"
    return (f"{len(blows)} blows logged: {normal} normal monster blows all life/4 less resist, {boss} boss blows (boss branch: the C++ unit test)")
