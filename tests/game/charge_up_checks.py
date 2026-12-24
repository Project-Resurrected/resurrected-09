"""Game check for #243: Fists of Fire, Claws of Thunder and Blades of Ice hit twice per use.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module charge_up_checks run charge-up --slot N

Makes a new Lord of Destruction Assassin `cucheck`, edits the save to level 99 with the three skills on F1-F3 and Hell open, and
for each loadout and skill casts in place (shift, right button) at Hell zombies. Once with the part on (`cutrace`), once as the
control (`cutrace cubase`: no second call, D2R's behaviour). Judged by charge_up.judge: server attacks and hits per use.
The three skills require a claw (itypea1 h2h): with a hand axe the game must refuse them (no call at all), in both runs.
"""
import math
import os
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit import saves  # noqa: E402
from modkit.tsv import Table  # noqa: E402

import charge_up as cu  # noqa: E402
import game_ctl  # noqa: E402
import lod_checks  # noqa: E402
import save_edit  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

CHAR = "cucheck"
ASSASSIN, PORTRAIT = 6, (0.315, 0.46)
FIRST_ASSASSIN_SKILL = 251
SKILLS = (259, 269, 274)  # on F1, F2, F3
SKILL_LEVEL = 10
HOTKEYS = 0x28
HELL = (0.5, 0.56)  # the difficulty button (interrupt_checks, hit_recovery_checks)
PLAYER = (0.5, 0.45)
INVENTORY_CELL = (1318 / 1920, 600 / 1080)
WEAPON_SLOT = (1325 / 1920, 320 / 1080)  # screen left: the character's weapon
OFF_SLOT = (1700 / 1920, 320 / 1080)     # screen right: shield or second claw
# name, weapon code, off-hand code, two claws, can use the skills
LOADOUTS = (("two-claws", "ktr", "ktr", True, True), ("claw-shield", "ktr", "buc", False, True), ("claw", "ktr", None, False, True),
            ("axe-shield", "hax", "buc", False, False), ("axe", "hax", None, False, False))
ZOMBIES = 4
MAX_LIFE = 100000
ROUND_SECONDS, ROUNDS = 8, 4


def _give_skills(ctx) -> None:
    """With the game closed: level 99, the three skills with F1-F3, every difficulty done and Hell current."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)  # an extended save: 16-bit stat ids
    assert s.data[0x18] == ASSASSIN, f"{CHAR} is class {s.data[0x18]}, want an Assassin ({ASSASSIN})"
    s.stats[12] = 99
    s.stats[0] = s.stats[2] = 200  # strength and dexterity for every item used
    for i, skill in enumerate(SKILLS):
        s.set_class_skill(skill - FIRST_ASSASSIN_SKILL, SKILL_LEVEL)
        s.data[HOTKEYS + 4 * i:HOTKEYS + 4 * i + 4] = skill.to_bytes(4, "little")
    s.data[:] = save_edit.unlocked(bytes(s.data))
    s.save()


def _console(ctx, *cmds: str, pause: float = 1.0) -> None:
    for cmd in cmds:
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(pause)


def _equip(ctx, name: str, weapon: str, off: str | None) -> None:
    """Empties inventory and hands, then each spawned item lands in the first cell and is clicked into its slot."""
    _console(ctx, "cheat clearinventory", "cheat itemspawnlevel 1")
    for code, slot in ((weapon, WEAPON_SLOT), (off, OFF_SLOT)):
        if code is None:
            continue
        _console(ctx, f"cheat spawn {code},inv 0", "cheat idall", "cheat durability 999")
        ctx.game.key("i")
        time.sleep(1.5)
        ctx.game.click(*INVENTORY_CELL)
        time.sleep(1)
        ctx.game.click(*slot)
        time.sleep(1)
        ctx.game.key("i")
        time.sleep(1)
    ctx.game.key("i")
    time.sleep(1.5)
    ctx.shot(f"{name}-equipped")
    ctx.game.key("i")
    time.sleep(1)


def _cast(ctx) -> None:
    """ROUND_SECONDS of right-button casts in place, the cursor going round the character; a new press for every cast."""
    hn = ctx.game.need_harness()
    hwnd = ctx.game.need_window()
    w, h = game_ctl.client_size(hwnd)
    hn.activate()
    end, k = time.monotonic() + ROUND_SECONDS, 0
    try:
        while time.monotonic() < end:
            a = (k // 3) * math.pi / 4
            x, y = int((PLAYER[0] + 0.05 * math.cos(a)) * w), int((PLAYER[1] + 0.075 * math.sin(a)) * h)
            lp = ((y & 0xFFFF) << 16) | (x & 0xFFFF)
            hn.set_mods(["shift"])
            hn.move(x, y)
            game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, 0, lp)
            hn.buttons(2)
            game_ctl.post(hwnd, game_ctl.WM_RBUTTONDOWN, 2, lp)
            time.sleep(0.1)
            hn.buttons(0)
            game_ctl.post(hwnd, game_ctl.WM_RBUTTONUP, 0, lp)
            time.sleep(0.9)  # longer than the swing: hit lines must not run into the next use
            k += 1
    finally:
        hn.buttons(0)
        hn.set_mods([])


def _state(ctx, words: str, patched: bool) -> list[str]:
    """One game session with `words` in the off-file; returns the problems of every loadout and skill."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text(f"{before or ''} {words}", encoding="utf-8")
    problems: list[str] = []
    try:
        ctx.ensure_running()
        ctx.require_harness()
        time.sleep(15)
        ctx.game.click(*PLAY)
        time.sleep(4)
        ctx.game.click(*HELL)
        time.sleep(16)
        log = plugin_log(ctx, PLUGIN)
        state = "chargeup on:" if patched else "chargeup baseline:"
        assert f"{PLUGIN}: {state}" in log, f"09-rules' chargeup part is not '{state}': {[l for l in log.splitlines() if 'chargeup' in l][:3]}"
        assert "tracing" in log and "without hits" not in log, "09-rules did not read cutrace, or the hit trace hook failed"
        _console(ctx, "debug_mode", "cheat god 1", f"cheat stat maxhp,{MAX_LIFE}", f"cheat stat hitpoints,{MAX_LIFE}",
                 "cheat setmaxmana 1000", "cheat goto 2")
        ctx.game.click(*PLAYER)  # leave town-neutral mode
        time.sleep(3)
        for name, weapon, hand, two, usable in LOADOUTS:
            _equip(ctx, name, weapon, hand)
            for i, skill in enumerate(SKILLS):
                ctx.game.key(f"f{i + 1}")
                time.sleep(0.5)
                mark = len(plugin_log(ctx, PLUGIN))
                found: list[dict] = []
                for _ in range(ROUNDS if usable else 1):
                    _console(ctx, f"cheat stat hitpoints,{MAX_LIFE}", "cheat setmana 1000", f"cheat mspawn zombie1,{ZOMBIES}", pause=0.5)
                    time.sleep(2)
                    _cast(ctx)
                    found = cu.uses(plugin_log(ctx, PLUGIN)[mark:])
                    if usable and len(found) >= cu.MIN_USES:
                        break
                ctx.shot(f"{words.replace(' ', '-')}-{name}-{skill}")
                if usable:
                    number = cu.want(patched, two)
                    bad = cu.judge(found, skill, number)
                else:
                    bad = [f"{len(found)} calls with a hand axe, want none"] if found else []
                ctx.log(f"{words}: {name} skill {skill}: {len(found)} uses, "
                        f"(attacks, hits) {sorted({(u['attacks'], u['hits']) for u in found})} {bad or 'ok'}")
                problems += [f"{words}: {name} {skill}: {p}" for p in bad]
        text = plugin_log(ctx, PLUGIN)
        os.makedirs(ctx.run_dir, exist_ok=True)
        with open(os.path.join(ctx.run_dir, f"09-rules-{words.replace(' ', '-')}.log"), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    finally:
        ctx.game.stop()
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")
    return problems


@check("charge-up", tags=["charge-up", "game"])
def charge_up_hits(ctx):
    """Two server hits per use of the three charge-ups with every claw loadout; the control (cubase) gives D2R's one without two claws."""
    ctx.ensure_running()
    ctx.log(lod_checks.create_save_reload(ctx, CHAR, "assassin", class_pos=PORTRAIT, class_id=ASSASSIN))
    ctx.game.stop()
    _give_skills(ctx)
    problems = _state(ctx, "cutrace", True) + _state(ctx, "cutrace cubase", False)
    assert not problems, "; ".join(problems)
    return f"{len(SKILLS)} skills x {len(LOADOUTS)} loadouts: two hits per use with claws, control one without two claws, none with a hand axe"
