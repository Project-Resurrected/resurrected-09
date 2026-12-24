"""The rows of skill_batch_checks.py against a made-up game: a row must fail when the game is wrong and also when it cannot be read.
Needs the toolkit (its testing/ modules); skipped without it."""
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import server_units as su

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
try:
    import toolkit_boot
    root = toolkit_boot.find(Path(__file__).parent)
    sys.path[1:1] = [str(root / "testing"), str(root)]
    import skill_batch_checks as c
    import energy_shield_checks as es
except toolkit_boot.ToolkitUnavailable:
    c = None

ROWS = {"zombie1": 5, "wraith1": 38, "pet": 363}
ME = 1


class World:
    """Units with stats and states (None: cannot be read), a clock that only sleeping moves, and the game's answer to a cast or a key."""

    def __init__(self):
        self.now, self.units, self.casts, self.on_cast, self.on_shot = 0.0, {}, 0, lambda key, at: None, lambda: None
        self.add(ME, 0, 0, {c.LIFE: 500 << 8, 7: 5000 << 8})

    def add(self, uid, kind, cls, stats, mode=1):
        self.units[uid] = SimpleNamespace(uid=uid, kind=kind, cls=cls, mode=mode, stats=stats, states=set(), at=(5, 5))
        return self.units[uid]

    def sleep(self, seconds):
        self.now += seconds


@unittest.skipIf(c is None, "toolkit not found")
class RowTest(unittest.TestCase):
    def setUp(self):
        self.w = w = World()
        unit = lambda u: su.Unit(u.uid, u.uid, u.cls, u.mode)  # noqa: E731

        class Fake(c.Session):
            def __init__(s):
                s.ctx = SimpleNamespace(shot=lambda name: w.on_shot(), log=lambda text: None)
                s.game = SimpleNamespace(key=lambda key: w.on_cast(key, None), click=lambda *a, **k: None)
                s.probe, s.class_id, s.rows, s.changed = SimpleNamespace(read=None), 0, ROWS, None

            def units(s, kind): return {u.uid: unit(u) for u in w.units.values() if u.kind == kind}
            def do(s, *cmds): w.sleep(0.4)

            def spawn(s, monster, count, command=None, dead=False):
                first = max(w.units) + 1
                return [unit(w.add(first + i, 1, ROWS[monster], {c.LIFE: 0 if dead else 1000 << 8}, 12 if dead else 1)) for i in range(count)]

            def cast(s, key, at=None, button="right"):
                w.casts += 1
                w.on_cast("left" if button == "left" else key, at and w.units[at.uid])

        def in_state(read, u, state):
            got = w.units.get(u.uid)
            return None if got is None or got.states is None else state in got.states

        def stats(read, u):
            got = w.units.get(u.uid)
            return dict(got.stats or {}) if got else {}
        for target, name, new in ((c, "time", SimpleNamespace(monotonic=lambda: w.now, sleep=w.sleep)), (su, "in_state", in_state), (su, "stats", stats),
                                  (su, "position", lambda read, u: w.units[u.uid].at)):
            patch = mock.patch.object(target, name, new)
            patch.start()
            self.addCleanup(patch.stop)
        self.s = Fake()

    def monsters(self, cls=None):
        return [u for u in self.w.units.values() if u.kind == 1 and (cls is None or u.cls == ROWS[cls]) and u.mode == 1]

    def fails(self, row, why):
        with self.assertRaisesRegex(AssertionError, why):
            row(self.s)

    def test_me_is_the_player_who_stands_somewhere(self):
        self.w.add(2, 0, 0, {}, mode=0).at = (0, 0)
        self.assertEqual(self.s.me().uid, ME)

    # Energy Shield
    def shield(self, mana):
        """The zombies hit once a second for 37 life and `mana` mana."""
        me = self.w.units[ME]
        me.stats.update({c.MANA: 2000 << 8, c.DAMAGE_RES: 75})
        self.w.on_cast = lambda key, at: me.states.add(es.ENERGY_SHIELD)
        start, read = self.w.now, self.s.read

        def hit(unit):
            n = int(self.w.now - start)
            me.stats.update({c.LIFE: (5000 - 37 * n) << 8, c.MANA: (2000 - mana * n) << 8})
            return read(unit)
        self.s.read = hit

    def test_energy_shield(self):
        self.shield(126)
        self.assertIn("3.4 mana per life", es._mana_per_hit(self.s))

    def test_energy_shield_before_resists(self):
        self.shield(504)
        self.fails(es._mana_per_hit, "13.6 mana per life")

    def test_energy_shield_needs_the_shield(self):
        self.shield(126)
        self.w.on_cast = lambda key, at: None
        self.fails(es._mana_per_hit, "not up")

    # raising to the cap
    def raising(self, cap, dies_at=()):
        n = [0]

        def cast(key, at):
            pets = self.monsters("pet")
            if len(pets) == cap:
                pets[0].mode = 12
            self.w.add(max(self.w.units) + 1, 1, ROWS["pet"], {c.LIFE: 256})
            n[0] += 1
            if n[0] in dies_at:
                pets[0].mode = 12
        self.w.on_cast = cast

    def test_raise_finds_the_cap(self):
        self.raising(10)
        self.assertEqual(c._raise(self.s, "f1", "pet"), (10, 13))

    def test_a_lost_pet_is_not_the_cap(self):
        self.raising(10, dies_at=(5, 9, 11))
        self.assertEqual(c._raise(self.s, "f1", "pet")[0], 10)

    # Grim Ward
    def ward(self, resist=0):
        def cast(key, at):
            for m in self.monsters():
                m.states.add(c.TERROR)
                m.stats[c.DAMAGE_RES] = resist
        self.w.on_cast = cast

    def end_terror(self):
        for m in self.monsters():
            m.states.discard(c.TERROR)
            m.stats[c.DAMAGE_RES] = 0

    def test_grim_ward(self):
        self.ward()
        self.assertIn("terror", c._grim_ward(self.s))

    def test_grim_ward_slows(self):
        def cast(key, at):
            for m, speed in zip(self.monsters(), (-63, 57, 57, 57)):  # one stands, the rest flee
                m.states.add(c.TERROR)
                m.stats[c.VELOCITY] = speed
        self.w.on_cast = cast
        self.fails(c._grim_ward, "grim-ward-speed: -63")

    def test_grim_ward_reads_before_the_shot(self):
        self.ward(resist=-1000)
        self.w.on_shot = self.end_terror  # the state, and what it did, are over when the picture is taken
        self.fails(c._grim_ward, "grim-ward-resist: -1000")

    def test_grim_ward_needs_the_terror_at_the_read(self):
        self.ward()
        read = self.s.read

        def late(unit):
            if self.w.casts:
                self.end_terror()
            return read(unit)
        self.s.read = late
        self.fails(c._grim_ward, "ended before")

    def test_grim_ward_unreadable(self):
        self.ward()
        cast = self.w.on_cast

        def blind(key, at):
            cast(key, at)
            for m in self.monsters():
                m.stats = None
        self.w.on_cast = blind
        self.fails(c._grim_ward, "cannot be read")

    # a monster that is no longer listed
    def test_vanished_is_not_hurt(self):
        self.s.cast = lambda key, at=None, button="right": self.w.units.pop(at.uid, None)
        self.fails(c._berserk, "did not take effect")

    def test_dead_is_hurt(self):
        def kill(key, at):
            at.mode, at.stats = 12, {7: 1000 << 8}
        self.w.on_cast = kill
        self.assertIn("lost life", c._berserk(self.s))

    # other rows with "nothing happened" as the good answer
    def test_state_change_needs_the_state_at_the_read(self):
        def flash(key, at):
            at.states.add(c.WEAKEN)
        self.w.on_cast = flash
        read = self.s.read

        def late(unit):
            if self.w.casts:
                self.w.units[unit.uid].states.clear()
            return read(unit)
        self.s.read = late
        with self.assertRaisesRegex(AssertionError, "ended before"):
            self.s.state_change("f3", "zombie1", c.WEAKEN, c.DAMAGE_PCT)

    def charge(self, spend):
        me = self.w.units[ME]

        def cast(key, at):
            if key == "left":
                spend(me)
            else:
                me.states.add(c.COBRA)
                me.stats[c.CHARGE_COBRA] = min(me.stats.get(c.CHARGE_COBRA, 0) + 1, 3)
        self.w.on_cast = cast

    def test_charges_released(self):
        self.charge(lambda me: me.states.clear())
        self.assertIn("all three", c._charges_released(self.s))

    def test_one_charge_spent(self):
        self.charge(lambda me: me.stats.update({c.CHARGE_COBRA: 2}))
        self.fails(c._charges_released, "left a charge")

    def test_unreadable_is_not_released(self):
        self.charge(lambda me: setattr(me, "states", None))
        self.fails(c._charges_released, "released nothing")

    def test_low_mana_row_needs_mana_to_count(self):
        me, cost = self.w.units[ME], [4]
        me.stats[c.MANA] = 0
        self.s.do = lambda *cmds: [me.stats.update({c.MANA: int(x.split(",")[1]) << 8}) for x in cmds if x.startswith("cheat stat mana,")]

        def missiles(row, seconds, act=None):
            act()
            return {9: (0, 1)} if me.stats[c.MANA] >= cost[0] << 8 else {}
        self.s.missiles = missiles
        self.assertIn("starts at 4", c._arctic_blast(self.s))
        cost[0] = 6
        self.fails(c._arctic_blast, "did not start at 4")
        cost[0] = 0  # god still pays
        self.fails(c._arctic_blast, "still free")


if __name__ == "__main__":
    unittest.main()
