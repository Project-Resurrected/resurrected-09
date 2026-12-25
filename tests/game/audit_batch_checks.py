"""Game check for the last 1.09d audit (#354): the next-hit delay, champions, unique mods and monster poison, on the slot's own Druid and
Sorceress in Hell. The numbers and the judging are in audit_batch.py; the table cells and the one-number parts (Hellforge, mercenary
experience, recharge price) are proved offline and only have to report "on" here.

Run in a slot you locked, on a fresh build with the merge (docs/game-checks.md); about 5 minutes:
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module audit_batch_checks run audit-batch --slot N
or one half: `run audit-next-hit` or `run audit-monsters`.
"""
import re
import struct
import threading
import time
from pathlib import Path

import audit_batch as ab
import skill_batch as sb
import skill_batch_checks as batch
from check_helpers import plugin_log
from game_checks import check
from skeleton_checks import PLUGIN

PARTS = ("nexthit", "extrafast", "champtypes", "auraench", "monpoison", "champcc", "hellforge", "mercxp", "recharge")
ZOMBIE, POISON_ZOMBIE = "zombie1", "zombie5"
ZOMBIE_VELOCITY = 1  # monstats
POISON = (3, 6, 400 * 5)  # zombie5's El1MinD(H), El1MaxD(H) and 5 x El1Dur(H); D2R: 30, 60, 800
VELOCITY, ATTACK_RATE, POISON_STATS = 67, 68, (57, 58, 59)
CHAMPION, UNIQUE = 4, 8  # type flags
UNIT_DATA, UNIT_SKILLS, MODS = batch.su.UNIT_DATA, 0x100, 0x20


def _parts(s):
    log = plugin_log(s.ctx, PLUGIN)
    off = [w for w in PARTS if not re.search(rf"{PLUGIN}: {w} on: ", log)]
    assert not off, "not on: " + "; ".join(re.findall(rf"{PLUGIN}: (?:{'|'.join(off)}) [^\n]*", log) or off)
    return f"{len(PARTS)} parts on"


# the next-hit delay ----------------------------------------------------------------------------------------------------------

def _hits(s, keys: tuple[str, ...], casts: int) -> list[float]:
    """When Duriel, who stands beside the character, lost life while the skills were cast at him in turn."""
    boss = s.spawn("duriel", 1)[0]
    s.do("cheat setmana 500")
    time.sleep(2)
    samples, stop = [], threading.Event()

    def sample():
        while not stop.is_set():
            if value := s.life(boss):
                samples.append((time.monotonic(), value))
            time.sleep(0.01)
    reader = threading.Thread(target=sample)
    reader.start()
    try:
        for n in range(casts):
            s.cast(keys[n % len(keys)], boss)
            time.sleep(0.15)
            if n % 8 == 7:
                s.do("cheat setmana 500")
        time.sleep(1)
    finally:
        stop.set()
        reader.join()
    return sb.drops(samples)


def _tornado_and_twister(s):
    return "Tornado and Twister, many casts at once: " + ab.waits(_hits(s, ("f1", "f2"), 24))


def _tornado_and_firestorm(s):
    return "with Firestorm, which has no next-hit delay: " + ab.crowds(_hits(s, ("f1", "f3"), 24))


# champions and uniques -------------------------------------------------------------------------------------------------------

def _u64(s, at: int) -> int:
    return struct.unpack("<Q", s.probe.read(at, 8))[0]


def _mods(s, unit) -> list[int]:
    return [m for m in s.probe.read(_u64(s, unit.ptr + UNIT_DATA) + MODS, 9) if m]


def _skills(s, unit) -> dict[int, int]:
    out, node = {}, _u64(s, _u64(s, unit.ptr + UNIT_SKILLS))
    while node and len(out) < 40:
        out[struct.unpack("<h", s.probe.read(_u64(s, node), 2))[0]] = struct.unpack("<i", s.probe.read(node + 0x40, 4))[0]
        node = _u64(s, node + 8)
    return out


def _leader(s, champion: bool, mod: int | None = None):
    """A unique or champion Zombie without company; `mod` is forced on it (the test word umodtrace)."""
    for _ in range(8):
        s.fresh()
        if mod:
            s.do(f"umod-force {mod}")
        unit = s.spawn(ZOMBIE, 1, f"cheat monster player unique:{s.rows[ZOMBIE]}")[0]
        flags = batch.su.types(s.probe.read, unit)
        if bool(flags & CHAMPION) == champion and flags & UNIQUE and (mod is None or mod in _mods(s, unit)):
            return unit
        if champion:  # a toggle that cannot be read
            s.do("cheat champions")
    raise AssertionError(f"no {'champion' if champion else 'unique'} with mod {mod} in 8 spawns")


def _unique_speeds(s):
    out = []
    for mod in (ab.FAST, ab.GHOSTLY, ab.FANATIC, ab.POSSESSED):
        unit = _leader(s, False, mod)
        time.sleep(1)
        mods, got = _mods(s, unit), s.read(unit)
        have = got.get(VELOCITY, 0), got.get(ATTACK_RATE, 0)
        want = ab.speeds(mods, ZOMBIE_VELOCITY)
        out.append(f"mods {mods}: speed {have[0]} (want {want[0]}), attack rate {have[1]} (want {want[1]})")
        assert have == want, "; ".join(out)
    return "; ".join(out)


def _aura(s):
    unit = _leader(s, False, ab.AURA)
    time.sleep(1)
    return ab.aura(_skills(s, unit), s.stat(unit, batch.LEVEL))


def _champion_freeze(s):
    """Ice Blast freezes a plain Zombie and only hurts a champion."""
    s.cast_until("f1", s.spawn(ZOMBIE, 2), lambda m: s.has(m, batch.FREEZE))
    champion = _leader(s, True)
    hits = 0
    try:
        for _ in range(10):
            s.do("cheat setmana 500")
            before = s.life(champion)
            s.cast("f1", champion)
            frozen = []
            s.until(lambda: False, 1.2, lambda: frozen.append(s.has(champion, batch.FREEZE)))
            assert not any(frozen), "the champion is frozen, as in D2R"
            hits += bool(before) and s.hurt(champion, before)
            if hits == 3 or not s.life(champion):
                break
    finally:
        s.do("cheat champions")
    assert hits, "no Ice Blast hurt the champion"
    return f"a plain Zombie froze, a champion did not in {hits} hits"


def _poison(s):
    unit, seen = s.spawn(POISON_ZOMBIE, 1)[0], set()

    def step():
        got = batch.su.stats(s.probe.read, unit)
        if got.get(POISON_STATS[2]):
            seen.add(tuple(got.get(i, 0) for i in POISON_STATS))
    s.until(lambda: seen, 40, step)
    assert seen == {POISON}, f"poison (minimum, maximum, frames) {sorted(seen)}, 1.09d gives {POISON}"
    return f"poison (minimum, maximum, frames) {POISON}"


@check("audit-next-hit", tags=["audit-batch", "game"])
def audit_next_hit(ctx):
    """One next-hit delay for Tornado and Twister; Firestorm hits through it."""
    return batch._run(ctx, "druid", {"Tornado": 1, "Twister": 1, "Firestorm": 1}, (_parts, _tornado_and_twister, _tornado_and_firestorm))


@check("audit-monsters", tags=["audit-batch", "game"])
def audit_monsters(ctx):
    """Speeds of Extra Fast, Ghostly, Fanatic and Possessed, the aura, a champion that does not freeze, a zombie's poison."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " umodtrace", encoding="utf-8")
    try:
        def alone(s):
            s.do("cheat nominions 1")
            return "no followers"
        return batch._run(ctx, "sorceress", {"Ice Blast": 1}, (alone, _unique_speeds, _aura, _poison, _champion_freeze))
    finally:
        ctx.game.stop()
        off.unlink() if before is None else off.write_text(before, encoding="utf-8")
