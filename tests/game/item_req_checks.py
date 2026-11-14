"""Game check for the level requirement of crafted items (#45): no cap at 98, as in 1.09d (D2R: min(98, affixMax + 10 + 3n)).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module item_req_checks run item-req --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module item_req_checks run item-req-baseline --slot N

A crafted item needs `max(affix level requirement) + 10 + 3 per affix`. D2R 3.3 keeps the lower of that and 98 (experience.txt
MaxLvl 99 minus 1) at D2RCore 0x3d45a6 (`cmovl ebx, ecx`); the 09-rules part `itemreq` makes it a nop. It clips when the top
affix level requirement is 86 or more (one affix), 83 (two), 80 (three) or 77 (four).

A crafted item cannot be made with `cheat spawn` (no quality letter gives 8) and `cheat cubemake` dropped nothing the earlier runs
could see, so the check is deterministic instead: the test-only console command `itemreq-probe` (word `itemreqtrace`, plugin/09-rules/
item_req_trace.cpp) takes every item in the inventory, sets its quality to 8 for the duration of one call to D2RCore 0x3d4170, restores
it and logs the affix ids, n, top and the crafted value v. The check:
  cheat clearinventory
  cheat spawn lgl,typ r,lvl 99,suf 494/495/496,inv 0   rare gloves with a forced suffix (pre/suf N is stored as N+1; of Freezing
                                                       Arrows, level 86 for a Barbarian, is magicsuffix row 495: one of the three has it)
  cheat spawn lgl,typ r,lvl 5,inv 0 (twice)            low controls
  cheat idall, itemreq-probe
`item-req`: the part is on, every v == top + 10 + 3n and the forced item's v >= 99. `item-req-baseline`: the word `itemreq` is in the
off-file (D2R as shipped), the forced item's v == 98 while top + 10 + 3n >= 99, and the controls' v == top + 10 + 3n. The judging is
`item_req.judge`, unit-tested on log lines.
"""
import time

from game_checks import check

from item_req import judge  # noqa: E402
from monster_level_checks import _enter_hell, _restore  # noqa: E402  (also puts the toolkit on sys.path)
from skeleton_checks import PLUGIN  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

FORCED = ("494", "495", "496")  # pre/suf N is stored as N+1: the magicsuffix row 495 (of Freezing Arrows) is one of these
CONTROLS = 2


def _run(ctx, patched: bool) -> str:
    words = ("itemreqtrace",) if patched else ("itemreqtrace", "itemreq")
    off, before = _enter_hell(ctx, words, monlevel=False)
    try:
        log = plugin_log(ctx, PLUGIN)
        part = next((ln.strip() for ln in log.splitlines() if f"{PLUGIN}: itemreq " in ln), "no itemreq line")
        trace = next((ln.strip() for ln in log.splitlines() if f"{PLUGIN}: itemreqlog " in ln), "no itemreqlog line")
        assert "itemreq-probe registered" in trace, f"step 0: the probe is not registered: {trace}"
        if patched:
            assert part.split("itemreq ", 1)[1].startswith("on: crafted level requirement uncapped"), f"step 0: the part is not on: {part}"
        else:
            assert "left out" in part, f"step 0: the baseline must have the part left out: {part}"
        ctx.log(f"{part}; {trace}")
        mark = len(plugin_log(ctx, PLUGIN))
        for cmd in ["cheat clearinventory"] + [f"cheat spawn lgl,typ r,lvl 99,suf {s},inv 0" for s in FORCED] + \
                   ["cheat spawn lgl,typ r,lvl 5,inv 0"] * CONTROLS + ["cheat idall"]:
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(1.0)
        ctx.game.key("i")  # the client asks the requirement of every item it draws: the trace must log each (item, result) once
        time.sleep(4.0)
        ctx.shot("spawned")
        ctx.game.key("i")
        time.sleep(1.0)
        assert ctx.game.console("itemreq-probe"), "console refused itemreq-probe"
        time.sleep(2.0)
        text = plugin_log(ctx, PLUGIN)[mark:]
        with open(f"{ctx.run_dir}/itemreq-probe-{'on' if patched else 'baseline'}.txt", "w", encoding="utf-8") as f:
            f.write("\n".join(ln for ln in text.splitlines() if "itemreq" in ln) + "\n")
        return judge(text, patched)
    finally:
        ctx.game.stop()
        _restore(off, before)


@check("item-req", tags=["itemgen", "game"])
def item_req(ctx):
    """With the itemreq part on, a rare with a forced high suffix, probed as crafted, needs top + 10 + 3n, above 98."""
    return _run(ctx, patched=True)


@check("item-req-baseline", tags=["itemgen", "game"])
def item_req_baseline(ctx):
    """Positive control: with the itemreq part left out, D2R's min(98, ...) clips the same probe at exactly 98."""
    return _run(ctx, patched=False)
