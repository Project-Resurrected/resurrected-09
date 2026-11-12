"""Single clicks made in get-hit or block (#225, research step 5 of #38): reading 09-rules' `hitclick` lines and classifying each click.

The question: a player in get-hit (4) or block (9) clicks once. D2R's client holds the click and sends it 1 frame before the
mode end, where D2R's gate accepts it. With the hit-recovery rule on (`hitrecon`) the server refuses that send. What then
happens to the click: does it run late (the client sends again once the unit is in neutral), or is it lost?

The plugin's `hitclicktrace` part logs two kinds of line (plugin/09-rules/hit_click_trace.cpp):
  req   one per request a player makes to the start wrapper: the game frame, the mode before, the requested mode, the mode-end
        frame pending, the return value (0 accepted, 1 refused, 4 buffered) and the mode after
  mode  one per change of the player's mode, seen in the regen event, which D2R runs every frame: the game frame, from, to, and
        the mode-end frame pending

The driver (hit_click_checks.py) records the wall-clock time of every click, and the log lines carry wall-clock times, so a click
is matched to the get-hit it was made in by time. Everything else is frames. A click is classed by the first accepted start of
the action it asked for, against the frame the unit left get-hit or block, L:
  early    a start at a frame before L (D2R: the client's early send is accepted)
  late     exactly one start at L or after (the rule: refused early, run once at the mode end)
  repeat   two or more starts at L or after
  lost     a request was sent and no start followed
  unsent   no request for the action reached the server in get-hit or block (the client did not send it)
  stale    the unit had already left get-hit or block when the click was made: not counted
"""
import re
from datetime import datetime

TS = r"\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d{3})\]"
REQ = re.compile(TS + r".*?hitclick: req (?:unit ([0-9a-f]+) )?frame (-?\d+) before (-?\d+) requested 0x([0-9a-f]+) forced (-?\d+) end (-?\d+) ret (-?\d+) after (-?\d+)")
MODE = re.compile(TS + r".*?hitclick: mode (?:unit ([0-9a-f]+) )?frame (-?\d+) from (-?\d+) to (-?\d+) end (-?\d+)")
HIT = (4, 9)
ATTACK = (7, 8, 10, 11, 12, 13, 14, 15, 16, 18)  # the issue's list of attack, cast, throw, kick and skill modes
WALK = (2, 3, 6)
DEAD = (0, 17)
KINDS = {"attack": ATTACK, "walk": WALK}
CLASSES = ("early", "late", "repeat", "lost", "unsent", "stale")


def stamp(text: str) -> float:
    return datetime.strptime(text, "%Y-%m-%d %H:%M:%S.%f").timestamp()


def real_units(text: str) -> set:
    """The units that were ever alive. The game holds other player-type units that sit in mode 0 for good: they are not the player."""
    return {m.group(2) or "" for m in MODE.finditer(text) if int(m.group(5)) not in DEAD}


def reqs(text: str) -> list[dict]:
    out = []
    real = real_units(text)
    for m in REQ.finditer(text):
        t, unit, frame, before, req, forced, end, ret, after = m.groups()
        if (unit or "") in real:
            out.append(dict(t=stamp(t), unit=unit or "", frame=int(frame), before=int(before), req=int(req, 16), forced=int(forced),
                            end=int(end), ret=int(ret), after=int(after)))
    return out


def modes(text: str) -> list[dict]:
    out = []
    real = real_units(text)
    for m in MODE.finditer(text):
        t, unit, frame, frm, to, end = m.groups()
        if (unit or "") in real:
            out.append(dict(t=stamp(t), unit=unit or "", frame=int(frame), frm=int(frm), to=int(to), end=int(end)))
    return out


def death(rs: list[dict], ms: list[dict]) -> str | None:
    """A line that says the player died, or None. A request for mode 0 is death; so is a change of mode to 0 or 17."""
    for r in rs:
        if r["req"] in DEAD:
            return f"request for mode 0x{r['req']:x} at frame {r['frame']}"
    for m in ms:
        if m["to"] in DEAD and m["frm"] >= 0:
            return f"mode {m['frm']} -> {m['to']} at frame {m['frame']}"
    return None


def _episode(click_t: float, ms: list[dict]):
    """(entry line, leave line or None) of the get-hit or block the click was made in; None when the unit was not in one."""
    entry = None
    for m in ms:
        if m["t"] > click_t + 0.03:  # the client's mode reads a little behind or ahead of the server's: 30 ms of slack
            break
        if m["to"] in HIT:
            entry = m
        elif entry is not None and m["frm"] in HIT:
            entry = None if m["t"] < click_t - 0.03 else entry
    if entry is None:
        return None
    leave = next((m for m in ms if m["t"] > entry["t"] and m["frm"] in HIT and m["to"] not in HIT), None)
    if leave is not None and leave["t"] < click_t - 0.03:
        return None
    return entry, leave


def classify(click_t: float, kind: str, until: float, rs: list[dict], ms: list[dict], client_starts: int | None = None) -> dict:
    """One click. `until` is the time of the next click (or the end of the observation); `client_starts` is the number of
    times the client's own player entered an action mode of this kind in the window (from the driver's polling), if known."""
    want = KINDS[kind]
    ep = _episode(click_t, ms)
    if ep is None:
        return dict(cls="stale", kind=kind, t=click_t)
    entry, leave = ep
    window_end = min(until, click_t + 3.0)
    # the next get-hit after this one ends the observation
    nxt = next((m for m in ms if leave is not None and m["t"] > leave["t"] and m["to"] in HIT), None)
    if nxt is not None:
        window_end = min(window_end, nxt["t"])
    left = leave["frame"] if leave is not None else None
    in_win = [r for r in rs if click_t - 0.03 <= r["t"] <= window_end]
    sent = [r for r in in_win if r["before"] in HIT and r["req"] in want]
    # accepted: in get-hit or block the mode changes only at the mode end, so a request taken at the frame before it leaves reads
    # "after" = the old mode; what counts is the answer (0) and the action asked for
    starts = [r for r in in_win if r["ret"] == 0 and r["req"] in want and (r["before"] in HIT or r["after"] in want)]
    out = dict(kind=kind, t=click_t, mode=entry["to"], entered=entry["frame"], left=left, end=entry["end"],
               sent=[(r["frame"], r["ret"]) for r in sent], starts=[r["frame"] for r in starts], client_starts=client_starts)
    if left is None:
        out["cls"] = "unsent"  # the unit never left in the window: nothing to measure against
        return out
    rel = [r["frame"] - left for r in starts]
    out["rel"] = rel
    if not sent and not starts:
        out["cls"] = "unsent"
    elif any(x < 0 for x in rel):
        out["cls"] = "early"
    elif len(rel) == 1:
        out["cls"] = "late"
    elif len(rel) > 1:
        out["cls"] = "repeat"
    else:
        out["cls"] = "lost"
    if client_starts is not None:
        out["desync"] = client_starts > len(starts)  # the client animated an action the server did not start
    return out


def summary(cs: list[dict]) -> str:
    counted = [c for c in cs if c["cls"] != "stale"]
    parts = []
    for kind in ("attack", "walk"):
        for mode in (4, 9):
            sub = [c for c in counted if c["kind"] == kind and c.get("mode") == mode]
            if sub:
                n = {k: sum(c["cls"] == k for c in sub) for k in CLASSES if any(c["cls"] == k for c in sub)}
                parts.append(f"{kind} in mode {mode}: {len(sub)} {n}")
    desync = sum(bool(c.get("desync")) for c in counted)
    delays = sorted(c["rel"][0] for c in counted if c["cls"] == "late")
    return (f"{len(counted)} counted clicks ({len(cs) - len(counted)} stale); " + "; ".join(parts) + f"; client animated a refused action: {desync}"
            + (f"; late delays in frames {delays}" if delays else ""))


def enough(cs: list[dict], need_clicks: int, need_mode4: int, need_mode9: int, kind: str) -> bool:
    counted = [c for c in cs if c["cls"] != "stale" and c["kind"] == kind]
    return (len(counted) >= need_clicks and sum(c.get("mode") == 4 for c in counted) >= need_mode4
            and sum(c.get("mode") == 9 for c in counted) >= need_mode9)


def verdict(cs: list[dict], need_clicks: int, need_mode4: int, need_mode9: int, kind: str) -> str:
    """Raises AssertionError unless the counts the issue asks for are reached. The classes are results, not asserted."""
    counted = [c for c in cs if c["cls"] != "stale" and c["kind"] == kind]
    s = summary([c for c in cs if c["kind"] == kind])
    assert len(counted) >= need_clicks, f"only {len(counted)} counted {kind} clicks, {need_clicks} needed: {s}"
    n4 = sum(c.get("mode") == 4 for c in counted)
    assert n4 >= need_mode4, f"only {n4} {kind} clicks in get-hit, {need_mode4} needed: {s}"
    n9 = sum(c.get("mode") == 9 for c in counted)
    assert n9 >= need_mode9, f"only {n9} {kind} clicks in block, {need_mode9} needed: {s}"
    return s
