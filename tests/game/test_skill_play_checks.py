"""The rows of skill_play_checks.py against test_skill_batch_checks.py's made-up game: each passes on 1.09d's play and fails on the build's
before the fix. Skipped without the toolkit."""
import unittest

import test_skill_batch_checks as base

if base.c:
    import skill_play_checks as p

    base.ROWS.update({"dopplezon": 356, "firegolem": 292, "bloodgolem": 290, "claygolem": 289, "spiritwolf": 420, "oaksage": 424})


@unittest.skipIf(base.c is None, "toolkit not found")
class PlayTest(unittest.TestCase):
    setUp, fails, monsters = base.RowTest.setUp, base.RowTest.fails, base.RowTest.monsters

    def test_weapon_hit(self):
        def hit(life):
            def cast(key, at):
                at.stats[base.c.LIFE] -= life
            self.w.on_cast = cast
        hit(12 << 8)
        self.assertIn("took 12 life", p._weapon_hit(self.s, 12))
        hit(1)
        self.fails(lambda s: p._weapon_hit(s, 12), "did not take effect")

    def test_weapon_hit_that_kills(self):
        def kill(key, at):
            at.mode, at.stats = 12, {7: 1000 << 8}
        self.w.on_cast = kill
        self.assertIn("a hit took", p._weapon_hit(self.s, 12))

    def summon(self, pet, stats):
        self.w.on_cast = lambda key, at: self.w.add(90, 1, base.ROWS[pet], stats)

    def test_decoy(self):
        self.summon("dopplezon", {p.MAX_LIFE: 5000 << 8})
        self.assertIn("decoy-life 100", p._decoy(self.s))
        self.summon("dopplezon", {p.MAX_LIFE: 2500 << 8})
        self.fails(p._decoy, "before the fix")

    def test_fire_golem(self):
        self.summon("firegolem", {p.MIN_DAMAGE: 76, p.MAX_DAMAGE: 206})
        self.assertIn("76-206", p._fire_golem(self.s))
        self.summon("firegolem", {base.c.LIFE: 256})
        self.fails(p._fire_golem, "0-0 damage")

    def test_one_of_three(self):
        me, states = self.w.units[base.ME], {"f1": p.VENOM, "f2": p.BURST, "f3": p.FADE}
        self.w.on_cast = lambda key, at: (me.states.clear(), me.states.add(states[key]))
        self.assertIn("end each other", p._one_of_three(self.s))
        me.states.clear()
        self.w.on_cast = lambda key, at: me.states.add(states[key])
        self.fails(p._one_of_three, "stayed beside")

    def double_swing(self, bonus):
        me = self.w.units[base.ME]
        me.stats[p.ATTACK_RATE] = 100

        def cast(key, at):
            me.mode, me.stats[p.ATTACK_RATE] = p.SEQUENCE, 100 + bonus
        self.w.on_cast, p._wield = cast, lambda s, *codes: None

    def test_double_swing(self):
        self.addCleanup(setattr, p, "_wield", p._wield)
        self.double_swing(50)
        self.assertIn("double-swing 50", p._double_swing(self.s))
        self.double_swing(0)
        self.w.units[base.ME].mode = 1
        self.fails(p._double_swing, "before the fix")

    def trail(self, times):
        self.addCleanup(setattr, p, "_wield", p._wield)
        p._wield = lambda s, *codes: None
        self.s.missiles = lambda row, seconds, act: {i: (t, t + 2) for i, t in enumerate(times)}

    def test_plague_javelin(self):
        self.trail([0.0, 0.1, 0.2, 0.3, 0.4])
        spawn = self.s.spawn

        def poisoned(*a):
            mons = spawn(*a)
            before = self.s.lives

            def lives(units):
                got = before(units)
                self.w.units[mons[0].uid].states.add(p.POISON)
                self.w.units[mons[0].uid].stats[base.c.LIFE] -= 256
                return got
            self.s.lives = lives
            return mons
        self.s.spawn = poisoned
        self.assertIn("5 clouds", p._plague_javelin(self.s))

    def test_plague_javelin_impact_only(self):
        self.trail([0.6] * 8)
        self.fails(p._plague_javelin, "no trail")
        self.trail([])
        self.fails(p._plague_javelin, "no cloud")

    def arrow(self, low, high):
        self.addCleanup(setattr, p, "_wield", p._wield)
        p._wield = lambda s, *codes: None
        me = self.w.units[base.ME]
        for uid in [u.uid for u in self.w.units.values() if u.kind == base.su.MISSILE]:
            del self.w.units[uid]

        def act(key, at):
            if key == "f1":
                me.states.add(p.ENCHANT)
                me.stats.update({p.FIRE_MIN: 78, p.FIRE_MAX: 80})
            elif key == "left":
                self.w.add(max(self.w.units) + 1, base.su.MISSILE, p.ARROW, {p.FIRE_MIN: low << 8, p.FIRE_MAX: high << 8})
        self.w.on_cast = act

    def test_enchant_arrow(self):
        self.arrow(26, 26)
        self.assertIn("26-26 fire damage of Enchant's 78-80", p._enchant_arrow(self.s))
        for damage in ((78, 80), (0, 0), (26, 27)):
            self.arrow(*damage)
            self.fails(p._enchant_arrow, "not a third")

    def test_enchant_arrow_needs_enchant_and_an_arrow(self):
        self.arrow(26, 26)
        act, self.w.on_cast = self.w.on_cast, lambda key, at: None
        self.fails(p._enchant_arrow, "Enchant is not up")
        self.w.on_cast = lambda key, at: key == "f1" and act(key, at)
        self.fails(p._enchant_arrow, "no arrow was seen")

    def pets(self, **stats):
        """F-keys in the order of the row's own casts make these pets: (defense, percent, level, attack rating)."""
        made = iter(stats.items())

        def cast(key, at):
            pet, values = next(made)
            self.w.add(max(self.w.units) + 1, 1, base.ROWS[pet], dict(zip((p.DEFENSE, p.DEFENSE_PCT, p.LEVEL, p.RATING), values)))
        self.w.on_cast = cast

    def test_own_defense(self):
        clay, fire, wolf, sage = (23, 0, 94, 4150), (188, 0, 94, 3750), (67, 380, 99, 4180), (49, 0, 99, 3940)
        for row, first, second in ((p._golem_defense, ("claygolem", clay), ("firegolem", fire)), (p._druid_defense, ("spiritwolf", wolf), ("oaksage", sage))):
            for change, why in (((0, 0, 0, 0), None), ((1810, 0, 0, 0), "before the fix"), ((0, 0, 1, 0), "level"), ((0, 0, 0, -3750), "attack rating")):
                self.setUp()
                self.pets(**{first[0]: first[1], second[0]: tuple(a + b for a, b in zip(second[1], change))})
                if why:
                    self.fails(row, why)
                else:
                    self.assertIn(f"{second[0]} {second[1][0]} defense", row(self.s))

    def losing(self, *steps):
        """Each read of a unit's life takes its next step off, in 1/256; the steps repeat."""
        n = [0]
        life = {90: 1 << 20, base.ME: 1 << 20}

        def read(unit):
            golem, owner = steps[n[0] // 2 % len(steps)]
            n[0] += 1
            life[unit.uid] -= golem if unit.uid == 90 else owner
            return life[unit.uid]
        self.s.life = read

    def test_blood_golem(self):
        self.summon("bloodgolem", {base.c.LIFE: 100 << 8})
        self.losing((0, 0), (0, 12544), (13645, 1510), (0, 0))  # a direct hit, then the sharing seen in the game
        self.assertIn("lost 53.3 life and the Necromancer 5.9", p._blood_golem(self.s))
        for steps in ([(0, 0), (13645, 0)], [(0, 0), (0, 1510)], [(0, 0), (13645, 12544)]):  # not shared; only the owner; a monster's own hit
            self.losing(*steps)
            self.fails(p._blood_golem, "nothing was shared")

    def test_fire_absorb(self):
        base.ROWS["fallenshaman5"] = 62
        self.summon("firegolem", {base.c.LIFE: 100 << 8})
        self.losing((2560, 0), (-1800, 0))
        self.assertIn("healed the golem by 7", p._fire_absorb(self.s))
        self.losing((2560, 0), (-200, 0))  # wounds and regeneration
        self.fails(p._fire_absorb, "no fire bolt healed")


if __name__ == "__main__":
    unittest.main()
