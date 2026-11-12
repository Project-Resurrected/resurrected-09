"""Game check for Ignore Target Defense and -% Target Defense (#35): the defense the to-hit roll sees is 1.09d's.

1.09d (docs/research/reduce-defense-35.md): Ignore Target Defense (stat 115) zeroes the defense of a monster outside the
boss set (champions, uniques, super uniques, act and quest bosses) and is refused on those; -% Target Defense (stat 116)
leaves stat% of the defense on EVERY target (no halving on bosses). Stock D2R lets ITD work on a champion and removes
stat% (halved on bosses), so a stat of 50 leaves 75% on a boss there and 50% in 1.09d.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module reduce_defense_checks run reduce-defense --slot N

The check closes the game, turns on `rdtrace` in the 09-rules off-file, enters Hell on `lodcheck`, gives the character
the stats with `cheat stat item_ignoretargetac,N` / `cheat stat item_fractionaltargetac,N`, spawns targets deterministically
(`cheat mspawn zombie1,6` for plain monsters, `cheat nominions 1` + `cheat monster player unique:5` for a unique,
docs/research/test-spawns.md) and shift-attacks. 09-rules' reduce_defense part logs every attack that has stat 115 or 116:
the defender's class and type flags, whether it is in the boss set, both stats and the defense before and after. Every
logged line is checked exactly against `reduce_defense.classic`. Required, each at least once: ITD on a normal monster
(defense 0), ITD on a boss-set monster (refused), -% (stat 50) on a normal monster (half) and on a boss-set monster (half,
not D2R's three quarters). A missing case fails the check; nothing is relaxed to pass. The check also reads the running
process: the first bytes of 0x4503c0 are no longer the prologue.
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

import reduce_defense  # noqa: E402
from crushing_blow_checks import HELL, PLAYER, _modules, _unlock_hell  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, read  # noqa: E402
from skeleton_checks import PLAY, PLUGIN, _plugin_log  # noqa: E402

MAX_LIFE, LIFE = 100000, 50000
MAX_SECONDS = 540  # hard wall-clock cap for the fights
MAX_ROUNDS = 4
ZOMBIE_ROW = 5  # monstats row of zombie1 (a plain land monster) for unique:<row>
BOSS_BITS = 0x2 | 0x4 | 0x8  # Super Unique, Champion, Unique
ENTRY = 0x4503c0
PROLOGUE = bytes.fromhex("48895c240848896c24104889742418" "5741564157" "4883ec20")  # 24 bytes, the dump 0x6ab3782c
LINE = re.compile(r"reducedef: defender (-?\d+) class (-?\d+) types (\d+) umbrella (\d) itd (-?\d+) reduce (-?\d+) "
                  r"defense (-?\d+) -> (-?\d+) ")
REDUCE = 50  # a "-50% Target Defense" item


def _hits(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in LINE.finditer(_plugin_log(ctx)[mark:])]


def _attack_round(ctx) -> None:
    hn = ctx.game.need_harness()
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a))
        time.sleep(0.4)
    hn.set_mods([])


def _check_hook(ctx) -> str:
    """The running process no longer holds D2R's prologue at 0x4503c0 (the loader put its detour there)."""
    h = k32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, ctx.game.pids()[0])
    assert h, f"OpenProcess failed ({ctypes.get_last_error()})"
    try:
        mods = _modules(h)
        exe = next(iter(mods.values()))[0]  # the first module EnumProcessModulesEx lists is the main image (as dr_cap_checks)
        head = read(h, exe + ENTRY, len(PROLOGUE))
        assert head != PROLOGUE, "0x4503c0 still holds D2R's prologue: the hook is not installed"
        return f"0x{ENTRY:x} starts {head[:8].hex()} (D2R's prologue is {PROLOGUE[:8].hex()})"
    finally:
        k32.CloseHandle(h)


def _verify(hits) -> dict[str, int]:
    """Asserts each logged attack on a monster is 1.09d's. Returns the count per case."""
    seen = {"itd-normal": 0, "itd-boss": 0, "reduce-normal": 0, "reduce-boss": 0}
    for defender, cls, types, umbrella, itd, reduce, before, after in hits:
        if defender != 1:
            continue
        # the plugin works the umbrella out only when ITD is non-zero (reduce alone does not need it), so it logs 0 otherwise
        assert itd == 0 or bool(umbrella) == bool(types & BOSS_BITS), (
            f"class {cls}: umbrella {umbrella} with type bits 0x{types:x} (no class in this check is on the class rule)")
        boss = bool(types & BOSS_BITS)
        want = reduce_defense.classic(before, itd, reduce, umbrella=boss)
        stock = reduce_defense.d2r(before, itd, reduce, boss=boss)
        assert after == want, (f"class {cls} types 0x{types:x} itd {itd} reduce {reduce}: defense {before} -> {after}, "
                               f"1.09d gives {want}, stock D2R {stock}")
        kind = "boss" if boss else "normal"
        if itd != 0 and before > 0:
            seen[f"itd-{kind}"] += 1
        if itd == 0 and reduce == REDUCE and before >= 4:
            seen[f"reduce-{kind}"] += 1
            if boss:
                assert after != stock, f"defense {before} -> {after} is stock D2R's value"
    return seen


@check("reduce-defense", tags=["reduce-defense", "game"])
def reduce_defense_check(ctx):
    """Ignore Target Defense is refused on bosses and zeroes normal monsters; -50% Target Defense leaves half on both."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " rdtrace", encoding="utf-8")
    try:
        return _run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _phase(ctx, mark, start, itd, reduce, spawn, case):
    """Sets the stats, spawns and attacks until `case` has a logged attack (or rounds/time run out)."""
    for _ in range(MAX_ROUNDS):
        if time.time() - start > MAX_SECONDS:
            break
        for cmd in (f"cheat stat hitpoints,{LIFE}", f"cheat stat item_ignoretargetac,{itd}",
                    f"cheat stat item_fractionaltargetac,{reduce}", spawn):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(3)
        _attack_round(ctx)
        if _verify(_hits(ctx, mark))[case] > 0:
            return


def _run(ctx):
    _unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)  # the main menu answers clicks late after a fresh install (a click at 5 s did nothing in run pr35)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    mark = len(_plugin_log(ctx))
    log = _plugin_log(ctx)
    assert f"{PLUGIN}: reducedef on" in log, "09-rules' reducedef part is not on (off-file or image?)"
    assert "tracing hits" in log, "09-rules did not read rdtrace from its off-file"
    hook = _check_hook(ctx)
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    start = time.time()
    zombies = "cheat mspawn zombie1,6"
    _phase(ctx, mark, start, 1, 0, zombies, "itd-normal")
    _phase(ctx, mark, start, 0, REDUCE, zombies, "reduce-normal")
    assert ctx.game.console("cheat nominions 1"), "console refused nominions"
    try:
        unique = f"cheat monster player unique:{ZOMBIE_ROW}"
        _phase(ctx, mark, start, 1, 0, unique, "itd-boss")
        _phase(ctx, mark, start, 0, REDUCE, unique, "reduce-boss")
    finally:
        ctx.game.console("cheat resetnominions")
        for cmd in ("cheat stat item_ignoretargetac,0", "cheat stat item_fractionaltargetac,0"):
            ctx.game.console(cmd)
    ctx.shot("fought")
    hits = _hits(ctx, mark)
    seen = _verify(hits)
    missing = [k for k, v in seen.items() if v == 0]
    assert not missing, f"no logged attack for {missing} in {len(hits)} logged ({seen}): the case was not reached"
    flagged = sorted({types for d, _, types, _, _, _, _, _ in hits if d == 1 and types & BOSS_BITS})
    return (f"{len(hits)} attacks logged, all exactly 1.09d's defense; cases seen {seen} (boss type bits "
            f"{', '.join(f'0x{t:x}' for t in flagged)}, tested with & 0x{BOSS_BITS:x}); {hook}")
