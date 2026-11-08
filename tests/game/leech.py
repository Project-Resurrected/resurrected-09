"""Life and mana leech amounts (#29): D2R 3.3's rounding and 1.09d's, both through D2R's own arithmetic.

Amounts are in D2R's life units (1/256 of a point). `pct` is the attacker's life or mana steal percent, `divisor` the
difficultylevels LifeStealDivisor / ManaStealDivisor, `damage` the hit's damage capped at the target's life, `drain`
the target's monstats Drain for the difficulty (100 or 0 once the 1.09d tables are in).

- D2R `0x450c90`: percent << 6 (1/64 fixed point), divided by the divisor, times damage / 100, times drain / 100, >> 6.
- 1.09d D2Game `0x6fcaf4a0`: percent / divisor (the fraction dropped), then damage * percent / 100.

09-rules hands D2R's code the percent `pct // divisor * divisor`, so D2R's own steps give 1.09d's (classic()).
"""
from __future__ import annotations


def _d2r_steps(fixed: int, damage: int, drain: int) -> int:
    # D2R's plain multiply branches; it switches to other forms for bigger values (asserted out of the checks)
    assert 0 <= damage < 0x100001 and 0 <= fixed < 0x10001, f"fixed {fixed}, damage {damage}: outside D2R's plain branch"
    amount = fixed * damage // 100
    if drain != 100:
        assert amount < 0x100001, f"amount {amount}: outside D2R's plain branch"
        amount = amount * drain // 100
    return amount >> 6


def d2r(pct: int, divisor: int, damage: int, drain: int = 100) -> int:
    """What stock D2R 3.3 adds for a player's hit on a monster."""
    return _d2r_steps((pct << 6) // divisor if divisor else pct << 6, damage, drain)


def classic(pct: int, divisor: int, damage: int, drain: int = 100) -> int:
    """What Resurrected 09 adds for a player's hit on a monster: D2R's steps fed pct // divisor * divisor."""
    fed = pct // divisor * divisor if divisor else pct
    return _d2r_steps((fed << 6) // divisor if divisor else fed << 6, damage, drain)


def classic_109d(pct: int, divisor: int, damage: int) -> int:
    """1.09d's own formula (D2Game 0x6fcaf4a0)."""
    return damage * (pct // divisor) // 100
