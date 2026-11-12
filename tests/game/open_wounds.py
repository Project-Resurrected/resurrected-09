"""Open wounds as 1.09d does it (#27): the timed life regen it puts on a target.

1.09d: -(9 * clvl + 40) with clvl the attacker's level, at least 1, halved (rounding toward zero) on a player and on a
boss. Stock D2R: a five-segment curve (40 at level 1, 9c+31 to 15, 18c-104 to 30, 27c-374 to 45, 36c-779 to 60,
45c-1319 above), / 8 on a player for a melee hit and / 4 for another, halved on a champion or gold unique only.
"""


def classic(level: int, boss: bool = False, player: bool = False) -> int:
    """The life regen stat 74 a 1.09d open wound adds (negative)."""
    amount = max(level, 1) * 9 + 40
    if boss or player:
        amount //= 2
    return -amount


def d2r(level: int, melee: bool = True, player: bool = False, champion_or_unique: bool = False) -> int:
    """The same in stock D2R (negative)."""
    c = max(level, 1)
    if c < 2:
        amount = 40
    elif c <= 15:
        amount = 9 * c + 31
    elif c <= 30:
        amount = 18 * c - 104
    elif c <= 45:
        amount = 27 * c - 374
    elif c <= 60:
        amount = 36 * c - 779
    else:
        amount = 45 * c - 1319
    if player:
        amount = int(amount / (8 if melee else 4))
    elif champion_or_unique:
        amount = int(amount / 2)
    return -amount
