"""Game check for the hireling rules (#42): the hire level and the class-restricted gear rule, as in 1.09d.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module hire_checks run hire-rules --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module hire_checks run hire-rules-baseline --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module hire_checks run hire-act2-weapons --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module hire_checks run hire-merc-gear --slot N

The Kashya dialog is not needed: 09-rules' test word `hiretrace` (09-rules-off.txt) hooks the hire list builder 0x3c17b0 so it logs
every hireling it makes (row id, level, the player's level) and adds two console commands:
  hirelevel-probe <version> <seeds>  asks the builder for hirelings of every type and difficulty for the local player;
  hiregear-probe <class>             asks the gear class check (the call at 0x36c247) about a fake monster unit of that class.
  hirearm-probe <class>              reads the monstats arm item types of a monster class (0x3aeb70) and asks the equip type test
                                     (0x373890, the call the slot chooser 0x36e360 makes) about every item in the inventory.
The check enters Hell, raises the character to a high level, probes both Versions and checks every hireling's level against the
exact 1.09d window for its Act and difficulty (hire.FIRST_LEVEL: Act 2 Nightmare 31..35, ...; hire.verify_levels), then probes the
classes 560, 561 (Act 5 Barbarian) and 559, 562, 271, 338, 359, 0 (hire.verify_gear). The fake unit carries the hireling flag 0x200.
`hire-rules-baseline` adds `hirebaseline` (neither part writes its patch) and checks D2R as shipped: levels within diff of the
player's, and the hireling row's class (4 for 560 and 561, ama = 0 for the Rogue 271, 8 for the rest). The same probes fail the
other rule, so each check passes with only its own build.

`hire-act2-weapons` (#42) is the weapon half of the Act 2 mercenary's equip test on the merged data. D2R's slot chooser 0x36e360 reads
the mercenary's arm types from monstats (act2hire: `sppl`, none) and takes a hand item only when 0x373890 finds the item's type under
one of them in the Equiv closure. The check spawns a spear (`spr`), a polearm (`bar`, Bardiche) and a sword (`lsd`) into a cleared
inventory and runs `hirearm-probe 338`: the right arm type must be the itemtypes record of `sppl` and the left the `none` type, the spear and the
polearm must pass the right-arm test and the sword must not (1.09d, D2Game 0x4ca34: `spea` and `pole` for class 338, no sword). It runs
the game's own functions on real items and a fake monster unit of the class; it does not hire a mercenary or drag an item.

`hire-merc-gear` (#42) is the proof for the class skill bonus data (`equivalentcharclass` pal on class 338, sor on class 359).
hire-rules already asks the hooked class check about every class; this check runs `hirearm-probe <class> <tors> <helm>` for the
Act 2 (338), Act 3 (359) and Act 1 (271) mercenary with a fresh inventory each time (hire.MERC_GEAR): spear / sword / shield / body
armor / helm pass where 1.09d's allow-list passes them, and the Paladin shield (pa1) and the orb (ob1) pass no test on the mercs
whose column now holds pal / sor. The Rogue's Amazon bow passes her arm test (bow), so only the class check refuses it: the
swap path's class check is the hooked one (hire-rules: 8 for 271), the item placement checks are not reached by this check.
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
from crushing_blow_checks import HELL  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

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


@check("hire-act2-weapons", tags=["hiregear", "game"])
def hire_act2_weapons(ctx):
    """The Act 2 Desert Mercenary's arm type reaches a spear and a polearm in the running game, and not a sword."""
    return _with_words(ctx, "hiretrace", patched=True, run=_run_arm)


@check("hire-merc-gear", tags=["hiregear", "game"])
def hire_merc_gear(ctx):
    """The Act 2 and Act 3 mercenary's equip types with pal / sor in the class column: a Paladin shield and an orb pass no test."""
    return _with_words(ctx, "hiretrace", patched=True, run=_run_merc)


def _with_words(ctx, words: str, patched: bool, run=None):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " " + words, encoding="utf-8")
    try:
        return (run or _run)(ctx, patched)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx, patched: bool):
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
    for part in ("hiregear", "hirelevel"):
        lines = re.findall(rf"{PLUGIN}: {part} [^\n]*", log)
        if patched:
            assert any(f"{part} on: " in ln for ln in lines), f"the {part} part is not on: {lines}"
            assert all("trace hook FAILED" not in ln and "FAILED to register" not in ln for ln in lines), f"{part}: {lines}"
        else:
            assert any(f"{part} off: hirebaseline" in ln for ln in lines), f"the {part} part did not take hirebaseline: {lines}"
    assert ctx.game.console("debug_mode"), "console refused debug_mode"
    time.sleep(1)
    mark = len(plugin_log(ctx, PLUGIN))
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
    tail = plugin_log(ctx, PLUGIN)[mark:]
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


EXCEL = Path(__file__).resolve().parents[2] / "generated" / "data" / "global" / "excel" / "base"


def _run_arm(ctx, patched: bool):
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
    lines = re.findall(rf"{PLUGIN}: hiregear [^\n]*", log)
    assert any("hirearm-probe registered" in ln for ln in lines), f"hirearm-probe is not registered: {lines}"
    assert ctx.game.console("debug_mode"), "console refused debug_mode"
    time.sleep(1)
    classes = hire.item_classes(str(EXCEL))
    for cmd in ("cheat clearinventory", "cheat itemspawnlevel 1", *(f"cheat spawn {code},inv 0" for code in hire.ACT2_TAKES)):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    mark = len(plugin_log(ctx, PLUGIN))
    assert ctx.game.console(f"hirearm-probe {hire.ACT2_CLASS}"), "console refused hirearm-probe"
    time.sleep(3)
    ctx.shot("probed")
    tail = plugin_log(ctx, PLUGIN)[mark:]
    assert "hirearm:" in tail, "no hirearm line in the log:\n" + "\n".join(re.findall(r"hire[a-z]*: [^\n]*", plugin_log(ctx, PLUGIN))[-20:])
    got = hire.verify_arm(tail, classes, hire.ACT2_CLASS, hire.type_record(str(EXCEL), "sppl"),
                          hire.type_record(str(EXCEL), "none"))
    return (f"class {hire.ACT2_CLASS} arm types right {got['right']} (sppl) left {got['left']}; right-arm type test "
            f"{ {c: r for c, (r, _) in got['items'].items()} }")


def _run_merc(ctx, patched: bool):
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
    lines = re.findall(rf"{PLUGIN}: hiregear [^\n]*", log)
    assert any("hirearm-probe registered" in ln for ln in lines), f"hirearm-probe is not registered: {lines}"
    assert ctx.game.console("debug_mode"), "console refused debug_mode"
    time.sleep(1)
    classes = hire.item_classes(str(EXCEL))
    body = " ".join(str(hire.type_record(str(EXCEL), code)) for code in ("tors", "helm"))
    done = {}
    for cls, gear in hire.MERC_GEAR.items():
        for cmd in ("cheat clearinventory", "cheat itemspawnlevel 1", *(f"cheat spawn {code},inv 0" for code in gear)):
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(1)
        mark = len(plugin_log(ctx, PLUGIN))
        assert ctx.game.console(f"hirearm-probe {cls} {body}"), "console refused hirearm-probe"
        time.sleep(3)
        ctx.shot(f"probed-{cls}")
        tail = plugin_log(ctx, PLUGIN)[mark:]
        assert "hirearm:" in tail, "no hirearm line in the log:\n" + "\n".join(re.findall(r"hire[a-z]*: [^\n]*", plugin_log(ctx, PLUGIN))[-20:])
        right, left = hire.arm_type_records(str(EXCEL), cls)
        done[cls] = hire.verify_merc_gear(tail, classes, cls, right, left)["items"]
    return "type test (right, left, body) by class: " + "; ".join(f"{c}: {i}" for c, i in done.items())
