"""Game check for life and mana leech rounding (#29): in Hell a player's leech percent is integer-divided by the
difficulty divisor, as 1.09d does, so 5% steals 1% (stock D2R: 1.67%).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module leech_checks run leech --slot N

The check closes the game, unlocks Hell on `lodcheck` (save progression byte 0x15, difficulty bytes 0x98-0x9a), enters
Hell, sets life steal and mana steal 5%, a big max life and a small max mana (30; lowering max mana empties the pool, raising it fills it) with the cheats, spawns zombies in the Blood Moor and
shift-attacks around the character. 09-rules' leech part logs each hit: the steal percents, the difficulty divisors,
the target's Drain, the hit's damage and the attacker's life and mana around D2R's leech. Every hit whose add is not
capped must add exactly leech.classic(), 1.09d's amount, and some of them must differ from stock D2R's (leech.d2r()).
The cap is the attacker's max life / max mana that the leech part logs for the hit, not an assumed cheat value.
Mana is reported as shown only when at least one uncapped mana add was checked; otherwise the result says "mana not
shown" and no mana claim is made (#94). Leech is not random: each hit is checked exactly, so stats.py is not needed.
"""
import math
import os
import re
import sys
import time
from pathlib import Path

import game_checks
import game_ctl
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit.saves import finalize  # noqa: E402

import leech  # noqa: E402
from skeleton_checks import CHAR, PLAY, PLUGIN, _plugin_log  # noqa: E402

HELL = (0.5, 0.542)  # in the Select Difficulty dialog after Play
PLAYER = (0.5, 0.45)  # the character on screen
STEAL = 5
LOW_STEAL = 2  # below Hell's divisor 3
# A small max mana is the way to an uncapped mana add (#133). Raising max mana (`stat maxmana,400000`) fills the pool, and
# `depletemana N` and `stat mana,N` left it full at every logged hit (#94, #133: mana == max at every hit). Lowering max
# mana empties the pool: it stays far enough below max for a steal of a few raw units to be added.
MAX_LIFE, LIFE, MAX_MANA, RAISED_MANA = 100000, 50000, 30, 40
WANT_HITS = 8
LINE = re.compile(r"leech: attacker 0 target (\d+) difficulty (\d+) divisors (-?\d+)/(-?\d+) drain (-?\d+) "
                  r"steal (\d+)/(\d+) fed -?\d+/-?\d+ left (-?\d+)/(-?\d+) damage (-?\d+) target life (-?\d+) "
                  r"life (-?\d+) -> (-?\d+) mana (-?\d+) -> (-?\d+) max (-?\d+)/(-?\d+)")


def _unlock_hell(ctx) -> None:
    """Hell open and current on lodcheck, with the game closed (the save is read at character select)."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    if not path.is_file():
        ctx.skip(f"no {CHAR}.d2s in the slot's saves: run the skeleton checks first")
    data = bytearray(path.read_bytes())
    data[0x15] = 0x0f  # progression: every difficulty done
    data[0x98:0x9b] = b"\x00\x00\x80"  # Normal, Nightmare, Hell: Hell current, act 1
    finalize(path, data)


def _hits(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in LINE.finditer(_plugin_log(ctx)[mark:])]


def _attack_round(ctx) -> None:
    hn = ctx.game.need_harness()
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])  # attack in place
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a))
        time.sleep(0.4)
    hn.set_mods([])


def _verify(hits) -> tuple[int, int, int, int]:
    """Asserts every uncapped add is 1.09d's. Returns (life hits, mana hits, life differing from D2R, mana differing).
    An add is capped when the attacker's logged max life / max mana would stop it."""
    counts = [0, 0, 0, 0]
    for target, difficulty, ldiv, mdiv, drain, lsteal, msteal, lleft, mleft, damage, tlife, l0, l1, m0, m1, lmax, mmax in hits:
        if target != 1 or drain <= 0 or damage <= 0:
            continue
        # D2R's caller drains the target's mana by the mana field after the leech: it must be what stock D2R leaves
        assert (lleft, mleft) == ((lsteal << 6) // ldiv, (msteal << 6) // mdiv), (
            f"steal fields left {lleft}/{mleft}, stock D2R leaves {(lsteal << 6) // ldiv}/{(msteal << 6) // mdiv}")
        hit = min(damage, tlife)
        for i, (pct, div, before, after, top) in enumerate(((lsteal, ldiv, l0, l1, lmax), (msteal, mdiv, m0, m1, mmax))):
            want, stock = leech.classic(pct, div, hit, drain), leech.d2r(pct, div, hit, drain)
            if before + max(want, stock) >= top:
                continue  # capped at max: says nothing about the rounding
            what = ("life", "mana")[i]
            assert after - before == want, (
                f"{what}: steal {pct}% divisor {div} drain {drain} hit {hit}: added {after - before}, 1.09d adds "
                f"{want}, stock D2R {stock}")
            counts[i] += 1
            counts[2 + i] += want != stock
    return tuple(counts)


@check("leech-rounding", tags=["leech", "game"])
def leech_rounding(ctx):
    """In Hell a player's life and mana steal add damage * (steal / divisor) / 100, the fraction of the divided percent
    dropped as 1.09d drops it."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " leechtrace", encoding="utf-8")  # the leech part logs each player hit
    try:
        return _leech_rounding(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _leech_rounding(ctx):
    _unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(3)
    ctx.shot("difficulty")
    ctx.game.click(*HELL)
    time.sleep(14)
    mark = len(_plugin_log(ctx))
    log = _plugin_log(ctx)
    assert f"{PLUGIN}: leech on" in log, "09-rules' leech part is not on (off-file or image?)"
    assert "tracing hits" in log, "09-rules did not read leechtrace from its off-file"
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}",
                f"cheat stat lifedrainmindam,{STEAL}",
                f"cheat stat manadrainmindam,{STEAL}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    for _ in range(12):
        # raise, then lower max mana: the lowering empties the pool
        for cmd in (f"cheat stat hitpoints,{LIFE}", f"cheat stat maxmana,{RAISED_MANA}", f"cheat stat maxmana,{MAX_MANA}",
                    "cheat mspawn zombie1,6"):
            ctx.game.console(cmd)
        time.sleep(3)
        _attack_round(ctx)
        _attack_round(ctx)
        counts = _verify(_hits(ctx, mark))
        if counts[0] >= WANT_HITS and counts[1] >= 1:
            break
    ctx.shot("fought")
    hits = _hits(ctx, mark)
    assert hits, "no player hit logged by 09-rules' leech part"
    assert all(h[1] == 2 and h[2] > 1 for h in hits), f"not Hell with a divisor above 1: {hits[:3]}"
    life, mana, life_diff, mana_diff = _verify(hits)
    assert life >= WANT_HITS, f"{life} uncapped life steals of {len(hits)} hits logged, want {WANT_HITS}"
    assert life_diff >= 1, "no life steal where 1.09d and stock D2R differ: the check proved nothing"

    # Steal below the divisor: 1.09d steals nothing, and D2R, fed 0/0, stops at its entry check; the fields must still
    # be left as stock D2R leaves them (_verify asserts it)
    for cmd in (f"cheat stat lifedrainmindam,{LOW_STEAL}", f"cheat stat manadrainmindam,{LOW_STEAL}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
    for _ in range(6):
        for cmd in (f"cheat stat hitpoints,{LIFE}", "cheat mspawn zombie1,6"):
            ctx.game.console(cmd)
        time.sleep(3)
        _attack_round(ctx)
        low = [h for h in _hits(ctx, mark) if h[5] == LOW_STEAL and h[0] == 1 and h[4] > 0]
        if low:
            break
    hits = _hits(ctx, mark)
    _verify(hits)
    assert low, f"no hit logged with {LOW_STEAL}% steal on a monster with Drain"
    max_mana = max(h[16] for h in hits)
    if mana:
        mana_text = f"{mana} uncapped mana adds all 1.09d's ({mana_diff} differ)"
    else:
        mana_text = (f"mana not shown: mana was full (max {max_mana / 256:g}) at every hit, so every add was capped "
                     f"(no mana claim)")
    return (f"{len(hits)} hits in Hell (divisors {hits[0][2]}/{hits[0][3]}, steal {STEAL}%): {life} life adds all "
            f"1.09d's ({life_diff} differ from stock D2R), {mana_text}; "
            f"{len(low)} hits at {LOW_STEAL}% left the steal fields at stock's {low[0][7]}/{low[0][8]}")
