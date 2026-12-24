"""Game checks for single clicks made in get-hit or block (#225, research step 5 of #38).

  hit-click          the hit-recovery rule on (`hitrecon`): one click per get-hit or block, classified against the frame the unit left it
  hit-click-default  the same with the plugin's default (D2R's answer, or the rule once the default is flipped; see DEFAULT_WANT)

Run after the skeleton checks (the character `lodcheck`, a Barbarian; README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module hit_click_checks run hit-click --slot N

Setup as the other hit-recovery checks (Hell, `cheat goto 2`, zombies spawned a few at a time around the standing character),
plus a tower shield and a 50% block chance, so both get-hit (4) and block (9) happen. 09-rules' `hitclicktrace` logs every
request a player makes to the start wrapper and every change of the player's mode (hit_click_trace.cpp); `hitalive` keeps the
character alive from inside the game (pr38b runs A and B died under a driver top-up every 0.3 s).

The driver reads the client's own player mode (read-only, unit_probe) every few milliseconds. When it reads 4 or 9 it sends ONE
left click (shift held for an attack in place, none for a walk), then no input at all for QUIET seconds. A re-press loop would
hide a lost click behind the next one. Every click is classified from the trace (hit_click.py): early, late, repeat, lost or
unsent, against the frame the unit left get-hit or block. The classes are results; the asserts are the counts the issue asks
for (at least NEED_CLICKS counted clicks, NEED_MODE4 of them in get-hit, NEED_MODE9 in block), and a death fails at once.

It also reads the client's player mode through every window: a click that the server refused and that the client animated
anyway is counted as a desync (`client animated a refused action`).
"""
import os
import struct
import sys
import time

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import build_stamp  # noqa: E402
import game_ctl  # noqa: E402
import hit_click  # noqa: E402
import unit_probe  # noqa: E402
from crushing_blow_checks import HELL, PLAYER  # noqa: E402
from hit_recovery_checks import _with_words  # noqa: E402
from skeleton_checks import PLUGIN, unlock_hell  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

MAX_LIFE, LIFE = 500, 500  # a hit starts get-hit from maxhp / 16 of damage (hit_recovery_checks.py)
BLOCK_CHANCE = 50
STRENGTH, DEXTERITY = 300, 1000
INVENTORY_SHIELD = (1318 / 1920, 600 / 1080)  # the first inventory cell, where the spawned shield lands (1920x1080 client)
RIGHT_HAND = (1700 / 1920, 320 / 1080)        # the right-hand weapon slot, the shield's
ZOMBIES, SPAWN_EVERY = 2, 4.0
QUIET = 1.5  # seconds without input after a click (the issue asks for at least 1)
NEED_CLICKS, NEED_MODE4, NEED_MODE9 = 24, 12, 3  # the issue: at least 20 clicks, 10 attacks in get-hit; block coverage
NEED_WALK = 6
ATTACK_SECONDS, WALK_SECONDS = 600, 300
# The 09-rules status the `hitrec` part reports in each run
ON_WANT, DEFAULT_WANT = "on (hitrecon)", "built, opt-in"
CLIENT_MODES = {"attack": hit_click.ATTACK, "walk": hit_click.WALK}


class ClientPlayer:
    """The client's own player unit, read from the game's memory (read-only)."""

    def __init__(self, ctx):
        self.probe = unit_probe.UnitProbe.for_slot(ctx.cfg, ctx.slot)
        self.ptr = 0
        self.last = None
        self.changes: list[tuple[float, int, int]] = []  # (wall time, from, to) of every change the poll saw

    def close(self):
        self.probe.close()

    def _find(self) -> int:
        for u in struct.unpack("<128Q", self.probe.read(unit_probe.table_address(self.probe.base, unit_probe.PLAYER), 128 * 8)):
            for _ in range(64):
                if not u:
                    break
                head = self.probe.read(u, unit_probe.UNIT_NEXT + 8)
                if struct.unpack_from("<I", head, 0)[0] == unit_probe.PLAYER:
                    return u
                u = struct.unpack_from("<Q", head, unit_probe.UNIT_NEXT)[0]
        return 0

    def mode(self) -> int:
        """The client player's mode, or -1 when it cannot be read (between games)."""
        try:
            if not self.ptr:
                self.ptr = self._find()
                if not self.ptr:
                    return -1
            head = self.probe.read(self.ptr, 0x10)
            if struct.unpack_from("<I", head, 0)[0] != unit_probe.PLAYER:
                self.ptr = 0
                return -1
            m = struct.unpack_from("<i", head, unit_probe.UNIT_MODE)[0]
        except OSError:
            self.ptr = 0
            return -1
        if m != self.last:
            self.changes.append((time.time(), -1 if self.last is None else self.last, m))
            self.last = m
        return m

    def starts(self, kind: str, a: float, b: float) -> int:
        """Times the client's player entered a mode of this kind (from another) between wall times a and b."""
        want = CLIENT_MODES[kind]
        return sum(1 for t, frm, to in self.changes if a <= t <= b and to in want and frm not in want)


def _lp(xy):
    return ((xy[1] & 0xFFFF) << 16) | (xy[0] & 0xFFFF)


def _point(ctx, fx: float, fy: float) -> tuple[int, int]:
    w, h = game_ctl.client_size(ctx.game.need_window())
    return int(fx * w), int(fy * h)


def _click(ctx, xy, hold: float = 0.08) -> float:
    """One press and release of the left button at xy. Returns the wall time of the press."""
    hn, hwnd = ctx.game.need_harness(), ctx.game.need_window()
    hn.move(*xy)
    game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, 0, _lp(xy))
    t = time.time()
    hn.buttons(1)
    game_ctl.post(hwnd, game_ctl.WM_LBUTTONDOWN, 1, _lp(xy))
    time.sleep(hold)
    hn.buttons(0)
    game_ctl.post(hwnd, game_ctl.WM_LBUTTONUP, 0, _lp(xy))
    return t


def _equip_shield(ctx) -> None:
    """As block_lock_checks._equip_shield: a player has no block chance without a type 0x33 item (D2R 0x347da0)."""
    for cmd in ("cheat clearinventory", "cheat itemspawnlevel 1", "cheat spawn tow,inv 0", "cheat idall", "cheat durability 999",
                f"cheat stat strength,{STRENGTH}", f"cheat stat dexterity,{DEXTERITY}"):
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


def _quiet(cp: ClientPlayer, seconds: float) -> None:
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        cp.mode()
        time.sleep(0.002)


def _classify_all(ctx, cp: ClientPlayer, kind: str, clicks: list[float], mark: int) -> list[dict]:
    text = plugin_log(ctx, PLUGIN)[mark:]
    rs, ms = hit_click.reqs(text), hit_click.modes(text)
    died = hit_click.death(rs, ms)
    assert died is None, f"the character died ({died}); {len(clicks)} clicks made"
    out = []
    for i, t in enumerate(clicks):
        until = clicks[i + 1] if i + 1 < len(clicks) else time.time()
        c = hit_click.classify(t, kind, until, rs, ms, client_starts=cp.starts(kind, t, min(until, t + 3.0)))
        out.append(c)
    return out


def _phase(ctx, cp: ClientPlayer, kind: str, seconds: float, need_clicks: int, need4: int, need9: int, mark: int) -> list[dict]:
    """Clicks once per get-hit or block until the counts are reached or the time is up."""
    hn = ctx.game.need_harness()
    hn.activate()
    hn.set_mods(["shift"] if kind == "attack" else [])
    here = _point(ctx, *PLAYER)
    targets = ([(here[0] + int(0.04 * 1920), here[1])] if kind == "attack"
               else [_point(ctx, PLAYER[0] + 0.12, PLAYER[1] + 0.05), _point(ctx, PLAYER[0] - 0.12, PLAYER[1] + 0.05)])
    clicks: list[float] = []
    classified: list[dict] = []
    end, last_spawn = time.monotonic() + seconds, 0.0
    try:
        while time.monotonic() < end:
            m = cp.mode()
            if m in hit_click.HIT:
                clicks.append(_click(ctx, targets[len(clicks) % len(targets)]))
                _quiet(cp, QUIET)
                classified = _classify_all(ctx, cp, kind, clicks, mark)
                counted = [c for c in classified if c["cls"] != "stale"]
                ctx.log(f"{kind} click {len(clicks)}: client mode {m}, {classified[-1]['cls']}; {len(counted)} counted")
                if hit_click.enough(classified, need_clicks, need4, need9, kind):
                    break
            elif time.monotonic() - last_spawn > SPAWN_EVERY:
                ctx.game.console(f"cheat mspawn zombie1,{ZOMBIES}", timeout=2.0)
                last_spawn = time.monotonic()
            else:
                time.sleep(0.002)
    finally:
        hn.set_mods([])
    return classified


def _enter(ctx, rule_on: bool) -> int:
    """Start the game, enter Hell, set the character up (shield, block chance, life), and return the log mark for the trace."""
    ctx.log(build_stamp.stamp(ctx))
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
    lines = [l for l in log.splitlines() if " hitrec " in l or " hitclick " in l]
    want = ON_WANT if rule_on else DEFAULT_WANT
    assert any(f" hitrec {want}" in l for l in lines), f"09-rules' hitrec part is not '{want}': {lines[:4]}"
    assert any(" hitclick on:" in l and "hitalive" in l for l in lines), f"09-rules' hitclick trace is not on with hitalive: {lines[:4]}"
    for cmd in ("debug_mode", "cheat goto 2", f"cheat stat maxhp,{MAX_LIFE}", f"cheat stat hitpoints,{LIFE}", "cheat nokillbydamage 1",
                "cheat invincible 0", "cheat god 0", "cheat nogethit 0", f"cheat stat toblock,{BLOCK_CHANCE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    _equip_shield(ctx)
    ctx.game.click(0.5, 0.62)  # `goto` leaves the unit in town-neutral mode 5; a click on the ground walks, into the field's modes
    time.sleep(3)
    return len(plugin_log(ctx, PLUGIN))


def _session(ctx, rule_on: bool) -> str:
    mark = _enter(ctx, rule_on)
    cp = ClientPlayer(ctx)
    result = []
    try:
        for kind, seconds, clicks, n4, n9 in (("attack", ATTACK_SECONDS, NEED_CLICKS, NEED_MODE4, NEED_MODE9),
                                              ("walk", WALK_SECONDS, NEED_WALK, NEED_WALK, 0)):
            ctx.game.console(f"cheat stat hitpoints,{LIFE}", timeout=2.0)
            cs = _phase(ctx, cp, kind, seconds, clicks, n4, n9, mark)
            ctx.shot(f"{kind}-clicks")
            result.append(f"{kind}: " + hit_click.verdict(cs, clicks, n4, n9, kind))
            _dump(ctx, kind, rule_on, cs, cp)
    finally:
        cp.close()
    return " | ".join(result)


def _dump(ctx, kind: str, rule_on: bool, cs: list[dict], cp: ClientPlayer) -> None:
    import json
    path = os.path.join(ctx.run_dir, f"clicks-{'on' if rule_on else 'default'}-{kind}.json")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(dict(clicks=cs, client_changes=cp.changes), f, indent=1)


@check("hit-click", tags=["hit-recovery", "game"])
def hit_click_on(ctx):
    """With the rule on (`hitrecon`): one click per get-hit or block, classified."""
    return _with_words(ctx, "hitclicktrace hitalive hitrectrace hitrecon", lambda: _session(ctx, True))


@check("hit-click-default", tags=["hit-recovery", "game"])
def hit_click_default(ctx):
    """With the plugin's default: the same clicks."""
    return _with_words(ctx, "hitclicktrace hitalive hitrectrace", lambda: _session(ctx, False))
