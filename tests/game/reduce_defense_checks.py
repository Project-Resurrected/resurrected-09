"""Game check for Ignore Target Defense and -% Target Defense (#35): the defense the to-hit roll sees is 1.09d's, and the
cases are chosen so that 1.09d and stock D2R differ.

1.09d (docs/research/reduce-defense-35.md): Ignore Target Defense (stat 115) zeroes the defense of a monster outside the
boss set (champions, uniques, super uniques, act and quest bosses) and is refused on those; -% Target Defense (stat 116)
leaves stat% of the defense on EVERY target (no halving). Stock D2R (0x4503c0): ITD refused on type bits 0xa (Super, Unique),
the monstats boss flag and pets; the reduction removes stat% of the defense, the stat halved only for a player, the boss
flag, a Super Unique or a pet (NOT a Unique or Champion), ignored below 1. So a -50% stat on a normal monster, ITD on a
normal monster and ITD on a unique are the same in both builds. These differ and are required, each `after != stock`:
-30% on a normal monster (24 of 80 left; stock 56), -100% on a normal monster (80 left; stock 0), and ITD with -50% on a
Super Unique (ITD refused, 40 left; stock 60). A console champion carries bit 8 as well (flags 0xd, docs/research/
test-spawns.md) and stock refuses it too, so the "champion-only" case (type bits exactly 0x4, where stock zeroes the
defense and 1.09d does not) is not reachable from the console; if a logged target does have bits exactly 0x4 it is
asserted to differ and counted, and it is not required.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module reduce_defense_checks run reduce-defense --slot N

The check closes the game, turns on `rdtrace` in the 09-rules off-file, enters Hell on `lodcheck`, gives the character
the stats with `cheat stat item_ignoretargetac,N` / `cheat stat item_fractionaltargetac,N`, spawns targets deterministically
(`cheat mspawn zombie1,6` for plain monsters, `cheat nominions 1` + `cheat monster player unique:5` for a unique and, with
`cheat champions` toggled, a champion; `cheat multiunique 1` + `cheat monster player super:1` for Bonebreaker,
docs/research/test-spawns.md) and shift-attacks. 09-rules' reduce_defense part logs every attack that has stat 115 or 116:
the defender's class and type flags, whether it is in the boss set, both stats and the defense before and after. Every
logged line is checked exactly against `reduce_defense.classic`, and each required case needs at least MIN_HITS hits. A
missing case fails the check; nothing is relaxed to pass. The check also reads the running process (the first bytes of
0x4503c0 are no longer the prologue) and copies the 09-rules log of the run, and its `reducedef:` lines, into the run dir.
"""
import ctypes
import math
import os
import re
import shutil
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import reduce_defense  # noqa: E402
from crushing_blow_checks import HELL, PLAYER, _modules  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, read  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

MAX_LIFE, LIFE = 100000, 50000
MAX_SECONDS = 540  # hard wall-clock cap for the fights
MAX_ROUNDS = 4
ZOMBIE_ROW = 5  # monstats row of zombie1 (a plain land monster) for unique:<row>
SUPER_ROW = 1  # superuniques row (hcIdx) of Bonebreaker (skeleton1, not a boss-flag class), for super:<id>
BOSS_BITS = 0x2 | 0x4 | 0x8  # Super Unique, Champion, Unique
ENTRY = 0x4503c0
PROLOGUE = bytes.fromhex("48895c240848896c24104889742418" "5741564157" "4883ec20")  # 24 bytes, the dump 0x6ab3782c
LINE = re.compile(r"reducedef: defender (-?\d+) class (-?\d+) types (\d+) umbrella (\d) itd (-?\d+) reduce (-?\d+) "
                  r"defense (-?\d+) -> (-?\d+) ")
REDUCE = 50  # a "-50% Target Defense" item
MIN_HITS = 2  # logged attacks per required case
# Required cases: key (kind:itd:reduce, the kind from the type bits) -> must the value differ from stock D2R's.
REQUIRED = {
    "normal:1:0": False,    # ITD on a normal monster: 0 in both builds
    "normal:0:50": False,   # -50% on a normal monster: 40 of 80 in both builds
    "normal:0:30": True,    # 1.09d leaves 30% (24 of 80), stock leaves 70% (56)
    "normal:0:100": True,   # 1.09d leaves everything, stock removes everything
    "unique:1:0": False,    # ITD refused on a unique in both builds
    "champion:1:0": False,  # a console champion has bit 8 too: refused in both builds
    "super:1:50": True,     # ITD refused; 1.09d leaves 50%, stock halves the stat and leaves 75%
}


def _hits(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in LINE.finditer(plugin_log(ctx, PLUGIN)[mark:])]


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


def _kind(types: int) -> str:
    """Bit tests on the logged type bits (2 super, 4 champion, 8 unique, 0x10 minion); a champion-only monster is its own kind."""
    if types & 0x2:
        return "super"
    if types & 0x4:
        return "champion" if types & 0x8 else "champion-only"
    if types & 0x8:
        return "unique"
    return "minion" if types else "normal"


def _verify(hits) -> dict[str, int]:
    """Asserts each logged attack on a monster is 1.09d's, and that a required discriminating case is not stock D2R's
    value. Returns the number of counted hits (defense of 4 or more) per kind:itd:reduce key."""
    seen: dict[str, int] = {}
    for defender, cls, types, umbrella, itd, reduce, before, after in hits:
        if defender != 1:
            continue
        # the plugin works the umbrella out only when ITD is non-zero (reduce alone does not need it), so it logs 0 otherwise
        boss = bool(types & BOSS_BITS)
        assert itd == 0 or bool(umbrella) == boss, (
            f"class {cls}: umbrella {umbrella} with type bits 0x{types:x} (no class in this check is on the class rule)")
        want = reduce_defense.classic(before, itd, reduce, umbrella=boss)
        stock = reduce_defense.d2r(before, itd, reduce, types=types)  # no class here has the monstats boss flag (umbrella above)
        assert after == want, (f"class {cls} types 0x{types:x} itd {itd} reduce {reduce}: defense {before} -> {after}, "
                               f"1.09d gives {want}, stock D2R {stock}")
        key = f"{_kind(types)}:{itd}:{reduce}"
        if before < 4:
            continue
        if REQUIRED.get(key) or key.startswith("champion-only:1"):
            assert after != stock, f"{key}: defense {before} -> {after} is stock D2R's value"
        seen[key] = seen.get(key, 0) + 1
    return seen


@check("reduce-defense", tags=["reduce-defense", "game"])
def reduce_defense_check(ctx):
    """Ignore Target Defense and -% Target Defense are 1.09d's on normal, unique, champion and super unique targets."""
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


def _phase(ctx, mark, start, itd, reduce, spawn, keys, rounds=MAX_ROUNDS, flip_on_miss=False):
    """Sets the stats, spawns and attacks (two attack rounds per spawn) until every key in `keys` has MIN_HITS logged
    attacks (or rounds/time run out). `flip_on_miss` flips `cheat champions` when a round gave no new hit for a key: it is
    a toggle that cannot be read back, so the wrong kind (unique for champion and the reverse) is the sign to flip."""
    for _ in range(rounds):
        if time.time() - start > MAX_SECONDS:
            break
        before = _verify(_hits(ctx, mark))
        for cmd in (f"cheat stat hitpoints,{LIFE}", f"cheat stat item_ignoretargetac,{itd}",
                    f"cheat stat item_fractionaltargetac,{reduce}", spawn):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(3)
        for _ in range(2):
            _attack_round(ctx)
            seen = _verify(_hits(ctx, mark))
            if all(seen.get(k, 0) >= MIN_HITS for k in keys):
                return
        if flip_on_miss and all(seen.get(k, 0) == before.get(k, 0) for k in keys):
            assert ctx.game.console("cheat champions"), "console refused 'cheat champions'"


def _save_log(ctx):
    """Keeps the run's 09-rules log and its reducedef lines in the run dir (the slot's log is overwritten by the next run)."""
    path = os.path.join(ctx.cfg.mod_dir(ctx.slot), "d2rloader", "logs", f"{PLUGIN}.log")
    os.makedirs(ctx.run_dir, exist_ok=True)
    if os.path.isfile(path):
        shutil.copyfile(path, os.path.join(ctx.run_dir, f"{PLUGIN}.log"))
    lines = re.findall(r"[^\n]*reducedef: [^\n]*", plugin_log(ctx, PLUGIN))
    Path(ctx.run_dir, "reducedef-lines.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")


def _run(ctx):
    unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)  # the main menu answers clicks late after a fresh install (a click at 5 s did nothing in run pr35)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    mark = len(plugin_log(ctx, PLUGIN))
    log = plugin_log(ctx, PLUGIN)
    assert f"{PLUGIN}: reducedef on" in log, "09-rules' reducedef part is not on (off-file or image?)"
    assert "tracing hits" in log, "09-rules did not read rdtrace from its off-file"
    hook = _check_hook(ctx)
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    start = time.time()
    try:
        zombies = "cheat mspawn zombie1,6"
        _phase(ctx, mark, start, 1, 0, zombies, ["normal:1:0"])
        _phase(ctx, mark, start, 0, REDUCE, zombies, ["normal:0:50"])
        _phase(ctx, mark, start, 0, 30, zombies, ["normal:0:30"])
        _phase(ctx, mark, start, 0, 100, zombies, ["normal:0:100"])
        assert ctx.game.console("cheat nominions 1"), "console refused nominions"
        assert ctx.game.console("cheat multiunique 1"), "console refused multiunique"
        unique = f"cheat monster player unique:{ZOMBIE_ROW}"
        _phase(ctx, mark, start, 1, 0, unique, ["champion:1:0"], rounds=8, flip_on_miss=True)
        _phase(ctx, mark, start, 1, 0, unique, ["unique:1:0"], rounds=8, flip_on_miss=True)
        _phase(ctx, mark, start, 1, REDUCE, f"cheat monster player super:{SUPER_ROW}", ["super:1:50"])
    finally:
        for cmd in ("cheat resetnominions", "cheat multiunique 0", "cheat stat item_ignoretargetac,0",
                    "cheat stat item_fractionaltargetac,0"):
            ctx.game.console(cmd)
        ctx.shot("fought")
        _save_log(ctx)
    hits = _hits(ctx, mark)
    seen = _verify(hits)
    missing = {k: seen.get(k, 0) for k in REQUIRED if seen.get(k, 0) < MIN_HITS}
    assert not missing, (f"fewer than {MIN_HITS} logged attacks for {missing} in {len(hits)} logged ({seen}): "
                         f"the case was not reached")
    flagged = sorted({types for d, _, types, _, _, _, _, _ in hits if d == 1 and types & BOSS_BITS})
    differing = ", ".join(k for k, v in REQUIRED.items() if v)
    return (f"{len(hits)} attacks logged, all exactly 1.09d's defense; cases {dict(sorted(seen.items()))}, each required case "
            f">= {MIN_HITS} hits and the ones that must differ from stock D2R ({differing}) do; boss type bits "
            f"{', '.join(f'0x{t:x}' for t in flagged)}; {hook}")
