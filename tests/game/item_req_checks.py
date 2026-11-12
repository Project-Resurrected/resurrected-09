"""Game check for the level requirement of crafted items (#45): no cap at 98, as in 1.09d (D2R: min(98, affixMax + 10 + 3n)).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module item_req_checks run item-req --slot N
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module item_req_checks run item-req-baseline --slot N

A crafted item needs `max(affix level requirement) + 10 + 3 per affix`. D2R 3.3 keeps the lower of that and 98 (experience.txt
MaxLvl 99 minus 1) at D2RCore 0x3d45a6 (`cmovl ebx, ecx`); the 09-rules part `itemreq` makes it a nop. It clips when the top
affix level requirement is 86 or more (one affix), 83 (two), 80 (three) or 77 (four). The character is a Barbarian, so the
Amazon glove suffixes use their `levelreq`: of Freezing Arrows (86, level 94) and of Lightning Strike (82, level 90), both
spawnable on gloves, and the class-neutral ones the research doc lists.

The 09-rules part `itemreqlog` (off-file word `itemreqtrace`) hooks D2RCore 0x3d4170, the requirement function the client asks
for every item it draws in the inventory, and logs each distinct (item, result) once: the quality and the value
(plugin/09-rules/item_req_trace.cpp). The check spawns crafted leather gloves of item level 99 into the inventory, ten at a time
(the grid holds ten 2x2 items), opens the inventory so the client asks for each, and clears them again, until the trace has
a crafted item above 98 (item-req) or a crafted item at 98 and none above it (item-req-baseline), up to a cap on batches.
`item-req`: the part is on. `item-req-baseline`: the word `itemreq` is in the off-file, so D2R's own min(98, ...) runs: this is
the positive control, without it a trace that never shows a clipped item proves nothing.
The judging is `item_req.judge`, unit-tested on log lines.

STATUS: not yet passing. `cheat cubemake` was tried on the crafted glove recipes (output rewritten to a concrete item) and no item
showed up in the inventory, so no crafted item was traced; how to make one in game is open (#45).
"""
import time
from pathlib import Path

from game_checks import check

from item_req import MIN_CRAFTED, crafted, judge  # noqa: E402
from monster_level_checks import _enter_hell, _restore  # noqa: E402  (also puts the toolkit on sys.path)
from skeleton_checks import PLUGIN, _plugin_log  # noqa: E402

MAKE = 10  # crafted items per cubemake call (the grid holds ten 2x2 gloves)
MAX_BATCHES = 12
INVENTORY_GRID = [(0.745 + 0.0156 * c, 0.50 + 0.0285 * r) for r in range(4) for c in range(10)]  # hover sweep, if no line comes
ITEM_LEVEL = 99


def _cubemain_files(ctx) -> list[Path]:
    mod = Path(ctx.cfg.mod_dir(ctx.slot))
    return sorted(p for p in mod.rglob("cubemain.txt") if p.parent.name in ("excel", "base"))


def _raise_crafted_level(path: Path) -> tuple[bytes, list[int]]:
    """Test-only edit of the slot's own copy: every crafted recipe (output `crf`) makes an item of level 99 (lvl 99, plvl 0,
    ilvl 0), so a crafted glove can roll the high glove suffixes (of Freezing Arrows, level 94; of Lightning Strike, 90).
    Returns the original bytes (the caller restores them) and the 0-based data rows of the crafted glove recipes."""
    raw = path.read_bytes()
    lines = raw.decode("latin-1").split(chr(10))  # a line may end in CR; the columns edited are not the last
    head = lines[0].split(chr(9))
    out, enabled, inp = head.index("output"), head.index("enabled"), head.index("input 1")
    lvl, plvl, ilvl = head.index("lvl"), head.index("plvl"), head.index("ilvl")
    gloves = []
    for n in range(1, len(lines)):
        r = lines[n].split(chr(9))
        if len(r) > ilvl and "crf" in r[out].split(",") and r[enabled] == "1":
            r[lvl], r[plvl], r[ilvl] = str(ITEM_LEVEL), "0", "0"
            lines[n] = chr(9).join(r)
            if r[inp][1:3] == "gl":
                r[out] = r[inp].split(",")[0] + ",crf"  # `usetype` takes the item type from an input; cubemake has no inputs and refuses it
                lines[n] = chr(9).join(r)
                gloves.append(n - 1)
    path.write_bytes(chr(10).join(lines).encode("latin-1"))
    return raw, gloves


def _lines(ctx, mark: int) -> str:
    return _plugin_log(ctx)[mark:]


def _run(ctx, patched: bool) -> str:
    words = ("itemreqtrace",) if patched else ("itemreqtrace", "itemreq")
    ctx.game.stop()
    saved = {}
    gloves = []
    for f in _cubemain_files(ctx):
        saved[f], g = _raise_crafted_level(f)
        gloves = gloves or g
    ctx.log(f"cubemain copies edited: {[str(f) for f in saved]}; crafted glove recipes (0-based rows) {gloves}")
    assert gloves, "no enabled crafted glove recipe in the slot's cubemain.txt"
    off, before = _enter_hell(ctx, words, monlevel=False)
    try:
        log = _plugin_log(ctx)
        part = next((ln.strip() for ln in log.splitlines() if f"{PLUGIN}: itemreq " in ln), "no itemreq line")
        trace = next((ln.strip() for ln in log.splitlines() if f"{PLUGIN}: itemreqlog " in ln), "no itemreqlog line")
        assert "on: tracing item level requirements" in trace, f"step 0: the trace is not on: {trace}"
        if patched:
            assert part.split("itemreq ", 1)[1].startswith("on: crafted level requirement uncapped"), f"step 0: the part is not on: {part}"
        else:
            assert "left out" in part, f"step 0: the baseline must have the part left out: {part}"
        ctx.log(f"{part}; {trace}")
        mark = len(_plugin_log(ctx))
        seen = 0
        recipe = None
        candidates = [str(g) for g in gloves] + [str(g + 1) for g in gloves] + [str(g + 2) for g in gloves]  # 0-based row, or a 1-based number or sheet line  # a row number is 0-based or the sheet's line
        for batch in range(1, MAX_BATCHES + 1):
            ctx.game.console("cheat clearinventory")
            time.sleep(1.0)
            for arg in ([recipe] if recipe else candidates):
                ctx.log(f"cubemake {arg}: {ctx.game.console_text(f'cheat cubemake {arg},{MAKE}')!r}")
                time.sleep(2.0)
                for _ in range(3):
                    ctx.game.console("cheat pickup")
                    time.sleep(1.0)
                ctx.game.key("i")  # the inventory: the client asks the requirement of every item it draws
                time.sleep(3.0)
                if len(crafted(_lines(ctx, mark))) <= seen:
                    for x, y in INVENTORY_GRID:  # hovering an item shows its tooltip, which asks for the requirement too
                        ctx.game.click(x, y, move_only=True)
                        time.sleep(0.25)
                if batch == 1:
                    ctx.shot(f"inventory-{arg}")
                ctx.game.key("i")
                time.sleep(1.0)
                if len(crafted(_lines(ctx, mark))) > seen:
                    recipe = arg
                    break
                ctx.log(f"cubemake {arg}: no new crafted item in the trace")
            mine = crafted(_lines(ctx, mark))
            seen = len(mine)
            top = max((i.req for i in mine), default=0)
            ctx.log(f"batch {batch}: recipe {recipe}, {seen} crafted items seen, highest requirement {top}")
            if recipe is None:
                break
            if seen >= MIN_CRAFTED and (top > 98 if patched else sum(1 for i in mine if i.req == 98) >= 2):
                break
        ctx.shot("done")
        text = _lines(ctx, mark)
        with open(f"{ctx.run_dir}/itemreq-trace-{'on' if patched else 'baseline'}.txt", "w", encoding="utf-8") as f:
            f.write(chr(10).join(ln for ln in text.splitlines() if "itemreq" in ln) + chr(10))
        return judge(text, patched)
    finally:
        ctx.game.stop()
        for f, raw in saved.items():
            f.write_bytes(raw)
        _restore(off, before)


@check("item-req", tags=["itemgen", "game"])
def item_req(ctx):
    """With the itemreq part on, a crafted item whose affixes clip under D2R's rule needs more than 98."""
    return _run(ctx, patched=True)


@check("item-req-baseline", tags=["itemgen", "game"])
def item_req_baseline(ctx):
    """Positive control: with the itemreq part left out, D2R's min(98, ...) clips the same crafted items at 98."""
    return _run(ctx, patched=False)
