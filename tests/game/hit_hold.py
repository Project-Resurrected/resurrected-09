"""Held-button presses made in get-hit or block (#225 item 2, follow-up of hit_click.py).

hit_click.py classifies single clicks. Those never show what a player gets who keeps the button down: the client repeats
the command every frame while the button is held, so what matters is the first start the server accepts, the attack
animations the client plays that the server never ran (phantoms), and whether the client asks again after a refusal.

The driver (hit_hold_checks.py) presses the left button (shift held, an attack in place) as soon as it reads the client's own
player in mode 4 or 9, keeps the button down until HOLD_AFTER seconds after the client has left that mode, then lets go. The
trace is the one of hit_click.py (09-rules `hitclick` lines); the client's own mode changes come from the driver's polling.

A press is measured against L, the game frame the server's unit left get-hit or block (the `hitclick: mode` line "4 -> x"):
  first_rel   the frame of the first accepted attack start (ret 0) minus L; negative is early (D2R's one-frame window)
  refused     requests for an attack mode the server refused (ret 1 or 4) before the first accepted start
  retries     requests for an attack mode after the first refusal and before the first accepted start
  phantoms    attack animations the client began (its mode entered an attack mode from a non-attack mode) with no accepted
              start of the server within MATCH seconds of it, while the button was down
  lag_ms      first accepted start (log time) minus the time the client left 4 or 9 (driver poll), milliseconds
Classes:
  early      first accepted start before L (D2R's answer; the client's first send is taken)
  retry      refused at least once, then accepted at or after L
  late       accepted at or after L with no refusal before it
  stuck      no accepted attack start while the button was down
  walk       no attack request at all and a walk request instead (the held button moved the character: shift lost);
             not counted, it says nothing about attack starts
  stale      the client or the server was not in get-hit or block at the press
"""
import statistics

import hit_click

HOLD_AFTER = 0.30  # the issue: release at least 300 ms after the client leaves
MATCH = 0.03       # a client animation counts as run when the server accepts an attack within this many seconds of it (a frame is 0.04)
CLASSES = ("early", "retry", "late", "stuck", "walk", "stale")
UNCOUNTED = ("stale", "walk")
ATTACK = hit_click.ATTACK
HIT = hit_click.HIT


def client_leave(changes, press_t: float):
    """Wall time the client's player left 4 or 9 at or after the press, or None. `changes` is [(t, from, to)]."""
    for t, frm, to in changes:
        if t >= press_t - 0.03 and frm in HIT and to not in HIT:
            return t
    return None


def client_starts(changes, a: float, b: float) -> list[float]:
    """Wall times the client's player entered an attack mode from a non-attack mode between a and b."""
    return [t for t, frm, to in changes if a <= t <= b and to in ATTACK and frm not in ATTACK]


def measure(press_t: float, release_t: float, changes, rs: list[dict], ms: list[dict], press_mode: int) -> dict:
    ep = hit_click._episode(press_t, ms)
    leave_c = client_leave(changes, press_t)
    out = dict(t=press_t, release=release_t, press_mode=press_mode, client_leave=leave_c)
    if ep is None or leave_c is None:
        out["cls"] = "stale"
        return out
    entry, leave = ep
    if leave is None:
        out["cls"] = "stale"
        return out
    out.update(mode=entry["to"], left=leave["frame"], left_t=leave["t"], held_after=release_t - leave_c)
    end = release_t + 0.2
    window = [r for r in rs if press_t - 0.03 <= r["t"] <= end and r["req"] in ATTACK]
    accepted = [r for r in window if r["ret"] == 0]
    first = accepted[0] if accepted else None
    until = first["t"] if first else end
    refused_all = [r for r in window if r["ret"] != 0 and r["t"] <= until]
    out["refused"] = len(refused_all)
    out["refusal_frames"] = sorted({r["frame"] - leave["frame"] for r in refused_all})
    if refused_all:
        first_ref = refused_all[0]
        # a retry is a request for an attack mode before the unit is hit again; a new get-hit or block ends the window
        again = [m["t"] for m in ms if m["to"] in HIT and m["t"] > leave["t"]]
        stop = min(again + [until])
        out["retries"] = sum(1 for r in window if r is not first_ref and first_ref["t"] <= r["t"] <= stop and r is not first)
    else:
        out["retries"] = 0
    starts = client_starts(changes, press_t - 0.03, release_t)
    acc_t = [r["t"] for r in accepted]
    out["client_starts"] = len(starts)
    out["phantoms"] = sum(1 for s in starts if not any(s - MATCH <= a <= s + MATCH for a in acc_t))
    if first is None:
        walked = any(r["req"] in hit_click.WALK for r in rs if press_t - 0.03 <= r["t"] <= end)
        out["cls"] = "walk" if walked and not window else "stuck"
        return out
    out["first_rel"] = first["frame"] - leave["frame"]
    out["lag_ms"] = round((first["t"] - leave_c) * 1000)
    out["cls"] = "early" if out["first_rel"] < 0 else ("retry" if refused_all else "late")
    return out


def summary(ps: list[dict]) -> str:
    counted = [p for p in ps if p["cls"] not in UNCOUNTED]
    parts = []
    for mode in (4, 9):
        sub = [p for p in counted if p.get("mode") == mode]
        if sub:
            n = {k: sum(p["cls"] == k for p in sub) for k in CLASSES if any(p["cls"] == k for p in sub)}
            parts.append(f"mode {mode}: {len(sub)} {n}")
    rel = sorted(p["first_rel"] for p in counted if "first_rel" in p)
    lag = [p["lag_ms"] for p in counted if "lag_ms" in p]
    ph = [p["phantoms"] for p in counted]
    ret = [p["retries"] for p in counted if p["refused"]]
    return (f"{len(counted)} counted presses ({len(ps) - len(counted)} not counted: stale or walk); " + "; ".join(parts)
            + f"; first accepted start vs L in frames {rel}"
            + (f"; lag after client leave ms median {statistics.median(lag):.0f} (min {min(lag)}, max {max(lag)})" if lag else "")
            + f"; phantom animations {sum(ph)} in {sum(1 for x in ph if x)} presses"
            + (f"; retries after the first refusal {ret}" if ret else ""))


def enough(ps: list[dict], need: int, need4: int, need9: int) -> bool:
    counted = [p for p in ps if p["cls"] not in UNCOUNTED]
    return (len(counted) >= need and sum(p.get("mode") == 4 for p in counted) >= need4
            and sum(p.get("mode") == 9 for p in counted) >= need9)


def verdict(ps: list[dict], need: int, need4: int, need9: int) -> str:
    """Raises AssertionError unless the counts the issue asks for are reached. Classes and counts are results, not asserted."""
    counted = [p for p in ps if p["cls"] not in UNCOUNTED]
    s = summary(ps)
    assert len(counted) >= need, f"only {len(counted)} counted presses, {need} needed: {s}"
    n4 = sum(p.get("mode") == 4 for p in counted)
    assert n4 >= need4, f"only {n4} presses in get-hit, {need4} needed: {s}"
    n9 = sum(p.get("mode") == 9 for p in counted)
    assert n9 >= need9, f"only {n9} presses in block, {need9} needed: {s}"
    short = [p for p in counted if p["held_after"] < HOLD_AFTER - 0.02]
    assert not short, f"{len(short)} presses were released less than {HOLD_AFTER} s after the client left: {s}"
    return s
