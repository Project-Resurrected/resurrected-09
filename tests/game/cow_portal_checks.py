"""Game check for the cow level portal (#163): a player without the cow level quest cannot enter a portal to it that D2R
lets through (class 60, the permanent portal the cube's Cow Portal recipe makes; a player's own town portal twin).

1.09d: any portal in the Rogue Encampment with the cow level as destination is refused to a player whose quest 26/40 is
not complete. D2R 3.3 (0x58f680) asks only class 59 portals that are not the player's own pair. See plugin/09-rules/cow_portal.cpp.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module cow_portal_checks run cow-portal --slot N

The check closes the game, turns on `cowtrace` and `cowtest` in the 09-rules off-file, enters Hell on `lodcheck` (a fresh
character: the cow level quest is not done), makes a class 60 portal in the Rogue Encampment with `cheat ospawn 60` (the
`cowtest` word gives it the cow level as destination, as the cube recipe does) and clicks around the character until the
portal is operated. Required, each `ours != stock`: a logged operate of a class 60 portal in level 1 to level 39 with the
quest not done, where D2R's own verdict is allow and 09-rules' is refuse. With the part off (no trace) or on stock D2R it
cannot pass. The check then completes the quests (`cheat quests`) and clicks again: if the cow level quest is among them the
portal must be let through (observed, not required); every logged verdict must follow the quest.
"""
import math
import os
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import cow_portal as cp  # noqa: E402
from crushing_blow_checks import HELL, PLAYER  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

MAX_ROUNDS = 4


def _click_around(ctx) -> None:
    """Left-clicks eight points around the character and then the character's own spot (the portal opens beside it)."""
    for k in range(8):
        a = k * math.pi / 4
        ctx.game.click(PLAYER[0] + 0.05 * math.cos(a), PLAYER[1] + 0.08 * math.sin(a))
        time.sleep(1.2)


def _operates(ctx, mark: int):
    return cp.operates(plugin_log(ctx, PLUGIN)[mark:])


@check("cow-portal", tags=["cow-portal", "game"])
def cow_portal(ctx):
    """A class 60 portal to the cow level is refused to a player whose quest is not done (D2R lets them in)."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " cowtrace cowtest", encoding="utf-8")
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
    time.sleep(15)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    log = plugin_log(ctx, PLUGIN)
    assert f"{PLUGIN}: cowportal on:" in log, "09-rules' cowportal part is not on (off-file, image or bytes?): " + \
        "; ".join(l for l in log.splitlines() if "cowportal" in l)[-400:]
    assert "tracing" in log and "test destination" in log, "09-rules did not read cowtrace and cowtest from its off-file"
    for cmd in ("debug_mode", "cheat god 1", "cheat nogethit 1", "cheat goto 1"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    time.sleep(4)
    mark = len(plugin_log(ctx, PLUGIN))
    seen = []
    for _ in range(MAX_ROUNDS):
        assert ctx.game.console("cheat ospawn 60"), "console refused ospawn"
        time.sleep(3)
        ctx.shot("spawned")
        _click_around(ctx)
        seen = _operates(ctx, mark)
        if cp.gap(seen):
            break
    ctx.shot("clicked")
    ctx.log("operates: " + repr(seen))
    assert seen, "no portal operate reached the check (the portal was not clicked, or the hook did not fire)"
    assert not cp.wrong(seen), f"verdicts that do not follow the quest: {cp.wrong(seen)}"
    refused = cp.gap(seen)
    assert refused, f"no class 60 operate where D2R allows and 09-rules refuses: {seen}"
    assert all(o.cls == 60 and o.level == 1 and o.dest == 39 and o.quest == 0 for o in refused), refused
    # the control: with the quests done the same kind of portal is let through (observed)
    mark2 = len(plugin_log(ctx, PLUGIN))
    ctx.game.console("cheat quests")
    time.sleep(3)
    ctx.game.console("cheat ospawn 60")
    time.sleep(3)
    _click_around(ctx)
    after = _operates(ctx, mark2)
    ctx.log("after cheat quests: " + repr(after))
    assert not cp.wrong(after), f"verdicts that do not follow the quest after cheat quests: {cp.wrong(after)}"
    ctx.log(f"PASS cow-portal: {len(refused)} refused operate(s) where D2R allows; {sum(1 for o in after if o.quest == 1)} allowed after quests")
