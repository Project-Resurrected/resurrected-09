"""The numbers and the judging of the player-skill batch (skill_batch_checks.py, #354), without the game.

EXPECT holds, per automated row that compares a number, what 1.09d gives and what the build gave before the fix. Both come from the
merged tables' formulas (`ln`, `dm`), so a row can only pass on the fixed value: test_skill_batch.py asserts they differ.
"""


def ln(level: int, a: int, b: int) -> int:
    return a + (level - 1) * b


def dm(level: int, a: int, b: int) -> int:
    return a + (110 * level // (level + 6)) * (b - a) // 100


# row -> (1.09d, before the fix); the skill's level is in the comment
EXPECT = {
    "inner-sight": (-dm(20, 40, 80), 0),                        # 20; #363: aurastatcalc1 was -edmn, and EMin is 0
    "weaken": (-33, 33),                                        # #359: Param5 was 33
    "skeletons": (10, 2 + 10 // 3),                             # 10; #375: petmax lvl < 4 ? lvl : 2 + lvl/3
    "skeleton-speed": (100, 0),                                 # over the mage's; #375: no velocitypercent
    "holy-shock": (ln(20, 50, 35), 0),                          # 20; #359: exms * par5 / 256 with Param5 0
    "battle-command": (1, 0),                                   # #359: Param3 was 0
    "grim-ward-resist": (0, -1000),                             # #359, #375: aurastat4 damageresist at -par3
    "grim-ward-speed": (0, -(110 * 20 // 26) * 75 // 100),      # 20; #375: aurastat1 velocitypercent at -dm78
    "oak-sage": (30, 0),                                        # 1; #359, #363: Param3 0 and aura 0
    "wolverine-rating": (25, 0),                                # 1; the same
    "wolverine-damage": (20, 0),
    "barbs": (50, 0),                                           # 1; #363: item_attackertakesdamage at edmn
    "sentry-bolts": (5, 0),                                     # #355: ln12 of BoltSentry's own zero params
    "chill": (-50, -33),                                        # Hell; #382: coldeffect(H) (in Normal it was +50, no chill)
    "double-swing": (50, 0),                                    # Param5 was blank (skill_play_checks.py)
    "decoy-life": (100, 50),                                    # calc3, percent of the Amazon's (skill_play_checks.py)
}


def expect(row: str, got) -> str:
    """Asserts a row's number is 1.09d's; returns the evidence."""
    want, old = EXPECT[row]
    assert got == want, f"{row}: {got}, 1.09d gives {want}" + (" (this is the value before the fix)" if got == old else f" (before the fix: {old})")
    return f"{row} {got} (before the fix {old})"


def drops(samples: list[tuple[float, int]]) -> list[float]:
    """The times at which a monster's life fell, from (time, life) samples. Life that grows back does not count."""
    return [t for (_s, a), (t, b) in zip(samples, samples[1:]) if b < a]


def mana_per_life(samples: list[tuple[int, int]]) -> tuple[float, int]:
    """(mana lost per life lost, hits) of a character under Energy Shield, from its (life, mana) samples. What grows back does not count."""
    hits = [(a - c, b - d) for (a, b), (c, d) in zip(samples, samples[1:]) if c < a]
    assert hits, "no hit took life"
    return sum(max(mana, 0) for _life, mana in hits) / sum(life for life, _mana in hits), len(hits)


def shared(golem: list[tuple[float, int]], owner: list[tuple[float, int]]) -> tuple[int, int] | None:
    """The first life loss of a Blood Golem and its owner's share of it, in 1/256: within 0.1 s, and 1/9 of it (10% of the hit against
    the golem's 90%) to within 10%. None without one: a monster's own hit on the owner is no match."""
    def losses(samples):
        return [(t, a - b) for (_s, a), (t, b) in zip(samples, samples[1:]) if b < a]
    mine = losses(owner)
    return next(((g, o) for t, g in losses(golem) for u, o in mine if abs(t - u) <= 0.1 and abs(9 * o - g) <= g / 10), None)


def healed(samples: list[tuple[float, int]], least: int) -> int:
    """The first rise of `least` life or more between two samples 0.1 s apart at most, in life; 0 when there is none. Regeneration is slower."""
    return next(((b - a) >> 8 for (s, a), (t, b) in zip(samples, samples[1:]) if t - s <= 0.1 and b - a >= least << 8), 0)


def released(values: list[int], seconds: float) -> str:
    """A charge stat's values, one per change, through three charging hits and then one normal attack; 0 is no charge. 1.09d spends all
    three charges at once; the build took one (prgchargesconsumed 1) and left a lower charge standing.
    `seconds` runs from the last charge to the release: a charge ends by itself after 9 s."""
    peak = values.index(max(values))
    assert len(set(values[:peak + 1]) - {0}) >= 3, f"three charges were not built: {values}"
    after = values[peak + 1:]
    assert after, f"the attack released nothing: {values}"
    assert after[0] == 0, f"the attack left a charge standing: {values}; 1.09d spends all three, before the fix one"
    assert seconds < 7, f"the charges went {seconds:.1f} s after the last hit: they may have run out (9 s), not been spent"
    return f"charges {values}: all three spent by one attack (before the fix one)"


def summary(rows: list[tuple[str, str, str]]) -> str:
    """rows: (name, passed or failed, text). Raises when one failed, with every row in the message."""
    text = "\n".join(f"{status.upper()} {name}: {why}" for name, status, why in rows)
    failed = [name for name, status, _why in rows if status != "passed"]
    assert rows and not failed, f"{len(failed)} of {len(rows)} rows failed ({', '.join(failed)})\n{text}"
    return text
