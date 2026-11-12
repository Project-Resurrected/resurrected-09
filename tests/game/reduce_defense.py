"""Ignore Target Defense (stat 115) and -% Target Defense (stat 116) as 1.09d does them (#35), and as stock D2R does.

1.09d (D2Game 0x6fcb0510, a player attacker): ITD sets the defender's defense to 0 when the defender is a monster outside
the umbrella set (champions, uniques, super uniques, promoted monsters, act and quest bosses). -% Target Defense is
stat * defense / 100 in 32-bit arithmetic, the fraction that REMAINS, for every defender; a negative result is left for
the caller, which turns it into attack rating.
Stock D2R (0x4503c0): ITD refused on type bits 0xa (Super, Unique), the monstats boss flag and pets (a champion-only
monster, bits exactly 0x4, is allowed); the reduction removes stat% of the defense, the stat halved only for a player,
the boss flag, a Super Unique or a pet (not for a Unique or Champion), ignored below 1, clamped to 0..100.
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


TYPE_SUPER, TYPE_CHAMPION, TYPE_UNIQUE = 0x2, 0x4, 0x8
STOCK_ITD_REFUSED = TYPE_SUPER | TYPE_UNIQUE  # 0x38e870(monster, 0xa) at 0x450403..0x45042a: a Champion (4) is NOT in it


def d2r(defense: int, itd: int, reduce: int, monster: bool = True, types: int = 0, boss_flag: bool = False,
        pet: bool = False, player: bool = False) -> int:
    """The same in stock D2R (0x4503c0, dump stamp 0x6ab3782c).
    ITD zeroes a monster unless it has a type bit in 0xa (Super Unique or Unique), the monstats boss flag (0x3aeff0) or is
    a pet (0x3af240). The reduction removes stat% of the defense; the stat is halved only for a player defender, the
    boss flag, a Super Unique (type bit 2) or a pet (a Unique or Champion without the flag is NOT halved), ignored below 1
    and clamped to 0..100."""
    if itd != 0 and monster and not (types & STOCK_ITD_REFUSED or boss_flag or pet):
        defense = 0
    if reduce >= 1:
        v = reduce
        if player or boss_flag or types & TYPE_SUPER or pet:
            v = _div2(v)
        v = max(0, min(100, v))
        defense -= _div100(defense * v)
    return defense


def _div2(v: int) -> int:
    return -(-v // 2) if v < 0 else v // 2
