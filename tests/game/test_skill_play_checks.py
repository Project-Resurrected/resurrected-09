"""The rows of skill_play_checks.py against test_skill_batch_checks.py's made-up game: each passes on 1.09d's play and fails on the build's
before the fix. Skipped without the toolkit."""
import unittest

import test_skill_batch_checks as base

if base.c:
    import skill_play_checks as p

    base.ROWS.update({"dopplezon": 356, "firegolem": 292, "bloodgolem": 290})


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

    def test_blood_golem(self):
        self.summon("bloodgolem", {base.c.LIFE: 100 << 8})
        falls, flat = [(0, 100), (1, 90)], [(0, 100), (1, 100)]
        for mine, its, why in ((falls, falls, None), (flat, falls, "nothing was shared"), (falls, flat, "proved nothing")):
            self.s.watch = lambda units, seconds: {base.ME: mine, 90: its}
            if why:
                self.fails(p._blood_golem, why)
            else:
                self.assertIn("Necromancer 1 times", p._blood_golem(self.s))


if __name__ == "__main__":
    unittest.main()
