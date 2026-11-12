"""The model of a were-form's attack speed (#31) and the parser of 09-rules' wftrace lines, without the game.

1.09d: N = (DF << 8) / (((100 + stat93 + stat0x44) * DS) / 100), the Druid's attack frames with the swing weapon (19 with none);
speed = ((W << 8) / N) * R / 100, unsigned; W the form's frames (wolf, bear), DF and DS the Druid's attack frames and speed, R the
rate clamped to 15..175. D2R 3.3: Q = R * DS / 100, speed = W * Q / DF (+1 when (DF << 8) / Q < (W << 8) / speed), R clamped to 15..250.
The wereform part (wereform.cpp) lowers the cap to 175 and returns 1.09d's value; its wfbaseline off-word returns D2R's value at cap 250.
"""
import re

LINE = re.compile(
    r"wereform: unit=(\S+) mode=(-?\d+) W=(\d+) DF=(\d+) DS=(\d+) R=(\d+) weapon=(\d) s93=(-?\d+) s44=(-?\d+) N=(-?\d+) out=(\d+) d2r=(\d+) "
    r"prevrate=(-?\d+)( baseline)?"
)
EMPTY_HAND_FRAMES = 19
CAP_1_09D, CAP_D2R = 175, 250


def weapon_frames(df: int, ds: int, has_weapon: bool, s93: int, s44: int) -> int:
    """N; 0 when the denominator is zero or N is not positive (the part then keeps D2R's value). C division truncates toward zero."""
    if not has_weapon:
        return EMPTY_HAND_FRAMES
    denom = int((100 + s93 + s44) * ds / 100)
    if denom == 0:
        return 0
    n = int((df << 8) / denom)
    return n if n > 0 else 0


def d2r_speed(w: int, df: int, ds: int, r: int) -> int:
    q = r * ds // 100
    if q == 0 or df == 0:
        return 0
    speed = w * q // df
    if speed and (df << 8) // q < (w << 8) // speed:
        speed += 1
    return speed


def classic_speed(w: int, df: int, ds: int, r: int, has_weapon: bool, s93: int, s44: int) -> int:
    n = weapon_frames(df, ds, has_weapon, s93, s44)
    if n <= 0:
        return d2r_speed(w, df, ds, r)
    return ((w << 8) // n) * r // 100


def events(log: str) -> list[dict]:
    out = []
    for n, line in enumerate(log.splitlines(), 1):
        m = LINE.search(line)
        if not m:
            continue
        g = m.groups()
        out.append({"unit": g[0], "mode": int(g[1]), "W": int(g[2]), "DF": int(g[3]), "DS": int(g[4]), "R": int(g[5]),
                    "weapon": g[6] == "1", "s93": int(g[7]), "s44": int(g[8]), "N": int(g[9]), "out": int(g[10]), "d2r": int(g[11]),
                    "prevrate": int(g[12]), "baseline": g[13] is not None, "n": n})
    return out


def verify(evs: list[dict], patched: bool, marker: bool = True) -> None:
    """Every line: N is the model's, `out` is 1.09d's value (patched) or D2R's own (baseline), `d2r` is D2R's value, R is within the cap."""
    assert evs, "no wftrace lines"
    for e in evs:
        where = f"line {e['n']} {e}"
        assert not marker or e["baseline"] == (not patched), f"{where}: the run is {'baseline' if e['baseline'] else 'patched'}, want the other"
        assert e["N"] == weapon_frames(e["DF"], e["DS"], e["weapon"], e["s93"], e["s44"]), f"{where}: N differs from the model"
        assert e["d2r"] == d2r_speed(e["W"], e["DF"], e["DS"], e["R"]), f"{where}: d2r differs from the model of D2R's value"
        want = classic_speed(e["W"], e["DF"], e["DS"], e["R"], e["weapon"], e["s93"], e["s44"]) if patched else e["d2r"]
        assert e["out"] == want, f"{where}: out {e['out']}, want {want}"
        assert e["R"] <= (CAP_1_09D if patched else CAP_D2R), f"{where}: R above the cap"
