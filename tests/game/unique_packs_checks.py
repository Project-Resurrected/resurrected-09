"""Game check for a unique's followers (#354): a unique Fallen Shaman in Hell leads Fallen Shamans at normal level and experience.

Needs PR #388 (slot_character.py: the slot's own level 99 characters). Run in a slot you locked, on a fresh build with the merge; about 2 minutes:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module unique_packs_checks run unique-packs --slot N
"""
import skill_batch_checks as batch
from game_checks import check
from unique_packs import Mon, judge

SHAMAN = "fallenshaman1"
LIFE_H = (507, 836)  # its MinHP(H) and MaxHP(H)
LEVEL, EXPERIENCE, MAX_LIFE = 12, 13, 7  # itemstatcost ids
CHAMPION, MINION = 4, 0x10  # type flags


def _pack(s):
    def mon(unit) -> Mon:
        got = s.read(unit)
        return Mon(unit.cls, got.get(LEVEL, 0), got.get(EXPERIENCE, 0), got.get(MAX_LIFE, 0) >> 8)

    def flags(unit) -> int:
        return batch.su.types(s.probe.read, unit)

    normal = mon(s.spawn(SHAMAN, 1)[0])
    for _ in range(8):  # one in five comes as a champion, which has no followers
        s.fresh()
        before = set(s.units(batch.su.MONSTER))
        s.do(f"cheat monster player unique:{s.rows[SHAMAN]}")
        batch.time.sleep(2)
        new = [u for u in s.units(batch.su.MONSTER).values() if u.uid not in before]
        leaders = [u for u in new if flags(u) & 8 and not flags(u) & (CHAMPION | 2) and u.cls == s.rows[SHAMAN]]
        if len(leaders) == 1:
            s.ctx.shot("unique-pack")
            # the leader's own: other packs of the area may have loaded with it
            near = batch.su.position(s.probe.read, leaders[0])
            mine = [u for u in new if flags(u) & MINION and _close(batch.su.position(s.probe.read, u), near)]
            return judge(normal, LIFE_H, mon(leaders[0]), [mon(u) for u in mine])
    raise AssertionError("no unique Fallen Shaman in 8 spawns")


def _close(a, b) -> bool:
    return a is not None and b is not None and max(abs(a[0] - b[0]), abs(a[1] - b[1])) <= 15


@check("unique-packs", tags=["unique-packs", "game"])
def unique_packs(ctx):
    """The followers of a unique Fallen Shaman are Fallen Shamans at normal level and experience."""
    return batch._run(ctx, "barbarian", {}, (_pack,))
