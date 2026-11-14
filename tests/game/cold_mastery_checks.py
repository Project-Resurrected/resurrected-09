"""Game check for Cold Mastery as 1.09d has it (#172): the skill takes a percent of a monster's cold resist, not a flat
10 + 100 * (lvl - 1). 1.09d: res -= pct * res / 100 with pct from D2Common Ordinal 11034 over Param1/Param2 (10/100): 23 at
level 1, 85 at level 20, only when the resist is at least 1; a monster at 100 or more is skipped.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module cold_mastery_checks run cold-mastery --slot N

The check closes the game, turns on `cmtrace` in the 09-rules off-file, enters Hell on `lodcheck`, gives the Barbarian
cold damage (`cheat stat coldmindam/coldmaxdam`) and Cold Mastery (`cheat sklvl`), spawns by name (`cheat mspawn`, no
wandering; docs/research/test-spawns.md) a monster with 50% cold resist (blunderbore4) and shift-attacks it at skill level 1
and again at 20; then a cold-immune one (frozenhorror1 is 100 in Hell) at level 20. 09-rules' coldmastery part logs every
stat-335 step: the resist going in, the flat amount D2R took (= the stat's value) and the result. The check asserts, per
line, the result is 1.09d's `res - pct*res/100` for a resist under 100, the stat's value is 23 (level 1) and 85 (level
20), and an immune monster's resist comes out unchanged.
"""
import math
import re
import time
from pathlib import Path

import game_checks
from game_checks import check

from crushing_blow_checks import HELL, PLAYER
from skeleton_checks import PLUGIN, unlock_hell
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

PCT = {1: 23, 20: 85}  # Ordinal 11034 over Param1 10 / Param2 100
MAX_LIFE, LIFE = 100000, 50000
MAX_ROUNDS = 5
LINE = re.compile(r"coldmastery: resist (-?\d+) flat (-?\d+) out (-?\d+)")


def pct(level: int) -> int:
    return min(10 + (110 * level) // (level + 6) * 90 // 100, 100)


def _steps(ctx, mark: int) -> list[tuple[int, int, int]]:
    return [tuple(int(v) for v in m.groups()) for m in LINE.finditer(plugin_log(ctx, PLUGIN)[mark:])]


def _attack_round(ctx) -> None:
    hn = ctx.game.need_harness()
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a))
        time.sleep(0.4)
    hn.set_mods([])


def _stage(ctx, level: int, spawn: str, want):
    """Sets Cold Mastery to `level`, spawns, attacks until want(steps) holds; returns the steps."""
    assert ctx.game.console(f"cheat sklvl Cold Mastery,{level}"), "console refused sklvl"
    time.sleep(1)
    mark = len(plugin_log(ctx, PLUGIN))
    steps: list[tuple[int, int, int]] = []
    for _ in range(MAX_ROUNDS):
        for cmd in (f"cheat stat hitpoints,{LIFE}", spawn):
            ctx.game.console(cmd)
        time.sleep(3)
        _attack_round(ctx)
        steps = _steps(ctx, mark)
        if want(steps):
            break
    return steps


@check("cold-mastery", tags=["cold-mastery", "game"])
def cold_mastery_percent(ctx):
    """Cold Mastery takes pct% of a non-immune monster's cold resist (23 at level 1, 85 at 20) and leaves an immune one."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " cmtrace", encoding="utf-8")
    try:
        return _run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx):
    unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(3)
    ctx.game.click(*HELL)
    time.sleep(14)
    log = plugin_log(ctx, PLUGIN)
    assert f"{PLUGIN}: coldmastery on" in log, "09-rules' coldmastery part is not on (off-file, image or bytes?)"
    assert "tracing steps" in log, "09-rules did not read cmtrace from its off-file"
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}",
                "cheat stat tohit,100000", "cheat stat coldmindam,200", "cheat stat coldmaxdam,200"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    got = {}
    for level in (1, 20):
        steps = _stage(ctx, level, "cheat mspawn blunderbore4,2",
                       lambda s: any(0 < r < 100 and f == pct(level) for r, f, _ in s))
        under = [(r, f, o) for r, f, o in steps if 0 < r < 100]
        assert under, f"level {level}: no stat-335 step on a monster under 100 cold resist ({len(steps)} steps: {steps[:6]})"
        for r, f, o in under:
            assert f == pct(level), f"level {level}: stat 335 took {f} (resist {r}), 1.09d's percent is {pct(level)}"
            assert o == r - pct(level) * r // 100, f"level {level}: resist {r} -> {o}, 1.09d gives {r - pct(level) * r // 100}"
        got[level] = under[0]
    steps = _stage(ctx, 20, "cheat mspawn frozenhorror1,1", lambda s: any(r >= 100 for r, _, _ in s))
    immune = [(r, f, o) for r, f, o in steps if r >= 100]
    other = re.findall(r"coldmastery: other stat (\d+) resist (-?\d+) out (-?\d+)", plugin_log(ctx, PLUGIN)[-60000:])
    assert immune, (f"no stat-335 step on an immune monster ({len(steps)} steps: {steps[:6]}); other-stat steps seen: "
                    f"{sorted({(int(a), int(b)) for a, b, _ in other})[:12]}")
    for r, f, o in immune:
        assert o == r, f"immune monster: resist {r} -> {o}, must be unchanged (1.09d skips it)"
    ctx.shot("fought")
    g1, g20 = got[1], got[20]
    return (f"non-immune monster: level 1 took {g1[1]}% (resist {g1[0]} -> {g1[2]}), level 20 took {g20[1]}% "
            f"(resist {g20[0]} -> {g20[2]}), all lines = res - pct*res/100; immune monster: {len(immune)} steps at "
            f"resist {sorted({r for r, _, _ in immune})}, all unchanged")
