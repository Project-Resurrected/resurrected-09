"""Game checks for patches/354-skill-play.json (#354): the skills whose fix shows only in the running game, one check per class, on the slot's
own level 99 character in Hell. The patch's other cells are proven by the table gate.

Run in a slot you locked, on a fresh build with the merge (docs/game-checks.md); a check takes about 2 minutes:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module skill_play_checks run skill-play --slot N
or one class: `run play-amazon`. The rows, the reads and the session are skill_batch_checks.py's. The weapon rows empty the borrowed character's
inventory and put a plain weapon in its hands; the character is put back afterwards.
"""
import time

from game_checks import check

import server_units as su
import skill_batch as sb
from block_modes_checks import INVENTORY_CELL, SHIELD_SLOT, WEAPON_SLOT
from skill_batch_checks import _run

MIN_DAMAGE, MAX_DAMAGE, ATTACK_RATE, MAX_LIFE = 21, 22, 68, 7  # itemstatcost ids
LEVEL, DEFENSE_PCT, RATING, DEFENSE = 12, 16, 19, 31
POISON, VENOM, BURST, FADE = 2, 31, 157, 159  # states.txt rows
ENCHANT, FIRE_MIN, FIRE_MAX = 16, 48, 49  # states.txt row, itemstatcost ids
ARROW, PLAGUE_CLOUD = 0, 221  # missiles.txt rows
SEQUENCE = 18  # player mode
GROUND = (0.5, 0.7)  # below the character, where mspawn puts monsters


def _wield(s, *codes: str) -> None:
    """Plain level-1 weapons in the right and the left hand, and nothing else worn or carried."""
    s.do("cheat stat strength,300", "cheat stat dexterity,300", "cheat clearinventory", "cheat itemspawnlevel 1")
    s.game.key("i")
    time.sleep(2)
    for code, slot in zip(codes, (WEAPON_SLOT, SHIELD_SLOT)):
        s.do(f"cheat spawn {code},inv 0", "cheat idall", "cheat durability 999")
        time.sleep(1)
        for spot in (INVENTORY_CELL, slot):
            s.game.click(*spot)
            time.sleep(1)
    s.ctx.shot("wield-" + "-".join(codes))
    s.game.key("i")
    time.sleep(1)


def _weapon_hit(s, least: int) -> str:
    """One hit takes at least `least` life: the weapon's smallest damage with the skill's bonus."""
    mons = s.spawn("zombie1", 4)
    before = s.lives(mons)

    def landed(m) -> bool:
        now = s.life(m)
        return before[m.uid] - now >= least << 8 if now else s.hurt(m, before[m.uid])
    hit = s.cast_until("f1", mons, landed, tries=8, wait=2)
    return f"a hit took {(before[hit.uid] - s.life(hit)) >> 8} life, {least} or more wanted (before the fix no weapon damage)"


def _pet(s, key: str, pet: str) -> su.Unit:
    s.do("cheat setmana 500")
    s.cast(key)
    assert s.until(lambda: s.alive(pet), 4), f"no {pet} was made"
    time.sleep(0.5)
    return s.alive(pet)[0]


def _own_defense(s, pets) -> str:
    """(key, pet, its monstats defense in Hell, defense percent, level, attack rating) of level 20 skills: the last two are D2R's, unchanged."""
    s.do("cheat clearinventory")  # no item with skill levels
    said = []
    for key, pet, *want in pets:
        got = s.read(_pet(s, key, pet))
        got = [got.get(i, 0) for i in (DEFENSE, DEFENSE_PCT, LEVEL, RATING)]
        assert got == want, f"{pet}: defense, its percent, level, attack rating {got}, want {want} (before the fix over 1,800 more defense)"
        said.append(f"{pet} {got[0]} defense +{got[1]}%, level {got[2]}, attack rating {got[3]}")
    return "; ".join(said)


# ---------------------------------------------------------------- Amazon

def _impale(s):
    _wield(s, "spr")
    return _weapon_hit(s, 3 * 4)  # a Spear's 3, +300%


def _plague_javelin(s):
    """Clouds are made one after another along the flight (the ones of an impact come all at once), and they poison monsters that arrive later."""
    _wield(s, "jav")
    s.do("cheat setmana 500")

    def throw():
        s.game.key("f2")
        time.sleep(0.3)
        s.game.click(*GROUND, button="right")
    born = sorted(first for first, _last in s.missiles(PLAGUE_CLOUD, 2, throw).values())
    assert born, "the javelin left no cloud"
    assert len(set(born)) >= 4 and born[-1] - born[0] >= 0.2, f"{len(born)} clouds within {born[-1] - born[0]:.2f} s: no trail (before the fix none)"
    mons = s.spawn("zombie1", 6)
    before = s.lives(mons)
    assert s.until(lambda: any(s.has(m, POISON) and s.hurt(m, before[m.uid]) for m in mons), 8), "the clouds poisoned no monster"
    return f"{len(born)} clouds over {born[-1] - born[0]:.2f} s, and they poison (before the fix no trail)"


def _decoy(s):
    s.do("cheat setmana 500")
    s.cast("f3")
    assert s.until(lambda: s.alive("dopplezon"), 4), "no Decoy was made"
    time.sleep(0.5)
    return sb.expect("decoy-life", round(100 * s.stat(s.alive("dopplezon")[0], MAX_LIFE) / s.stat(s.me(), MAX_LIFE)))


@check("play-amazon", tags=["skill-play", "game"])
def play_amazon(ctx):
    """Impale's weapon damage, Plague Javelin's trail, the Decoy's life."""
    return _run(ctx, "amazon", {"Impale": 1, "Plague Javelin": 20, "Dopplezon": 20}, (_decoy, _impale, _plague_javelin))


# ---------------------------------------------------------------- Barbarian

def _double_swing(s):
    _wield(s, "hax", "hax")
    mons = s.spawn("zombie1", 4)
    base, rates = s.stat(s.me(), ATTACK_RATE), []

    def step():
        me = s.me()
        if me.mode == SEQUENCE and (rate := su.stats(s.probe.read, me).get(ATTACK_RATE)) is not None:
            rates.append(rate - base)
    for n in range(8):
        s.do("cheat setmana 500")
        s.cast("f1", mons[n % len(mons)])
        if s.until(lambda: len(rates) >= 5, 1.5, step):
            break
    assert rates, "no Double Swing was seen"
    return sb.expect("double-swing", max(rates))


@check("play-barbarian", tags=["skill-play", "game"])
def play_barbarian(ctx):
    """Double Swing's attack rate."""
    return _run(ctx, "barbarian", {"Double Swing": 1}, (_double_swing,))


# ---------------------------------------------------------------- Paladin

def _sacrifice(s):
    _wield(s, "hax")
    return _weapon_hit(s, 8)  # a Hand Axe's 3, +180%


@check("play-paladin", tags=["skill-play", "game"])
def play_paladin(ctx):
    """Sacrifice's weapon damage."""
    return _run(ctx, "paladin", {"Sacrifice": 1}, (_sacrifice,))


# ---------------------------------------------------------------- Sorceress

def _enchant_arrow(s):
    """Reads the fire damage (1/256) off the arrow in flight. No Fire Mastery and no other fire damage, so it is Enchant's alone."""
    _wield(s, "sbw", "aqv")
    me = s.me()
    s.do("cheat setmana 500")
    s.cast("f1")
    assert s.until(lambda: s.has(me, ENCHANT), 3), "Enchant is not up"
    full = [s.stat(me, i) for i in (FIRE_MIN, FIRE_MAX)]
    assert full[0] >= 60, f"Enchant gives {full[0]}-{full[1]} fire damage, about 78-80 wanted"
    mons, found = s.spawn("zombie1", 4), []

    def step():
        for m in s.units(su.MISSILE).values():
            if m.cls == ARROW and (got := su.stats(s.probe.read, m)):
                found.append([got.get(i, 0) / 256 for i in (FIRE_MIN, FIRE_MAX)])
    for mon in mons:
        s.cast("f1", mon, button="left")
        if s.until(lambda: found, 2, step):
            break
    assert found, "no arrow was seen"
    text = f"an arrow has {found[0][0]:g}-{found[0][1]:g} fire damage of Enchant's {full[0]}-{full[1]}"
    assert found[0] == [n // 3 for n in full], f"{text}: not a third (before the fix all of it)"
    return f"{text} (before the fix all of it)"


@check("play-sorceress", tags=["skill-play", "game"])
def play_sorceress(ctx):
    """Enchant's third on an arrow."""
    return _run(ctx, "sorceress", {"Enchant": 20}, (_enchant_arrow,))


# ---------------------------------------------------------------- Assassin

def _one_of_three(s):
    """Each cast ends the one before it."""
    me, last = s.me(), None
    for key, state in (("f1", VENOM), ("f2", BURST), ("f1", VENOM), ("f3", FADE), ("f1", VENOM)):
        s.do("cheat setmana 500")
        s.cast(key)
        assert s.until(lambda: s.has(me, state), 3), f"{key} did not give state {state}"
        assert last is None or s.until(lambda: s.lacks(me, last), 1), f"state {last} stayed beside {state} (before the fix Venom ran with either)"
        last = state
    return "Venom, Burst of Speed and Fade end each other (before the fix Venom ran with either)"


@check("play-assassin", tags=["skill-play", "game"])
def play_assassin(ctx):
    """Venom, Burst of Speed and Fade cancel each other."""
    return _run(ctx, "assassin", {"Venom": 1, "Quickness": 1, "Fade": 1}, (_one_of_three,))


# ---------------------------------------------------------------- Necromancer

def _fire_golem(s):
    got = s.read(_pet(s, "f1", "firegolem"))
    low, high = got.get(MIN_DAMAGE, 0), got.get(MAX_DAMAGE, 0)
    want = [n * sb.ln(20, 100, 35) // 100 for n in (10, 27)]
    assert low >= want[0] and high >= want[1], f"{low}-{high} damage, the skill alone gives {want[0]}-{want[1]} at level 20 (before the fix nothing)"
    return f"{low}-{high} damage, {want[0]}-{want[1]} of it the skill's (before the fix nothing)"


def _seen(s, units: list[su.Unit], judge):
    """Up to 40 s of (time, life) samples of the units, until judge(*their last samples) finds something; returns that."""
    samples = [[] for _ in units]

    def step():
        now = time.monotonic()
        for unit, out in zip(units, samples):
            if life := s.life(unit):
                out.append((now, life))
                del out[:-12]
    found = []
    s.until(lambda: found.append(judge(*samples)) or found[-1], 40, step)
    return found[-1]


def _fire_absorb(s):
    """Shamans' fire bolts heal the golem, which zombies wound. Before the fix D2R's 40% cap left each bolt a net loss."""
    golem = _pet(s, "f1", "firegolem")
    s.spawn("zombie1", 4)
    s.spawn("fallenshaman5", 6)
    got = _seen(s, [golem], lambda life: sb.healed(life, 5))
    assert got, "no fire bolt healed the golem by 5 life or more in 40 s (its bolts do 8-14; before the fix fire hurt it)"
    return f"a fire bolt healed the golem by {got} life (before the fix fire hurt it)"


def _blood_golem(s):
    """`nogethit` stops only the flinch: with `god` off monsters hurt the Necromancer too, so only a loss that is the golem's ninth counts."""
    golem = _pet(s, "f2", "bloodgolem")
    s.do("cheat stat maxhp,100000", "cheat stat hitpoints,100000", "cheat god 0", "cheat invincible 0")
    try:
        s.spawn("zombie1", 8)
        got = _seen(s, [golem, s.me()], sb.shared)
    finally:
        s.do("cheat god 1")
    assert got, "no life loss of the golem came with a ninth of it for the Necromancer in 40 s (before the fix nothing was shared)"
    return f"the golem lost {got[0] / 256:.1f} life and the Necromancer {got[1] / 256:.1f} with it (before the fix nothing)"


def _golem_defense(s):
    """monlvl's Hell attack rating of level 94 (3/4 of 99, and 20) is 3750; Clay Golem adds 20 a level."""
    return _own_defense(s, (("f3", "claygolem", 23, 0, 94, 3750 + 20 * 20), ("f1", "firegolem", 188, 0, 94, 3750)))


@check("play-necromancer", tags=["skill-play", "game"])
def play_necromancer(ctx):
    """The Fire Golem's damage and fire absorb, the Blood Golem's sharing, the golems' own defense."""
    return _run(ctx, "necromancer", {"FireGolem": 20, "BloodGolem": 20, "Clay Golem": 20},
                (_fire_golem, _fire_absorb, _blood_golem, _golem_defense))


# ---------------------------------------------------------------- Druid

def _druid_defense(s):
    """monlvl's Hell attack rating of level 99 is 3940; Spirit Wolf adds 50, and 10 a level after the first."""
    return _own_defense(s, (("f1", "spiritwolf", 67, sb.ln(20, 50, 10) + 7 * 20, 99, 3940 + sb.ln(20, 50, 10)), ("f2", "oaksage", 49, 0, 99, 3940)))


@check("play-druid", tags=["skill-play", "game"])
def play_druid(ctx):
    """The own defense of a wolf and a spirit."""
    return _run(ctx, "druid", {"Summon Spirit Wolf": 20, "Oak Sage": 20}, (_druid_defense,))
