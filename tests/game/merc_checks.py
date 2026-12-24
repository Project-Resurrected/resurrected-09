"""Game check for the mercenaries' plain attack (#354, patches/354-merc-attack.json): each takes life off zombies while the character stands still.

Run in a slot you locked, on a fresh build with the merge (README.md "Game checks"); about 6 minutes, one game per mercenary:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module merc_checks run merc-attacks --slot N

The level 99 Barbarian (slot_character.py) gets a level 98 mercenary without items in his save. A mercenary passes when a zombie loses life within
15 s, it never enters death mode, and its plain attack is seen within 30 s: the Rogue's own arrow (missile rogue1; her Fire Arrow is another
missile), mode 4 of the Desert Mercenary and the Barbarian (their skills use modes 14 and 5). The Iron Wolf rolls his plain attack too rarely to
ask for it, so his row can also pass on the build before the fix; the other three cannot: there the Rogue shoots no rogue1 and nobody uses mode 4.
"""
from game_checks import check

import server_units as su
import skill_batch_checks as sbc

ROGUE_ARROW, PLAIN = 120, 4  # missiles.txt row; monmode A1
FIRST_HIT, WINDOW = 15, 30  # seconds
# name -> (hireling.txt Id, monstats Id, the plain attack is asked for)
MERCS = {"rogue": (4, "roguehire", True), "desert-mercenary": (35, "act2hire", True), "iron-wolf": (21, "act3hire", False),
         "barbarian": (28, "act5hire2", True)}


def _attacks(name: str):
    _, monster, asked = MERCS[name]

    def row(s) -> str:
        s.area = 2  # Stony Field: Flavie, between the first two areas, shoots rogue1 too
        s.fresh()
        s.until(lambda: s.alive(monster), 5)
        mine = s.alive(monster)
        assert len(mine) == 1, f"want one living {monster}: {mine}"
        zombies, modes, arrows, start = [], set(), set(), sbc.time.monotonic()
        life, hit_at = {}, []

        def step():
            if not any(z.mode not in su.DEAD for z in s.units(su.MONSTER).values() if z.uid in life):
                zombies[:] = s.spawn("zombie4", 6)
                life.update({z.uid: s.life(z) for z in zombies})
            if now := s.units(su.MONSTER).get(mine[0].uid):
                modes.add(now.mode)
            arrows.update(m.uid for m in s.units(su.MISSILE).values() if m.cls == ROGUE_ARROW)
            if not hit_at and any(s.hurt(z, life[z.uid]) for z in zombies):
                hit_at.append(sbc.time.monotonic() - start)

        def plain() -> bool:
            return bool(arrows) if name == "rogue" else PLAIN in modes
        s.until(lambda: modes & set(su.DEAD) or (hit_at and plain()), WINDOW, step)
        seen = f"modes {sorted(modes)}, {len(arrows)} rogue1 arrows"
        assert not modes & set(su.DEAD), f"it died: {seen}"
        assert hit_at and hit_at[0] <= FIRST_HIT, f"no zombie lost life in {FIRST_HIT} s ({hit_at}): {seen}"
        assert plain() or not asked, f"no plain attack in {WINDOW} s: {seen}"
        return f"first hit after {hit_at[0]:.1f} s, {seen}"
    row.__name__ = name
    return row


@check("merc-attacks", tags=["merc", "game"])
def merc_attacks(ctx):
    """The Rogue, Desert Mercenary, Iron Wolf and Barbarian mercenary fight on their own, with their plain attack too."""
    done, bad = [], []
    for name, (kind, _, _) in MERCS.items():
        try:
            done.append(sbc._run(ctx, "barbarian", {}, [_attacks(name)], kind))
        except AssertionError as e:  # one mercenary must not hide the others
            bad.append(str(e))
    assert not bad, "\n".join(bad + done)
    return "\n".join(done)
