"""Game checks for the 1.09d table merge (#56).

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <this repo>/tests/game --module merge_checks run merge --slot <N>

  merge-tables-installed  data check on the mod folder the slot runs: both table sets are identical, the Token of
                          Absolution recipe is the enabled four-essence one and its essences drop, no placeholder item or
                          monster is reachable (monster, superunique and chest treasure classes, minions, level monster
                          lists), and no placeholder unique, set item or runeword can still spawn or complete.
  merge-lod-game-starts   a new Expansion (Lord of Destruction) character enters a game and saves on exit.
  merge-rotw-game-starts  a new Reign of the Warlock character enters a game and saves on exit.

The reachability check is the sampled-drops check as data: it walks every drop the tables can produce rather than a
random run of them. Placeholder rows come from merge/placeholders-109d.tsv.
"""
import os
import sys
import time
from pathlib import Path

import game_checks
import game_ctl
from game_checks import check

from merge_data import live_dead_rows, reachable_placeholders, token_problems
import skeleton_checks  # noqa: E402,F401  (puts the toolkit on sys.path, for modkit below)
from menu_layout import CREATE, CREATE_NEW, EXPANSION, NAME_FIELD, SAVE_AND_EXIT, VERSION_LIST  # noqa: E402
from menu_layout import CLASSES  # noqa: E402

BARBARIAN = CLASSES["barbarian"][1]

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
ROTW = (0.867, 0.831)  # "Reign of the Warlock" in the Game Version list (the list opens upward, above the box)
CHARS = {"lod": "mergelod", "rotw": "mergerotw"}  # letters only


def _tables(ctx):
    from shared.classic_import import ids
    root = os.path.join(ctx.cfg.mod_dir(ctx.slot), "Resurrected09.mpq", "data", "global", "excel")
    assert os.path.isdir(root), f"no installed tables at {root}"
    return ids, root


def _placeholders():
    path = os.path.join(REPO, "merge", "placeholders-109d.tsv")
    rows = [ln.split("\t") for ln in open(path, encoding="utf-8").read().splitlines()[1:]]
    return rows


@check("merge-tables-installed", tags=["merge", "data"])
def tables_installed(ctx):
    ids, root = _tables(ctx)
    base = os.path.join(root, "base")
    names = sorted(n for n in os.listdir(root) if n.endswith(".txt"))
    assert names == sorted(n for n in os.listdir(base) if n.endswith(".txt")), "the two sets hold different files"
    for n in names:
        with open(os.path.join(root, n), "rb") as a, open(os.path.join(base, n), "rb") as b:
            assert a.read() == b.read(), f"{n} differs between excel/ and excel/base/"
    T = lambda name: ids.Table(Path(root) / (name + ".txt"), ids.KEY.get(name))  # noqa: E731
    placeholders = _placeholders()
    bad = token_problems(T, placeholders)
    assert not bad, f"Token of Absolution recipe: {bad}"
    bad = reachable_placeholders(T, placeholders)
    assert not bad, f"{len(bad)} placeholder rows reachable, e.g. {bad[:5]}"
    bad = live_dead_rows(T, placeholders)
    assert not bad, f"{len(bad)} unique, set or runeword rows wrong, e.g. {bad[:5]}"
    return f"{len(names)} tables identical in both sets, Token recipe intact, no placeholder row reachable"


def _start_game(ctx, which: str, version) -> str:
    char = CHARS[which]
    ctx.game.stop()  # character select caches the list: delete the last run's character with the game closed
    folder = ctx.cfg.save_dir(ctx.slot)
    for name in os.listdir(folder) if os.path.isdir(folder) else []:
        if os.path.splitext(name)[0] == char:
            os.remove(os.path.join(folder, name))
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(8)
    ctx.game.click(*CREATE_NEW)
    time.sleep(3)
    ctx.game.click(*BARBARIAN)
    time.sleep(3)
    ctx.game.click(*VERSION_LIST)
    time.sleep(1)
    ctx.game.click(*version)
    time.sleep(1)
    ctx.game.click(*NAME_FIELD)
    for c in char:
        ctx.game.key(c)
    ctx.shot(f"{which}-create")
    ctx.game.click(*CREATE)
    save = os.path.join(ctx.cfg.save_dir(ctx.slot), char + ".d2s")
    game_ctl.wait_for(lambda: os.path.isfile(save), 30, 1.0, f"{char}.d2s created")
    time.sleep(12)  # entering Act 1
    ctx.shot(f"{which}-in-game")
    before = os.path.getmtime(save)
    ctx.game.key("esc")
    time.sleep(1.5)
    ctx.game.click(*SAVE_AND_EXIT)
    game_ctl.wait_for(lambda: os.path.getmtime(save) > before, 30, 1.0, f"{char}.d2s saved on exit")
    time.sleep(3)
    ctx.shot(f"{which}-select")
    with open(save, "rb") as f:
        data = f.read()
    assert data[:4] == b"\x55\xaa\x55\xaa" and data[0x18] == 4 and data[0x1B] == 1, "not a level 1 Barbarian save"
    return f"{char}: {len(data)} bytes, level 1 Barbarian entered Act 1 and saved"


@check("merge-lod-game-starts", tags=["merge", "game"])
def lod_game_starts(ctx):
    return _start_game(ctx, "lod", EXPANSION)


@check("merge-rotw-game-starts", tags=["merge", "game"])
def rotw_game_starts(ctx):
    return _start_game(ctx, "rotw", ROTW)
