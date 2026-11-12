"""Crushing blow as 1.09d does it (#28): the life a blow takes off a monster, and what stock D2R takes instead.

Both builds: blow = life / divisor (integer division), then less blow * resist / 100 for a resist above 0 (resist
capped at 100); the divisor is 4, 10 for a boss (stock D2R: 8), doubled for a missile (ranged) hit. The life is the
game's fixed point value (<< 8), and the new life is clamped at 0.

D2RCore's sink (0x3cec90, where D2R's own blow also ends) rounds the resist step differently for a big blow: from
0x100001 on it takes (blow / 100) * resist, not blow * resist / 100 (0x3cede6..0x3cedff). `sink` models that; `classic`
is exact 1.09d. They differ by up to 99 * resist / 100 points of the fixed-point life (docs/deviations.md).
"""

LARGE_BLOW = 0x100001  # D2RCore 0x3cede6: the blow from which the resist step divides first


def _after(life: int, divisor: int, resist: int, divide_first: bool = False) -> int:
    blow = life // divisor
    resist = min(resist, 100)
    if resist > 0:
        blow -= (blow // 100) * resist if divide_first and blow >= LARGE_BLOW else blow * resist // 100
    return max(life - blow, 0)


def classic(life: int, resist: int, boss: bool = False, missile: int = 0) -> int:
    """The target's life after a crushing blow in 1.09d."""
    return _after(life, (10 if boss else 4) << (1 if missile else 0), resist)


def d2r(life: int, resist: int, boss: bool = False, missile: int = 0) -> int:
    """The target's life after a crushing blow in stock D2R, one player in the game."""
    return _after(life, (8 if boss else 4) << (1 if missile else 0), resist)


def sink(life: int, resist: int, boss: bool = False, missile: int = 0) -> int:
    """The target's life after a crushing blow through D2RCore's sink with 09-rules' divisor fed (4 / 10, doubled for a
    missile): 1.09d's divisor, D2RCore's resist rounding for a blow of 0x100001 or more."""
    return _after(life, (10 if boss else 4) << (1 if missile else 0), resist, divide_first=True)
