"""Game checks for the player skills #354 fixed that were plainly broken: one check per class, on the slot's own level 99 character of that
class (slot_character.py) in one game in Hell. A row passes only on 1.09d's value; skill_batch.py holds that value beside the one before the
fix. Changes that are only a table value have no row: the merge tests and the table gate prove those.

Run in a slot you locked, on a fresh build with the merge (docs/game-checks.md); a check takes about 3 minutes:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module skill_batch_checks run skill-batch --slot N
or one class: `run skills-necromancer`. Start with that one: it uses every kind of read (monsters, corpses, pets, missiles, states) and aiming,
so a wrong layout shows there first. The rows do not stop each other: the result lists them all, and the check fails if one failed.

Nothing is traced: stats, states, life, pets and missiles are read from the server's own units (server_units.py, read-only). Each session
first sets a stat and reads it back; when that fails the layout is wrong and the whole check fails. Every row moves to another Act 1 area, so
earlier monsters are away.

The Duriel (Amazon) and Blade Sentinel (Assassin) rows are #294's: Duriel's aura and the blade's damage. Shots a person has to look at are
listed in LOOK.
"""
import os
import sys
import time

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import server_units as su  # noqa: E402
import skill_batch as sb  # noqa: E402
import slot_character  # noqa: E402
from ai_harness import DIFF_BUTTON  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from pets_checks import _monstats_rows  # noqa: E402
from unit_probe import DEFAULT_LAYOUT, UnitProbe, aim, burst_sizes  # noqa: E402

AREAS = (2, 3, 4, 5, 6, 7)  # Blood Moor to Tamoe Highland
SAMPLE = 0.02  # seconds between two reads

# itemstatcost ids
STRENGTH, LIFE, MANA, LEVEL, DAMAGE_PCT, ARMOR, DAMAGE_RES, LIGHT_MAX, VELOCITY = 0, 6, 8, 12, 25, 31, 36, 51, 67
MAXHP_PCT, TOHIT_PCT, ALL_SKILLS, THORNS_PCT, SLOW_MISSILES, CHARGE_COBRA, CHARGE_TOHIT = 76, 119, 127, 131, 161, 319, 325
# states.txt rows
FREEZE, COLD, INNER_SIGHT, WEAKEN, STUNNED, HOLY_WIND, TERROR, SLOWED, COBRA = 1, 11, 17, 19, 21, 43, 56, 87, 123
ROYAL = 124
# missiles.txt rows
MAGE_SHOTS, HYDRA_BOLT, CREEPER_BLADE, ARCTIC, SENTRY_BOLT = range(208, 212), 247, 392, 459, 495

LOOK = {  # shot name -> what a person should see on it
    "skeletons": "10 skeletons, and party frames for them at the top left",
    "mages": "mages throwing bolts of more than one element",
    "grim-ward": "the ward stands and the monsters face away from it",
    "holy-shock": "the character sheet's attack damage tops 700",
    "blade-sentinel": "a spinning blade on the ground between the character and the monsters",
}


class Session:
    """One character in Hell with its probe; every row works through this."""

    def __init__(self, ctx, probe, class_id: int):
        self.ctx, self.game, self.probe, self.class_id = ctx, ctx.game, probe, class_id
        self.rows = _monstats_rows(ctx)
        self.area = 0
        self.changed: su.Unit | None = None  # the monster state_change read last
        self.skeleton_speed: int | None = None  # the skeletons row leaves it for the mages row

    # reading
    def units(self, kind: int) -> dict[int, su.Unit]:
        game = su.find_game(self.probe.read, self.probe.base)
        assert game, "no running game on the server side"
        return su.units(self.probe.read, game, kind)

    def me(self) -> su.Unit:
        # the game also holds player units of the same class that stand nowhere, at (0, 0)
        mine = [u for u in self.units(su.PLAYER).values() if u.cls == self.class_id and su.position(self.probe.read, u) not in (None, (0, 0))]
        assert len(mine) == 1, f"want one player of class {self.class_id} on the server: {mine}"
        return mine[0]

    def read(self, unit: su.Unit) -> dict[int, int]:
        """All its stats; never an empty answer."""
        for _ in range(3):  # the server may be rebuilding the list
            if got := su.stats(self.probe.read, unit):
                return got
            time.sleep(SAMPLE)
        raise AssertionError(f"unit {unit.uid} (class {unit.cls}) cannot be read")

    def stat(self, unit: su.Unit, stat: int) -> int:
        return self.read(unit).get(stat, 0)

    def life(self, unit: su.Unit) -> int:
        """Life in 1/256; 0 when it is dead or cannot be read."""
        return su.stats(self.probe.read, unit).get(LIFE, 0)

    def lives(self, mons: list[su.Unit]) -> dict[int, int]:
        """uid -> life of monsters that must be alive."""
        out = {m.uid: self.stat(m, LIFE) for m in mons}
        assert all(v > 0 for v in out.values()), f"a monster is already dead: {out}"
        return out

    def hurt(self, unit: su.Unit, before: int) -> bool:
        """Read with less life, or read dead. A monster that cannot be read or is no longer listed does not count."""
        if value := self.life(unit):
            return value < before
        now = self.units(su.MONSTER).get(unit.uid)
        return now is not None and now.mode in su.DEAD

    def has(self, unit: su.Unit, state: int) -> bool:
        return su.in_state(self.probe.read, unit, state) is True

    def lacks(self, unit: su.Unit, state: int) -> bool:
        return su.in_state(self.probe.read, unit, state) is False

    def alive(self, monster: str) -> list[su.Unit]:
        return [u for u in self.units(su.MONSTER).values() if u.cls == self.rows[monster.lower()] and u.mode not in su.DEAD]

    # acting
    def do(self, *cmds: str) -> None:
        for cmd in cmds:
            assert self.game.console(cmd), f"console refused {cmd!r}"
            time.sleep(0.4)

    def fresh(self) -> None:
        self.do(f"cheat goto {AREAS[self.area % len(AREAS)]}")
        self.area += 1
        time.sleep(4)

    def spawn(self, monster: str, count: int, command: str | None = None, dead: bool = False) -> list[su.Unit]:
        """The new units of that class nearest the character, `count` at most; `command` (run `count` times) in place of mspawn."""
        cls, before = self.rows[monster.lower()], set(self.units(su.MONSTER))
        for cmd in [command] * count if command else [f"cheat mspawn {monster},{count}"]:
            self.do(cmd)

        def new() -> list[su.Unit]:
            return [u for u in self.units(su.MONSTER).values() if u.uid not in before and u.cls == cls and (u.mode in su.DEAD) == dead]
        self.until(lambda: len(new()) >= count, 4)
        found = new()
        assert found, f"no {monster} appeared"
        x, y = su.position(self.probe.read, self.me())

        def distance(u: su.Unit) -> int:  # the area's own monsters of the class count as new when they come into view
            at = su.position(self.probe.read, u)
            return max(abs(at[0] - x), abs(at[1] - y)) if at else 1 << 16
        return sorted(found, key=distance)[:count]

    def until(self, done, seconds: float, step=None) -> bool:
        end = time.monotonic() + seconds
        while True:
            if step:
                step()
            if done():
                return True
            if time.monotonic() > end:
                return False
            time.sleep(SAMPLE)

    def cast(self, key: str, at: su.Unit | None = None, button: str = "right") -> None:
        """Selects the F key's skill and clicks on the unit, or on the ground up and left of the character (mspawn puts monsters below)."""
        self.game.key(key)
        time.sleep(0.3)
        spot = (0.35, 0.3)
        if at is not None:
            me, there = su.position(self.probe.read, self.me()), su.position(self.probe.read, at)
            assert me and there, f"unit {at.uid} has no position"
            x, y = aim(me, there)
            spot = (min(max(x, 0.05), 0.95), min(max(y, 0.05), 0.8))
        self.game.click(*spot, button=button)

    def cast_until(self, key: str, targets: list[su.Unit], done, tries: int = 6, wait: float = 1.5):
        """Casts at the targets in turn until done(target) holds for one of them; returns that one."""
        assert not any(done(t) for t in targets), "the effect is there before the cast"
        for n in range(tries):
            self.do("cheat setmana 500")
            target = targets[n % len(targets)]
            self.cast(key, target)
            hit: list[su.Unit] = []
            if self.until(lambda: hit, wait, lambda: hit.extend(t for t in targets if done(t))):
                return hit[0]
        raise AssertionError(f"{tries} casts with {key} did not take effect on {len(targets)} monsters")

    def state_change(self, key: str, monster: str, state: int, *ids: int) -> list[int]:
        """Casts until a monster has the state; how much each stat of it changed."""
        mons = self.spawn(monster, 4)
        before = {m.uid: self.read(m) for m in mons}
        hit = self.cast_until(key, mons, lambda m: self.has(m, state))
        time.sleep(0.2)
        after = self.read(hit)
        assert self.has(hit, state), f"state {state} ended before its stats were read"
        self.changed = hit
        return [after.get(i, 0) - before[hit.uid].get(i, 0) for i in ids]

    def watch(self, mons: list[su.Unit], seconds: float) -> dict[int, list[tuple[float, int]]]:
        """uid -> (time, life) samples while the unit lives."""
        out: dict[int, list[tuple[float, int]]] = {m.uid: [] for m in mons}

        def step():
            for m in mons:
                if value := self.life(m):
                    out[m.uid].append((time.monotonic(), value))
        self.until(lambda: False, seconds, step)
        return out

    def missiles(self, row, seconds: float, act=None) -> dict[int, tuple[float, float]]:
        """uid -> (first seen, last seen) of the new server missiles of that row (or rows) in the time after act()."""
        want = set(row) if isinstance(row, range) else {row}
        before, seen = set(self.units(su.MISSILE)), {}
        if act:
            act()

        def step():
            now = time.monotonic()
            for m in self.units(su.MISSILE).values():
                if m.cls in want and m.uid not in before:
                    seen[m.uid] = (seen.get(m.uid, (now,))[0], now)
        self.until(lambda: False, seconds, step)
        return seen

    def shot(self, name: str) -> None:
        self.ctx.shot(name)
        self.ctx.log(f"LOOK at {name}: {LOOK[name]}")


def _calibrate(s: Session) -> None:
    """The server read is right: a stat set through the console comes back, and the level is the save's."""
    s.do("cheat stat strength,321")
    s.until(lambda: s.stat(s.me(), STRENGTH) == 321, 3)
    got = s.stat(s.me(), STRENGTH), s.stat(s.me(), LEVEL)
    assert got == (321, 99), f"strength and level read {got}, set to (321, 99): server_units.py's layout does not fit this build"


def _run(ctx, class_name: str, skills: dict[str, int], rows, mercenary: int | None = None, difficulty: str = "hell") -> str:
    done: list[tuple[str, str, str]] = []
    with slot_character.borrowed(ctx, class_name, skills, mercenary) as class_id:
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(12)
        ctx.game.click(*PLAY)
        time.sleep(4)
        ctx.game.click(*DIFF_BUTTON[difficulty])
        time.sleep(16)
        ctx.shot(f"entered-{class_name}")
        with UnitProbe.for_slot(ctx.cfg, ctx.slot, layout=DEFAULT_LAYOUT) as probe:
            s = Session(ctx, probe, class_id)
            # easykill: the loader's saved settings may have it on, and then no monster outlives a hit
            s.do("debug_mode", "cheat god 1", "cheat nogethit 1", "cheat easykill 0", "cheat setmaxmana 500", "cheat stat tohit,100000")
            _calibrate(s)
            for row in rows:
                name = row.__name__.strip("_").replace("_", "-")
                if not ctx.game.is_running():
                    done.append((name, "failed", "not run: the game is gone"))
                    continue
                try:
                    s.fresh()
                    done.append((name, "passed", row(s)))
                except Exception as e:  # one row must not hide the others
                    if ctx.game.is_running():
                        ctx.shot(f"failed-{name}")
                    done.append((name, "failed", f"{type(e).__name__}: {e}"))
                ctx.log(": ".join(done[-1]))
    return sb.summary(done)


# ---------------------------------------------------------------- Amazon

def _inner_sight(s):
    return sb.expect("inner-sight", s.state_change("f1", "zombie1", INNER_SIGHT, ARMOR)[0])


def _slow_missiles(s):
    got = []
    for level in (1, 20):  # before the fix 71 and 94: Param1 33, Param2 0
        s.do(f"cheat sklvl Slow Missiles,{level}")
        got += s.state_change("f2", "zombie1", SLOWED, SLOW_MISSILES)
        s.fresh()
    assert got == [33, 33], f"missile speed percent at level 1 and 20: {got}, 1.09d has 33 at both (before the fix 71 and 94)"
    return "missile speed 33% at level 1 and 20 (before the fix 71 and 94)"


def _duriel(s):
    """#294: his Holy Freeze (Skill4 from patches/266-duriel-aura.json) runs; before it he had no aura. The attack mix is only reported."""
    duriel = s.spawn("duriel", 1)[0]
    assert s.until(lambda: s.has(duriel, HOLY_WIND), 15), "no Holy Freeze aura state on Duriel in 15 s (before the fix he had none)"
    modes: dict[int, int] = {}
    last = [None]

    def step():
        now = s.units(su.MONSTER).get(duriel.uid)
        if now and now.mode != last[0]:
            last[0] = now.mode
            modes[now.mode] = modes.get(now.mode, 0) + 1
    s.until(lambda: False, 40, step)
    return f"aura state on Duriel; attacks in 40 s: melee {modes.get(4, 0) + modes.get(5, 0)}, sequence skills {modes.get(14, 0)} (reported, not judged)"


@check("skills-amazon", tags=["skill-batch", "game"])
def skills_amazon(ctx):
    """Inner Sight, Slow Missiles; Duriel's aura."""
    return _run(ctx, "amazon", {"Inner Sight": 20, "Slow Missiles": 1}, (_inner_sight, _slow_missiles, _duriel))


# ---------------------------------------------------------------- Sorceress

def _ice_blast(s):
    s.cast_until("f1", s.spawn("zombie4", 4), lambda m: s.has(m, FREEZE))
    return "the target is frozen (before the fix ELen 0: never)"


def _hurt_by_one_cast(s, key: str, monster: str, want: int) -> int:
    """The most monsters of a pack that one cast hurt, over a few casts."""
    best = 0
    for n in range(4):
        if n:
            s.fresh()  # an earlier pack would stand in the way
        pack = s.spawn(monster, 6)
        s.do("cheat setmana 500")
        before = s.lives(pack)
        hurt: set[int] = set()  # a small loss grows back within the wait
        s.cast(key, pack[0])
        s.until(lambda: len(hurt) >= want, 2, lambda: hurt.update(m.uid for m in pack if s.hurt(m, before[m.uid])))
        best = max(best, len(hurt))
        if best >= want:
            break
    return best


def _chain_lightning(s):
    got = _hurt_by_one_cast(s, "f2", "zombie4", 3)
    assert got >= 3, f"one bolt hurt {got} of 6, want 3 or more (before the fix no jump: 1)"
    return f"one bolt hurt {got} (before the fix 1)"


def _fire_ball(s):
    got = _hurt_by_one_cast(s, "f3", "zombie1", 2)
    assert got >= 2, f"one ball hurt {got} of 6, want 2 or more (before the fix radius 0: 1)"
    return f"one ball hurt {got} (before the fix 1)"


def _chill(s):
    return sb.expect("chill", s.state_change("f5", "zombie2", COLD, VELOCITY)[0])


def _hydra(s):
    mons = s.spawn("zombie2", 4)
    s.do("cheat setmana 500")
    before = s.lives(mons)
    bolts = s.missiles(HYDRA_BOLT, 8, lambda: s.cast("f6", mons[0]))
    assert len(bolts) >= 4, f"{len(bolts)} bolts in 8 s (before the fix the heads never fired; 13 seen after it)"
    assert any(s.hurt(m, before[m.uid]) for m in mons), "the bolts hurt no monster"
    return f"{len(bolts)} bolts in 8 s, and they hurt (before the fix 0)"


def _thunder_storm(s):
    """Last: the storm goes on striking for minutes."""
    mons = s.spawn("zombie4", 5)
    s.cast("f4")
    strikes = sum(len(sb.drops(v)) for v in s.watch(mons, 15).values())
    assert strikes >= 3, f"{strikes} strikes in 15 s after one cast, want 3 or more (before the fix, periodic 0, they stop)"
    return f"{strikes} strikes in 15 s (before the fix they stop)"


@check("skills-sorceress", tags=["skill-batch", "game"])
def skills_sorceress(ctx):
    """Freeze, chain, splash, chill, the hydra, the storm."""
    return _run(ctx, "sorceress", {"Ice Blast": 20, "Chain Lightning": 1, "Fire Ball": 1, "Thunder Storm": 20, "Ice Bolt": 1,
                               "Hydra": 20},
                (_ice_blast, _chain_lightning, _fire_ball, _chill, _hydra, _thunder_storm))


# ---------------------------------------------------------------- Necromancer

def _raise(s, key: str, pet: str) -> tuple[int, int]:
    """Raises from corpses until three new pets in a row left the number alive the same; (most alive at once, made in all).
    A pet that dies in between starts the three again, so a lost pet never passes for the cap."""
    made: set[int] = set()
    most = full = 0
    corpse = f"cheat monster player dead {s.rows['zombie1']}"
    for _ in range(36):
        s.do("cheat setmana 500")
        try:
            body = s.spawn("zombie1", 1, corpse, dead=True)[0]
        except AssertionError:  # now and then the console makes no corpse
            continue
        s.cast(key, body)
        time.sleep(1.2)
        now = {u.uid for u in s.alive(pet)}
        full = full + 1 if now - made and len(now) == most else 0
        made |= now
        most = max(most, len(now))
        if full == 3:
            break
    assert full == 3, f"{len(made)} {pet} made, {most} alive at most: the cap was not reached"
    return most, len(made)


def _skeletons(s):
    most, made = _raise(s, "f1", "necroskeleton")
    s.shot("skeletons")
    s.skeleton_speed = s.stat(s.alive("necroskeleton")[0], VELOCITY)
    return sb.expect("skeletons", most) + f", {made} raised"


def _mages(s):
    most, made = _raise(s, "f2", "necromage")
    s.spawn("zombie1", 4)
    shots = s.missiles(MAGE_SHOTS, 15)
    s.shot("mages")
    assert s.skeleton_speed is not None, "the skeletons row gave no speed to compare with"
    speed = sb.expect("skeleton-speed", s.skeleton_speed - s.stat(s.alive("necromage")[0], VELOCITY))
    assert shots, "no mage fired in 15 s beside monsters (before the fix, without Skill1, none did)"
    return sb.expect("skeletons", most) + f" mages, {made} raised; {len(shots)} shots in 15 s (before the fix 0); {speed}"


def _weaken(s):
    return sb.expect("weaken", s.state_change("f3", "zombie1", WEAKEN, DAMAGE_PCT)[0])


@check("skills-necromancer", tags=["skill-batch", "game"])
def skills_necromancer(ctx):
    """Skeleton and mage caps, mage shots, skeleton speed, Weaken."""
    return _run(ctx, "necromancer", {"Raise Skeleton": 10, "Raise Skeletal Mage": 10, "Weaken": 20}, (_weaken, _skeletons, _mages))


# ---------------------------------------------------------------- Paladin

def _holy_shock(s):
    base = s.stat(s.me(), LIGHT_MAX)
    s.game.key("f1")
    s.until(lambda: s.stat(s.me(), LIGHT_MAX) != base, 6)
    s.game.key("a")
    time.sleep(1)
    s.shot("holy-shock")
    s.game.key("a")
    return sb.expect("holy-shock", s.stat(s.me(), LIGHT_MAX) - base)


@check("skills-paladin", tags=["skill-batch", "game"])
def skills_paladin(ctx):
    """Holy Shock's damage."""
    return _run(ctx, "paladin", {"Holy Shock": 20}, (_holy_shock,))


# ---------------------------------------------------------------- Barbarian

def _stun(s):
    s.cast_until("f1", s.spawn("zombie1", 3), lambda m: s.has(m, STUNNED), tries=8, wait=2)
    return "the target is stunned (before the fix no EType and ELen 0: never)"


def _berserk(s):
    mons = s.spawn("wraith1", 3)
    before = s.lives(mons)
    s.cast_until("f2", mons, lambda m: s.hurt(m, before[m.uid]), tries=10, wait=2)
    return "a physical immune lost life (before the fix no EType: 0 damage)"


def _slowest(s, mons: list[su.Unit], seconds: float, state: int | None = None) -> int:
    """The lowest speed stat seen on them, only while in the state if one is given. The monster's own running raises the stat (a zombie has
    75, 175 running, 195 fleeing), so one reading says nothing; an aura's change moves the lowest too."""
    seen: list[int] = []

    def step():
        for m in mons:
            if (got := su.stats(s.probe.read, m)) and (state is None or s.has(m, state)):
                seen.append(got.get(VELOCITY, 0))
    s.until(lambda: False, seconds, step)
    assert seen, "no speed was read"
    return min(seen)


def _grim_ward(s):
    corpse = s.spawn("zombie1", 1, f"cheat monster player dead {s.rows['zombie1']}", dead=True)[0]
    mons = s.spawn("zombie1", 4)
    before, speed = {m.uid: s.read(m) for m in mons}, _slowest(s, mons, 3)
    hit = None
    for _ in range(4):
        s.do("cheat setmana 500")
        s.cast("f3", corpse)
        if s.until(lambda: any(s.has(m, TERROR) for m in mons), 3):
            hit = next((m for m in mons if s.has(m, TERROR)), None)
            break
    assert hit, "no monster beside the ward is in terror"
    time.sleep(0.2)
    after = s.read(hit)
    assert s.has(hit, TERROR), "the terror ended before its stats were read"
    speed = _slowest(s, mons, 3, TERROR) - speed
    s.shot("grim-ward")
    resist = after.get(DAMAGE_RES, 0) - before[hit.uid].get(DAMAGE_RES, 0)
    return f"terror; {sb.expect('grim-ward-resist', resist)}; {sb.expect('grim-ward-speed', speed)}"


def _battle_command(s):
    """Last: it raises every skill."""
    s.cast("f4")
    s.until(lambda: s.stat(s.me(), ALL_SKILLS) > 0, 3)
    return sb.expect("battle-command", s.stat(s.me(), ALL_SKILLS))


@check("skills-barbarian", tags=["skill-batch", "game"])
def skills_barbarian(ctx):
    """Stun, Berserk on an immune, Grim Ward, Battle Command."""
    return _run(ctx, "barbarian", {"Stun": 20, "Berserk": 20, "Grim Ward": 20, "Battle Command": 1},
                (_stun, _berserk, _grim_ward, _battle_command))


# ---------------------------------------------------------------- Druid

def _raven(s):
    """One raven's hits that took life, until it leaves. It casts its attack without an attack animation, so life is what shows it."""
    mons = s.spawn("zombie4", 5)
    s.cast("f1")
    assert s.until(lambda: s.alive("druidhawk"), 4), "no raven was made"
    raven = s.alive("druidhawk")[0]
    samples: dict[int, list[tuple[float, int]]] = {m.uid: [] for m in mons}

    def step():
        for m in mons:
            if value := s.life(m):
                samples[m.uid].append((time.monotonic(), value))
    left = s.until(lambda: raven.uid not in {u.uid for u in s.alive("druidhawk")}, 90, step)
    hits = sum(len(sb.drops(v)) for v in samples.values())
    assert 3 < hits <= 12, f"{hits} hits by one raven, 1.09d's makes 12 attacks at level 1 and some miss (before the fix 3)"
    return f"{hits} hits of 12 attacks by one raven, {'then it left' if left else 'still out after 90 s'} (before the fix at most 3)"


def _spirit(key: str, *wants: tuple[str, int]):
    def row(s):
        base = [s.stat(s.me(), stat) for _row, stat in wants]
        s.do("cheat setmana 500")
        s.cast(key)
        s.until(lambda: s.stat(s.me(), wants[0][1]) != base[0], 8)
        time.sleep(0.3)
        return "; ".join(sb.expect(name, s.stat(s.me(), stat) - b) for (name, stat), b in zip(wants, base))
    return row


_oak_sage = _spirit("f2", ("oak-sage", MAXHP_PCT))
_wolverine = _spirit("f3", ("wolverine-rating", TOHIT_PCT), ("wolverine-damage", DAMAGE_PCT))
_barbs = _spirit("f4", ("barbs", THORNS_PCT))
_oak_sage.__name__, _wolverine.__name__, _barbs.__name__ = "oak-sage", "wolverine", "spirit-of-barbs"


def _pet(s, key: str, pet: str) -> su.Unit:
    s.do("cheat setmana 500")
    s.cast(key)
    assert s.until(lambda: s.alive(pet), 4), f"no {pet} was made"
    time.sleep(0.5)
    return s.alive(pet)[0]


def _starts_at(s, key: str, mana: int, missile: int, before: int) -> str:
    """The skill starts with exactly that much mana; `god` would make it free, and a small pool hardly refills."""
    s.do("cheat god 0", "cheat invincible 1", "cheat stat maxmana,10")
    try:
        for _ in range(3):
            s.do("cheat stat mana,1")
            assert not s.missiles(missile, 1.5, lambda: s.cast(key)), "it starts at 1 mana too: mana is still free"
            s.do(f"cheat stat mana,{mana}")
            now = s.stat(s.me(), MANA) / 256
            assert mana <= now < before, f"{now:.1f} mana before the cast, set to {mana}"
            if s.missiles(missile, 1.5, lambda: s.cast(key)):
                return f"starts at {mana} mana (before the fix it needed {before})"
        raise AssertionError(f"did not start at {mana} mana (before the fix it needed {before})")
    finally:
        s.do("cheat god 1", "cheat setmaxmana 500")


def _arctic_blast(s):
    return _starts_at(s, "f5", 4, ARCTIC, 6)


@check("skills-druid", tags=["skill-batch", "game"])
def skills_druid(ctx):
    """Raven's attacks, the three spirits, Arctic Blast's mana."""
    return _run(ctx, "druid", {"Raven": 1, "Oak Sage": 1, "Heart of Wolverine": 1, "Spirit of Barbs": 1, "Arctic Blast": 1},
                (_raven, _oak_sage, _wolverine, _barbs, _arctic_blast))


# ---------------------------------------------------------------- Assassin

def _charge_time(s, key: str, state: int, before: str) -> tuple[float, int]:
    """One charging hit: how long the charge state lasts and the attack rating bonus it gives."""
    mons = s.spawn("zombie1", 3)
    me = s.me()
    s.cast_until(key, mons, lambda _m: s.has(me, state), tries=8)
    start, bonus = time.monotonic(), s.stat(me, CHARGE_TOHIT)
    assert s.until(lambda: s.lacks(me, state), 18), f"the charge is still on after 18 s, 1.09d has 9 (before the fix {before})"
    lasted = time.monotonic() - start
    assert 8 <= lasted <= 10, f"the charge lasted {lasted:.1f} s, 1.09d has 9 (before the fix {before})"
    return lasted, bonus


def _cobra_strike(s):
    lasted, bonus = _charge_time(s, "f1", COBRA, "Param3 0, no time")
    assert bonus > 0, "no attack rating while charged (before the fix 0)"
    return f"the charge lasts {lasted:.1f} s and gives {bonus} attack rating (before the fix no time, 0)"


def _royal_strike(s):
    return f"the charge lasts {_charge_time(s, 'f2', ROYAL, '15')[0]:.1f} s (before the fix 15)"


def _charges_released(s):
    mons, me = s.spawn("zombie1", 3), s.me()
    values, times = [0], [time.monotonic()]

    def step():
        if s.lacks(me, COBRA):
            now = 0
        elif not (now := su.stats(s.probe.read, me).get(CHARGE_COBRA, 0)):
            return  # not readable just now: no evidence of either
        if now != values[-1]:
            values.append(now)
            times.append(time.monotonic())
    for n in range(14):
        s.do("cheat setmana 500")
        s.cast("f1", mons[n % 3])
        s.until(lambda: len(set(values) - {0}) >= 3, 1.2, step)
        if len(set(values) - {0}) >= 3:
            break
    built = len(values)
    for n in range(4):  # an attack may miss
        s.cast("f1", mons[n % 3], button="left")
        if s.until(lambda: len(values) > built, 1.2, step):
            break
    return sb.released(values, times[-1] - times[built - 1])


def _bolt_sentry(s):
    mons = s.spawn("zombie1", 4)
    seen = s.missiles(SENTRY_BOLT, 8, lambda: s.cast("f3", mons[0]))
    sizes = burst_sizes({u: t[0] for u, t in seen.items()})
    return sb.expect("sentry-bolts", max(set(sizes), key=sizes.count, default=0)) + f" a shot, {len(sizes)} shots"


def _mind_blast(s):
    s.cast_until("f4", s.spawn("zombie1", 6), lambda m: s.has(m, STUNNED))
    return "a target is stunned (before the fix no EType: never)"


def _blade_sentinel(s):
    """#294: a real cast. Only the blade can hurt the monsters: the character does nothing else."""
    mons = s.spawn("zombie1", 4)
    before = s.lives(mons)
    seen = s.missiles(CREEPER_BLADE, 1.0, lambda: s.cast("f5", mons[0]))
    s.shot("blade-sentinel")
    assert seen, "no blade missile (without Skill1 on bladecreeper the cast vanished)"
    assert s.until(lambda: any(s.hurt(m, before[m.uid]) for m in mons), 4), "the blade hurt no monster"
    return "the blade is out and hurts monsters"


@check("skills-assassin", tags=["skill-batch", "game"])
def skills_assassin(ctx):
    """Charge time and release, the bolt sentry, Mind Blast; Blade Sentinel (#294)."""
    return _run(ctx, "assassin", {"Cobra Strike": 1, "Royal Strike": 1, "Charged Bolt Sentry": 1, "Mind Blast": 20, "Blade Sentinel": 20},
                (_cobra_strike, _royal_strike, _charges_released, _mind_blast, _blade_sentinel, _bolt_sentry))
