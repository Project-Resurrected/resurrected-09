"""The numbers and the judging of the player-skill batch (skill_batch_checks.py, #354), without the game.

EXPECT holds, per automated row that compares a number, what 1.09d gives and what the build gave before the fix. Both come from the
merged tables' formulas (`ln`, `dm`), so a row can only pass on the fixed value: test_skill_batch.py asserts they differ.
"""
from statistics import median


def ln(level: int, a: int, b: int) -> int:
    return a + (level - 1) * b


def dm(level: int, a: int, b: int) -> int:
    return a + (110 * level // (level + 6)) * (b - a) // 100


# row -> (1.09d, before the fix); the skill's level is in the comment
EXPECT = {
    "inner-sight": (-dm(20, 40, 80), 0),                        # 20; #363: aurastatcalc1 was -edmn, and EMin is 0
    "multiple-shot": (ln(30, 2, 1), 24),                        # 30; #375: min(ln12, 24)
    "charged-bolt": (ln(30, 3, 1), 24),                         # 30; #355: min(24, ln12)
    "weaken": (-33, 33),                                        # #359: Param5 was 33
    "decrepify-attack-rate": (0, -50),                          # #375: aurastat4 attackrate at Param5
    "skeletons": (10, 2 + 10 // 3),                             # 10; #375: petmax lvl < 4 ? lvl : 2 + lvl/3
    "skeleton-speed": (100, 0),                                 # over the mage's; #375: no velocitypercent
    "holy-shock": (ln(20, 50, 35), 0),                          # 20; #359: exms * par5 / 256 with Param5 0
    "prayer-pulse": (ln(20, 2, 1), 0),                          # 20; #363: EMin and EMinLev were 0
    "resist-fire-max": (0, 20),                                 # 20; #374: aurastat2 maxfireresist at the base level
    "axe-mastery": (28, 0),                                     # 1; #359: Param1-4 were 0
    "battle-command": (1, 0),                                   # #359: Param3 was 0
    "taunt-tohit-percent": (0, ln(20, -5, -2)),                 # 20; #375: the percent stat took the flat number
    "grim-ward-resist": (0, -1000),                             # #359, #375: aurastat4 damageresist at -par3
    "grim-ward-speed": (0, -(110 * 20 // 26) * 75 // 100),      # 20; #375: aurastat1 velocitypercent at -dm78
    "oak-sage": (30, 0),                                        # 1; #359, #363: Param3 0 and aura 0
    "wolverine-rating": (25, 0),                                # 1; the same
    "wolverine-damage": (20, 0),
    "barbs": (50, 0),                                           # 1; #363: item_attackertakesdamage at edmn
    "bear-resist": (0, min(5 * 20, 85)),                        # 20; #374: all four resists at min(par8 * lvl, 85)
    "wolf-damage": (ln(20, 25, 5), 0),                          # Grizzly 20; #374: passivestat7 was blank
    "cloak": (-dm(20, 15, 60), -min(ln(20, 15, 60), 95)),       # 20; #359
    "cloak-own-defense": (0, ln(20, 10, 3)),                    # 20; #374: passivestat1 item_armor_percent
    "shadow-resist": (0, min(20 * 4, 75)),                      # 20; #374: four resists at min(lvl * 4, 75)
    "sentry-bolts": (5, 0),                                     # #355: ln12 of BoltSentry's own zero params
    "chill": (-50, -33),                                        # Hell; #382: coldeffect(H) (in Normal it was +50, no chill)
}


def expect(row: str, got) -> str:
    """Asserts a row's number is 1.09d's; returns the evidence."""
    want, old = EXPECT[row]
    assert got == want, f"{row}: {got}, 1.09d gives {want}" + (" (this is the value before the fix)" if got == old else f" (before the fix: {old})")
    return f"{row} {got} (before the fix {old})"


def resists(row: str, got: list[int], gear: bool = False) -> str:
    """Every one of the four resists is 1.09d's. A pet that wears gear may get some from it, but the old skill gave each at least `old`."""
    want, old = EXPECT[row]
    bad = [v for v in got if (v >= old if gear else v != want)]
    assert got and not bad, f"{row}: {got}, 1.09d gives {want} each{' and gear a little' if gear else ''} (before the fix {old} each)"
    return f"{row} {got} (before the fix {old} each)"


def drops(samples: list[tuple[float, int]]) -> list[float]:
    """The times at which a monster's life fell, from (time, life) samples. Life that grows back does not count."""
    return [t for (_s, a), (t, b) in zip(samples, samples[1:]) if b < a]


def rises(samples: list[tuple[float, int]]) -> list[int]:
    return [b - a for (_s, a), (_t, b) in zip(samples, samples[1:]) if b > a]


def pulse(times: list[float]) -> str:
    """An aura's damage pulses are 75 frames (3 s) apart in 1.09d; the build had D2R's 50 (2 s)."""
    gaps = [b - a for a, b in zip(times, times[1:])]
    assert len(gaps) >= 3, f"only {len(times)} pulses seen, want 4"
    assert 2.7 <= median(gaps) <= 3.3, f"pulses {median(gaps):.2f} s apart (median of {len(gaps)}), 1.09d has 3, before the fix 2"
    return f"{len(times)} pulses, {median(gaps):.2f} s apart (before the fix 2)"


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


# Hell: unique, champion and minion life over a normal monster's (#382), 1.09d and before the fix (monumod constants 9, 6 and 3)
LIFE = {"unique": (8, 2), "champion": (4, 2), "minion": (2, 1.5)}


def kind(types: int) -> str:
    return "super" if types & 2 else "champion" if types & 4 else "unique" if types & 8 else "minion" if types & 0x10 else "normal"


def life(kind_: str, lives: list[int], low: int, high: int) -> str:
    """Each life is `n` times a roll in the monstats range low..high. A champion variant with extra life may lie above the range."""
    n, old = LIFE[kind_]
    good = [v for v in lives if n * low <= v <= n * high]
    assert len(good) >= 2, f"{kind_}: {lives}, want at least 2 in {n * low}..{n * high} (x{n}; before the fix x{old}: {int(old * low)}..{int(old * high)})"
    assert min(lives) >= n * low, f"{kind_}: {min(lives)} is under x{n} of the lowest roll {low}: {lives}"
    assert kind_ == "champion" or len(good) == len(lives), f"{kind_}: {lives}, want all in {n * low}..{n * high}"
    return f"{kind_} x{n}: {len(good)} of {len(lives)} in {n * low}..{n * high} (before the fix x{old})"


def summary(rows: list[tuple[str, str, str]]) -> str:
    """rows: (name, passed or failed, text). Raises when one failed, with every row in the message."""
    text = "\n".join(f"{status.upper()} {name}: {why}" for name, status, why in rows)
    failed = [name for name, status, _why in rows if status != "passed"]
    assert rows and not failed, f"{len(failed)} of {len(rows)} rows failed ({', '.join(failed)})\n{text}"
    return text
