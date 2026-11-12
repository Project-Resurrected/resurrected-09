"""Parsing and judging the 09-rules `itemreq-probe` output (the `itemreqlog` part with the `itemreqtrace` word, #45); no game needed.

`itemreq-probe` walks the local player's inventory and, for each item, reads the six affix ids, works out n (affixes present) and
top (the highest affix level requirement for the wearer), sets the quality to 8 (crafted), calls D2RCore 0x3d4170 and logs
`itemreq-probe: item 0x.. quality Q affixes a b c d e f n N top T crafted V`. D2R computes a crafted item's requirement as
min(98, top + 10 + 3n); 1.09d has no cap. The `itemreq` part removes the cap.
"""
import re

PROBE = re.compile(r"itemreq-probe: item (?:0x)?([0-9a-fA-F]+) quality (\d+) affixes (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) "
                   r"n (\d+) top (\d+) crafted (-?\d+)")
CAP = 98  # experience.txt MaxLvl 99, minus 1
CLIP_TOP = 86  # the forced affix (of Freezing Arrows) needs 86 for the Barbarian: a single such affix already clips


class Probe:
    def __init__(self, m: re.Match):
        self.ptr, self.quality = int(m[1], 16), int(m[2])
        self.affixes = [int(m[i]) for i in range(3, 9)]
        self.n, self.top, self.v = int(m[9]), int(m[10]), int(m[11])

    @property
    def raw(self) -> int:
        """What the crafted rule gives without the cap."""
        return self.top + 10 + 3 * self.n

    def __repr__(self) -> str:
        return f"<n {self.n} top {self.top} raw {self.raw} crafted {self.v}>"


def probes(log: str) -> list[Probe]:
    """Distinct probed items (a probe repeated in the log counts each pointer once, the last answer)."""
    last = {}
    for m in PROBE.finditer(log):
        p = Probe(m)
        last[p.ptr] = p
    return list(last.values())


TRACE = re.compile(r"itemreq: item (\S+) class \d+ quality (\d+) level requirement (-?\d+)")


def trace_repeats(log: str) -> list[str]:
    """Trace lines (`itemreq: item ...`) that appear more than once: the dedup of the hook must log each (item, result) once
    (run pr45 logged the same ten items about 400 times each)."""
    seen, dup = set(), []
    for m in TRACE.finditer(log):
        key = m.groups()
        if key in seen:
            dup.append(m[0])
        seen.add(key)
    return dup


def judge(log: str, patched: bool) -> str:
    """Raise AssertionError unless the probe lines of `log` show:
    - clipping candidates: at least one item with top >= 86 and raw (top + 10 + 3n) >= 99, so a natural 98 cannot pass;
    - a control: at least one item with raw < 98 (the probe is not constant);
    - patched (the `itemreq` part on): every item's v == raw, so the candidates are >= 99;
    - not patched (`itemreq` in the off-file, D2R as shipped): every candidate's v == 98 and every other item's v == raw.
    Returns the summary line."""
    got = probes(log)
    assert got, "no itemreq-probe line in the log: the command did not run (itemreqtrace not on, or no item in the inventory)"
    bad = [p for p in got if p.n == 0]
    assert not bad, f"probed items without affixes (not identified, or not magic/rare): {bad[:3]}"
    cand = [p for p in got if p.raw > CAP]  # everything the cap would clip
    forced = [p for p in cand if p.top >= CLIP_TOP]
    control = [p for p in got if p.raw < CAP]
    assert forced, f"no item with top >= {CLIP_TOP} and top + 10 + 3n > {CAP} among {len(got)}: the forced affix is missing: {got[:6]}"
    assert control, f"no control item with top + 10 + 3n < {CAP} among {len(got)}: {got[:6]}"
    off = [p for p in got if p.v != p.raw] if patched else [p for p in control if p.v != p.raw]
    assert not off, f"{'patched' if patched else 'baseline'}: crafted value differs from top + 10 + 3n: {off[:3]}"
    repeats = trace_repeats(log)
    assert not repeats, f"the trace logged {len(repeats)} repeated lines, e.g. {repeats[:2]}: the dedup does not work"
    summary = (f"{len(got)} items, {len(cand)} clipping candidates (top {sorted({p.top for p in cand})}, "
               f"raw {sorted({p.raw for p in cand})})")
    if patched:
        low = [p for p in cand if p.v < CAP + 1]
        assert not low, f"candidates still at or under {CAP}: {low[:3]}"
        return f"{summary}: crafted {sorted({p.v for p in cand})} (uncapped), control {sorted({p.v for p in control})}"
    wrong = [p for p in cand if p.v != CAP]
    assert not wrong, f"candidates not clipped at exactly {CAP}: {wrong[:3]}"
    return f"{summary}: all clipped at {CAP}, control {sorted({p.v for p in control})} unclipped"
