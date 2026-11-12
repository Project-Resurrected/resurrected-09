"""Game checks for the Resurrected 09 skeleton (#22): the mod loads, 09-rules logs that it loaded, and a new Lord of
Destruction character saves and reloads.

Run in a slot you locked (README.md "Game checks" has the whole sequence):
  python <toolkit>/testing/game_checks.py run skeleton --slot N --path tests/game --module skeleton_checks

The character check clicks through the menus with the test harness (test-harness.dll, the slot's game-wide plugin).
Positions are fractions of a 1920x1080 client (the config's client_size) on D2R 3.3's menus.
"""
import os
import re
import struct
import sys
import time

import game_checks
import game_ctl
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
import toolkit_boot  # noqa: E402

# The toolkit root is the one running game_checks.py (game_checks was imported from its testing/ folder), so a toolkit
# worktree never mixes with the main checkout; the finder still validates it and checks toolkit.version.
try:
    sys.path.insert(0, str(toolkit_boot.find(os.path.dirname(os.path.abspath(__file__)),
                                             prefer=os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))))
except toolkit_boot.ToolkitUnavailable as e:
    sys.exit(f"error: {e}")
from modkit.saves import checksum  # noqa: E402

PLUGIN = "09-rules"
CHAR = "lodcheck"  # letters only; deleted and made again on every run

CREATE_NEW = (0.896, 0.869)
BARBARIAN = (0.448, 0.46)
VERSION_LIST = (0.958, 0.863)
EXPANSION = (0.867, 0.812)  # "Expansion" in the Game Version list: a Lord of Destruction character
NAME_FIELD = (0.5, 0.83)
CREATE = (0.893, 0.932)
SAVE_AND_EXIT = (0.5, 0.44)  # in the Esc menu
PLAY = (0.395, 0.898)


def _plugin_log(ctx) -> str:
    """The plugin log since the last load (D2RLoader writes a mod-scoped plugin's log inside the mod folder)."""
    path = os.path.join(ctx.cfg.mod_dir(ctx.slot), "d2rloader", "logs", f"{PLUGIN}.log")
    if not os.path.isfile(path):
        return ""
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    starts = [m.start() for m in re.finditer(rf"{PLUGIN}: \S+ loaded \(", text)]
    return text[starts[-1]:] if starts else ""


@check("plugin-loaded", tags=["skeleton", "game"])
def plugin_loaded(ctx):
    """The mod runs and 09-rules logs that it loaded, on the expected game image, with its environment guard ok."""
    ctx.ensure_running()
    try:
        game_ctl.wait_for(lambda: "environment" in _plugin_log(ctx), 90, 2.0, "09-rules' load and environment lines")
    except game_ctl.WaitTimeout:
        raise AssertionError(f"no '{PLUGIN}: ... loaded' and environment lines in the plugin log (plugin not loaded?)")
    log = _plugin_log(ctx)
    loaded = re.search(rf"{PLUGIN}: (\S+ loaded \([^\n]*)", log).group(1)
    assert "mod Resurrected09" in loaded, loaded
    assert "match)" in loaded, f"wrong game image: {loaded}"
    assert f"{PLUGIN}: environment ok" in log, re.findall(rf"{PLUGIN}: environment[^\n]*", log)
    return loaded


def _save(ctx) -> str:
    return os.path.join(ctx.cfg.save_dir(ctx.slot), CHAR + ".d2s")


def _read_save(ctx) -> bytes:
    with open(_save(ctx), "rb") as f:
        data = f.read()
    assert data[:4] == b"\x55\xaa\x55\xaa", "not a .d2s"
    assert struct.unpack_from("<I", data, 8)[0] == len(data), "size field differs from the file size"
    assert struct.unpack_from("<I", data, 0xC)[0] == checksum(data), "bad checksum"
    return data


def _save_and_exit(ctx, label: str) -> None:
    """Esc, Save and Exit; waits until the game wrote the save (the extended format and its sidecar)."""
    before = os.path.getmtime(_save(ctx))
    ctx.game.key("esc")
    time.sleep(1.5)
    ctx.shot(f"{label}-menu")
    ctx.game.click(*SAVE_AND_EXIT)
    game_ctl.wait_for(lambda: os.path.getmtime(_save(ctx)) > before and _read_save(ctx)[6:8] == b"RD"
                      and os.path.isfile(_save(ctx)[:-4] + ".d2rl"), 30, 1.0, f"{CHAR}.d2s saved on exit")
    time.sleep(3)
    ctx.shot(f"{label}-select")


@check("lod-character-saves", tags=["skeleton", "game"])
def lod_character_saves(ctx):
    """A new Expansion (Lord of Destruction) Barbarian is created, saved on exit, and after a game restart loads and
    saves again."""
    ctx.require_harness()
    ctx.game.stop()  # character select caches the list: delete the last run's character with the game closed
    folder = ctx.cfg.save_dir(ctx.slot)
    for name in os.listdir(folder) if os.path.isdir(folder) else []:
        if os.path.splitext(name)[0] == CHAR:
            os.remove(os.path.join(folder, name))
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)  # the menu takes input a little after the window shows

    ctx.game.click(*CREATE_NEW)
    time.sleep(3)
    ctx.game.click(*BARBARIAN)
    time.sleep(3)
    ctx.game.click(*VERSION_LIST)
    time.sleep(1)
    ctx.game.click(*EXPANSION)
    time.sleep(1)
    ctx.game.click(*NAME_FIELD)
    for c in CHAR:
        ctx.game.key(c)
    ctx.shot("create")
    ctx.game.click(*CREATE)
    game_ctl.wait_for(lambda: os.path.isfile(_save(ctx)), 30, 1.0, f"{CHAR}.d2s created")
    time.sleep(10)  # entering Act 1
    ctx.shot("created")
    _save_and_exit(ctx, "first")
    first = _read_save(ctx)
    assert first[0x18] == 4 and first[0x1B] == 1, f"class {first[0x18]} level {first[0x1B]}, want a level 1 Barbarian (4)"

    ctx.game.stop()
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.shot("restarted")
    ctx.game.click(*PLAY)  # the only character, so it is selected
    time.sleep(12)
    ctx.shot("reloaded")
    _save_and_exit(ctx, "second")
    second = _read_save(ctx)
    assert second[0x12B:0x12B + len(CHAR)] == CHAR.encode(), "the save holds another name"
    return f"{CHAR}: {len(first)} bytes after creation, {len(second)} after the reload, checksums ok, extended format"
