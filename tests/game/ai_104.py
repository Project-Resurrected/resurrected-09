"""Parsing and judging the 09-rules trace of the spawner and nest AIs (the `ai104` part with the `ai104trace` word, #104);
no game needed.

One line per init and per think of the five AIs: `ai104: <ai> <init|think> unit=<p> frame=<f> dist=<d> mode=<m> count=<n> t0=<t>`
(dist, mode, count and t0 as the AI sees them on entry; after an init they are the values the init wrote).
"""
import re
import statistics
from collections import defaultdict
from typing import NamedTuple

LINE = re.compile(r"ai104: (\w+) (init|think) unit=(\S+) frame=(-?\d+) dist=(-?\d+) mode=(-?\d+) count=(-?\d+) t0=(-?\d+)")


class Ev(NamedTuple):
    ai: str
    what: str
    unit: str
    frame: int
    dist: int
    mode: int
    count: int
    t0: int


def events(log: str) -> list[Ev]:
    return [Ev(m[0], m[1], m[2], *map(int, m[3:])) for m in (x.groups() for x in LINE.finditer(log))]


def by_unit(evs: list[Ev], ai: str) -> dict[str, list[Ev]]:
    out = defaultdict(list)
    for e in evs:
        if e.ai == ai:
            out[e.unit].append(e)
    return out


def thinks(evs: list[Ev]) -> list[Ev]:
    return [e for e in evs if e.what == "think"]


def gaps(frames: list[int]) -> list[int]:
    return [b - a for a, b in zip(frames, frames[1:])]


def bone_wall(unit: list[Ev]) -> str | None:
    """None when the wall lived 1200 frames and thought every 10; else why not."""
    init = [e for e in unit if e.what == "init"]
    t = thinks(unit)
    if not init or len(t) < 3:
        return "no init or fewer than 3 thinks"
    life = init[0].t0 - init[0].frame
    if life != 1200:
        return f"lifetime {life} frames, 1.09d has skill 78's Param2 = 1200"
    g = gaps([e.frame for e in t])
    if any(x != 10 for x in g):
        return f"think gaps {sorted(set(g))}, 1.09d idles 10"
    if not init[0].t0 < t[-1].frame <= init[0].t0 + 10:
        return f"last think at frame {t[-1].frame}, the wall should die on the first think past t0 {init[0].t0}"
    return None


def drops(t: list[Ev]) -> list[Ev]:
    """The thinks after which the count went down (a spawn made), by the next think's count."""
    return [a for a, b in zip(t, t[1:]) if b.count < a.count]


def rises(t: list[Ev]) -> list[Ev]:
    return [a for a, b in zip(t, t[1:]) if b.count > a.count]


def inviso(unit: list[Ev]) -> str | None:
    init = [e for e in unit if e.what == "init"]
    t = thinks(unit)
    if not init or len(t) < 4:
        return "no init or fewer than 4 thinks"
    if init[0].count != 4 or init[0].t0 - init[0].frame != 125:
        return f"init count {init[0].count} t0-frame {init[0].t0 - init[0].frame}, want 4 and 125"
    sp = drops(t)
    if len(sp) < 2:
        return f"{len(sp)} spawn(s) seen, want a burst of 2 or more"
    if sp[0].frame - init[0].frame < 125:
        return f"first spawn {sp[0].frame - init[0].frame} frames after init, 1.09d waits 125"
    g = gaps([e.frame for e in sp])
    if statistics.median(g) != 10:
        return f"spawn gaps {g}, 1.09d spawns on every think, 10 frames apart (D2R re-armed 124)"
    return None


def nest(unit: list[Ev]) -> str | None:
    init = [e for e in unit if e.what == "init"]
    t = thinks(unit)
    if not init or len(t) < 6:
        return "no init or fewer than 6 thinks"
    casts = rises(t)
    if not casts:
        return "no cast seen"
    first = casts[0].frame - init[0].frame
    if not 200 <= first <= 260:
        return f"first cast {first} frames after init, 1.09d waits 200"
    cg = gaps([e.frame for e in casts])
    if any(not 200 <= x <= 300 for x in cg):
        return f"cast gaps {cg}, 1.09d waits 200 between casts"
    cast_frames = {e.frame for e in casts}
    idle = [b.frame - a.frame for a, b in zip(t, t[1:]) if a.frame not in cast_frames]
    if idle and statistics.median(idle) != 20:
        return f"idle gaps (median {statistics.median(idle)}), 1.09d idles 20 between failed tries"
    return None


def evil_hole(unit: list[Ev]) -> str | None:
    t = thinks(unit)
    if len(t) < 6:
        return "fewer than 6 thinks"
    for a, b in zip(t, t[1:]):
        if a.mode == 1 and a.dist <= 10 and b.mode == 1:
            return f"mode 1 at distance {a.dist} did not open (1.09d opens at 10 or less)"
        if a.mode == 1 and a.dist > 10 and b.mode != 1:
            return f"mode 1 at distance {a.dist} opened (1.09d needs 10 or less)"
    sp = drops(t)
    if len(sp) >= 3:
        g = gaps([e.frame for e in sp])
        if statistics.median(g) != 50:
            return f"spawn gaps {g}, 1.09d spawns every P2 = 50 frames (D2R every second delay, 100)"
    return None


def minion(unit: list[Ev]) -> str | None:
    init = [e for e in unit if e.what == "init"]
    t = thinks(unit)
    if not init or len(t) < 5:
        return "no init or fewer than 5 thinks"
    if init[0].t0 - init[0].frame != 100 or init[0].count != 0:
        return f"init t0-frame {init[0].t0 - init[0].frame} count {init[0].count}, want 100 and 0"
    sp = rises(t)
    if len(sp) < 2:
        return f"{len(sp)} spawn(s) seen, want 2 or more"
    if sp[0].frame - init[0].frame < 100:
        return f"first spawn {sp[0].frame - init[0].frame} frames after init, 1.09d waits P2 = 100"
    g = gaps([e.frame for e in sp])
    if any(not 100 <= x <= 200 for x in g):
        return f"spawn gaps {g}, 1.09d spawns again once P2 = 100 frames have passed"
    if any(a.dist > 20 and b.count > a.count for a, b in zip(t, t[1:])):
        return "spawned from beyond distance 20"
    return None


THIN = ("no init or fewer", "fewer than")  # a verdict that says the unit did not run long enough, not that it is wrong


def settle(results: dict[str, dict[str, str | None]], required: set[str]) -> tuple[list[str], list[str], str | None]:
    """results: case -> unit -> verdict. Returns (passed cases, skipped cases, why the check fails or None):
    it fails on a real verdict, and when a required case has no unit that passed (no units, or all too thin)."""
    wrong = {c: {u: v for u, v in r.items() if v and not v.startswith(THIN)} for c, r in results.items()}
    wrong = {c: w for c, w in wrong.items() if w}
    passed = [c for c, r in results.items() if any(v is None for v in r.values()) and c not in wrong]
    skipped = [c for c in results if c not in passed and c not in wrong]
    if wrong:
        return passed, skipped, "not 1.09d's: " + str(wrong)
    short = sorted(required & set(skipped))
    return passed, skipped, f"no unit of {short} ran long enough to judge" if short else None
