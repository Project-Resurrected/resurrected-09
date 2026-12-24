"""Game check for Royal Strike's jumping lightning (#354; plugin part royalstrike, patches/354-royal-strike.json).

Runs on the slot's level 99 Assassin (slot_character.py and skill_batch_checks._run of #388). In a slot you locked, on a fresh build:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module royal_strike_checks run royal-strike --slot N

It builds two charges in a pack of 8 zombies in Hell and releases them with a normal attack. The 4 bolts hit one monster each without
jumps, so 5 or more hurt monsters beside the struck one are proof of the jumps.
"""
from game_checks import check

import server_units as su
from skill_batch_checks import _run

CHARGES = 320  # itemstatcost progressive_other


def _two_charges(s):
    mons = s.spawn("zombie1", 8)
    assert len(mons) == 8, f"{len(mons)} zombies, want 8"

    def target():
        here = su.position(s.probe.read, s.me())
        near = [(max(abs(p[0] - here[0]), abs(p[1] - here[1])), m.uid, m) for m in s.alive("zombie1") if (p := su.position(s.probe.read, m))]
        return min(near)[2]

    def charges() -> int:
        return su.stats(s.probe.read, s.me()).get(CHARGES, 0)
    for _ in range(14):  # an attack may miss
        if charges() >= 2:
            break
        s.do("cheat setmana 500")
        now = charges()
        s.cast("f1", target())
        s.until(lambda: charges() > now, 1.2)
    assert charges() == 2, f"{charges()} charges, want 2"
    for _ in range(4):
        struck = target()
        others = [m for m in s.alive("zombie1") if m.uid != struck.uid]
        assert len(others) >= 5, f"only {len(others)} other zombies are left"
        before = s.lives(others)
        s.cast("f1", struck, button="left")
        if s.until(lambda: charges() == 0, 1.2):
            break
    else:
        raise AssertionError("no attack released the charges")

    def hurt() -> int:
        return sum(s.hurt(m, before[m.uid]) for m in others)
    s.until(lambda: hurt() == len(others), 4)
    assert hurt() >= 5, f"the release hurt {hurt()} of {len(others)} other zombies; 4 bolts that do not jump hurt at most 4"
    return f"the release hurt {hurt()} of {len(others)} zombies beside the struck one"


@check("royal-strike", tags=["skill-batch", "game"])
def royal_strike(ctx):
    """Two charges of Royal Strike released in a pack hurt more monsters than its 4 bolts can without jumps."""
    return _run(ctx, "assassin", {"Royal Strike": 20}, (_two_charges,))
