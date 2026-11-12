"""Hit recovery request window (#38): reading 09-rules' `hitrectrace` lines and judging them.

1.09d refuses every requested mode but 0, 1, 5 and 0x11 while a player is in get-hit (4) or block (9) and the mode-end
event has not run. D2R 0x42d700 accepts when the mode-end timer is 1 frame away or less. The part's hook logs every call of
the gate that has a player in mode 4 or 9: the current mode, the requested mode, the flag, the mode-end frame, the game
frame, the frames left, D2R's own answer and the hook's.
"""
import re

LINE = re.compile(r"hitrec: mode 0x([0-9a-f]+) requested 0x([0-9a-f]+) flag (\d+) end (-?\d+) frame (-?\d+) left (-?\d+) "
                  r"D2R (-?\d+) -> (-?\d+)")
PASSES = (0, 1, 5, 0x11)  # requested modes 1.09d lets through whatever the current mode is
KEYS = ("mode", "req", "flag", "end", "frame", "left", "d2r", "final")


def calls(text: str) -> list[dict]:
    """Every traced call of the gate, in log order."""
    out = []
    for m in LINE.finditer(text):
        v = [int(m[1], 16), int(m[2], 16)] + [int(x) for x in m.groups()[2:]]
        out.append(dict(zip(KEYS, v)))
    return out


def judged(cs: list[dict]) -> list[dict]:
    """The calls the 1.09d rule speaks about: a player in get-hit or block, a request outside 0, 1, 5 and 0x11, a mode-end
    timer pending."""
    return [c for c in cs if c["mode"] in (4, 9) and c["req"] not in PASSES and c["end"] != 0]


def window(cs: list[dict]) -> list[dict]:
    """The judged calls D2R itself accepts: its one-frame window (or less)."""
    return [c for c in judged(cs) if c["d2r"] == 0]


def accepted(cs: list[dict]) -> list[dict]:
    """The judged calls the hook let through: 1.09d accepts none."""
    return [c for c in judged(cs) if c["final"] == 0]


def verdict(cs: list[dict], need: int, hooked: bool, need_non_walk: int = 0) -> str:
    """Raises AssertionError unless the trace shows the rule (hooked) or D2R's window (control). Returns a summary."""
    w, acc = window(cs), accepted(cs)
    lefts = sorted({c["left"] for c in w})
    summary = (f"{len(cs)} gate calls in get-hit or block, {len(judged(cs))} judged, D2R accepted {len(w)} (frames left {lefts}), "
               f"final answers on those {sorted({c['final'] for c in w})}, accepted after the hook {len(acc)}")
    assert len(w) >= need, f"only {len(w)} requests D2R accepts in get-hit or block, {need} needed: {summary}"
    if hooked:
        non_walk = [c for c in w if c["req"] not in (2, 3, 6)]
        assert len(non_walk) >= need_non_walk, f"only {len(non_walk)} attack or cast requests judged, {need_non_walk} needed: {summary}"
        assert not acc, f"{len(acc)} requests accepted in get-hit or block with a mode-end timer pending: {acc[:3]}: {summary}"
        for c in w:
            walk = c["req"] in (2, 3, 6)
            assert c["final"] == (4 if walk else 1), f"request 0x{c['req']:x} answered {c['final']}: {c}: {summary}"
    else:
        assert len(acc) == len(w), f"the control still refused {len(w) - len(acc)} of D2R's accepted requests: {summary}"
    return summary
