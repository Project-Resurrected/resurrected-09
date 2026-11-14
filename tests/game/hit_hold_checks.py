"""Game checks for a held button pressed in get-hit or block (#225 item 2; classifier hit_hold.py).

  hit-hold          the hit-recovery rule on (`hitrecon`)
  hit-hold-default  the plugin's default (D2R's answer)

Setup, character and trace as hit_click_checks.py (Hell, zombies, a tower shield with 50% block, `hitclicktrace hitalive`). The
driver reads the client's own player mode every few milliseconds. When it reads 4 or 9 it presses the left button (shift held,
an attack in place) at once and keeps it down until HOLD_AFTER seconds after the client's mode left 4 or 9, then lets go and
makes no input for QUIET seconds. Every press is measured from the trace and the driver's polling (hit_hold.py): the first
accepted attack start against the frame the server's unit left get-hit or block, the attack animations the client played that the
server never ran (phantoms), and how many times the client asked again after a refusal. The numbers are results; the asserts
are the counts (at least NEED presses, NEED4 of them in get-hit, NEED9 in block, each released at least 300 ms after the client
left) and that the character did not die.

  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module hit_hold_checks run hit-hold --slot N
"""
import json
import os
import sys
import time

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import game_ctl  # noqa: E402
import hit_click  # noqa: E402
import hit_hold  # noqa: E402
from hit_click_checks import PLAYER, QUIET, ClientPlayer, _enter, _point, _quiet  # noqa: E402
from hit_recovery_checks import _with_words  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

NEED, NEED4, NEED9 = 14, 4, 6
SECONDS = 600
SPAWN_EVERY, ZOMBIES = 4.0, 2
MAX_HOLD = 4.0  # a press that has not seen the client leave by then is let go (the unit must have died or left the game)


def _press(ctx, xy) -> float:
    hn, hwnd = ctx.game.need_harness(), ctx.game.need_window()
    lp = ((xy[1] & 0xFFFF) << 16) | (xy[0] & 0xFFFF)
    hn.move(*xy)
    game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, 0, lp)
    t = time.time()
    hn.buttons(1)
    game_ctl.post(hwnd, game_ctl.WM_LBUTTONDOWN, 1, lp)
    return t


def _release(ctx, xy) -> float:
    hn, hwnd = ctx.game.need_harness(), ctx.game.need_window()
    lp = ((xy[1] & 0xFFFF) << 16) | (xy[0] & 0xFFFF)
    t = time.time()
    hn.buttons(0)
    game_ctl.post(hwnd, game_ctl.WM_LBUTTONUP, 0, lp)
    return t


def _hold(ctx, cp: ClientPlayer, xy, mode: int) -> tuple[float, float]:
    """Press now, keep the button down until HOLD_AFTER after the client's mode leaves 4 or 9, release. Returns (press, release)."""
    ctx.game.need_harness().set_mods(["shift"])  # a lost shift turns the held attack into a walk (seen in lane hc225g)
    t0 = _press(ctx, xy)
    left = None
    while True:
        m = cp.mode()
        now = time.time()
        if left is None and m not in hit_click.HIT:
            left = now
        if left is not None and now >= left + hit_hold.HOLD_AFTER:
            break
        if now - t0 > MAX_HOLD:
            break
        time.sleep(0.002)
    return t0, _release(ctx, xy)


def _measure_all(ctx, cp: ClientPlayer, presses: list[tuple[float, float, int]], mark: int) -> list[dict]:
    text = plugin_log(ctx, PLUGIN)[mark:]
    rs, ms = hit_click.reqs(text), hit_click.modes(text)
    died = hit_click.death(rs, ms)
    assert died is None, f"the character died ({died}); {len(presses)} presses made"
    return [hit_hold.measure(p, r, cp.changes, rs, ms, m) for p, r, m in presses]


def _session(ctx, rule_on: bool) -> str:
    mark = _enter(ctx, rule_on)
    cp = ClientPlayer(ctx)
    hn = ctx.game.need_harness()
    hn.activate()
    hn.set_mods(["shift"])
    here = _point(ctx, *PLAYER)
    target = (here[0] + int(0.04 * 1920), here[1])
    presses: list[tuple[float, float, int]] = []
    measured: list[dict] = []
    end, last_spawn = time.monotonic() + SECONDS, 0.0
    try:
        ctx.game.console("cheat stat hitpoints,500", timeout=2.0)
        while time.monotonic() < end:
            m = cp.mode()
            if m in hit_click.HIT:
                t, r = _hold(ctx, cp, target, m)
                presses.append((t, r, m))
                _quiet(cp, QUIET)
                measured = _measure_all(ctx, cp, presses, mark)
                last = measured[-1]
                ctx.log(f"press {len(presses)}: client mode {m}, {last['cls']}; "
                        f"{sum(p['cls'] != 'stale' for p in measured)} counted")
                if hit_hold.enough(measured, NEED, NEED4, NEED9):
                    break
            elif time.monotonic() - last_spawn > SPAWN_EVERY:
                ctx.game.console(f"cheat mspawn zombie1,{ZOMBIES}", timeout=2.0)
                last_spawn = time.monotonic()
            else:
                time.sleep(0.002)
    finally:
        hn.set_mods([])
        hn.buttons(0)
        cp.close()
    ctx.shot("holds")
    path = os.path.join(ctx.run_dir, f"holds-{'on' if rule_on else 'default'}.json")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(dict(presses=measured, client_changes=cp.changes), f, indent=1)
    s = hit_hold.verdict(measured, NEED, NEED4, NEED9)
    with open(os.path.join(ctx.run_dir, "hold-summary.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(s + "\n")
    return s


@check("hit-hold", tags=["hit-recovery", "game"])
def hit_hold_on(ctx):
    """With the rule on (`hitrecon`): a held button pressed in get-hit or block, measured."""
    return _with_words(ctx, "hitclicktrace hitalive hitrectrace hitrecon", lambda: _session(ctx, True))


@check("hit-hold-default", tags=["hit-recovery", "game"])
def hit_hold_default(ctx):
    """With the plugin's default: the same presses."""
    return _with_words(ctx, "hitclicktrace hitalive hitrectrace", lambda: _session(ctx, False))
