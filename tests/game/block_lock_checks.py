"""Game checks for block lock (#36): 1.09d has none. A player with a high block chance who is hit again and again keeps
blocking as soon as the block animation has ended; D2R makes the block wait for frame - lastblockframe > 15 + trunc(fbr / 8)
(so two block starts are at least 16 + trunc(fbr / 8) frames apart) and for 10 frames after leaving a get-hit or block.

Two checks, one game run each, the same setup (docs/research/block-lock-36.md, runtime steps 1 to 3):
  block-lock           09-rules' `blocklock` part on: the gap between two block starts must fall below D2R's floor
  block-lock-baseline  the part's patches left out (`blbase`): every gap must be at or above D2R's floor

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module block_lock_checks run block-lock --slot N

The check closes the game, writes `bltrace` (and `blbase` for the baseline) into the 09-rules off-file, enters Hell on
`lodcheck`, sets a high block chance and some block speed (`cheat stat toblock`, `item_fasterblockrate`), and spawns plain
zombies by name (`cheat mspawn zombie1,6`, docs/research/test-spawns.md) around the standing character, which never moves
or attacks. The hit reaction D2R 0x44a9b0 is hooked at its entry by the part (trace mode) and logs every hit that rolled a
block: the game frame, the unit's mode, whether a block started (stat 0x5f changed), that stat and the raw block speed
(stat 0x66). The check reads the block starts and the frame gaps between them.

Asserts, never relaxed: at least MIN_STARTS block starts were logged; with the part, at least MIN_SHORT gaps under D2R's floor
(16 + trunc(fbr / 8) at the block speed of the later start); in the baseline, no gap under it.
"""
import time
from pathlib import Path

import game_checks
from game_checks import check

import block_lock
from crushing_blow_checks import HELL, _unlock_hell
from skeleton_checks import PLAY, PLUGIN, _plugin_log

MAX_LIFE, LIFE = 100000, 50000
BLOCK_CHANCE, BLOCK_SPEED = 75, 40
MIN_STARTS, MIN_SHORT = 30, 3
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
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}",
                f"cheat stat toblock,{BLOCK_CHANCE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    ctx.game.console(f"cheat stat item_fasterblockrate,{BLOCK_SPEED}")  # read back from the trace (fbr)
    time.sleep(3)
    # `goto` leaves the player in town-neutral mode 5 (run 3 logged every hit in mode 5 with flags 5, never a block roll);
    # a click on the ground walks, which puts the unit in the field's modes
    ctx.game.click(0.5, 0.62)
    time.sleep(3)


def _collect(ctx) -> list[dict]:
    """Zombies hit the standing character; waits until enough block starts are logged."""
    mark = len(_plugin_log(ctx))
    rs: list[dict] = []
    for _ in range(MAX_ROUNDS):
        for cmd in (f"cheat stat hitpoints,{LIFE}", "cheat mspawn zombie1,6"):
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
    started = [r for r in rs if r["started"]]
    return [(b["last"] - a["last"], block_lock.cooldown(b["fbr"])) for a, b in zip(started, started[1:])]


def _summary(rs, pairs) -> str:
    g = sorted(g for g, _ in pairs)
    fbr = sorted({r["fbr"] for r in rs})
    return (f"{len([r for r in rs if r['started']])} block starts in {len(rs)} rolls, {len(pairs)} gaps (frames) {g[:12]}"
            f"{'...' if len(g) > 12 else ''}, min {g[0] if g else None}, raw block speed {fbr}, "
            f"D2R's floor {sorted({f for _, f in pairs})}")


def _need_blocks(rs, pairs):
    starts = len(block_lock.starts(rs))
    assert starts >= MIN_STARTS, (
        f"only {starts} block starts logged ({len(rs)} block rolls): no block chance or no hits? {_summary(rs, pairs)}; "
        f"first hits (mode, flags) {block_lock.hits(_plugin_log(ctx))[:8]}")


@check("block-lock", tags=["block-lock", "game"])
def block_lock_gaps(ctx):
    """With the part, a hit-after-hit player blocks again with fewer frames between two blocks than D2R's cooldown allows."""
    return _run_with_words(ctx, "bltrace", _on)


def _on(ctx):
    _setup(ctx, "on", "tracing block rolls")
    rs = _collect(ctx)
    pairs = _gaps(rs)
    _need_blocks(rs, pairs)
    short = [(g, f) for g, f in pairs if g < f]
    assert len(short) >= MIN_SHORT, (
        f"{len(short)} gaps under D2R's floor, want {MIN_SHORT}: the block lock is still there. {_summary(rs, pairs)}")
    return f"block lock gone: {len(short)} of {len(pairs)} gaps under D2R's floor. {_summary(rs, pairs)}"


@check("block-lock-baseline", tags=["block-lock", "game"])
def block_lock_baseline(ctx):
    """Without the part (D2R as shipped), no two block starts are closer than D2R's cooldown."""
    return _run_with_words(ctx, "bltrace blbase", _base)


def _base(ctx):
    _setup(ctx, "off", "tracing block rolls")
    rs = _collect(ctx)
    pairs = _gaps(rs)
    _need_blocks(rs, pairs)
    short = [(g, f) for g, f in pairs if g < f]
    assert not short, f"D2R let a block start inside its cooldown: {short[:8]}. {_summary(rs, pairs)}"
    return f"D2R's block lock holds: no gap under its floor. {_summary(rs, pairs)}"
