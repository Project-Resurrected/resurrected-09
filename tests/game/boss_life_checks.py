"""Game check for monsters with more than 32767 life or experience (09-rules `biglife`): each has 1.09d's numbers when it spawns, loses what a
hit takes and gives its experience. D2R reads both as signed 16-bit numbers: Hell's Duriel had -17286 life, died to the first hit and gave 1.

Run in a slot you locked, on a fresh build with the merge (docs/game-checks.md); the parts can run in several slots at once:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module boss_life_checks run boss-life-hell --slot N
  (and boss-life-nightmare, boss-life-normal)
"""
import time

import skill_batch_checks as batch
from game_checks import check

MAX_LIFE, LEVEL, EXPERIENCE = 7, 12, 13
# 1.09d monstats, MinHP = MaxHP and Exp; None is a life that is rolled
HELL = {"duriel": (48250, 389932), "mephisto": (59213, 533917), "diablo": (67108, 589138), "izual": (98688, 852081), "navi": (83929, 0),
        "baalthrone": (65785, 569765), "baalcrab": (69431, 777763), "siegebeast1": (None, 52986), "frozenhorror1": (None, 44707)}
NIGHTMARE = {"izual": (39000, 184830), "mephisto": (22275, 94540), "duriel": (17313, 59184), "baalcrab": (31414, 303809)}
NORMAL = {"diablo": (5270, 44896), "baalcrab": (7666, 297964)}


def _numbers(want: dict[str, tuple[int | None, int]]):
    def numbers(s):
        bad = {}
        for monster, (life, exp) in want.items():
            s.fresh()
            s.do(f"cheat mspawn {monster},1")
            time.sleep(1.5)
            read = [s.read(u) for u in s.units(batch.su.MONSTER).values() if u.cls == s.rows[monster]]
            got = {(None if life is None else r.get(MAX_LIFE, 0) / 256, r.get(EXPERIENCE, 0)) for r in read}
            if got != {(life, exp)}:
                bad[monster] = got
        assert not bad, f"life and experience {bad}, 1.09d has {({m: want[m] for m in bad})}"
        return "life and experience " + ", ".join(f"{m} {life or 'rolled'} {exp}" for m, (life, exp) in want.items())
    return numbers


def _hit(s):
    """Before the fix the first hit killed Duriel."""
    boss = s.spawn("duriel", 1)[0]
    before = s.life(boss)
    s.cast_until("f1", [boss], lambda m: s.life(m) != before)
    time.sleep(0.5)
    after = s.life(boss)
    assert before - 1000 * 256 < after < before, f"Duriel's life went from {before / 256:.0f} to {after / 256:.0f}"
    return f"a Fire Bolt took {(before - after) / 256:.0f} of Duriel's {before / 256:.0f}"


def _kill(s):
    """A level 90 character gets a quarter (ExpRatio 256 of 1024) of Hell Diablo's experience; before the fix it got 1."""
    boss = s.spawn("diablo", 1)[0]
    s.do("cheat stat level,90", "cheat stat experience,1764543065", "cheat easykill 1")
    had = s.stat(s.me(), EXPERIENCE)
    assert (s.stat(s.me(), LEVEL), had) == (90, 1764543065), f"level and experience are {s.stat(s.me(), LEVEL)}, {had}"
    s.cast_until("f1", [boss], lambda m: s.stat(s.me(), EXPERIENCE) != had)
    gain = s.stat(s.me(), EXPERIENCE) - had
    want = HELL["diablo"][1] * 256 // 1024
    assert abs(gain - want) <= 1, f"Diablo gave {gain}, 1.09d gives {want}"
    return f"Hell Diablo gave a level 90 character {gain}"


@check("boss-life-hell", tags=["boss-life", "game"])
def boss_life_hell(ctx):
    """The seven bosses above 32767 life in Hell, two common monsters above it in experience, a hit on Duriel and a kill of Diablo."""
    return batch._run(ctx, "sorceress", {"Fire Bolt": 1}, (_numbers(HELL), _hit, _kill))


@check("boss-life-nightmare", tags=["boss-life", "game"])
def boss_life_nightmare(ctx):
    """Izual's life in Nightmare and the experience of four bosses."""
    return batch._run(ctx, "sorceress", {"Fire Bolt": 1}, (_numbers(NIGHTMARE),), difficulty="nightmare")


@check("boss-life-normal", tags=["boss-life", "game"])
def boss_life_normal(ctx):
    """The experience of Diablo and Baal in Normal."""
    return batch._run(ctx, "sorceress", {"Fire Bolt": 1}, (_numbers(NORMAL),), difficulty="normal")
