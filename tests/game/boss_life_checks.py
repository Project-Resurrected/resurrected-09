"""Game check for the life of monsters with more than 32767 of it (09-rules `biglife`): each has 1.09d's life when it spawns and loses what a
hit takes. D2R reads the monstats life as a signed 16-bit number: Duriel had -17286 in Hell and died to the first hit.

Run in a slot you locked, on a fresh build with the merge (docs/game-checks.md); the two halves can run in two slots at once:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module boss_life_checks run boss-life-hell --slot N
  (and boss-life-nightmare)
"""
import time

import skill_batch_checks as batch
from game_checks import check

MAX_LIFE = 7
# 1.09d monstats MinHP = MaxHP
HELL = {"duriel": 48250, "mephisto": 59213, "diablo": 67108, "izual": 98688, "navi": 83929, "baalthrone": 65785, "baalcrab": 69431}
NIGHTMARE = {"izual": 39000, "baalcrab": 31414}  # Baal still fits D2R's number


def _life(want: dict[str, int]):
    def life(s):
        got = {}
        for monster in want:
            s.fresh()
            s.do(f"cheat mspawn {monster},1")
            time.sleep(1.5)
            units = [u for u in s.units(batch.su.MONSTER).values() if u.cls == s.rows[monster]]
            read = [s.read(u) for u in units]
            s.ctx.log(f"{monster}: {[{k: r.get(k) for k in (6, 7, 12, 13)} for r in read]}")
            got[monster] = [r.get(MAX_LIFE, 0) / 256 for r in read]
        bad = {m: v for m, v in got.items() if v != [want[m]]}
        assert not bad, f"life {bad}, 1.09d has {({m: want[m] for m in bad})}"
        return "life " + ", ".join(f"{m} {v}" for m, v in want.items())
    return life


def _hit(s):
    """Before the fix the first hit killed Duriel."""
    boss = s.spawn("duriel", 1)[0]
    before = s.life(boss)
    s.cast_until("f1", [boss], lambda m: s.life(m) != before)
    time.sleep(0.5)
    after = s.life(boss)
    assert before - 1000 * 256 < after < before, f"Duriel's life went from {before / 256:.0f} to {after / 256:.0f}"
    return f"a Fire Bolt took {(before - after) / 256:.0f} of Duriel's {before / 256:.0f}"


@check("boss-life-hell", tags=["boss-life", "game"])
def boss_life_hell(ctx):
    """The seven bosses above 32767 life in Hell, and one hit on Duriel."""
    return batch._run(ctx, "sorceress", {"Fire Bolt": 1}, (_life(HELL), _hit))


@check("boss-life-nightmare", tags=["boss-life", "game"])
def boss_life_nightmare(ctx):
    """Izual, the one boss above it in Nightmare."""
    return batch._run(ctx, "sorceress", {"Fire Bolt": 1}, (_life(NIGHTMARE),), difficulty="nightmare")
