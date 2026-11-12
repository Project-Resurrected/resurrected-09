"""Game check for the hireling rules (#42): the hire level and the class-restricted gear rule, as in 1.09d.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module hire_checks run hire-rules --slot N
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module hire_checks run hire-rules-baseline --slot N

The Kashya dialog is not needed: 09-rules' test word `hiretrace` (09-rules-off.txt) hooks the hire list builder 0x3c17b0 so it logs
every hireling it makes (row id, level, the player's level) and adds two console commands:
  hirelevel-probe <version> <seeds>  asks the builder for hirelings of every type and difficulty for the local player;
  hiregear-probe <class>             asks the gear class check (the call at 0x36c247) about a fake monster unit of that class.
The check enters Hell, raises the character to a high level, probes both Versions and checks every hireling's level against the
exact 1.09d window for its Act and difficulty (hire.FIRST_LEVEL: Act 2 Nightmare 31..35, ...; hire.verify_levels), then probes the
classes 560, 561 (Act 5 Barbarian) and 559, 562, 271, 338, 359, 0 (hire.verify_gear). The fake unit carries the hireling flag 0x200.
`hire-rules-baseline` adds `hirebaseline` (neither part writes its patch) and checks D2R as shipped: levels within diff of the
player's, and the hireling row's class (4 for 560 and 561, ama = 0 for the Rogue 271, 8 for the rest). The same probes fail the
other rule, so each check passes with only its own build.
"""
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import hire  # noqa: E402
from crushing_blow_checks import HELL, _unlock_hell  # noqa: E402
from skeleton_checks import PLAY, PLUGIN, _plugin_log  # noqa: E402

PLAYER_LEVEL = 60
CLASSES = (560, 561, 559, 562, 271, 338, 359, 0)
SEEDS = 6
HIRELING_TXT = Path(__file__).resolve().parents[2] / "generated" / "data" / "global" / "excel" / "base" / "hireling.txt"


@check("hire-rules", tags=["hiregear", "hirelevel", "game"])
def hire_rules(ctx):
    """The running game gives hirelings 1.09d's level and lets only the Act 5 Barbarian wear class-restricted gear."""
    return _with_words(ctx, "hiretrace", patched=True)


@check("hire-rules-baseline", tags=["hiregear", "hirelevel", "game"])
def hire_rules_baseline(ctx):
    """D2R as shipped (hirebaseline): hireling levels near the player's, no class for any merc. The control for hire-rules."""
    return _with_words(ctx, "hiretrace hirebaseline", patched=False)


def _with_words(ctx, words: str, patched: bool):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " " + words, encoding="utf-8")
    try:
        return _run(ctx, patched)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx, patched: bool):
    _unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    log = _plugin_log(ctx)
    for part in ("hiregear", "hirelevel"):
        lines = re.findall(rf"{PLUGIN}: {part} [^\n]*", log)
        if patched:
            assert any(f"{part} on: " in ln for ln in lines), f"the {part} part is not on: {lines}"
            assert all("trace hook FAILED" not in ln and "FAILED to register" not in ln for ln in lines), f"{part}: {lines}"
        else:
            assert any(f"{part} off: hirebaseline" in ln for ln in lines), f"the {part} part did not take hirebaseline: {lines}"
    assert ctx.game.console("debug_mode"), "console refused debug_mode"
    time.sleep(1)
    mark = len(_plugin_log(ctx))
    for cmd in (f"cheat stat level,{PLAYER_LEVEL}", f"cheat stat experience,{3_000_000_000}"):
        ctx.game.console(cmd)
        time.sleep(1)
    for cls in CLASSES:
        assert ctx.game.console(f"hiregear-probe {cls}"), f"console refused hiregear-probe {cls}"
        time.sleep(0.5)
    for version in (1, 0):
        assert ctx.game.console(f"hirelevel-probe {version} {SEEDS}"), f"console refused hirelevel-probe {version}"
        time.sleep(2)
    time.sleep(3)
    ctx.shot("probed")
    tail = _plugin_log(ctx)[mark:]
    answers = hire.gear_answers(tail)
    hits = hire.hirings(tail)
    assert answers, "no hiregear-probe answer in the log:\n" + "\n".join(re.findall(r"hire[a-z]*: [^\n]*", tail)[-20:])
    assert hits, "no hireling traced in the log:\n" + "\n".join(re.findall(r"hire[a-z]*: [^\n]*", tail)[-20:])
    player = hits[0]["player"]
    assert player >= 40, f"the player is level {player}, the console did not raise it; the two rules cannot be told apart"
    gear = hire.verify_gear(answers, patched)
    level = hire.verify_levels(hits, hire.row_levels(str(HIRELING_TXT)), patched)
    return (f"{'patched' if patched else 'baseline'}: gear class answers {gear['barbarian']} for 560/561 and "
            f"{sorted({a for c, (a, _) in answers.items() if c not in hire.BARBARIAN_CLASSES})} for the other {gear['classes'] - 2} classes; "
            f"{level['hirings']} hirelings at player level {level['player']}, levels {level['min']}..{level['max']}, "
            f"{level['d2r_range']} of them inside D2R's window")
