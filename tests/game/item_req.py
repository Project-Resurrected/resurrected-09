"""Parsing and judging the 09-rules trace of the item level requirement (the `itemreqlog` part with the `itemreqtrace`
word, #45); no game needed.

The trace hooks D2RCore 0x3d4170 (item, player -> level requirement) and logs each distinct (item, result) once:
`itemreq: item 0x.. class N quality Q level requirement V`. Quality 8 is crafted. D2R computes a crafted item's requirement as
min(98, affixMax + 10 + 3n); 1.09d has no cap. The `itemreq` part removes the cap.
"""
import re

LINE = re.compile(r"itemreq: item (?:0x)?([0-9a-fA-F]+) class (\d+) quality (\d+) level requirement (-?\d+)")
CRAFTED = 8
CAP = 98  # experience.txt MaxLvl 99, minus 1
MIN_CRAFTED = 20  # crafted items the judge wants to have seen


class Item:
    def __init__(self, m: re.Match):
        self.ptr, self.cls, self.quality, self.req = int(m[1], 16), int(m[2]), int(m[3]), int(m[4])

    def __repr__(self) -> str:
        return f"<class {self.cls} quality {self.quality} requirement {self.req}>"


def items(log: str) -> list[Item]:
    return [Item(m) for m in LINE.finditer(log)]


def crafted(log: str) -> list[Item]:
    return [i for i in items(log) if i.quality == CRAFTED]


def judge(log: str, patched: bool) -> str:
    """Raise AssertionError unless `log` (the plugin log of the run) shows enough crafted items and:
    - patched (the `itemreq` part on): at least one crafted item needs more than 98, which is the cap D2R would apply;
    - not patched (the `itemreq` word in the off-file, D2R as shipped, the baseline): no crafted item needs more than 98 and
      at least one needs exactly 98, the clipped value.
    Returns the summary line."""
    every = items(log)
    assert every, "no itemreq line in the log: the hook on D2RCore 0x3d4170 never fired (itemreqtrace not on, or no item was shown)"
    mine = crafted(log)
    assert len(mine) >= MIN_CRAFTED, (f"{len(mine)} crafted items seen, want {MIN_CRAFTED}; qualities seen "
                                      f"{sorted({i.quality for i in every})}")
    top = max(i.req for i in mine)
    over = [i for i in mine if i.req > CAP]
    at = [i for i in mine if i.req == CAP]
    if patched:
        assert over, f"no crafted item needs more than {CAP} among {len(mine)} (highest {top}): the cap is still on, or none clipped"
        return f"{len(mine)} crafted items, {len(over)} need more than {CAP} (highest {top}), {len(at)} exactly {CAP}"
    assert not over, f"{len(over)} crafted items need more than {CAP} with the cap on (D2R as shipped): {over[:3]}"
    assert at, f"no crafted item needs exactly {CAP} among {len(mine)} (highest {top}): nothing was seen clipped"
    return f"{len(mine)} crafted items, highest {top}, {len(at)} clipped at {CAP}, none above"
