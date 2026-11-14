"""Crushing blow as 1.09d does it (#28): the life a blow takes off a monster, and what stock D2R takes instead.

Both builds: blow = life / divisor (integer division), then less blow * resist / 100 for a resist above 0 (resist
capped at 100); the divisor is 4, 10 for a boss (stock D2R: 8), doubled for a missile (ranged) hit. The life is the
game's fixed point value (<< 8), and the new life is clamped at 0.

D2RCore's sink (0x3cec90, where D2R's own blow also ends) rounds the resist step differently for a big blow: from
0x100001 on it takes (blow / 100) * resist, not blow * resist / 100 (0x3cede6..0x3cedff). 09-rules' crushblow part turns the
branch over it into a jump (0x3cedec), so every blow takes 1.09d's step and `classic` is what the game does. `unpatched_sink`
models the sink without that patch (docs/differences.md).

1.09d multiplies in 32 bits (0x6fce45d0, imul eax, esi) before dividing by 100, so the product wraps once blow * resist
reaches 2^31; `classic` models that (a blow of 21.4 million points at resist 100: a target of about 335000 life at /4).
"""

LARGE_BLOW = 0x100001  # D2RCore 0x3cede6: the blow from which the unpatched sink divides first


def _wrap32(value: int) -> int:
    return (value + 2**31) % 2**32 - 2**31


def _trunc_div(a: int, b: int) -> int:
    q = abs(a) // b
    return q if a >= 0 else -q


def _after(life: int, divisor: int, resist: int, divide_first: bool = False) -> int:
    blow = life // divisor
    resist = min(resist, 100)
    if resist > 0:
        blow -= (blow // 100) * resist if divide_first and blow >= LARGE_BLOW else _trunc_div(_wrap32(blow * resist), 100)
    return max(life - blow, 0)



def fed_divisor(boss: bool, missile: int = 0) -> int:
    """The divisor 09-rules feeds the sink: 4, 10 for a boss, doubled for a missile hit."""
    return (10 if boss else 4) << (1 if missile else 0)


def classic(life: int, resist: int, boss: bool = False, missile: int = 0) -> int:
    """The target's life after a crushing blow in 1.09d."""
    return _after(life, fed_divisor(boss, missile), resist)


def d2r(life: int, resist: int, boss: bool = False, missile: int = 0) -> int:
    """The target's life after a crushing blow in stock D2R, one player in the game."""
    return _after(life, (8 if boss else 4) << (1 if missile else 0), resist)


def unpatched_sink(life: int, resist: int, boss: bool = False, missile: int = 0) -> int:
    """The target's life after a crushing blow through D2RCore's sink as shipped, with 09-rules' divisor fed (4 / 10, doubled
    for a missile) but not its resist patch: D2RCore's resist rounding for a blow of 0x100001 or more."""
    return _after(life, fed_divisor(boss, missile), resist, divide_first=True)
