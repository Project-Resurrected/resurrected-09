"""Game check for the D2R conveniences on every game version (#58): what the stash, the pause menu and the options
look like for a Classic, a Lord of Destruction (Expansion) and a Reign of the Warlock (RotW) character, and what
happens to a Classic or LoD character whose save is converted to RotW.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module conveniences_checks run conveniences --slot 10

How a character becomes RotW. The version dropdown on the create screen is the only in-game control, and it only
applies to a new character. The save holds the version in one byte, file offset 0xF8: 1 Classic, 2 Lord of Destruction,
3 Reign of the Warlock (read off new characters of each version; nothing else in the header differs, and the character
select badges follow it: Classic and LoD show a "II" and an "X" badge, RotW none). Writing 3 there with the size field,
checksum and .d2rl sidecar fixed (modkit.saves.finalize) converts the character; the game loads it as RotW and keeps
the byte on save. prepare() below does it for a character that exists in the slot's save folder.

The checks do not decide pass or fail from the pictures: they drive the same steps for each character and save the
screenshots (stash, pause menu, options, Chronicle, loot filter) for a person to read; the pass/fail part is that the
game ran each step and wrote the character back with the version byte it should have. The results are in
docs/research/conveniences-check.md.

Characters (letters only, made by hand in the same slot, see prepare()): classic (Classic), lodchk (LoD) and
rotwchk (RotW). prepare() copies nothing: it flips classic and lodchk to RotW in place, after saving a backup copy
next to the save folder.
"""
import os
import shutil
import sys
import time

import game_checks
import game_ctl
from game_checks import check

HERE = os.path.dirname(os.path.abspath(__file__))
from skeleton_checks import PLAY, SAVE_AND_EXIT  # noqa: E402  (also puts the toolkit on sys.path)
from modkit.saves import finalize  # noqa: E402

VERSION_BYTE = 0xF8
VERSIONS = {"classic": 1, "lod": 2, "rotw": 3}
CHARS = {"rotw": "rotwchk", "classic": "classic", "lod": "lodchk"}  # list order, newest first (see prepare)
ROW_X = 0.89
CHEST = (0.376, 0.375)        # the stash in the Rogue Encampment, from the Barbarian's start position
OPTIONS = (0.5, 0.375)        # pause menu
GAMEPLAY_TAB = (0.535, 0.157)
CONTROLS_TAB = (0.605, 0.157)
LOOT_FILTER = (0.5, 0.585)    # pause menu, RotW only
CHRONICLE = (0.5, 0.65)       # pause menu, RotW only
CHRONICLE_TABS = {"unique": (0.431, 0.157), "sets": (0.5, 0.157), "runewords": (0.57, 0.157)}
CHRONICLE_SEARCH = (0.666, 0.155)
# Searches that tell the tables apart: a Warlock entry (RotW only), a set 1.10 added and a runeword 1.11 added
# (neither in 1.09d). A name that shows up in the list is in the table, discovered or not.
SEARCHES = (("unique", "warlock"), ("sets", "sazabi"), ("runewords", "hustle"))


def _row_y(i: int) -> float:
    return (95 + 92 * i) / 1080  # character select rows are 92 px apart on the 1920x1080 client


def _save(ctx, name: str) -> str:
    return os.path.join(ctx.cfg.save_dir(ctx.slot), name + ".d2s")


def _version(ctx, name: str) -> int:
    with open(_save(ctx, name), "rb") as f:
        return f.read()[VERSION_BYTE]


def convert_to_rotw(path: str) -> int:
    """Write version 3 into the save at `path` (game closed) and fix size, checksum and sidecar. Returns the old value."""
    data = bytearray(open(path, "rb").read())
    assert data[:4] == b"\x55\xaa\x55\xaa", "not a .d2s"
    old = data[VERSION_BYTE]
    data[VERSION_BYTE] = 3
    finalize(__import__("pathlib").Path(path), data)
    return old


def _order_list(ctx) -> None:
    """The character list is newest save first: touch the three so the order is rotwchk, classic, lodchk."""
    now = time.time()
    for i, which in enumerate(("rotw", "classic", "lod")):
        stamp = now - i * 60
        for ext in (".d2s", ".d2rl", ".ctl", ".key", ".ma0", ".map"):
            p = os.path.join(ctx.cfg.save_dir(ctx.slot), CHARS[which] + ext)
            if os.path.isfile(p):
                os.utime(p, (stamp, stamp))


@check("conveniences-prepare", tags=["conveniences", "game"])
def prepare(ctx):
    """Game closed: back up classic and lodchk, then convert both to RotW. Needs the three characters to exist."""
    ctx.game.stop()
    folder = ctx.cfg.save_dir(ctx.slot)
    backup = os.path.join(os.path.dirname(folder), "pr58-backup")
    os.makedirs(backup, exist_ok=True)
    out = []
    for which in ("classic", "lod"):
        name = CHARS[which]
        for fn in os.listdir(folder):
            if os.path.splitext(fn)[0] == name and not os.path.exists(os.path.join(backup, fn)):  # keep the first backup
                shutil.copy2(os.path.join(folder, fn), os.path.join(backup, fn))
        old = convert_to_rotw(_save(ctx, name))
        assert _version(ctx, name) == 3
        out.append(f"{name} {old} -> 3")
    assert _version(ctx, CHARS["rotw"]) == 3
    _order_list(ctx)
    return "; ".join(out)


def _session(ctx, which: str) -> str:
    """Select `which`'s character in the list, play, shoot the stash, the pause menu, the options, the loot filter and the
    Chronicle, then save and exit. Returns the version byte the game wrote back."""
    name = CHARS[which]
    row = ("rotw", "classic", "lod").index(which)
    before = os.path.getmtime(_save(ctx, name))
    ctx.shot(f"{which}-select")
    ctx.game.click(ROW_X, _row_y(row))
    time.sleep(1)
    ctx.game.click(*PLAY)
    time.sleep(14)
    ctx.shot(f"{which}-in-game")
    ctx.game.click(*CHEST)
    time.sleep(5)
    ctx.shot(f"{which}-stash")
    ctx.game.key("esc")  # closes the stash and inventory
    time.sleep(1)
    ctx.game.key("esc")
    time.sleep(1.5)
    ctx.shot(f"{which}-pause")
    ctx.game.click(*OPTIONS)
    time.sleep(2)
    ctx.game.click(*GAMEPLAY_TAB)
    time.sleep(1.5)
    ctx.shot(f"{which}-options-gameplay")
    ctx.game.click(*CONTROLS_TAB)
    time.sleep(1.5)
    ctx.shot(f"{which}-options-controls")
    ctx.game.key("esc")  # back to the pause menu
    time.sleep(1.5)
    ctx.game.click(*LOOT_FILTER)
    time.sleep(3)
    ctx.shot(f"{which}-loot-filter")
    ctx.game.key("esc")
    time.sleep(1.5)
    ctx.game.click(*CHRONICLE)
    time.sleep(3)
    ctx.shot(f"{which}-chronicle")
    for tab, word in SEARCHES:
        ctx.game.click(*CHRONICLE_TABS[tab])
        time.sleep(1.5)
        ctx.game.click(*CHRONICLE_SEARCH)
        for c in word:
            ctx.game.key(c)
        time.sleep(2)
        ctx.shot(f"{which}-chronicle-{tab}-{word}")
        for _ in word:
            ctx.game.key("backspace")
        time.sleep(1)
    for attempt in range(4):  # whichever of the pause menu or a panel is up, Esc then the button converges
        ctx.game.key("esc")
        time.sleep(1.5)
        ctx.game.click(*SAVE_AND_EXIT)
        try:
            game_ctl.wait_for(lambda: os.path.getmtime(_save(ctx, name)) > before + 1, 8, 1.0, f"{name}.d2s saved")
            break
        except game_ctl.WaitTimeout:
            continue
    else:
        raise AssertionError(f"{name} was not saved on exit")
    time.sleep(4)
    return _version(ctx, name)


def _run(ctx, which: str, expect: int) -> str:
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(8)
    got = _session(ctx, which)
    assert got == expect, f"{CHARS[which]} version byte {got} after the game saved it, want {expect}"
    return f"{CHARS[which]}: version byte {got} after play"


@check("conveniences-rotw", tags=["conveniences", "game"])
def rotw(ctx):
    """A character made as RotW: baseline. Stops the game first and orders the character list."""
    ctx.game.stop()
    _order_list(ctx)
    return _run(ctx, "rotw", 3)


@check("conveniences-converted-classic", tags=["conveniences", "game"])
def converted_classic(ctx):
    """The Classic character after conversion (run conveniences-prepare first)."""
    return _run(ctx, "classic", 3)


@check("conveniences-converted-lod", tags=["conveniences", "game"])
def converted_lod(ctx):
    """The LoD character after conversion (run conveniences-prepare first)."""
    return _run(ctx, "lod", 3)
