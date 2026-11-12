"""The model of the Cursed unique mod (#179) and the parser of 09-rules' cursedtrace lines, without the game.

1.09d (D2Game 0x6fc62270): the Cursed monster's hit curses when `rand(100) >= 50` (50%), Amplify Damage at level `clvl >> 2`, 1 when
that is 0. D2R 3.3 (D2RCore 0x8208a0): `rand(100) < v` with v from a game table, level `clvl / 5 + 1`. The `cursed` part
(cursed_amplify.cpp) gives D2R 1.09d's two numbers; `cursedtrace` logs one line per handler call:
  cursedtrace: cast unit=<p> clvl=<n> roll=<0..99> curse=<0|1> level=<n> duration=<n>
  cursedtrace: skip unit=<p> clvl=<n>
"""
import math
import re

CAST = re.compile(r"cursedtrace: cast unit=(\S+) clvl=(-?\d+) roll=(\d+) curse=([01]) level=(-?\d+) duration=(-?\d+)")
SKIP = re.compile(r"cursedtrace: skip unit=(\S+) clvl=(-?\d+)")
SAMPLED = re.compile(r"cursedtrace: sampled (\d+)")

CHANCE_109D = 50  # percent: curse when the roll is 50 or more


def level_109d(clvl: int) -> int:
    """1.09d: clvl >> 2, 1 when that is 0."""
    return (clvl >> 2) or 1


def level_d2r(clvl: int) -> int:
    """D2R 3.3: clvl / 5 + 1 (never below 1)."""
    return max(1, clvl // 5 + 1)


def casts(log: str) -> list[dict]:
    """Every handler call that took a roll, in log order."""
    return [{"unit": m.group(1), "clvl": int(m.group(2)), "roll": int(m.group(3)), "curse": m.group(4) == "1",
             "level": int(m.group(5)), "duration": int(m.group(6))} for m in CAST.finditer(log)]


def skips(log: str) -> int:
    return len(SKIP.findall(log))


def sampled(log: str) -> int:
    return sum(int(v) for v in SAMPLED.findall(log))


def rate_band(n: int, p: float = 0.5, sigmas: float = 3.0) -> tuple[float, float]:
    """The curse rate band (fraction) a true chance p keeps within `sigmas` standard deviations over n rolls."""
    sd = math.sqrt(p * (1 - p) / n)
    return p - sigmas * sd, p + sigmas * sd


def verify_patched(events: list[dict]) -> dict:
    """Every roll follows 1.09d: curse iff roll >= 50, at level clvl >> 2 (1 at least). Returns the counts."""
    assert events, "no cursedtrace cast lines"
    for e in events:
        want = e["roll"] >= CHANCE_109D
        assert e["curse"] == want, f"roll {e['roll']} on unit {e['unit']}: curse={e['curse']}, 1.09d curses {want} (roll >= 50)"
        if e["curse"]:
            assert e["level"] == level_109d(e["clvl"]), (
                f"curse at clvl {e['clvl']}: Amplify Damage level {e['level']}, 1.09d gives {level_109d(e['clvl'])}")
    n = len(events)
    cursed = sum(1 for e in events if e["curse"])
    lo, hi = rate_band(n)
    assert lo <= cursed / n <= hi, f"{cursed} of {n} rolls cursed ({cursed / n:.3f}), outside 50% +- 3 sigma ({lo:.3f}..{hi:.3f})"
    return {"rolls": n, "cursed": cursed, "levels": sorted({e["level"] for e in events if e["curse"]}),
            "clvls": sorted({e["clvl"] for e in events})}


def baseline_threshold(events: list[dict]) -> tuple[int, int]:
    """D2R as shipped curses when roll < v. Returns (low, high): every v with max(cursing roll) < v <= min(non-cursing roll),
    or raises when no single v fits (the data is not a threshold rule)."""
    curse = [e["roll"] for e in events if e["curse"]]
    plain = [e["roll"] for e in events if not e["curse"]]
    lo = max(curse) + 1 if curse else 0
    hi = min(plain) if plain else 100
    assert lo <= hi, f"no threshold v fits: a roll of {max(curse)} cursed and a roll of {min(plain)} did not"
    return lo, hi


def verify_baseline(events: list[dict]) -> dict:
    """D2R as shipped: curse iff roll < v for one v, at level clvl / 5 + 1. Returns the counts and the v range."""
    assert events, "no cursedtrace cast lines"
    for e in events:
        if e["curse"]:
            assert e["level"] == level_d2r(e["clvl"]), (
                f"curse at clvl {e['clvl']}: Amplify Damage level {e['level']}, D2R gives {level_d2r(e['clvl'])}")
    lo, hi = baseline_threshold(events)
    n = len(events)
    cursed = sum(1 for e in events if e["curse"])
    return {"rolls": n, "cursed": cursed, "v_low": lo, "v_high": hi, "levels": sorted({e["level"] for e in events if e["curse"]}),
            "clvls": sorted({e["clvl"] for e in events})}
