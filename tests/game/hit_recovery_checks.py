"""Game checks for the hit recovery request window (#38): 1.09d refuses every request but 0, 1, 5 and 0x11 while a player is in
get-hit (4) or block (9) until the mode-end event has run; D2R 0x42d700 accepts at 1 frame left or less.

Two checks, one game run each, the same setup (docs/research/hit-recovery-38.md, runtime steps 2 to 4):
  hit-recovery          09-rules' `hitrec` part opted in (`hitrecon`) and tracing (`hitrectrace`): no request outside 0, 1, 5, 0x11 is accepted while
                        the unit is in mode 4 or 9 with a mode-end timer pending, and at least NEED requests that D2R accepts
                        were refused (4 for walk and run, else 1)
  hit-recovery-control  the hook installed but answering D2R's result (default: opt-in, no `hitrecon`; `hitrecpass` still forces it): the same requests are accepted, so the
                        first check's refusals come from the rule and not from the setup. Running the first check's verdict
                        on this trace fails (tests/game/test_hit_recovery.py), and so does running it with `hitrec` in the
                        off-file (no hook, no trace line).

Run after the skeleton checks, which make the character `lodcheck` (a Barbarian; README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module hit_recovery_checks run hit-recovery --slot N

The character stays alive: max life 500 (a hit starts get-hit only from maxhp / 16 of damage; see MAX_LIFE) topped up to full from
inside the game every frame it is below half (09-rules' `hitalive`, hit_click_trace.cpp; a driver top-up every 0.3 s did not keep
it alive, runs pr38b A and B), and a death fails the check at once (`hitclick` request for mode 0 or a change of mode to 0 or 17),
no `god` or `invincible` (they stop the damage that sets the get-hit flag), and only 3 zombies every 5 s, so there is no
pile (run pr198 died under one). Hell, `cheat goto 2`, zombies spawned around the standing
character, who holds shift and the left button on points around himself (an attack in place) and presses again every
~0.15 s, so the client sends attack requests while the zombies hit him.

The count of requests is random (hits and clicks meet by chance): the check asks for NEED requests D2R accepts, up to
MAX_ROUNDS rounds, and every one of them is judged, so the assertion on the accepted ones is not statistical.
Recorded, never asserted: the frames left of the requests D2R accepts (the client's early send). A resend after a refusal cannot
be seen here: the unit is in mode 1 by then and a request from mode 1 never reaches 0x42d700 (research step 5 needs the start-wrapper trace).
"""
import ctypes
import math
import os
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import game_ctl  # noqa: E402
import hit_click  # noqa: E402
import hit_recovery  # noqa: E402
from crushing_blow_checks import HELL, PLAYER, _modules  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, read  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

# A hit starts get-hit only when its damage is at least maxhp / 16 (and always from maxhp / 4; docs/research/interrupt-37.md,
# the damage threshold), so the life pool is small: a hell zombie hits for 29 to 91. A pool of 100000 got only blocks (run
# pr38a-1: 9 requests, all mode 9) and one of 2500 got no hit recovery at all (pr38a-2: 0 calls).
MAX_LIFE, LIFE = 500, 500
ZOMBIES, SPAWN_EVERY = 3, 5.0  # a few at a time: the character must not die under a pile (run pr198)
NEED = 10
NEED_NON_WALK = 3  # attack or cast requests among them (run pr38a-3 had 1: most clicks were walks)
MAX_ROUNDS, ROUND_SECONDS = 12, 30
ENTRY_GATE = bytes.fromhex("48895c2408" "48896c2410" "4889742420")  # D2R's entry at 0x42d700


def _ring(ctx, k: int, radius: float = 0.05) -> tuple[int, int]:
    w, h = game_ctl.client_size(ctx.game.need_window())
    a = k * math.pi / 4
    return int((PLAYER[0] + radius * math.cos(a)) * w), int((PLAYER[1] + radius * 1.5 * math.sin(a)) * h)


def _hold_round(ctx, seconds: float, mark: int = 0) -> None:
    """Shift and the left button on points round the character, pressed again every ~0.15 s; the driver's life top-up is the plugin's (`hitalive`)."""
    hn = ctx.game.need_harness()
    hwnd = ctx.game.need_window()
    hn.activate()
    hn.set_mods(["shift"])

    def lp(xy):
        return ((xy[1] & 0xFFFF) << 16) | (xy[0] & 0xFFFF)

    xy = _ring(ctx, 0)
    hn.move(*xy)
    game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, 0, lp(xy))
    time.sleep(0.2)
    start, k, last_move, last_look, last_spawn = time.monotonic(), 0, 0.0, 0.0, time.monotonic()
    try:
        while time.monotonic() - start < seconds:
            now = time.monotonic()
            if now - last_move > 1.0:
                xy = _ring(ctx, k)
                hn.move(*xy)
                game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, 1, lp(xy))
                k, last_move = k + 1, now
            if now - last_look > 3.0:  # a death fails the run at once, not after the rounds
                text = plugin_log(ctx, PLUGIN)[mark:]
                died = hit_click.death(hit_click.reqs(text), hit_click.modes(text))
                assert died is None, f"the character died ({died})"
                last_look = now
            if now - last_spawn > SPAWN_EVERY:
                ctx.game.console(f"cheat mspawn zombie1,{ZOMBIES}", timeout=2.0)
                last_spawn = now
            hn.buttons(1)
            game_ctl.post(hwnd, game_ctl.WM_LBUTTONDOWN, 1, lp(xy))
            time.sleep(0.1)
            hn.buttons(0)
            game_ctl.post(hwnd, game_ctl.WM_LBUTTONUP, 0, lp(xy))
            time.sleep(0.05)
    finally:
        hn.buttons(0)
        game_ctl.post(hwnd, game_ctl.WM_LBUTTONUP, 0, lp(xy))
        hn.set_mods([])


def _gate_bytes(ctx) -> bytes:
    h = k32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, ctx.game.pids()[0])
    assert h, f"OpenProcess failed ({ctypes.get_last_error()})"
    try:
        exe = next(v for k, v in _modules(h).items() if k.startswith("d2r") and k.endswith(".exe"))[0]
        return read(h, exe + 0x42D700, len(ENTRY_GATE))
    finally:
        k32.CloseHandle(h)


def _with_words(ctx, words: str, run):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " " + words, encoding="utf-8")
    try:
        return run()
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _fight(ctx, pass_through: bool) -> str:
    unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    log = plugin_log(ctx, PLUGIN)
    assert any(" hitclick on:" in l and "hitalive" in l for l in log.splitlines()), "09-rules' hitclick trace is not on with hitalive"
    lines = [l for l in log.splitlines() if " hitrec " in l]
    want = "built, opt-in" if pass_through else "on (hitrecon)"
    assert any(f" hitrec {want}" in l for l in lines), f"09-rules' hitrec part is not '{want}': {lines[:3]}"
    assert any("tracing calls" in l for l in lines), "09-rules did not read hitrectrace from its off-file"
    assert _gate_bytes(ctx) != ENTRY_GATE, "0x42d700 still holds D2R's entry bytes (not hooked)"
    for cmd in ("debug_mode", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}", f"cheat stat hitpoints,{LIFE}", "cheat nokillbydamage 1",
                "cheat invincible 0", "cheat god 0", "cheat nogethit 0", "cheat clearinventory"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    mark = len(plugin_log(ctx, PLUGIN))
    cs: list[dict] = []
    for rnd in range(MAX_ROUNDS):
        ctx.game.console(f"cheat stat hitpoints,{LIFE}")
        ctx.game.console(f"cheat mspawn zombie1,{ZOMBIES}")
        time.sleep(3)
        _hold_round(ctx, ROUND_SECONDS, mark)
        text = plugin_log(ctx, PLUGIN)[mark:]
        died = hit_click.death(hit_click.reqs(text), hit_click.modes(text))
        assert died is None, f"the character died ({died}) in round {rnd + 1}"
        cs = hit_recovery.calls(text)
        ctx.log(f"round {rnd + 1}: {len(cs)} gate calls in get-hit or block, D2R accepted {len(hit_recovery.window(cs))}")
        w = hit_recovery.window(cs)
        if len(w) >= NEED and sum(c["req"] not in (2, 3, 6) for c in w) >= NEED_NON_WALK:
            break
    ctx.shot("fought")
    summary = hit_recovery.verdict(cs, NEED, hooked=not pass_through, need_non_walk=NEED_NON_WALK)
    modes = sorted({c["mode"] for c in hit_recovery.window(cs)})
    return f"{summary}; modes {modes}"


@check("hit-recovery", tags=["hit-recovery", "game"])
def hit_recovery_rule(ctx):
    """With the part on, no request outside 0, 1, 5, 0x11 is accepted in get-hit or block while the mode-end timer is pending."""
    return _with_words(ctx, "hitrectrace hitrecon hitclicktrace hitalive", lambda: _fight(ctx, False))


@check("hit-recovery-control", tags=["hit-recovery", "game"])
def hit_recovery_control(ctx):
    """With the hook answering D2R's result, D2R accepts those requests at 1 frame left or less."""
    return _with_words(ctx, "hitrectrace hitclicktrace hitalive", lambda: _fight(ctx, True))
