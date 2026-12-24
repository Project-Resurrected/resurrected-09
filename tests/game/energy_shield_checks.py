"""Game check for absorb_order.cpp (#354): Energy Shield absorbs after resists, so resists also save mana.

Run in a slot you locked, on a fresh build with the merge (docs/game-checks.md); about 2 minutes, on the slot's `testsor`:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module energy_shield_checks run energy-shield --slot N

At level 20 the shield takes 63% of a hit for 2 mana a point and leaves 37%. Absorbing after resists that is 2 x 63 / 37 = 3.4 mana per
life lost, whatever the resist. Absorbing before a 75% resist it is four times that, 13.6. The hits are zombies' and the resist is
damageresist, which goes the same way as the elements. `god` makes mana free and `nogethit` stops the hits, so both are off, but only
while the hits are measured, with 5000 life.
"""
from game_checks import check

import skill_batch as sb
from skill_batch_checks import DAMAGE_RES, LIFE, MANA, _run

ENERGY_SHIELD = 30  # states.txt row
RESIST = 75
HITS, SECONDS = 8, 40
WANT = 3.0, 3.8


def _mana_per_hit(s):
    me = s.me()
    s.cast("f1")
    assert s.until(lambda: s.has(me, ENERGY_SHIELD), 3), "Energy Shield is not up"
    s.do("cheat stat maxhp,5000", "cheat stat hitpoints,5000", "cheat stat maxmana,2000", "cheat stat mana,2000",
         f"cheat stat damageresist,{RESIST}")
    got = s.stat(me, DAMAGE_RES)
    assert got >= RESIST, f"damage reduction reads {got}, set to {RESIST}"
    s.spawn("zombie1", 8)
    samples: list[tuple[int, int]] = []

    def step():
        now = s.read(me)
        samples.append((now.get(LIFE, 0), now.get(MANA, 0)))
    try:
        s.do("cheat god 0", "cheat nogethit 0")
        s.until(lambda: len(sb.drops([(0, life) for life, _mana in samples])) >= HITS, SECONDS, step)
    finally:
        s.do("cheat nogethit 1", "cheat god 1")
    assert s.has(me, ENERGY_SHIELD), "Energy Shield ended during the hits"
    ratio, hits = sb.mana_per_life(samples)
    assert WANT[0] < ratio < WANT[1], f"{ratio:.1f} mana per life over {hits} hits at {got}% resist; 1.09d has 3.4, D2R 13.6"
    return f"{ratio:.1f} mana per life over {hits} hits at {got}% resist (1.09d 3.4, D2R 13.6)"


@check("energy-shield", tags=["skill-batch", "game"])
def energy_shield(ctx):
    """Level 20 at 75% damage reduction: 3.4 mana per life lost."""
    return _run(ctx, "sorceress", {"Energy Shield": 20}, (_mana_per_hit,))
