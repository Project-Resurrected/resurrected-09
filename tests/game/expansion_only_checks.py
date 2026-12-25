"""Game checks for #389: only Expansion characters can be created and played, no other save is written, none can be converted.

Run in a slot you locked, on a fresh build with the merge (docs/game-checks.md):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module expansion_only_checks run expansion-only --slot N

  expansion-create    the version list has one entry; clicking where Reign of the Warlock stood still makes version byte 2.
  expansion-refuse    a Classic and a Reign of the Warlock character: Play, double click and Enter show the reason and enter no
                      game (the Warlock one also passes the difficulty dialog); a click where Convert stood opens nothing; an Expansion
                      character then enters. Every file of the two is the same after each step, and after the game was closed.
  expansion-backstop  the same Classic character with 09-rules' `expplay` off: the server refuses it, its files stay the same.
  expansion-borrowed  a level 99 test character, borrowed as an Expansion one, enters Hell, saves and is still version 2; the slot's own
                      files are the same afterwards.

Whether a game runs is read from the server (server_units.py): a player with a position. It must be no at character select and yes for the
Expansion character of the same session.

The characters are copies of the slot's `lodcheck` (skeleton checks) that the check makes and removes. The harness has no controller: the
controller sends the same messages to the same code (plugin/09-rules/expansion_only.cpp), not seen in the game. The screenshots of the version
list and of the dialog's text are for a person to read.
"""
import hashlib
import shutil
import time
from pathlib import Path

import check_helpers
import game_ctl
import lod_checks
import menu_layout as ml
from game_checks import check

import server_units as su
import slot_character as sc
from skeleton_checks import CHAR, PLUGIN, save_edit
from modkit.saves import finalize
from unit_probe import UnitProbe

NEW, CLASSIC, WARLOCK, EXPANSION = "expnew", "expclassic", "expwarlock", "explod"  # the check's own characters
OLD_WARLOCK_ENTRY = (0.867, 0.831)  # Reign of the Warlock in the version list while it had three entries: the lowest row, now Expansion
CONVERT = (0.935, 0.943)  # where the Convert button stood
HELL = (0.5, 0.542)  # in the Select Difficulty dialog after Play
DIALOG = (0.3, 0.3, 0.7, 0.7)  # the middle of the screen
DIALOG_MIN = 4.0  # signature distance of that part with and without a dialog
ENTER_SECONDS = 14
WRITE_GAP = 1.2  # seconds between two characters' files: character select sorts by their write time


def _folder(ctx) -> Path:
    return Path(ctx.cfg.save_dir(ctx.slot))


def _row(i: int) -> tuple[float, float]:
    return 0.89, (95 + 92 * i) / 1080  # character select, the newest file first


def files(folder: Path, name: str) -> dict[str, str]:
    """SHA-256 of every file of the character."""
    return {f.name: hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(folder.glob(f"{name}.*"))}


def make(folder: Path, name: str, version: int, all_difficulties: bool = False) -> None:
    """A copy of `lodcheck` (its key and map files too) as a character of that game version, with Normal open only or every difficulty."""
    path = save_edit.clone_character(folder / f"{CHAR}.d2s", name)
    for f in folder.glob(f"{CHAR}.*"):
        if f.suffix not in (".d2s", ".d2rl"):
            shutil.copy2(f, folder / (name + f.suffix))
    data = bytearray(save_edit.unlocked(path.read_bytes(), "hell" if all_difficulties else "normal"))
    if not all_difficulties:
        data[save_edit.PROGRESSION] = 0
    sc.set_version(data, version)
    data[sc.LAST_PLAYED] = int(time.time()).to_bytes(4, "little")
    finalize(path, data)


def make_rows(folder: Path, *characters: tuple[str, int, bool]) -> dict[str, tuple[float, float]]:
    """Makes (name, version, all difficulties) in that order, time between them, and returns where character select shows each."""
    for i, character in enumerate(characters):
        if i:
            time.sleep(WRITE_GAP)
        make(folder, *character)
    return {name: _row(len(characters) - 1 - i) for i, (name, _version, _all) in enumerate(characters)}


def changed(before: dict[str, str], after: dict[str, str]) -> list[str]:
    """The files that differ, are new or are gone."""
    return sorted(f for f in before.keys() | after.keys() if before.get(f) != after.get(f))


def remove(folder: Path, *names: str) -> None:
    for name in names:
        for f in folder.glob(f"{name}.*"):
            f.unlink()


def _start(ctx) -> None:
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(8)


def _entered(ctx) -> bool:
    """A game runs on the server with a player that has a position."""
    with UnitProbe.for_slot(ctx.cfg, ctx.slot) as probe:
        game = su.find_game(probe.read, probe.base)
        return bool(game) and any(su.position(probe.read, u) not in (None, (0, 0)) for u in su.units(probe.read, game, su.PLAYER).values())


def _same_files(ctx, folder: Path, before: dict[str, dict[str, str]], step: str) -> None:
    for name, was in before.items():
        differ = changed(was, files(folder, name))
        ctx.log(f"{step}: {name}'s changed files: {differ or 'none'}")
        assert not differ, f"{step} changed {differ}"


def _dialog(ctx, plain) -> float:
    now = ctx.game.screenshot()
    box = plain.box(*DIALOG)
    return game_ctl.signature_distance(plain.signature(box), now.signature(box))


def _close(ctx, plain) -> None:
    """One Esc closes the dialog in front and shows `plain` again. At character select one more would open "Are you sure you want to exit"."""
    ctx.game.key("esc")
    time.sleep(2)
    away = _dialog(ctx, plain)
    if away >= DIALOG_MIN:
        ctx.shot("not-closed")
        ctx.fail(f"the screen behind the dialog is not back after one Esc (distance {away:.1f})")


def _part_on(ctx, word: str) -> None:
    lines = [ln for ln in check_helpers.plugin_log(ctx, PLUGIN).splitlines() if f"{PLUGIN}: {word} " in ln]
    assert lines and f"{word} on:" in lines[-1], f"09-rules' {word} part is not on: {lines[-1:]}"


def _need_lodcheck(ctx) -> Path:
    ctx.game.stop()
    folder = _folder(ctx)
    if not (folder / f"{CHAR}.d2s").is_file():
        ctx.skip(f"no {CHAR}.d2s in the slot's saves: run the skeleton checks first")
    remove(folder, NEW, CLASSIC, WARLOCK, EXPANSION)  # of a run that was killed
    return folder


@check("expansion-create", tags=["expansion-only", "game"])
def create(ctx):
    """A click on the lowest entry of the version list, Reign of the Warlock in D2R, gives an Expansion character."""
    ctx.game.stop()
    folder = _folder(ctx)
    remove(folder, NEW)
    try:
        _start(ctx)
        _part_on(ctx, "expcreate")
        ctx.game.click(*ml.CREATE_NEW)
        time.sleep(3)
        ctx.game.click(*ml.CLASSES["barbarian"][1])
        time.sleep(3)
        ctx.game.click(*ml.VERSION_LIST)
        time.sleep(1)
        ctx.shot("version-list")
        ctx.game.click(*OLD_WARLOCK_ENTRY)
        time.sleep(1)
        ctx.game.click(*ml.NAME_FIELD)
        for c in NEW:
            ctx.game.key(c)
        ctx.shot("create")
        ctx.game.click(*ml.CREATE)
        game_ctl.wait_for((folder / f"{NEW}.d2s").is_file, 30, 1.0, f"{NEW}.d2s created")
        time.sleep(10)
        lod_checks.save_and_exit(ctx, NEW, "created")
        version = lod_checks.read_save(ctx, NEW)[sc.VERSION]
        assert version == sc.EXPANSION, f"version byte {version}, want {sc.EXPANSION}"
    finally:
        ctx.game.stop()
        remove(folder, NEW)
    return "one entry (see the version-list picture); the new save has version byte 2"


@check("expansion-refuse", tags=["expansion-only", "game"])
def refuse(ctx):
    """Neither character enters by Play, double click or Enter, the dialog shows, Convert is gone, no file changes."""
    folder = _need_lodcheck(ctx)
    try:
        rows = make_rows(folder, (EXPANSION, sc.EXPANSION, False), (WARLOCK, sc.WARLOCK, True), (CLASSIC, sc.CLASSIC, False))
        before = {name: files(folder, name) for name in (CLASSIC, WARLOCK)}
        _start(ctx)
        ctx.shot("select")
        assert not _entered(ctx), "a running game is read at character select: the reading proves nothing"
        _same_files(ctx, folder, before, "the start")
        for word in ("expload", "exptouch", "expplay", "expconvert"):
            _part_on(ctx, word)
        for name in (CLASSIC, WARLOCK):
            at = rows[name]

            def double_click():
                ctx.game.click(*at)
                ctx.game.click(*at)

            for route, act in (("play", lambda: ctx.game.click(*ml.PLAY)), ("double-click", double_click), ("enter", lambda: ctx.game.key("enter"))):
                ctx.game.click(*at)
                time.sleep(2)
                _same_files(ctx, folder, before, f"selecting {name}")
                plain = ctx.game.screenshot()
                act()
                time.sleep(3)
                if name == WARLOCK:
                    ctx.shot(f"{name}-{route}-difficulty")
                    _same_files(ctx, folder, before, f"{name} {route}, the difficulty dialog")
                    difficulty = ctx.game.screenshot()
                    ctx.game.click(*HELL)
                    time.sleep(3)
                    assert _dialog(ctx, difficulty) >= DIALOG_MIN, f"{name} by {route}: still the difficulty dialog, or it never opened"
                ctx.shot(f"{name}-{route}")
                shown = _dialog(ctx, plain)
                ctx.log(f"{name} {route}: distance {shown:.1f} from character select")
                assert shown >= DIALOG_MIN, f"{name} by {route}: no dialog (distance {shown:.1f})"
                time.sleep(ENTER_SECONDS)
                assert not _entered(ctx), f"{name} entered a game by {route}"
                if name == WARLOCK:
                    _close(ctx, difficulty)
                _close(ctx, plain)
                _same_files(ctx, folder, before, f"{name} {route}")
        ctx.game.click(*rows[EXPANSION])
        time.sleep(2)
        plain = ctx.game.screenshot()
        ctx.game.click(*CONVERT)
        time.sleep(2)
        ctx.shot("convert")
        assert _dialog(ctx, plain) < DIALOG_MIN, "a click where the Convert button stood opened something"
        ctx.game.click(*ml.PLAY)
        time.sleep(ENTER_SECONDS)
        ctx.shot("expansion-in-game")
        assert _entered(ctx), "the Expansion character did not enter, or the reading is wrong: the refusals above prove nothing"
        ctx.game.stop()
        _same_files(ctx, folder, before, "closing the game")
    finally:
        ctx.game.stop()
        remove(folder, CLASSIC, WARLOCK, EXPANSION)
    return "both refused by Play, double click and Enter; Convert gone; every file the same; the Expansion character entered"


@check("expansion-backstop", tags=["expansion-only", "game"])
def backstop(ctx):
    """With the front end's refusal off, the server still does not load a Classic character, and its files stay the same."""
    folder = _need_lodcheck(ctx)
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    words = off.read_text(encoding="utf-8") if off.is_file() else None
    try:
        off.write_text((words or "") + " expplay", encoding="utf-8")
        rows = make_rows(folder, (EXPANSION, sc.EXPANSION, False), (CLASSIC, sc.CLASSIC, False))
        before = {CLASSIC: files(folder, CLASSIC)}
        _start(ctx)
        for word in ("expload", "exptouch"):
            _part_on(ctx, word)
        assert not _entered(ctx), "a running game is read at character select: the reading proves nothing"
        ctx.game.click(*rows[CLASSIC])
        time.sleep(1)
        ctx.game.click(*ml.PLAY)
        time.sleep(ENTER_SECONDS)
        ctx.shot("after-play")
        time.sleep(ENTER_SECONDS)
        ctx.shot("later")
        assert not _entered(ctx), "the Classic character entered a game"
        _same_files(ctx, folder, before, "the server's refusal")
        ctx.game.click(*rows[EXPANSION])
        time.sleep(1)
        ctx.game.click(*ml.PLAY)
        time.sleep(ENTER_SECONDS)
        ctx.shot("expansion-in-game")
        assert _entered(ctx), "the Expansion character did not enter, or the reading is wrong: the refusal above proves nothing"
        ctx.game.stop()
        _same_files(ctx, folder, before, "closing the game")
    finally:
        ctx.game.stop()
        remove(folder, CLASSIC, EXPANSION)
        if words is None:
            off.unlink(missing_ok=True)
        else:
            off.write_text(words, encoding="utf-8")
    return "refused by the server, every file the same; what the player sees is in the pictures"


@check("expansion-borrowed", tags=["expansion-only", "game"])
def borrowed(ctx):
    """A level 99 Reign of the Warlock test character plays as an Expansion copy; the slot's own files come back as they were."""
    name = sc.CHARACTERS["barbarian"][0]
    before = files(_folder(ctx), name)
    with sc.borrowed(ctx, "barbarian", {"Stun": 20}):
        _start(ctx)
        ctx.game.click(*ml.PLAY)
        time.sleep(4)
        ctx.game.click(*HELL)
        time.sleep(ENTER_SECONDS)
        ctx.shot("in-game")
        assert _entered(ctx), f"{name} did not enter as an Expansion character"
        lod_checks.save_and_exit(ctx, name, "saved")
        saved = lod_checks.read_save(ctx, name)
        assert saved[sc.VERSION] == sc.EXPANSION and saved[lod_checks.LEVEL_OFFSET] == 99, f"version {saved[sc.VERSION]}, level {saved[lod_checks.LEVEL_OFFSET]}"
    assert files(_folder(ctx), name) == before, f"{name}'s own files are not as they were"
    return f"{name} entered Hell as an Expansion character, saved, and its own files are back"
