"""The model of the dual-wield attack rate (#30) and the parser of 09-rules' dwtrace lines, without the game.

1.09d: both hands swing at v_swing - A + trunc(s / 2), where s = A + B, A is the right-hand weapon's attack-rate stat (0x44), B the
left-hand's, and v_swing the swinging hand's own full single-hand rate. D2R 3.3: trunc((v1 + v2) / 2) for both hands.
The dualwield part (dual_wield.cpp) restores 1.09d's rule for every attack of a unit holding two weapons (D2R only reaches the step for
skills whose weapsel is above 1); a non-null swing item that is neither hand keeps D2R's average. D2R's own value, for the baseline run, is
`base` (the rate before the step) for weapsel 0 and 1, and the average above that.
"""
import re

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
            "final": None if final == "?" else int(final), "n": n,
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
