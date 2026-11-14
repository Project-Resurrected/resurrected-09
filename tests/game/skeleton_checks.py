"""Game checks for the Resurrected 09 skeleton (#22): the mod loads, 09-rules logs that it loaded, and a new Lord of
Destruction character saves and reloads.

Run in a slot you locked (README.md "Game checks" has the whole sequence):
  python <toolkit>/testing/game_checks.py --config <testing config> run skeleton --slot N --path tests/game --module skeleton_checks

The checks are the toolkit's lod_checks flow with this mod's plugin, mod and character name; the menu positions are the
toolkit's menu_layout.py (D2R 3.3, 1920x1080). The other checks here take PLUGIN and CHAR from this module.
"""
import os
import sys
from pathlib import Path

import check_helpers
import game_checks
import game_ctl
import lod_checks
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
import save_edit  # noqa: E402  (the toolkit's testing/)

PLUGIN = "09-rules"
MOD = "Resurrected09"
CHAR = "lodcheck"  # letters only; deleted and made again on every run



def unlock_hell(ctx) -> None:
    """Hell open and current on CHAR with the game closed (the save is read at character select); skips when the
    skeleton checks have not made the character yet. The edit is the toolkit's save_edit."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    if not path.is_file():
        ctx.skip(f"no {CHAR}.d2s in the slot's saves: run the skeleton checks first")
    save_edit.unlock_difficulties(path)


@check("plugin-loaded", tags=["skeleton", "game"])
def plugin_loaded(ctx):
    """The mod runs and 09-rules logs that it loaded, on the expected game image, with its environment guard ok."""
    ctx.ensure_running()
    try:  # the environment line follows the load line a little later
        game_ctl.wait_for(lambda: "environment" in check_helpers.plugin_log(ctx, PLUGIN, "mod"), 90, 2.0,
                          f"{PLUGIN}'s load and environment lines")
    except game_ctl.WaitTimeout:
        raise AssertionError(f"no '{PLUGIN}: ... loaded' and environment lines in the plugin log (plugin not loaded?)")
    loaded = lod_checks.assert_plugin_loaded(ctx, PLUGIN, MOD, expect=(f"{PLUGIN}: environment ok",), scope="mod")
    assert "match)" in loaded, f"wrong game image: {loaded}"
    return loaded


@check("lod-character-saves", tags=["skeleton", "game"])
def lod_character_saves(ctx):
    """A new Expansion (Lord of Destruction) Barbarian is created, saved on exit, and after a game restart loads and
    saves again."""
    return lod_checks.create_save_reload(ctx, CHAR, "barbarian")
