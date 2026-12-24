"""Game check for monster life and experience by player count (#60, #354): a monster has 1.09d's for the players in the game.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module monster_hp_checks run monster-hp --slot N

The check closes the game, unlocks Hell on `lodcheck`, enters Hell with the monhp part's `hptrace` word on and, for 1, 3 and
8 players (the part's test-only console command `monhp-players N`, which calls D2R's server-side players setter 0x425a60),
spawns zombies (fetish1, `cheat monster player 141`) in the Blood Moor. The part logs the init struct D2R's
builder filled (its player count, the game's player count 0x4251e0, D2R's own life percent, the percent it stored) and, after D2R's init, the monster's max
life stat. Per player count, each logged monster must have
  - a struct player count, a game player count and a stat 100 equal to the `players` setting,
  - the life percent monster_hp.percent() gives (0, 200, 525),
  - a max life in the set monster_hp.possible() builds from the monstats MinHP(H)..MaxHP(H) of fetish1 (read from the
    slot's compiled monstats.txt; the one-player lives must lie inside that range, which proves the columns are the roll),
  - the experience percent monster_hp.exp_percent() gives (0, 150, 350; D2R's own are 0, 100, 350) and an experience stat of
    the one-player value plus that percent.
It is exact per monster, not statistical: the roll is D2R's own and unknown, but the result is a function of it. The one-player
lives show the range; the 3 and 8 player lives must be members of the sets above (a wrong percent leaves them). At least 10
monsters per count are needed. Stock D2R's own percents are logged as "was" and reported.
"""
import csv
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import monster_hp  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

HELL = (0.5, 0.542)  # in the Select Difficulty dialog after Play
ZOMBIE = "fetish1"
PLAYERS = (1, 3, 8)
WANT = 10  # monsters per player count
STRUCT = re.compile(r"monhp: struct players (-?\d+) game players (-?\d+) life percent (-?\d+) -> (-?\d+) experience percent (-?\d+) -> (-?\d+) level (\d+)")
LIFE = re.compile(r"monhp: life class (\d+) players (-?\d+) life percent (-?\d+) stat100 (-?\d+) max life (-?\d+) \(x256\) = (-?\d+) experience (-?\d+)")


def _range(ctx) -> tuple[int, int, int]:
    """MinHP(H), MaxHP(H) and the row (class id) of fetish1 in the slot's compiled monstats.txt."""
    slot = Path(ctx.cfg.mod_dir(ctx.slot)).parents[1]
    path = slot / "d2rloader" / "data" / "compiler" / "3.3.0" / "data" / "global" / "excel" / "monstats.txt"
    if not path.is_file():
        ctx.skip(f"no compiled monstats.txt at {path}")
    with open(path, encoding="utf-8", errors="replace") as f:
        rows = list(csv.reader(f, delimiter="\t"))
    head = rows[0]
    for index, row in enumerate(rows[1:]):
        if row[0] == ZOMBIE:
            return int(row[head.index("MinHP(H)")]), int(row[head.index("MaxHP(H)")]), index
    ctx.skip(f"{ZOMBIE} is not in {path}")


def _set_players(ctx, n: int) -> None:
    """The players setting through the monhp part's test command (only registered under hptrace)."""
    mark = len(plugin_log(ctx, PLUGIN))
    assert ctx.game.console(f"monhp-players {n}"), f"console refused monhp-players {n}"
    time.sleep(1)
    assert f"monhp: players setting {n}" in plugin_log(ctx, PLUGIN)[mark:], f"monhp-players {n} did not reach the part (not registered?)"


def _lives(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in LIFE.finditer(plugin_log(ctx, PLUGIN)[mark:])]


def _structs(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in STRUCT.finditer(plugin_log(ctx, PLUGIN)[mark:])]


@check("monster-hp", tags=["monster-hp", "game"])
def monster_hp_by_players(ctx):
    """A Hell monster's max life is 1.09d's for 1, 3 and 8 players."""
    low, high, cls_id = _range(ctx)
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " hptrace", encoding="utf-8")
    try:
        unlock_hell(ctx)
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(12)
        ctx.game.click(*PLAY)
        time.sleep(4)
        ctx.game.click(*HELL)
        time.sleep(16)
        ctx.shot("entered")
        log = plugin_log(ctx, PLUGIN)
        assert f"{PLUGIN}: monhp on" in log, "09-rules' monhp part is not on (off-file, image or bytes?)"
        assert "damage and attack rating per player off" in log, "the per-player damage step is not patched"
        assert "tracing inits" in log, "09-rules did not read hptrace from its off-file"
        for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", "cheat stat maxhp,100000", "cheat stat hitpoints,50000"):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(0.5)
        time.sleep(3)
        report = []
        base_exp = 0  # the one-player experience
        for players in PLAYERS:
            _set_players(ctx, players)
            mark = len(plugin_log(ctx, PLUGIN))
            for _ in range(6):
                ctx.game.console("cheat stat hitpoints,50000")
                for _ in range(6):  # `monster player <row>` spawns one at the character (docs/research/test-spawns.md)
                    ctx.game.console(f"cheat monster player {cls_id}")
                    time.sleep(1.0)
                time.sleep(3)
                if len([x for x in _lives(ctx, mark) if x[0] == cls_id]) >= WANT:
                    break
            ctx.shot(f"players{players}")
            lives = [x for x in _lives(ctx, mark) if x[0] == cls_id]  # class, players, percent, stat100, raw, points, experience
            structs = _structs(ctx, mark)
            assert len(lives) >= WANT, f"{players} players: {len(lives)} {ZOMBIE} lives logged, want {WANT}"
            assert structs, f"{players} players: no init struct logged"
            want_pct = monster_hp.percent(players)
            for cls, n, pct, s100, raw, points, exp in lives:
                assert n == players, f"{players} players: the struct says {n} players ({lives[:3]})"
                assert s100 == players, f"{players} players: stat 100 is {s100}"
                assert pct == want_pct, f"{players} players: life percent {pct}, 1.09d has {want_pct}"
                assert raw == points << 8, f"{players} players: max life {raw} is not a whole number of points"
            exps = {x[6] for x in lives}
            if players == 1:
                assert len(exps) == 1 and min(exps) > 0, f"one player: experience stats {exps}, want one value above 0"
                base_exp = min(exps)
            want_exp = monster_hp.exp_percent(players)
            assert exps == {base_exp + base_exp * want_exp // 100}, (
                f"{players} players: experience {exps}, 1.09d has {base_exp} + {want_exp}%")
            assert {s[5] for s in structs} == {want_exp}, f"{players} players: experience percents {({s[5] for s in structs})}, want {want_exp}"
            points = sorted({x[5] for x in lives})
            if players == 1:
                assert points[0] >= low and points[-1] <= high, (
                    f"one-player lives {points} are outside the monstats MinHP(H)..MaxHP(H) {low}..{high}")
            allowed = monster_hp.possible(low, high, players)
            bad = [p for p in points if p not in allowed]
            assert not bad, f"{players} players: lives {bad} are not 1.09d's (roll {low}..{high} + {want_pct}%): {points}"
            assert all(s[1] == players for s in structs), (
                f"{players} players: D2R's count 0x4251e0 says {sorted({s[1] for s in structs})} (the game type byte +0x101 not 1..3?)")
            was = sorted({s[2] for s in structs})
            report.append(f"{players} players: {len(lives)} monsters, lives {points[0]}..{points[-1]} all in the 1.09d set, "
                          f"percent {want_pct} (D2R's was {was}), experience +{want_exp}% (D2R's was {sorted({s[4] for s in structs})})")
        _set_players(ctx, 1)
        return "; ".join(report)
    finally:
        if before is None:
            if off.is_file():
                off.unlink()
        else:
            off.write_text(before, encoding="utf-8")
