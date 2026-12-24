"""Game checks for the player skills fixed under #354 (#355, #359, #363, #374, #375, #378 Raven, #382): one check per class, each with one
new character and one game in Hell. A row passes only on 1.09d's value; skill_batch.py holds that value beside the one before the fix.

Run in a slot you locked, on a fresh build with the merge (README.md "Game checks"); a check takes about 6 minutes:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module skill_batch_checks run skill-batch --slot N
or one class: `run skills-necromancer`. Start with that one: it uses every kind of read (monsters, corpses, pets, missiles, states) and aiming,
so a wrong layout shows there first. The rows do not stop each other: the result lists them all, and the check fails if one failed.

Each check makes the character, sets it to level 99, writes the skill levels and F1-F8 into the save, and enters Hell. Nothing is traced: stats, states,
life, pets and missiles are read from the server's own units (server_units.py, read-only). Each session first sets a stat and reads it
back; when that fails the layout is wrong and the whole check fails. Every row moves to another Act 1 area, so earlier monsters are away.

The Duriel (Amazon) and Blade Sentinel (Assassin)
rows are #294's: Duriel's aura and the blade's damage. Shots a person has to look at are listed in LOOK.
"""
import os
import subprocess
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit import saves  # noqa: E402
from modkit.tsv import Table  # noqa: E402

import lod_checks  # noqa: E402
import server_units as su  # noqa: E402
import skill_batch as sb  # noqa: E402
from ai_harness import DIFF_BUTTON, ROOT, STATS  # noqa: E402
from block_modes_checks import SORC_PORTRAIT  # noqa: E402
from curse_immune_checks import NECRO, PALADIN, _skill_row  # noqa: E402
from dual_wield_checks import FIRST_CELL  # noqa: E402
from interrupt_checks import JAB, KICK  # noqa: E402
from menu_layout import CLASSES, PLAY  # noqa: E402
from pets_checks import DRUID, DRUID_PORTRAIT, HOTKEYS, _monstats_rows  # noqa: E402
from skeleton_checks import save_edit  # noqa: E402
from unit_probe import DEFAULT_LAYOUT, UnitProbe, aim, burst_sizes  # noqa: E402

AREAS = (2, 3, 4, 5, 6, 7)  # Blood Moor to Tamoe Highland
SAMPLE = 0.02  # seconds between two reads

# itemstatcost ids
STRENGTH, LIFE, MAX_LIFE, MANA, LEVEL, TOHIT, DAMAGE_PCT, ARMOR, DAMAGE_RES = 0, 6, 7, 8, 12, 19, 25, 31, 36
FIRE_RES, MAX_FIRE_RES, LIGHT_RES, COLD_RES, POISON_RES, LIGHT_MAX, VELOCITY, ATTACK_RATE = 39, 40, 41, 43, 45, 51, 67, 68
ARMOR_PCT, MAXHP_PCT, TOHIT_PCT, ALL_SKILLS, THORNS_PCT, SLOW_MISSILES, SKILL_ARMOR_PCT = 16, 76, 119, 127, 131, 161, 171
CHARGE_COBRA, CHARGE_TOHIT, MASTERY_TH, MASTERY_DMG = 319, 325, 342, 343
# states.txt rows
FREEZE, COLD, INNER_SIGHT, WEAKEN, STUNNED, TAUNT, HOLY_WIND, TERROR, DECREPIFY, SLOWED = 1, 11, 17, 19, 21, 27, 43, 56, 60, 87
MEDITATION, COBRA, ROYAL, CLOAKED = 48, 123, 124, 156
# missiles.txt rows
CHARGED_BOLT, BLAZE, MAGE_SHOTS, MULTI_ARROW, CREEPER_BLADE, ARCTIC, SENTRY_BOLT, FRAGMENT = 56, 67, range(208, 212), 213, 392, 459, 495, 506

LOOK = {  # shot name -> what a person should see on it
    "multiple-shot": "a wide fan of 31 arrows from one shot",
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
        mine = [u for u in self.units(su.PLAYER).values() if u.cls == self.class_id]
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
        """The new units of that class; `command` (run `count` times) in place of mspawn."""
        cls, before = self.rows[monster.lower()], set(self.units(su.MONSTER))
        for cmd in [command] * count if command else [f"cheat mspawn {monster},{count}"]:
            self.do(cmd)

        def new() -> list[su.Unit]:
            return [u for u in self.units(su.MONSTER).values() if u.uid not in before and u.cls == cls and (u.mode in su.DEAD) == dead]
        self.until(lambda: len(new()) >= count, 4)
        found = new()
        assert found, f"no {monster} appeared"
        return found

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


def _edit_save(ctx, char: str, class_id: int, skills: dict[str, int]) -> None:
    """With the game closed: level 99, the skill levels, the first eight on F1-F8, Hell open."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{char}.d2s"
    toolkit = Path(game_checks.__file__).resolve().parents[1]
    subprocess.run([sys.executable, "-m", "modkit", "save-set", "--extended", "--project", str(ROOT), str(path), *STATS], cwd=toolkit, check=True)
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)
    assert s.data[0x18] == class_id, f"{char} is class {s.data[0x18]}, want {class_id}"
    for i, (name, level) in enumerate(skills.items()):
        skill_id, slot = _skill_row(ctx, name)
        s.set_class_skill(slot, level)
        if i < 8:
            s.data[HOTKEYS + 4 * i:HOTKEYS + 4 * i + 4] = skill_id.to_bytes(4, "little")
    s.save()
    save_edit.unlock_difficulties(path)


def _run(ctx, char: str, class_name: str, portrait, class_id: int, skills: dict[str, int], rows) -> str:
    ctx.ensure_running()
    ctx.log(lod_checks.create_save_reload(ctx, char, class_name, class_pos=portrait, class_id=class_id))
    ctx.game.stop()
    _edit_save(ctx, char, class_id, skills)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(12)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*DIFF_BUTTON["hell"])
    time.sleep(16)
    ctx.shot(f"entered-{class_name}")
    done: list[tuple[str, str, str]] = []
    try:
        with UnitProbe.for_slot(ctx.cfg, ctx.slot, layout=DEFAULT_LAYOUT) as probe:
            s = Session(ctx, probe, class_id)
            s.do("debug_mode", "cheat god 1", "cheat setmaxmana 500", "cheat stat tohit,100000")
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
    finally:
        ctx.game.stop()
    return sb.summary(done)


# ---------------------------------------------------------------- Amazon: F1 Inner Sight, F2 Slow Missiles, F3 Multiple Shot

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


def _multiple_shot(s):
    s.do("cheat clearinventory", "cheat stat dexterity,500", "cheat itemspawnlevel 1")
    for code in ("sbw", "aqv"):  # each lands in the empty grid's first column; shift-click wears it
        s.do(f"cheat spawn {code},inv 0", "cheat idall")
        s.game.key("i")
        time.sleep(1)
        s.game.click(*FIRST_CELL, mods=("shift",))
        time.sleep(0.8)
        s.ctx.shot(f"wearing-{code}")
        s.game.key("i")
        time.sleep(0.8)
    s.do("cheat quantity 500", "cheat stat item_allskills,10")
    try:
        seen = s.missiles(MULTI_ARROW, 1.0, lambda: s.cast("f3"))
        s.cast("f3")
        s.shot("multiple-shot")
    finally:
        s.do("cheat stat item_allskills,0")
    return sb.expect("multiple-shot", max(burst_sizes({u: t[0] for u, t in seen.items()}), default=0))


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
    """Inner Sight, Slow Missiles, Multiple Shot; Duriel's aura."""
    return _run(ctx, "batchama", "amazon", JAB["pos"], 0, {"Inner Sight": 20, "Slow Missiles": 1, "Multiple Shot": 20},
                (_inner_sight, _slow_missiles, _multiple_shot, _duriel))


# ---------------------------------------------------------------- Sorceress

def _charged_bolt(s):
    s.do("cheat stat item_allskills,10")
    try:
        seen = s.missiles(CHARGED_BOLT, 1.0, lambda: s.cast("f1"))
    finally:
        s.do("cheat stat item_allskills,0")
    return sb.expect("charged-bolt", max(burst_sizes({u: t[0] for u, t in seen.items()}), default=0))


def _ice_blast(s):
    s.cast_until("f2", s.spawn("zombie4", 4), lambda m: s.has(m, FREEZE))
    return "the target is frozen (before the fix ELen 0: never)"


def _hurt_by_one_cast(s, key: str, monster: str, want: int) -> int:
    """The most monsters of a pack that one cast hurt, over a few casts."""
    best = 0
    for _ in range(4):
        pack = s.spawn(monster, 6)
        s.do("cheat setmana 500")
        before = s.lives(pack)
        s.cast(key, pack[0])
        s.until(lambda: sum(s.hurt(m, before[m.uid]) for m in pack) >= want, 2)
        best = max(best, sum(s.hurt(m, before[m.uid]) for m in pack))
        if best >= want:
            break
    return best


def _chain_lightning(s):
    got = _hurt_by_one_cast(s, "f3", "zombie4", 3)
    assert got >= 3, f"one bolt hurt {got} of 6, want 3 or more (before the fix no jump: 1)"
    return f"one bolt hurt {got} (before the fix 1)"


def _fire_ball(s):
    got = _hurt_by_one_cast(s, "f4", "zombie1", 2)
    assert got >= 2, f"one ball hurt {got} of 6, want 2 or more (before the fix radius 0: 1)"
    return f"one ball hurt {got} (before the fix 1)"


def _static_field(s):
    immune, control = s.spawn("zombie2", 2), s.spawn("zombie4", 2)
    before = s.lives(immune + control)
    s.cast_until("f6", control, lambda m: s.hurt(m, before[m.uid]))
    time.sleep(0.5)
    after = {m.uid: s.stat(m, LIFE) for m in immune}
    hurt = [uid for uid, value in after.items() if value < before[uid]]
    assert not hurt, f"Static Field hurt {len(hurt)} of {len(immune)} lightning immunes, 1.09d none (before the fix, without EType, all)"
    return f"{len(immune)} lightning immunes unhurt, the control hurt (before the fix both)"


def _blaze(s):
    s.cast("f7")
    time.sleep(0.8)
    s.game.click(0.3, 0.45)
    seen = s.missiles(BLAZE, 12, lambda: s.game.click(0.3, 0.45))
    longest = max((b - a for a, b in seen.values()), default=0)
    assert longest >= 8, f"{len(seen)} flames, the longest seen for {longest:.1f} s; 1.09d's last 23.6 s at level 20 (before the fix 3.6)"
    return f"a flame lasts over {longest:.1f} s at level 20 (before the fix 3.6)"


def _chill(s):
    return sb.expect("chill", s.state_change("f8", "fallen1", COLD, VELOCITY)[0])


def _unique_life(s):
    """#382. minion1's rolls are close together, so x2 for a minion never overlaps the old x1.5."""
    low, high = 1974, 2467  # monstats MinHP(H), MaxHP(H) of minion1
    lives: dict[str, list[int]] = {}
    row = s.rows["minion1"]
    for _ in range(2):  # the second round with the champion toggle flipped; the flags say what came
        for u in s.spawn("minion1", 4, f"cheat monster player unique:{row}"):
            lives.setdefault(sb.kind(su.types(s.probe.read, u)), []).append(s.stat(u, MAX_LIFE) >> 8)
        s.do("cheat champions")
        s.fresh()
    return "; ".join(sb.life(k, lives.get(k, []), low, high) for k in sb.LIFE)


def _thunder_storm(s):
    """Last: the storm goes on striking for minutes."""
    mons = s.spawn("zombie4", 5)
    s.cast("f5")
    strikes = sum(len(sb.drops(v)) for v in s.watch(mons, 15).values())
    assert strikes >= 3, f"{strikes} strikes in 15 s after one cast, want 3 or more (before the fix, periodic 0, they stop)"
    return f"{strikes} strikes in 15 s (before the fix they stop)"


@check("skills-sorceress", tags=["skill-batch", "game"])
def skills_sorceress(ctx):
    """Bolt count, freeze, chain, splash, immunes, flame time, chill, the storm; unique, champion and minion life."""
    return _run(ctx, "batchsor", "sorceress", SORC_PORTRAIT, 1,
                {"Charged Bolt": 20, "Ice Blast": 20, "Chain Lightning": 1, "Fire Ball": 1, "Thunder Storm": 20, "Static Field": 20,
                 "Blaze": 20, "Ice Bolt": 1},
                (_charged_bolt, _ice_blast, _chain_lightning, _fire_ball, _static_field, _blaze, _chill, _unique_life, _thunder_storm))


# ---------------------------------------------------------------- Necromancer: F1 skeletons, F2 mages, F3 Weaken, F4 Decrepify, F5 Clay Golem

def _raise(s, key: str, pet: str) -> tuple[int, int]:
    """Raises from corpses until two more than the cap were made; (most alive at once, made in all)."""
    made: set[int] = set()
    most = 0
    want = sb.EXPECT["skeletons"][0]
    corpse = f"cheat monster player dead {s.rows['zombie1']}"
    for _ in range(24):
        s.do("cheat setmana 500")
        s.cast(key, s.spawn("zombie1", 1, corpse, dead=True)[0])
        time.sleep(1.2)
        now = s.alive(pet)
        made |= {u.uid for u in now}
        most = max(most, len(now))
        if len(made) >= want + 2:
            break
    assert len(made) > most, f"{len(made)} {pet} made, never one over the cap: the corpses were not used"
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


def _decrepify(s):
    speed, rate = s.state_change("f4", "zombie1", DECREPIFY, VELOCITY, ATTACK_RATE)
    assert speed == -50, f"Decrepify changed the speed by {speed}, both builds have -50"
    return sb.expect("decrepify-attack-rate", rate)


def _golem_mastery(s):
    lives = []
    for level in (1, 20):
        s.do(f"cheat sklvl Golem Mastery,{level}", "cheat setmana 500")
        old = {u.uid for u in s.alive("claygolem")}
        s.cast("f5")
        assert s.until(lambda: any(u.uid not in old for u in s.alive("claygolem")), 4), "no Clay Golem was made"
        time.sleep(0.5)
        lives.append(s.stat(next(u for u in s.alive("claygolem") if u.uid not in old), MAX_LIFE) >> 8)
    ratio = lives[1] / lives[0]
    assert 3.8 <= ratio <= 4.5, f"golem life {lives[0]} at mastery 1, {lives[1]} at 20 (x{ratio:.2f}); 1.09d x4.17, before the fix x1"
    return f"golem life {lives[0]} at mastery 1, {lives[1]} at 20 (x{ratio:.2f}, before the fix x1)"


@check("skills-necromancer", tags=["skill-batch", "game"])
def skills_necromancer(ctx):
    """Skeleton and mage caps, mage shots, skeleton speed, Weaken, Decrepify, Golem Mastery."""
    return _run(ctx, "batchnec", "necromancer", NECRO[2], NECRO[3],
                {"Raise Skeleton": 10, "Raise Skeletal Mage": 10, "Weaken": 20, "Decrepify": 20, "Clay Golem": 1, "Golem Mastery": 1},
                (_weaken, _decrepify, _golem_mastery, _skeletons, _mages))


# ---------------------------------------------------------------- Paladin: F1 Holy Shock, F2 Prayer, F3 Resist Fire, F4 Holy Fire, F5 Meditation

def _holy_shock(s):
    base = s.stat(s.me(), LIGHT_MAX)
    s.game.key("f1")
    s.until(lambda: s.stat(s.me(), LIGHT_MAX) != base, 6)
    s.game.key("a")
    time.sleep(1)
    s.shot("holy-shock")
    s.game.key("a")
    return sb.expect("holy-shock", s.stat(s.me(), LIGHT_MAX) - base)


def _meditation(s) -> None:
    """Meditation is the running aura: nothing else pulses after this."""
    s.game.key("f5")
    assert s.until(lambda: s.has(s.me(), MEDITATION), 4), "Meditation did not start"
    time.sleep(3.2)  # the last aura's pulse is over
    assert s.has(s.me(), MEDITATION), "Meditation did not stay on"


def _prayer(s):
    s.do("cheat stat maxhp,5000", "cheat stat hitpoints,500")
    gains = {}
    for name in ("Meditation", "Prayer"):
        if name == "Meditation":
            _meditation(s)
        else:
            s.game.key("f2")
        me = s.me()
        samples = s.watch([me], 11)[me.uid]
        assert samples and samples[-1][0] - samples[0][0] > 10, f"{name}: {len(samples)} life samples do not cover the 11 s"
        gains[name] = [g >> 8 for g in sb.rises(samples) if g >= 256]
        assert name != "Meditation" or s.has(s.me(), MEDITATION), "Meditation did not stay on"
    assert not gains["Meditation"], f"Meditation healed {gains['Meditation']}, 1.09d heals nothing (before the fix Prayer's amount)"
    assert len(gains["Prayer"]) >= 3, f"{len(gains['Prayer'])} heals in 11 s of Prayer: {gains['Prayer']}, want 3 (before the fix 0)"
    return sb.expect("prayer-pulse", sorted(gains["Prayer"])[len(gains["Prayer"]) // 2]) + "; Meditation heals nothing"


def _resist_fire(s):
    _meditation(s)
    before = s.read(s.me())
    fire, top = before.get(FIRE_RES, 0), before.get(MAX_FIRE_RES, 0)
    s.game.key("f3")
    assert s.until(lambda: s.stat(s.me(), FIRE_RES) > fire, 6), "Resist Fire did not raise the fire resist"
    after = s.read(s.me())  # one read: the aura is on in it, and the maximum is from the same moment
    assert after.get(FIRE_RES, 0) > fire, "Resist Fire ended before it was read"
    return sb.expect("resist-fire-max", after.get(MAX_FIRE_RES, 0) - top) + f", fire resist +{after.get(FIRE_RES, 0) - fire}"


def _holy_fire(s):
    _meditation(s)
    mons = s.spawn("zombie1", 3)
    s.game.key("f4")
    times = [sb.drops(v) for v in s.watch(mons, 20).values()]
    return sb.pulse(max(times, key=len))


@check("skills-paladin", tags=["skill-batch", "game"])
def skills_paladin(ctx):
    """Holy Shock's damage, Prayer and Meditation, Resist Fire's maximum, the aura pulse."""
    return _run(ctx, "batchpal", "paladin", PALADIN[2], PALADIN[3],
                {"Holy Shock": 20, "Prayer": 20, "Resist Fire": 20, "Holy Fire": 1, "Meditation": 20},
                (_holy_shock, _prayer, _resist_fire, _holy_fire))


# ---------------------------------------------------------------- Barbarian: F1 Stun, F2 Berserk, F3 Taunt, F4 Grim Ward, F5 Battle Command

def _axe_mastery(s):
    """The starting axe is in the hand."""
    return sb.expect("axe-mastery", s.stat(s.me(), MASTERY_TH)) + "; " + sb.expect("axe-mastery", s.stat(s.me(), MASTERY_DMG))


def _stun(s):
    s.cast_until("f1", s.spawn("zombie1", 3), lambda m: s.has(m, STUNNED), tries=8, wait=2)
    return "the target is stunned (before the fix no EType and ELen 0: never)"


def _berserk(s):
    mons = s.spawn("wraith1", 3)
    before = s.lives(mons)
    s.cast_until("f2", mons, lambda m: s.hurt(m, before[m.uid]), tries=10, wait=2)
    return "a physical immune lost life (before the fix no EType: 0 damage)"


def _taunt(s):
    flat, percent = s.state_change("f3", "zombie1", TAUNT, TOHIT, TOHIT_PCT)
    assert flat < 0, f"Taunt changed the attack rating by {flat}, want less"
    return sb.expect("taunt-tohit-percent", percent) + f", attack rating {flat}"


def _grim_ward(s):
    corpse = s.spawn("zombie1", 1, f"cheat monster player dead {s.rows['zombie1']}", dead=True)[0]
    mons = s.spawn("zombie1", 4)
    before = {m.uid: s.read(m) for m in mons}
    hit = None
    for _ in range(4):
        s.do("cheat setmana 500")
        s.cast("f4", corpse)
        if s.until(lambda: any(s.has(m, TERROR) for m in mons), 3):
            hit = next((m for m in mons if s.has(m, TERROR)), None)
            break
    assert hit, "no monster beside the ward is in terror"
    after = s.read(hit)
    assert s.has(hit, TERROR), "the terror ended before its stats were read"
    s.shot("grim-ward")
    return "terror; " + "; ".join(sb.expect(row, after.get(i, 0) - before[hit.uid].get(i, 0))
                                  for row, i in (("grim-ward-resist", DAMAGE_RES), ("grim-ward-speed", VELOCITY)))


def _battle_command(s):
    """Last: it raises every skill."""
    s.cast("f5")
    s.until(lambda: s.stat(s.me(), ALL_SKILLS) > 0, 3)
    return sb.expect("battle-command", s.stat(s.me(), ALL_SKILLS))


@check("skills-barbarian", tags=["skill-batch", "game"])
def skills_barbarian(ctx):
    """Axe Mastery, Stun, Berserk on an immune, Taunt, Grim Ward, Battle Command."""
    class_id, portrait = CLASSES["barbarian"]
    return _run(ctx, "batchbar", "barbarian", portrait, class_id,
                {"Stun": 20, "Berserk": 20, "Taunt": 20, "Grim Ward": 20, "Battle Command": 1, "Axe Mastery": 1},
                (_axe_mastery, _stun, _berserk, _taunt, _grim_ward, _battle_command))


# ---------------------------------------------------------------- Druid: F1 Raven, F2-F4 spirits, F5 Grizzly, F6 Spirit Wolf, F7 Arctic Blast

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


def _grizzly(s):
    bear = _pet(s, "f5", "druidbear")
    return sb.resists("bear-resist", [s.stat(bear, i) for i in (FIRE_RES, LIGHT_RES, COLD_RES, POISON_RES)])


def _spirit_wolf(s):
    return sb.expect("wolf-damage", s.stat(_pet(s, "f6", "spiritwolf"), DAMAGE_PCT))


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
    return _starts_at(s, "f7", 4, ARCTIC, 6)


@check("skills-druid", tags=["skill-batch", "game"])
def skills_druid(ctx):
    """Raven's attacks, the three spirits, the bear's resists, the wolf's damage, Arctic Blast's mana."""
    return _run(ctx, "batchdru", "druid", DRUID_PORTRAIT, DRUID,
                {"Raven": 1, "Oak Sage": 1, "Heart of Wolverine": 1, "Spirit of Barbs": 1, "Summon Grizzly": 20, "Summon Spirit Wolf": 1,
                 "Arctic Blast": 1},
                (_raven, _oak_sage, _wolverine, _barbs, _grizzly, _spirit_wolf, _arctic_blast))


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


def _shadow_warrior(s):
    warrior = _pet(s, "f3", "shadowwarrior")
    return sb.resists("shadow-resist", [s.stat(warrior, i) for i in (FIRE_RES, LIGHT_RES, COLD_RES, POISON_RES)], gear=True)


def _cloak_of_shadows(s):
    own = s.stat(s.me(), ARMOR_PCT)
    got = s.state_change("f4", "zombie1", CLOAKED, SKILL_ARMOR_PCT)[0]
    change = s.stat(s.me(), ARMOR_PCT) - own
    assert s.has(s.changed, CLOAKED), "the cloak ended before the own defense was read"
    return sb.expect("cloak", got) + "; " + sb.expect("cloak-own-defense", change)


def _bolt_sentry(s):
    mons = s.spawn("zombie1", 4)
    seen = s.missiles(SENTRY_BOLT, 8, lambda: s.cast("f5", mons[0]))
    sizes = burst_sizes({u: t[0] for u, t in seen.items()})
    return sb.expect("sentry-bolts", max(set(sizes), key=sizes.count, default=0)) + f" a shot, {len(sizes)} shots"


def _mind_blast(s):
    s.cast_until("f6", s.spawn("zombie1", 6), lambda m: s.has(m, STUNNED))
    return "a target is stunned (before the fix no EType: never)"


def _blade_fury(s):
    return _starts_at(s, "f7", 3, FRAGMENT, 6)


def _blade_sentinel(s):
    """#294: a real cast. Only the blade can hurt the monsters: the character does nothing else."""
    mons = s.spawn("zombie1", 4)
    before = s.lives(mons)
    seen = s.missiles(CREEPER_BLADE, 1.0, lambda: s.cast("f8", mons[0]))
    s.shot("blade-sentinel")
    assert seen, "no blade missile (without Skill1 on bladecreeper the cast vanished)"
    assert s.until(lambda: any(s.hurt(m, before[m.uid]) for m in mons), 4), "the blade hurt no monster"
    return "the blade is out and hurts monsters"


@check("skills-assassin", tags=["skill-batch", "game"])
def skills_assassin(ctx):
    """Charge time and release, the Shadow Warrior, Cloak of Shadows, the bolt sentry, Mind Blast, Blade Fury; Blade Sentinel (#294)."""
    return _run(ctx, "batchasn", "assassin", KICK["pos"], 6,
                {"Cobra Strike": 1, "Royal Strike": 1, "Shadow Warrior": 20, "Cloak of Shadows": 20, "Charged Bolt Sentry": 1, "Mind Blast": 20,
                 "Blade Fury": 1, "Blade Sentinel": 20},
                (_cobra_strike, _royal_strike, _charges_released, _cloak_of_shadows, _mind_blast, _blade_fury, _blade_sentinel, _bolt_sentry,
                 _shadow_warrior))
