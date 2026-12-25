"""The numbers and the judging of the last 1.09d audit's game check (audit_batch_checks.py, #354), without the game."""
FAST, CHAMPION, GHOSTLY, FANATIC, POSSESSED, AURA = 6, 16, 36, 37, 38, 30  # unique mods
SPEED = {GHOSTLY: -50, FANATIC: 150, POSSESSED: 0}
AURAS = {98: 4, 102: 2, 108: 1, 114: 2, 123: 4, 122: 4, 118: 4}  # skill -> monster level / this
FRAMES = 25  # Tornado's and Twister's NextDelay
DELAY = FRAMES / 25  # seconds


def speeds(mods: list[int], velocity: int) -> tuple[int, int]:
    """(stat 67, stat 68) of a unique with those mods whose monstats Velocity is `velocity`; the champion mods' own +20 is not in it."""
    fast = min(60, max(10, 0x800 // velocity - 0x80)) if velocity > 0 else 0
    return sum(SPEED.get(m, 0) + (fast if m == FAST else 0) for m in mods), 100 + 100 * mods.count(FAST)


def aura(skills: dict[int, int], level: int) -> str:
    """Of a monster's skills (id -> level) the one of Aura Enchanted, at 1.09d's level."""
    got = {k: v for k, v in skills.items() if k in AURAS or k in (365, 368, 369)}
    assert len(got) == 1, f"want one aura of {sorted(AURAS)}: {skills}"
    (skill, has), = got.items()
    assert skill in AURAS, f"skill {skill} is D2R's monster version of the aura"
    assert has == level // AURAS[skill], f"aura {skill} at level {has} on a level {level} monster, 1.09d gives {level // AURAS[skill]}"
    return f"skill {skill} at level {has} on a level {level} monster"


def waits(drops: list[float]) -> str:
    """Every loss of life comes a full delay after the one before it (a tenth of a second for the reads)."""
    gaps = [b - a for a, b in zip(drops, drops[1:])]
    assert len(gaps) >= 4, f"{len(drops)} hits are too few to judge"
    assert min(gaps) >= DELAY - 0.1, f"hits {min(gaps):.2f} s apart, want {DELAY:.0f} s: {[round(g, 2) for g in gaps]}"
    return f"{len(drops)} hits, {min(gaps):.2f} s apart at least"


def shared(delays: list[tuple[int, int]]) -> str:
    """One delay at a time, of cast id 0: each ends a full delay after the one before it."""
    ends = [end for _cast, end in delays]
    assert {cast for cast, _end in delays} == {0}, f"delays of single casts, as in D2R: {delays}"
    assert len(ends) >= 4 and min(b - a for a, b in zip(ends, ends[1:])) >= FRAMES, f"delays end at frames {ends}, want {FRAMES} or more apart"
    return f"{len(ends)} delays for all casts, one after the other"


def crowds(drops: list[float]) -> str:
    """Some hits come sooner than the delay."""
    short = [b - a for a, b in zip(drops, drops[1:]) if b - a < DELAY - 0.1]
    assert len(short) >= 3, f"{len(short)} of {len(drops)} hits came inside the delay, want 3 or more"
    return f"{len(short)} of {len(drops)} hits came inside the delay"
