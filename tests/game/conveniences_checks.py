"""Game check for the D2R conveniences on every game version (#58): what the stash, the pause menu and the options
look like for a Classic, a Lord of Destruction (Expansion) and a Reign of the Warlock (RotW) character, and what
happens to a Classic or LoD character whose save is converted to RotW.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <this repo>/tests/game --module conveniences_checks run conveniences --slot <N>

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
rotwchk (RotW, optional). Run order: conveniences-classic and conveniences-lod first (the unconverted baselines;
they only shoot the stash and the pause menu, since those versions have no Loot Filter or Chronicle), then
conveniences-prepare, then conveniences-converted-classic and conveniences-converted-lod. prepare() makes no new
characters: it first copies the slot's whole save folder into a timestamped folder under the slot's own directory,
then flips classic and lodchk to RotW in place. It refuses to run while the game is up.
"""
import os
import time
from pathlib import Path

import game_checks
import game_ctl
import d2s_items
import stash_grid
from game_checks import check

HERE = os.path.dirname(os.path.abspath(__file__))
import skeleton_checks  # noqa: E402,F401  (puts the toolkit on sys.path)
from menu_layout import PLAY, SAVE_AND_EXIT  # noqa: E402
from modkit.saves import backup, finalize  # noqa: E402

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
# Chronicle searches: a Warlock entry, a set 1.10 added and a runeword 1.11 added. They do NOT tell the tables apart
# (see the doc): the Chronicle lists placeholder rows such as "Sazabi's Grand Tribute", and "hustle" is empty even on
# RotW. They are kept as screenshots for a person to read.
SEARCHES = (("unique", "warlock"), ("sets", "sazabi"), ("runewords", "hustle"))


ORDER = ("rotw", "classic", "lod")


def _row_y(i: int) -> float:
    return (95 + 92 * i) / 1080  # character select rows are 92 px apart on the 1920x1080 client


def _save(ctx, name: str) -> str:
    return os.path.join(ctx.cfg.save_dir(ctx.slot), name + ".d2s")


def _version(ctx, name: str) -> int:
    with open(_save(ctx, name), "rb") as f:
        return f.read()[VERSION_BYTE]


def convert_to_rotw(ctx, path: str) -> int:
    """Write version 3 into the save at `path` and fix size, checksum and sidecar. Returns the old value.
    Refuses (RuntimeError) while the slot's game runs, for a file that is not a .d2s, and for a version byte outside 1-3."""
    if ctx.game.is_running():
        raise RuntimeError("the game is running: it would overwrite the converted save")
    with open(path, "rb") as f:
        data = bytearray(f.read())
    if data[:4] != b"\x55\xaa\x55\xaa":
        raise RuntimeError(f"{path} is not a .d2s")
    old = data[VERSION_BYTE]
    if old not in (1, 2, 3):
        raise RuntimeError(f"{path}: version byte {old} is not 1, 2 or 3")
    data[VERSION_BYTE] = 3
    finalize(Path(path), data)
    return old


def _order_list(ctx) -> None:
    """The character list is newest save first: touch the three so the order is rotwchk, classic, lodchk."""
    now = time.time()
    for i, which in enumerate(ORDER):
        stamp = now - i * 60
        for ext in (".d2s", ".d2rl", ".ctl", ".key", ".ma0", ".map"):
            p = os.path.join(ctx.cfg.save_dir(ctx.slot), CHARS[which] + ext)
            if os.path.isfile(p):
                os.utime(p, (stamp, stamp))


@check("conveniences-prepare", tags=["conveniences", "game"])
def prepare(ctx):
    """Game closed: back up the slot's saves, then convert classic and lodchk to RotW. Needs those two characters;
    rotwchk is optional. The backup is a timestamped copy of the slot's save folder under the slot's own directory
    (<slot dir>/pr58-backups/<time>-pr58); a failed backup stops the check."""
    ctx.game.stop()
    if ctx.game.is_running():
        raise RuntimeError("the game is still running after stop(): refusing to write saves")
    folder = Path(ctx.cfg.save_dir(ctx.slot))
    for which in ("classic", "lod"):
        if not os.path.isfile(_save(ctx, CHARS[which])):
            raise RuntimeError(f"{CHARS[which]}.d2s is missing from {folder}")
    dest = backup(folder, dest_root=Path(ctx.cfg.slot_dir(ctx.slot)) / "pr58-backups", label="pr58")
    if not (dest / (CHARS["classic"] + ".d2s")).is_file():
        raise RuntimeError(f"backup to {dest} did not copy classic.d2s")
    out = [f"backup {dest}"]
    for which in ("classic", "lod"):
        name = CHARS[which]
        old = convert_to_rotw(ctx, _save(ctx, name))
        assert _version(ctx, name) == 3
        out.append(f"{name} {old} -> 3")
    if os.path.isfile(_save(ctx, CHARS["rotw"])):
        assert _version(ctx, CHARS["rotw"]) == 3
    _order_list(ctx)
    return "; ".join(out)


def _session(ctx, which: str, rotw_menus: bool = True) -> str:
    """Select `which`'s character in the list, play, shoot the stash, the pause menu and the options, then (rotw_menus,
    for RotW characters only) the loot filter and the Chronicle, then save and exit. Returns the version byte the game
    wrote back."""
    name = CHARS[which]
    present = [w for w in ORDER if os.path.isfile(_save(ctx, CHARS[w]))]  # list order is ORDER, see _order_list
    row = present.index(which)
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
    if rotw_menus:
        _rotw_menus(ctx, which)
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


def _rotw_menus(ctx, which: str) -> None:
    """The Loot Filter and Chronicle panels (RotW only), from the pause menu."""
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


def _run(ctx, which: str, expect: int, rotw_menus: bool = True) -> str:
    before = _version(ctx, CHARS[which])
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(8)
    got = _session(ctx, which, rotw_menus)
    assert got == expect, f"{CHARS[which]} version byte {got} after the game saved it (was {before}), want {expect}"
    return f"{CHARS[which]}: version byte {before} -> {got} after play"


@check("conveniences-classic", tags=["conveniences", "game"])
def classic(ctx):
    """The Classic character before any conversion (run first, before conveniences-prepare): stash and pause menu
    screenshots; asserts the session ran and the game kept version byte 1."""
    ctx.game.stop()
    _order_list(ctx)
    assert _version(ctx, CHARS["classic"]) == 1, "classic is not an unconverted Classic character (version byte 1)"
    return _run(ctx, "classic", 1, rotw_menus=False)


@check("conveniences-lod", tags=["conveniences", "game"])
def lod(ctx):
    """The LoD character before any conversion (run before conveniences-prepare): stash and pause menu screenshots;
    asserts the session ran and the game kept version byte 2."""
    ctx.game.stop()
    _order_list(ctx)
    assert _version(ctx, CHARS["lod"]) == 2, "lodchk is not an unconverted LoD character (version byte 2)"
    return _run(ctx, "lod", 2, rotw_menus=False)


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


# #127: a Classic character's personal stash is 10x10, the same panel a LoD character gets (patches/127-*.json).
# Two assertions. The screenshot one: stash_grid.cells counts the grid's lines on the open stash panel, which only shows
# what the layout draws (the patch writes it directly). The engine one: an item put in the far corner (column 9 / row 9,
# 0-based) is still there after Save and Exit and a rejoin, read from the stored page and x/y in the .d2s
# (tests/game/d2s_items.py), so it does not depend on a screenshot. A 6x4 page for a Classic character could not hold it.
CLASSIC_STASH_CELLS = (10, 10)
FAR_CELL = (9, 9)             # (column, row), 0-based: the far corner of the 10x10 stash
STASH_ORIGIN = (160, 211)     # pixel of the stash grid's top-left, 1920x1080 client (as stash_grid.py)
INVENTORY_ORIGIN = (1268, 555)  # the same for the inventory grid, which opens beside the stash
CELL = 49
INVENTORY_ITEM = (9, 3)       # the starter scroll in the Classic test character's inventory (a 1x1 item)


def _cell_at(origin, cell) -> tuple[float, float]:
    """Client fractions of the centre of grid cell (column, row) of a grid whose top-left is `origin` pixels."""
    return ((origin[0] + cell[0] * CELL + CELL / 2) / 1920, (origin[1] + cell[1] * CELL + CELL / 2) / 1080)


def _save_and_exit(ctx, name: str, before: float) -> None:
    for attempt in range(4):
        ctx.game.key("esc")
        time.sleep(1.5)
        ctx.game.click(*SAVE_AND_EXIT)
        try:
            game_ctl.wait_for(lambda: os.path.getmtime(_save(ctx, name)) > before + 1, 8, 1.0, f"{name}.d2s saved")
            return
        except game_ctl.WaitTimeout:
            continue
    raise AssertionError(f"{name} was not saved on exit")


def _classic_session(ctx, row: int) -> None:
    ctx.game.click(ROW_X, _row_y(row))
    time.sleep(1)
    ctx.game.click(*PLAY)
    time.sleep(14)
    ctx.game.click(*CHEST)
    time.sleep(5)


@check("conveniences-classic-stash", tags=["conveniences", "game"])
def classic_stash(ctx):
    """Unconverted Classic character, empty stash: the stash grid is drawn 10x10 cells (not the 4x6 Classic one), an
    item put in the far corner (column 9 / row 9) stays there after Save and Exit, and is still stored at page stash,
    x 9, y 9 in the .d2s after a rejoin. Needs `classic` (version byte 1) in the slot's save folder, with a 1x1 item
    at inventory cell (9, 3); run before conveniences-prepare."""
    ctx.game.stop()
    _order_list(ctx)
    assert _version(ctx, CHARS["classic"]) == 1, "classic is not an unconverted Classic character (version byte 1)"
    name = CHARS["classic"]
    save = _save(ctx, name)
    assert not d2s_items.items_at(save, d2s_items.PAGE_STASH, *FAR_CELL), "the stash already has an item in the far cell"
    mover = d2s_items.items_at(save, d2s_items.PAGE_INVENTORY, *INVENTORY_ITEM)
    assert len(mover) == 1, f"want one item at inventory cell {INVENTORY_ITEM}, found {len(mover)}"
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(8)
    present = [w for w in ORDER if os.path.isfile(_save(ctx, CHARS[w]))]
    before = os.path.getmtime(save)
    _classic_session(ctx, present.index("classic"))
    ctx.shot("classic-stash")
    panel = ctx.game.screenshot()
    # Put the inventory item in the far corner of the stash with the cursor.
    ctx.game.click(*_cell_at(INVENTORY_ORIGIN, INVENTORY_ITEM))
    time.sleep(1)
    ctx.game.click(*_cell_at(STASH_ORIGIN, FAR_CELL))
    time.sleep(1.5)
    ctx.shot("classic-stash-far-cell")
    _save_and_exit(ctx, name, before)
    time.sleep(2)
    where = d2s_items.stash_cells(save)
    assert FAR_CELL in where, (f"after the first save the item is not in stash cell {FAR_CELL}: stash cells {where}, "
                               f"inventory items {len(d2s_items.inventory_items(save))}")
    # Rejoin: the character list shows the newest save first, which is now this one.
    before = os.path.getmtime(save)
    time.sleep(3)
    _classic_session(ctx, 0)
    ctx.shot("classic-stash-rejoined")
    _save_and_exit(ctx, name, before)
    time.sleep(2)
    assert d2s_items.items_at(save, d2s_items.PAGE_STASH, *FAR_CELL), (
        f"after the rejoin and a second save the item is no longer in stash cell {FAR_CELL}: "
        f"stash cells {d2s_items.stash_cells(save)}")
    got = stash_grid.cells(panel)
    if got != CLASSIC_STASH_CELLS:
        ctx.fail(f"the Classic stash grid is {got[0]}x{got[1]} cells (columns x rows), want 10x10")
    return f"Classic stash grid {got[0]}x{got[1]}; item at stash cell {FAR_CELL} kept after save, exit and rejoin"
