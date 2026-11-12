"""Crushing blow as 1.09d does it (#28): the life a blow takes off a monster, and what stock D2R takes instead.

Both builds: blow = life / divisor (integer division), then less blow * resist / 100 for a resist above 0 (resist
capped at 100); the divisor is 4, 10 for a boss (stock D2R: 8), doubled for a missile (ranged) hit. The life is the
game's fixed point value (<< 8), and the new life is clamped at 0.
"""


def _after(life: int, divisor: int, resist: int) -> int:
    blow = life // divisor
    resist = min(resist, 100)
    if resist > 0:
        blow -= blow * resist // 100
    return max(life - blow, 0)


def classic(life: int, resist: int, boss: bool = False, missile: int = 0) -> int:
    """The target's life after a crushing blow in 1.09d."""
    return _after(life, (10 if boss else 4) << (1 if missile else 0), resist)


def d2r(life: int, resist: int, boss: bool = False, missile: int = 0) -> int:
    """The target's life after a crushing blow in stock D2R, one player in the game."""
    return _after(life, (8 if boss else 4) << (1 if missile else 0), resist)
