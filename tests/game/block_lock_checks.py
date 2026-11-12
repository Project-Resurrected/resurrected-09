"""Game checks for block lock (#36): 1.09d has none. A player with a high block chance who is hit again and again keeps
blocking as soon as the block animation has ended; D2R makes the block wait for frame - lastblockframe > 15 + trunc(fbr / 8)
(so two block starts are at least 16 + trunc(fbr / 8) frames apart) and for 10 frames after leaving a get-hit or block.

Three checks, one game run each, the same setup (docs/research/block-lock-36.md, runtime steps 1 to 3):
  block-lock           09-rules' `blocklock` part on: the gap between two block starts must fall below D2R's floor, and at
                       least MIN_TIGHT gaps must fall below TIGHT (16, the least gap a kept ready test allows: the block
                       animation plus 10 frames)
  block-lock-baseline  the part's patches left out (`blbase`): every gap must be at or above D2R's floor
  block-lock-ready     a build that NOPs only the cooldown (`blready`: D2R's ready test stays): it has gaps under D2R's
                       floor, and the `block-lock` assertions must reject it (fewer than MIN_TIGHT gaps under TIGHT)

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module block_lock_checks run block-lock --slot N

A block start is read directly: the unit's mode after the original call is 9 (the part logs it), and a roll that began in
get-hit (4), block (9) or knockback (0x13) is no start.

The check closes the game, writes `bltrace` (and `blbase` for the baseline) into the 09-rules off-file, enters Hell on
`lodcheck`, sets a high block chance and some block speed (`cheat stat toblock`, `item_fasterblockrate`), and equips a
tower shield (a player has no block chance without a type 0x33 item, D2R 0x347da0 via 0x385be0; durability to max so it
never breaks), and spawns plain zombies by name (`cheat mspawn zombie1,12`, docs/research/test-spawns.md) around the standing character, which never moves
or attacks. The hit reaction D2R 0x44a9b0 is hooked at its entry by the part (trace mode) and logs every hit that rolled a
block: the game frame, the unit's mode, whether a block started (stat 0x5f changed), that stat and the raw block speed
(stat 0x66). The check reads the block starts (rolls made in get-hit or block mode do not count: the hit reaction writes
the stat there too without a new block) and the frame gaps between them.

Asserts, never relaxed: at least MIN_STARTS block starts were logged; with the part, at least MIN_SHORT gaps under D2R's floor
(16 + trunc(fbr / 8) at the block speed of the later start) and at least MIN_TIGHT under TIGHT; in the baseline, no gap under
the floor; with the ready test kept, MIN_TIGHT gaps under TIGHT are not there (so the `block-lock` assertion fails on it).
"""
import time
from pathlib import Path

import game_checks
from game_checks import check

import block_lock
import build_stamp
from crushing_blow_checks import HELL, _unlock_hell
from skeleton_checks import PLAY, PLUGIN, _plugin_log

MAX_LIFE, LIFE = 100000, 50000
BLOCK_CHANCE, BLOCK_SPEED = 75, 40
STRENGTH = 300  # the tower shield needs 75
DEXTERITY = 1000  # the dexterity term of the block chance (if the game version applies it) must not cut the chance below the cap
INVENTORY_SHIELD = (1318 / 1920, 600 / 1080)  # the first inventory cell, where the spawned shield lands (1920x1080 client)
RIGHT_HAND = (1700 / 1920, 320 / 1080)         # the right-hand weapon slot, the shield's
MIN_STARTS, MIN_SHORT = 30, 3
TIGHT, MIN_TIGHT = 16, 3  # a kept ready test (10 frames after the unit left block) allows no gap under 6 + 10 = 16
MAX_ROUNDS, ROUND_SECONDS = 6, 25


def _run_with_words(ctx, words: str, run):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " " + words, encoding="utf-8")
    try:
        return run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _setup(ctx, want_state: str, want_line: str):
    ctx.log(build_stamp.stamp(ctx))  # the commit and DLL hashes next to the results (#204)
    _unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)  # the main menu answers clicks late after a fresh install (run 1 clicked Play at 5 s and never left the menu)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    log = _plugin_log(ctx)
    assert f"{PLUGIN}: blocklock {want_state}" in log, (
        f"09-rules' blocklock part is not {want_state} (off-file, image or bytes?): "
        f"{[l for l in log.splitlines() if 'blocklock' in l][:3]}")
    assert "tracing block rolls" in log, "09-rules did not read bltrace from its off-file (or the entry hook failed)"
    for cmd in ("debug_mode", "cheat invincible 1", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}",
                f"cheat stat toblock,{BLOCK_CHANCE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    ctx.game.console(f"cheat stat item_fasterblockrate,{BLOCK_SPEED}")  # read back from the trace (fbr)
    time.sleep(3)
    _equip_shield(ctx)
    # `goto` leaves the player in town-neutral mode 5 (run 3 logged every hit in mode 5 with flags 5, never a block roll);
    # a click on the ground walks, which puts the unit in the field's modes
    ctx.game.click(0.5, 0.62)
    time.sleep(3)


def _equip_shield(ctx) -> None:
    """D2R's block chance is 0 for a player with no shield in a weapon slot (0x347da0 -> 0x385be0: item type 0x33), so no hit
    ever carries flag 0x10 and the part's block roll is never reached (run pr197: every hit had flags 5). The test Barbarian
    holds two weapons: clear the inventory (the equipped ones too), spawn a plain level-1 tower shield (the most durable one
    the character can carry; a high item level makes a magic one that needs level 39), give it full durability (a spawned
    item starts with a random one: a buckler broke after a few hits and the block chance went to 0, runs pr197c and pr197d)
    and put it in the right hand with the cursor. The character is invincible, so the damage step (and its durability loss)
    is skipped, the hit reaction (and the block roll before it) still runs."""
    for cmd in ("cheat clearinventory", "cheat itemspawnlevel 1", "cheat spawn tow,inv 0", "cheat idall", "cheat durability 999",
                f"cheat stat strength,{STRENGTH}",
                f"cheat stat dexterity,{DEXTERITY}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    ctx.game.key("i")
    time.sleep(2)
    ctx.game.click(*INVENTORY_SHIELD)
    time.sleep(1)
    ctx.game.click(*RIGHT_HAND)
    time.sleep(1)
    ctx.shot("shield")
    ctx.game.key("i")
    time.sleep(1)


def _collect(ctx) -> list[dict]:
    """Zombies hit the standing character; waits until enough block starts are logged."""
    mark = len(_plugin_log(ctx))
    rs: list[dict] = []
    for _ in range(MAX_ROUNDS):
        for cmd in (f"cheat stat hitpoints,{LIFE}", "cheat mspawn zombie1,12"):
            ctx.game.console(cmd)
        for _ in range(ROUND_SECONDS // 5):
            time.sleep(5)
            ctx.game.console(f"cheat stat hitpoints,{LIFE}")
        rs = block_lock.rolls(_plugin_log(ctx)[mark:])
        if len(block_lock.starts(rs)) >= MIN_STARTS:
            break
    ctx.shot("fought")
    return rs


def _gaps(rs: list[dict]):
    """(gap, D2R's floor at the later start's block speed) for every pair of consecutive block starts."""
    started = block_lock.real_starts(rs)
    return [(b["last"] - a["last"], block_lock.cooldown(b["fbr"])) for a, b in zip(started, started[1:])]


def _summary(rs, pairs) -> str:
    g = sorted(g for g, _ in pairs)
    fbr = sorted({r["fbr"] for r in rs})
    return (f"{len(block_lock.real_starts(rs))} block starts in {len(rs)} rolls, {len(pairs)} gaps (frames) {g[:12]}"
            f"{'...' if len(g) > 12 else ''}, min {g[0] if g else None}, raw block speed {fbr}, "
            f"D2R's floor {sorted({f for _, f in pairs})}")


def _need_blocks(ctx, rs, pairs):
    starts = len(block_lock.starts(rs))
    assert starts >= MIN_STARTS, (
        f"only {starts} block starts logged ({len(rs)} block rolls): no block chance or no hits? {_summary(rs, pairs)}; "
        f"first hits (mode, flags) {block_lock.hits(_plugin_log(ctx))[:8]}; a player needs a shield to have a block chance")


@check("block-lock", tags=["block-lock", "game"])
def block_lock_gaps(ctx):
    """With the part, a hit-after-hit player blocks again with fewer frames between two blocks than D2R's cooldown allows."""
    return _run_with_words(ctx, "bltrace", _on)


def _on_verdict(pairs) -> list[str]:
    """The failures of the `block-lock` assertions on these gaps (empty: the part is on)."""
    short = [(g, f) for g, f in pairs if g < f]
    tight = [g for g, _ in pairs if g < TIGHT]
    out = []
    if len(short) < MIN_SHORT:
        out.append(f"{len(short)} gaps under D2R's floor, want {MIN_SHORT}: the block lock is still there")
    if len(tight) < MIN_TIGHT:
        out.append(f"{len(tight)} gaps under {TIGHT}, want {MIN_TIGHT}: D2R's ready test is still there")
    return out


def _on(ctx):
    _setup(ctx, "on", "tracing block rolls")
    rs = _collect(ctx)
    pairs = _gaps(rs)
    _need_blocks(ctx, rs, pairs)
    failed = _on_verdict(pairs)
    assert not failed, f"{'; '.join(failed)}. {_summary(rs, pairs)}"
    short = [(g, f) for g, f in pairs if g < f]
    tight = [g for g, _ in pairs if g < TIGHT]
    return (f"{build_stamp.stamp(ctx)}; block lock gone: {len(short)} of {len(pairs)} gaps under D2R's floor, "
            f"{len(tight)} under {TIGHT}. {_summary(rs, pairs)}")


@check("block-lock-ready", tags=["block-lock", "game"])
def block_lock_ready(ctx):
    """A build that keeps D2R's ready test (only the cooldown NOPed) fails the `block-lock` assertions: the check discriminates."""
    return _run_with_words(ctx, "bltrace blready", _ready)


def _ready(ctx):
    _setup(ctx, "ready", "tracing block rolls")
    rs = _collect(ctx)
    pairs = _gaps(rs)
    _need_blocks(ctx, rs, pairs)
    failed = _on_verdict(pairs)
    assert failed, f"the ready-test build passes the block-lock assertions, so they do not tell it apart. {_summary(rs, pairs)}"
    assert any("ready test" in f for f in failed), f"the tight assertion did not reject it: {failed}. {_summary(rs, pairs)}"
    short = [(g, f) for g, f in pairs if g < f]
    return (f"{build_stamp.stamp(ctx)}; ready test kept: the block-lock assertions reject it ({'; '.join(failed)}); {len(short)} of {len(pairs)} gaps "
            f"under D2R's floor, {len([g for g, _ in pairs if g < TIGHT])} under {TIGHT}. {_summary(rs, pairs)}")


@check("block-lock-baseline", tags=["block-lock", "game"])
def block_lock_baseline(ctx):
    """Without the part (D2R as shipped), no two block starts are closer than D2R's cooldown."""
    return _run_with_words(ctx, "bltrace blbase", _base)


def _base(ctx):
    _setup(ctx, "off", "tracing block rolls")
    rs = _collect(ctx)
    pairs = _gaps(rs)
    _need_blocks(ctx, rs, pairs)
    short = [(g, f) for g, f in pairs if g < f]
    assert not short, f"D2R let a block start inside its cooldown: {short[:8]}. {_summary(rs, pairs)}"
    return f"{build_stamp.stamp(ctx)}; D2R's block lock holds: no gap under its floor. {_summary(rs, pairs)}"
