"""Game check for terror_length.cpp (#354): in Hell, Terror lasts as long as in Normal and Dim Vision is still cut to a quarter.

Run in a slot you locked, on a fresh build with the merge (README.md "Game checks"); about 2 minutes, on the slot's `testnec`:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module terror_length_checks run terror-length --slot N
"""
import time

from game_checks import check

from skill_batch_checks import TERROR, _run

DIM_VISION = 23  # states.txt row


def _seconds(s, key: str, state: int) -> float:
    """How long a zombie has the state after one cast."""
    hit = s.cast_until(key, s.spawn("zombie1", 4), lambda m: s.has(m, state))
    start = time.monotonic()
    assert s.until(lambda: s.lacks(hit, state), 12), f"state {state} did not end in 12 s"
    return time.monotonic() - start


def _terror(s):
    got = _seconds(s, "f1", TERROR)
    assert 7 < got < 9, f"Terror lasted {got:.1f} s in Hell, 1.09d has 8 (200 frames; D2R 2)"
    return f"{got:.1f} s (1.09d 8, D2R 2)"


def _dim_vision(s):
    got = _seconds(s, "f2", DIM_VISION)
    assert 1 < got < 3, f"Dim Vision lasted {got:.1f} s in Hell, both games have 1.7 (175 frames / 4)"
    return f"{got:.1f} s (175 frames / 4 = 1.7)"


@check("terror-length", tags=["skill-batch", "game"])
def terror_length(ctx):
    """Level 1 in Hell on a zombie: Terror 8 s, Dim Vision 1.7 s."""
    return _run(ctx, "necromancer", {"Terror": 1, "Dim Vision": 1}, (_terror, _dim_vision))
