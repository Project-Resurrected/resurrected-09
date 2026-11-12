"""Ignore Target Defense (stat 115) and -% Target Defense (stat 116) as 1.09d does them (#35), and as stock D2R does.

1.09d (D2Game 0x6fcb0510, a player attacker): ITD sets the defender's defense to 0 when the defender is a monster outside
the umbrella set (champions, uniques, super uniques, promoted monsters, act and quest bosses). -% Target Defense is
stat * defense / 100 in 32-bit arithmetic, the fraction that REMAINS, for every defender; a negative result is left for
the caller, which turns it into attack rating.
Stock D2R (0x4503c0): ITD refused on Super, Unique, the monstats boss flag and pets (champions allowed); the reduction
removes stat% of the defense, halved for a boss, Super Unique, pet or player, ignored below 1, clamped to 0..100.
"""


def _wrap32(v: int) -> int:
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v & 0x80000000 else v


def _div100(v: int) -> int:
    """Signed divide truncating toward zero, as the 0x51eb851f sequence does."""
    return -(-v // 100) if v < 0 else v // 100


def classic(defense: int, itd: int, reduce: int, monster: bool = True, umbrella: bool = False) -> int:
    """The defense the to-hit roll sees in 1.09d (may be negative: the caller turns that into attack rating)."""
    if itd != 0 and monster and not umbrella:
        defense = 0
    if reduce != 0:
        defense = _div100(_wrap32(reduce * defense))
    return defense


def d2r(defense: int, itd: int, reduce: int, monster: bool = True, boss: bool = False, champion: bool = False,
        pet: bool = False, player: bool = False) -> int:
    """The same in stock D2R. boss: the monstats boss flag, Super Unique or Unique (for ITD); halved for the reduction
    when boss, Super Unique, pet or player (boss is used for both here; a Unique without the flag is halved by neither)."""
    if itd != 0 and monster and not boss and not pet:
        defense = 0
    if reduce >= 1:
        v = reduce
        if player or boss or pet:
            v = _div2(v)
        v = max(0, min(100, v))
        defense -= _div100(defense * v)
    return defense


def _div2(v: int) -> int:
    return -(-v // 2) if v < 0 else v // 2
