"""Block lock (#36): reading the gaps between block starts out of 09-rules' `bltrace` lines.

D2R refuses a block unless frame - lastblockframe > 15 + trunc(rawFBR / 8) (and 10 frames after a recovery), so two block
starts of one unit are at least 16 + trunc(fbr / 8) frames apart. 1.09d has no such cooldown: only the block animation
holds a second block back.
"""
import re

LINE = re.compile(r"blocklock: roll frame (\d+) mode (-?\d+) class (-?\d+) flags ([0-9a-f]+) started (\d) last (\d+) fbr (-?\d+)")


HIT = re.compile(r"blocklock: hit frame (\d+) call (\d+) mode (-?\d+) flags ([0-9a-f]+)")


def hits(text: str) -> list[tuple[int, int]]:
    """(unit mode, damage flags) of the first player hits the part logged, block roll or not."""
    return [(int(m.group(3)), int(m.group(4), 16)) for m in HIT.finditer(text)]


def rolls(text: str) -> list[dict]:
    """Every traced block roll on a player, in log order."""
    keys = ("frame", "mode", "cls", "flags", "started", "last", "fbr")
    out = []
    for m in LINE.finditer(text):
        v = m.groups()
        out.append(dict(zip(keys, (int(v[0]), int(v[1]), int(v[2]), int(v[3], 16), int(v[4]), int(v[5]), int(v[6])))))
    return out


def starts(rs: list[dict]) -> list[int]:
    """The frame of each block start (the unit's last-block frame when it changed), in order. A roll made while the unit is
    in get-hit (4) or block (9) is left out: the hit reaction writes the stat there too, but the unit is still in the
    animation it was in (run pr197f: "starts" one or two frames apart, all in mode 9), so it is no new block; the blocks
    that count start from a unit that had left the animation, which is what chaining means."""
    return [r["last"] for r in real_starts(rs)]


def real_starts(rs: list[dict]) -> list[dict]:
    """The rolls behind starts(): a block began and the unit was not in get-hit or block."""
    return [r for r in rs if r["started"] and r["mode"] not in (4, 9)]


def gaps(frames: list[int]) -> list[int]:
    return [b - a for a, b in zip(frames, frames[1:])]


def cooldown(fbr: int) -> int:
    """D2R's smallest gap between two block starts: the test is frame - last > 15 + trunc(fbr / 8) (the raw stat plus 7 for
    a negative one, shifted: truncation toward zero)."""
    return 16 + int(fbr / 8)
