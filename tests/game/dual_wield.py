"""The model of the dual-wield attack rate (#30) and the parser of 09-rules' dwtrace lines, without the game.

1.09d: both hands swing at v_swing - A + trunc(s / 2), where s = A + B, A is the right-hand weapon's attack-rate stat (0x44), B the
left-hand's, and v_swing the swinging hand's own full single-hand rate. D2R 3.3: trunc((v1 + v2) / 2) for both hands.
The dualwield part (dual_wield.cpp) restores 1.09d's rule for every attack of a unit holding two weapons (D2R only reaches the step for
skills whose weapsel is above 1); a non-null swing item that is neither hand keeps D2R's average. D2R's own value, for the baseline run, is
`base` (the rate before the step) for weapsel 0 and 1, and the average above that.
"""
import re
from datetime import datetime

STAMP = re.compile(r"^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d{3})\]")
NO_STEP = re.compile(r"dualwield: no averaging step: unit=(\S+) type=(-?\d+) mode=(-?\d+)")
BURST_MS = 150  # rate lines of one unit no further apart than this belong to one swing's burst; a swing is 400 ms or more

LINE = re.compile(
    r"dualwield: unit=(\S+) type=(-?\d+) mode=(-?\d+) swing=(first|second|none) ws=(-?\d+) sk=(-?\d+) A=(-?\d+) B=(-?\d+) v1=(-?\d+) v2=(-?\d+) "
    r"avg=(-?\d+) base=(-?\d+) out=(-?\d+)( baseline)? final=(-?\d+|\?)"
)


def trunc_half(n: int) -> int:
    """n / 2 toward zero (cdq / sub / sar)."""
    return n >> 1 if n >= 0 else -((-n) >> 1)


def d2r_average(v1: int, v2: int) -> int:
    return trunc_half(v1 + v2)


def classic(v_swing: int, a: int, b: int) -> int:
    return v_swing - a + trunc_half(a + b)


def d2r_value(e: dict) -> int:
    """What D2R 3.3 itself gives: the unchanged rate for weapsel 0 and 1 (it never reaches the step), the average above."""
    if 0 <= e["ws"] <= 1:
        return e["base"]
    return d2r_average(e["v1"], e["v2"])


def expected(e: dict, patched: bool) -> int:
    """The rate one traced call should return."""
    if not patched:
        return d2r_value(e)
    if e["swing"] == "none":
        return d2r_average(e["v1"], e["v2"])
    v_swing = e["v1"] if e["swing"] == "first" else e["v2"]
    return classic(v_swing, e["A"], e["B"])


def stamp_ms(line: str) -> float | None:
    """The log line's own time in milliseconds, None when it has none."""
    m = STAMP.match(line)
    return datetime.strptime(m.group(1), "%Y-%m-%d %H:%M:%S.%f").timestamp() * 1000 if m else None


def burst_misses(log: str, unit: str | None = None, gap_ms: float = BURST_MS) -> tuple[list[dict], list[dict]]:
    """Splits the 'no averaging step' lines (a rate call that did not reach the averaging step) into (persistent, transient).

    Every type 0 rate line of a unit, reached or missed, is put in time order; a burst is a run of one unit's lines no more than
    `gap_ms` apart. A miss is transient when a later line of the same burst reached the step: the server's equip re-check (0x470ca0)
    marks worn items 0x4000 for one round, and the same unit reaches the step a few ms later (run dw211-r3). It is persistent when the
    burst's last line for that unit is a miss: the swing kept a rate from outside the step. A line without a time is its own burst.
    `unit` limits the judgement to one unit. Each returned dict has unit, mode, n (line number), t and miss."""
    by_unit: dict[str, list[dict]] = {}
    for n, line in enumerate(log.splitlines(), 1):
        miss = NO_STEP.search(line)
        hit = None if miss else LINE.search(line)
        m = miss or hit
        if not m or (unit is not None and m.group(1) != unit) or int(m.group(2)) != 0:
            continue
        by_unit.setdefault(m.group(1), []).append(
            {"unit": m.group(1), "mode": int(m.group(3)), "n": n, "t": stamp_ms(line), "miss": miss is not None})
    persistent, transient = [], []
    for seq in by_unit.values():
        bursts: list[list[dict]] = []
        for c in seq:
            prev = bursts[-1][-1] if bursts else None
            if prev and prev["t"] is not None and c["t"] is not None and c["t"] - prev["t"] <= gap_ms:
                bursts[-1].append(c)
            else:
                bursts.append([c])
        for b in bursts:
            for i, c in enumerate(b):
                if c["miss"]:
                    (transient if any(not later["miss"] for later in b[i + 1:]) else persistent).append(c)
    return sorted(persistent, key=lambda c: c["n"]), sorted(transient, key=lambda c: c["n"])


def swing_count(evs: list[dict], unit: str, gap_ms: float = BURST_MS) -> int:
    """The swings of one unit among its trace lines: a swing is a burst of lines no more than `gap_ms` apart (D2R calls the rate
    function two to five times at the start of one swing, at most 40 ms apart; swings are 337 ms or more apart). A line with no
    time is a swing of its own."""
    count, prev = 0, None
    for e in sorted((e for e in evs if e["unit"] == unit), key=lambda e: e["n"]):
        if prev is None or prev["t"] is None or e["t"] is None or e["t"] - prev["t"] > gap_ms:
            count += 1
        prev = e
    return count


def second_hand_rule_lines(evs: list[dict]) -> list[dict]:
    """The swing=second lines whose out is the rule's value for the second hand, v2 - A + trunc(s/2), and not D2R's average.

    For the first hand the rule's value equals the average in this setup (v2 - v1 = B - A), so only a second-hand line can show the
    rule apart from the baseline."""
    return [e for e in evs if e["swing"] == "second" and e["out"] == classic(e["v2"], e["A"], e["B"]) and e["out"] != e["avg"]]


def events(log: str) -> list[dict]:
    out = []
    for n, line in enumerate(log.splitlines(), 1):
        m = LINE.search(line)
        if not m:
            continue
        final = m.group(15)
        out.append({
            "unit": m.group(1), "type": int(m.group(2)), "mode": int(m.group(3)), "swing": m.group(4), "ws": int(m.group(5)), "skill": int(m.group(6)),
            "A": int(m.group(7)), "B": int(m.group(8)), "v1": int(m.group(9)), "v2": int(m.group(10)),
            "avg": int(m.group(11)), "base": int(m.group(12)), "out": int(m.group(13)), "baseline": m.group(14) is not None,
            "final": None if final == "?" else int(final), "n": n, "t": stamp_ms(line),
        })
    return out


def verify(evs: list[dict], patched: bool) -> dict[str, int]:
    """Asserts every traced call returned exactly the model's rate. Returns counts."""
    count = {"calls": 0, "first": 0, "second": 0, "none": 0}
    for e in evs:
        assert e["avg"] == d2r_average(e["v1"], e["v2"]), f"line {e['n']}: logged D2R average {e['avg']} is not trunc((v1+v2)/2) of {e['v1']}, {e['v2']}"
        want = expected(e, patched)
        assert e["out"] == want, (
            f"line {e['n']}: swing={e['swing']} ws={e['ws']} A={e['A']} B={e['B']} v1={e['v1']} v2={e['v2']}: returned {e['out']}, "
            f"{'1.09d' if patched else 'D2R 3.3'} gives {want}")
        assert e["baseline"] == (not patched), f"line {e['n']}: the baseline flag does not match the run"
        count["calls"] += 1
        count[e["swing"]] += 1
    return count


def final_is_function_of_out(evs: list[dict]) -> None:
    """The stored rate [unit+0x54] must follow from the returned one: the same (mode, out) always stores the same final."""
    seen: dict[tuple[int, int], int] = {}
    for e in evs:
        if e["final"] is None:
            continue
        key = (e["mode"], e["out"])
        assert seen.setdefault(key, e["final"]) == e["final"], f"line {e['n']}: mode {e['mode']} out {e['out']} stored {e['final']}, earlier {seen[key]}"
