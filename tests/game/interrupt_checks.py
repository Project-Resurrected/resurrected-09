"""Game checks for the interrupt rules (#37): the 09-rules parts (evade, intgate, knockback) and the data patch are in the
running game, and a hit does not interrupt a kick or a sequence skill, as in 1.09d (D12).

Run after the skeleton checks (README.md "Game checks"), in a slot you locked:
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module interrupt_checks run interrupt --slot N
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module interrupt_checks run interrupt-control --slot N

Both checks make two Lord of Destruction characters like pets_checks does (a new character through the create screen, the
game closed, the save edited): Assassin `intkick` with Dragon Talon (255, a kick: mode 0xc) on F1, and Amazon `intjab` with
Jab (10, a sequence skill: mode 0x12) on F1 and Dodge (13) at level 20. Each fights in Hell, one act per round (`cheat goto <act>`), then 4 zombies
(`cheat mspawn zombie1,4`) every 5 s, max life 500 topped up every ~0.3 s (a hit needs damage of at least max life / 16 to
cause get-hit; `nokillbydamage` so a hit cannot kill; no `god`, no `invincible`: they stop the damage that sets the get-hit
flag). Run pr198n spawned 8 to 12 zombies at once and the character died under them within three rounds, after which no
request was made. F1, and shift plus the right button held with the cursor going round the character (a melee skill on the
ground only walks without shift). A hit on a player makes the server ask the start wrapper 0x42bfb0 for mode 4 (get-hit) or
9 (block); with the character in mode 0xc or 0x12, D2R's gate follows the skill's `interrupt` column (1 on all of these, so
D2R accepts: the hit interrupts), and 1.09d's refuses.

The verdict asserted is D2R's own answer, not the plugin's: the part `intwrap` (the word `wraptrace` in the off-file) logs
every player request to 0x42bfb0 with the return value, current mode, class, current skill and the mode after it.
  interrupt          `intgate` on. At least 3 requests for mode 4 or 9 with the Assassin in mode 0xc (class 6) and 3 with
                     the Amazon in mode 0x12 on Jab (class 0, skill 10); every such request returns 1 and leaves the mode as it was.
                     Also: the plugin log, the process bytes (nop at 0x44b13d, `cmp ebx,0xd` at 0x42c061, jump tables, the
                     two hooked entries), the built data, and a 0x34ce40 call from the reaction function (return 0x44adfb).
  interrupt-control  `intgate` in the off-file, wrapper trace still on: the same requests are made (at least 3 each) and
                     every one returns 0, the way D2R alone answers.

Mode 0x13 and extra mode-0xd evidence (probes, the test words `intprobe` and `kbprobe` in the off-file). The harness cannot
hold a player in knockback: zombies do not knock back. So the plugin asks D2R's own functions the question with the unit's
mode field set for that one call and put back (the call can advance the unit's seed: 0x42d840's bear (state 0x8c) and
concentration (0x2a) branches roll it; the Amazon here has neither), from inside a real request
(`intprobe`: after every 4th player request, the start wrapper's answer for requests 2, 3, 7, 10 as in mode 0xd (Amazon
only) and 4, 9, 2 as in mode 0x13) or a real hit (`kbprobe`: 0x34ce40 called from the reaction function, return 0x44adfb,
as in mode 0x13). Each character:
  mode 0x13   probe-verified, not played: at least 3 of each of the requests 4, 9 and 2, all returning 0. That only reads
              back the byte patch (0x42c108 -> 0x42c06a, a plain return 0) of 0x42bfb0, not 0x42ced0; and at least 3 probes
              of 0x34ce40 from the reaction function, all D2R 1 -> hook 0, where the 0 is computed by the probe from
              Answer(): the reaction function never sees mode 0x13. Both hold in both checks (the knockback part is on in
              the control too).
  mode 0xd    the Amazon, probe: at least 3 of each of the requests 2, 3, 7 and 10; with `intgate` on every one returns 1
              (1.09d refuses for classId 0); in the control the answers are recorded, not asserted.
The played mode-0xd arm: the Amazon's Dodge does happen, and the client does send commands during the animation (run
pr198n-era logs and run i212a: requested 0x12 and 0x2 in mode 0xd). `interrupt` asserts at least 3 of those real requests
(the round loop waits for them, up to MAX_ROUNDS), all returned 1 with the mode kept; `interrupt-control` records them.
The 0xd probe is extra evidence only: it keeps the Jab as the current skill, so D2R's passive Dodge / Param8 branch of
0x42d840 never runs in it, and in the control D2R alone mostly answers 1 to it too. A real mode-0x13 knockback was never
made by the game (zombies do not knock back); it is recorded if it appears (0x34ce40 answered false).
Not checked here: Evade playing its animation, the optional Sorceress Inferno control.
"""
import ctypes
import math
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root

import game_ctl  # noqa: E402
import lod_checks  # noqa: E402
from crushing_blow_checks import HELL, PLAYER, _modules  # noqa: E402
from modkit import saves  # noqa: E402
from modkit.tsv import Table  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, read  # noqa: E402
from skeleton_checks import PLAY, PLUGIN, _plugin_log  # noqa: E402

REACTION_RETURN = 0x44adfb
HOTKEYS = 0x28  # F1-F16 in the save: u32 skill ids
SKILL_LEVEL = 20
MAX_LIFE = 500
ROUND_SECONDS = 15  # a round: the hold loop, then the log is read
MAX_ROUNDS = 20  # real mode-0xd requests and kicks hit by a zombie are rare: 8 rounds were not enough (lane i212c-int)
ZOMBIES = 4  # per spawn
SPAWN_EVERY = 5.0  # seconds between spawns: the character kills them as fast as they come, so the pile stays small
NEED = 3  # requests per character, in the hooked run and in the control
TOPUP = 0.3  # seconds between life and mana top-ups

# name, class name, portrait on the create screen (measured from a screenshot at 1920x1080: Amazon x 490 px, Assassin 605 px; the
# portraits are not evenly spaced), class byte, first class skill id, [(skill id, level)], F1
KICK = dict(name="intkick", cls="assassin", pos=(0.315, 0.46), class_id=6, first=251, skills=((255, SKILL_LEVEL),), f1=255)
JAB = dict(name="intjab", cls="amazon", pos=(0.250, 0.46), class_id=0, first=6, skills=((10, SKILL_LEVEL), (13, SKILL_LEVEL)), f1=10)
# The play checks' Amazon: Jab on F1 and Impale (19, a sequence skill too) on F2, and all three passives that start mode 0xd: Dodge 13,
# Avoid 18 and Evade 29.
SKILL_DODGE, SKILL_AVOID, SKILL_EVADE, SKILL_IMPALE = 13, 18, 29, 19
AMAZON_PLAY = dict(JAB, name="intplay", skills=((10, SKILL_LEVEL), (SKILL_DODGE, SKILL_LEVEL), (SKILL_AVOID, SKILL_LEVEL),
                                         (SKILL_IMPALE, SKILL_LEVEL), (SKILL_EVADE, SKILL_LEVEL)), f2=SKILL_IMPALE)

# From the D2R dump (stamp 0x6ab3782c), unpatched: the entry bytes of the two hooked functions and the jump tables
ENTRY_TAKEOVER = bytes.fromhex("48895c240848896c24104889742418")  # 0x42d840
ENTRY_STATE = bytes.fromhex("40534883ec20488bd94885c9")  # 0x34ce40
TABLE_START = bytes.fromhex("47c042006ac0420061c0420061c0420085c042006ac0420061c042006ec0"
                            "42006ec0420085c042006ec042006ec042006ec042006ec042006ec042006ec042006ec042004cc042006ec0420085c04200")  # 0x42c0bc, 0x14 entries
TABLE_MOVE = bytes.fromhex("13cf42005ccf42005ccf42005ccf42004dcf42005ccf42005ccf420038cf"
                           "420038cf42004dcf420038cf420038cf420038cf420038cf420038cf420038cf420038cf420018cf420038cf42004dcf4200")  # 0x42cfc4, 0x14 entries
SLOT13 = 0x13 * 4

# interrupt: wrapper mode 0xC class 6 requested 0x4 skill -1 forced 0 -> ret 1 mode after 0xc
WRAPPER = re.compile(r"interrupt: wrapper mode 0x([0-9a-f]+) class (-?\d+) requested 0x([0-9a-f]+) skill (-?\d+) forced (-?\d+) "
                     r"(?:reqskill (-?\d+) )?-> ret (-?\d+) mode after 0x([0-9a-f]+)")
# interrupt: move wrapper mode 0x13 class 0 requested 0x2 skill -1 -> ret 0 mode after 0x2   (0x42ced0)
MOVE = re.compile(r"interrupt: move wrapper mode 0x([0-9a-f]+) class (-?\d+) requested 0x([0-9a-f]+) skill (-?\d+) -> ret (-?\d+) mode after 0x([0-9a-f]+)")
KNOCKBACK = re.compile(r"knockback: caller \+0x([0-9a-f]+) mode 0x([0-9a-f]+) D2R (\d) -> (\d)")
# interrupt: probe mode 0xd class 0 requested 0x2 -> ret 1
PROBE = re.compile(r"interrupt: probe mode 0x([0-9a-f]+) class (-?\d+) requested 0x([0-9a-f]+) -> ret (-?\d+)( \(faulted\))?")
# knockback: probe mode 0x13 D2R 1 -> 0
KB_PROBE = re.compile(r"knockback: probe mode 0x([0-9a-f]+) D2R (\d) -> (\d)( \(faulted\))?")
HIT_REQUESTS = (4, 9)  # get-hit, block


def _table(path: Path, row: str, cols: list[str]) -> list[str]:
    lines = path.read_text(encoding="latin-1").splitlines()
    head = lines[0].split("\t")
    for line in lines[1:]:
        cells = line.split("\t")
        if cells[0] == row:
            return [cells[head.index(c)] for c in cols]
    raise AssertionError(f"{path}: no row {row!r}")


def _check_data(ctx) -> str:
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    for bank in (excel, excel / "base"):
        for row in ("Normal", "Nightmare", "Hell"):
            got = _table(bank / "difficultylevels.txt", row, ["PlayerHitReactBufferVSPlayer", "PlayerHitReactBufferVSMonster"])
            assert got == ["0", "0"], f"{bank.name}/difficultylevels {row}: buffers {got}, want 0 and 0"
        for row, want in (("Dodge", "0"), ("Avoid", "0"), ("Evade", "")):
            got = _table(bank / "skills.txt", row, ["Param8"])[0]
            assert got == want, f"{bank.name}/skills {row}: Param8 {got!r}, want {want!r}"
    return "built data (both banks): hit-react buffers 0 on three rows, Dodge/Avoid Param8 0, Evade blank"


def _check_process(ctx, hooked: bool) -> str:
    h = k32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, ctx.game.pids()[0])
    assert h, f"OpenProcess failed ({ctypes.get_last_error()})"
    try:
        mods = _modules(h)
        exe = next(v for k, v in mods.items() if k.startswith("d2r") and k.endswith(".exe"))[0]

        def at(rva: int, n: int) -> bytes:
            return read(h, exe + rva, n)

        assert at(0x44B13D, 8) == bytes.fromhex("ba440000000f1f00"), f"0x44b13d is {at(0x44B13D, 8).hex()}"
        assert at(0x42C061, 9) == bytes.fromhex("83fb0d740484d27531"), f"0x42c061 is {at(0x42C061, 9).hex()}"
        for rva, original in ((0x42C0BC, TABLE_START), (0x42CFC4, TABLE_MOVE)):
            got = at(rva, len(original))
            assert got[:SLOT13] == original[:SLOT13] and got[SLOT13 + 4:] == original[SLOT13 + 4:], (
                f"table at 0x{rva:x}: an entry besides 0x13 changed: {got.hex()}")
        assert at(0x42C0BC + SLOT13, 4) == bytes.fromhex("6ac04200"), "0x42c108 is not 0x42c06a"
        assert at(0x42D010, 4) == bytes.fromhex("5ccf4200"), "0x42d010 is not 0x42cf5c"
        if hooked:
            assert at(0x42D840, len(ENTRY_TAKEOVER)) != ENTRY_TAKEOVER, "0x42d840 still holds D2R's entry bytes (not hooked)"
        else:
            assert at(0x42D840, len(ENTRY_TAKEOVER)) == ENTRY_TAKEOVER, "0x42d840 is hooked although intgate is off"
        assert at(0x34CE40, len(ENTRY_STATE)) != ENTRY_STATE, "0x34ce40 still holds D2R's entry bytes (not hooked)"
        return ("process: nop at 0x44b13d, cmp ebx,0xd at 0x42c061, slot 0x13 of both jump tables moved and the other 19 entries "
                "of each as D2R's, 0x42d840 " + ("hooked" if hooked else "D2R's own (intgate off)") + " and 0x34ce40 hooked")
    finally:
        k32.CloseHandle(h)




def _wrapper_lines(text: str) -> list[tuple[int, int, int, int, int, int, int]]:
    """(mode, class, requested, skill, forced, return value, mode after) of every logged player request to 0x42bfb0."""
    return [(int(m[1], 16), int(m[2]), int(m[3], 16), int(m[4]), int(m[5]), int(m[7]), int(m[8], 16))
            for m in WRAPPER.finditer(text)]


def _wrapper_full(text: str) -> list[dict]:
    """The same lines of 0x42bfb0 as dicts, with the skill the request carried (reqskill, -1 when none or not logged), and the
    lines of 0x42ced0 (move=True, no carried skill) in log order."""
    out = []
    for m in re.finditer(WRAPPER.pattern + "|" + MOVE.pattern, text):
        if m[1] is not None:
            out.append(dict(move=False, mode=int(m[1], 16), cls=int(m[2]), req=int(m[3], 16), skill=int(m[4]), forced=int(m[5]),
                            reqskill=int(m[6]) if m[6] is not None else -1, ret=int(m[7]), after=int(m[8], 16)))
        else:
            out.append(dict(move=True, mode=int(m[9], 16), cls=int(m[10]), req=int(m[11], 16), skill=int(m[12]), forced=0, reqskill=-1,
                            ret=int(m[13]), after=int(m[14], 16)))
    return out


def _hit_requests(lines, mode: int, cls: int, skill: int | None = None) -> list[tuple[int, ...]]:
    """The requests for get-hit or block made while the player is in `mode` (and on `skill` when given)."""
    return [w for w in lines if w[0] == mode and w[1] == cls and w[2] in HIT_REQUESTS and (skill is None or w[3] == skill)]


def _give_skills(ctx, who: dict) -> None:
    """With the game closed: the character's class skills at SKILL_LEVEL, F1 on the attack skill, Hell open and current."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{who['name']}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)  # an extended save: 16-bit stat ids
    assert s.data[0x18] == who["class_id"], f"{who['name']} is class {s.data[0x18]}, want a {who['cls']} ({who['class_id']})"
    for skill, level in who["skills"]:
        s.set_class_skill(skill - who["first"], level)
    s.data[HOTKEYS:HOTKEYS + 4] = who["f1"].to_bytes(4, "little")
    if "f2" in who:
        s.data[HOTKEYS + 4:HOTKEYS + 8] = who["f2"].to_bytes(4, "little")
    s.data[0x15] = 0x0f  # progression: every difficulty done
    s.data[0x98:0x9b] = b"\x00\x00\x80"  # Normal, Nightmare, Hell: Hell current, act 1
    s.save()
    got = s.class_skills()
    assert all(got[skill - who["first"]] == level for skill, level in who["skills"]), got.hex()


def _ring(ctx, k: int, radius: float = 0.05) -> tuple[int, int]:
    """Client pixels of the k-th of 8 points around the character: the cursor goes round the adjacent zombies."""
    w, h = game_ctl.client_size(ctx.game.need_window())
    a = k * math.pi / 4
    return int((PLAYER[0] + radius * math.cos(a)) * w), int((PLAYER[1] + radius * 1.5 * math.sin(a)) * h)


def _topup(ctx, mana: bool = False) -> None:
    ctx.game.console(f"cheat stat hitpoints,{MAX_LIFE}", timeout=2.0)
    if mana:
        ctx.game.console("cheat setmana 500", timeout=2.0)


def _hold_round(ctx, seconds: float, kind: str = "fight") -> None:
    """Shift and the right button held (a melee skill goes off at the cursor) with the cursor going round the character,
    topping life and mana up every TOPUP seconds and spawning ZOMBIES every SPAWN_EVERY seconds. The button goes down as a
    window message and in the harness block. `kind`: "fight" as above; "frog" adds two frog demons to every spawn (their spit
    knocks a player back 33% of the time; zombies never do); "walk" holds the left button instead, without shift, with the cursor
    on a wide ring, so the character walks while the zombies hit him (Evade starts only for a moving player)."""
    hn = ctx.game.need_harness()
    hwnd = ctx.game.need_window()
    hn.activate()
    walk = kind == "walk"
    down, down_msg, up_msg, wparam = (1, game_ctl.WM_LBUTTONDOWN, game_ctl.WM_LBUTTONUP, 1) if walk else (
        2, game_ctl.WM_RBUTTONDOWN, game_ctl.WM_RBUTTONUP, 2)
    hn.set_mods([] if walk else ["shift"])

    def lp(xy):
        return ((xy[1] & 0xFFFF) << 16) | (xy[0] & 0xFFFF)

    radius = 0.14 if walk else 0.05
    xy = _ring(ctx, 0, radius)
    hn.move(*xy)
    game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, 0, lp(xy))
    time.sleep(0.3)
    start, k, last_move, n, last_spawn = time.monotonic(), 0, 0.0, 0, 0.0
    try:
        hn.buttons(down)
        game_ctl.post(hwnd, down_msg, wparam, lp(xy))
        while time.monotonic() - start < seconds:
            if time.monotonic() - last_spawn > SPAWN_EVERY:
                ctx.game.console(f"cheat mspawn zombie1,{ZOMBIES}", timeout=2.0)
                if kind == "frog":
                    ctx.game.console("cheat mspawn frogdemon1,2", timeout=2.0)
                last_spawn = time.monotonic()
            if time.monotonic() - last_move > 1.5:
                xy = _ring(ctx, k, radius)
                hn.move(*xy)
                game_ctl.post(hwnd, game_ctl.WM_MOUSEMOVE, wparam, lp(xy))
                k, last_move = k + 1, time.monotonic()
            n += 1
            _topup(ctx, n % 4 == 0)
            time.sleep(TOPUP)
            hn.buttons(0)  # a new press every pass: one press (or a held button) started a single kick in 60 s
            game_ctl.post(hwnd, up_msg, 0, lp(xy))
            time.sleep(0.05)
            hn.buttons(down)
            game_ctl.post(hwnd, down_msg, wparam, lp(xy))
    finally:
        hn.buttons(0)
        game_ctl.post(hwnd, up_msg, 0, lp(xy))
        hn.set_mods([])


def _enter(ctx) -> None:
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)  # the main menu answers clicks late after a fresh install (a 3 s wait stuck on character select)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)


ACTS = (2, 3, 1, 4, 5)  # one act per round: zombies that are not killed stay behind, a pile of 150 in one place stalled the fight


def _setup(ctx, rnd: int = 0) -> None:
    """The round's act (a fresh area, so the zombies of earlier rounds are left behind; goto also brings a dead character
    back from town) and full life and mana. The zombies come from the hold loop."""
    for cmd in (f"cheat goto {ACTS[rnd % len(ACTS)]}", "cheat setmaxmana 500", f"cheat stat maxhp,{MAX_LIFE}",
                f"cheat stat hitpoints,{MAX_LIFE}", "cheat setmana 500"):
        ctx.game.console(cmd)
        time.sleep(0.5)
    time.sleep(3)


def _play(ctx, who: dict, hooked: bool, mark_text: dict) -> dict:
    """Makes the character, edits the save, fights in Hell until `NEED` hit requests arrive in the character's attack mode
    (or MAX_ROUNDS). Returns the evidence: the log text of the whole session."""
    ctx.ensure_running()  # create_save_reload wants the harness first, then restarts the game itself
    made = lod_checks.create_save_reload(ctx, who["name"], who["cls"], class_pos=who["pos"], class_id=who["class_id"])
    ctx.log(made)
    ctx.game.stop()
    _give_skills(ctx, who)
    _enter(ctx)
    ctx.shot(f"{who['name']}-entered")
    log0 = _plugin_log(ctx)
    for word in ("evade", "intgate", "knockback", "intwrap"):
        assert f"{PLUGIN}: {word} " in log0, f"09-rules logged nothing for {word}: the plugin is not loaded?"
    for word in ("evade", "knockback", "intwrap"):
        assert f"{PLUGIN}: {word} on" in log0, f"09-rules' {word} part is not on: {re.findall(rf'{word} [^\n]*', log0)}"
    if hooked:
        assert f"{PLUGIN}: intgate on" in log0, f"09-rules' intgate part is not on: {re.findall(r'intgate [^\n]*', log0)}"
    else:
        assert f"{PLUGIN}: intgate off" in log0, f"09-rules' intgate part is not off: {re.findall(r'intgate [^\n]*', log0)}"
    if who is KICK:
        mark_text["proc"] = _check_process(ctx, hooked)
    for cmd in ("debug_mode", "cheat invincible 0", "cheat god 0", "cheat nokillbydamage 1"):
        ctx.game.console(cmd)
        time.sleep(0.5)
    mode, cls, skill = (0xc, 6, None) if who is KICK else (0x12, 0, 10)
    start = len(log0)
    for rnd in range(MAX_ROUNDS):
        _setup(ctx, rnd)
        ctx.game.key("f1")
        time.sleep(0.5)
        _hold_round(ctx, ROUND_SECONDS)
        lines = _wrapper_lines(_plugin_log(ctx)[start:])
        got = _hit_requests(lines, mode, cls, skill)
        ctx.log(f"{who['name']} round {rnd + 1}: {len(lines)} player requests, {len(got)} hit requests in mode 0x{mode:x}, "
                f"returns {sorted({w[5] for w in got})}")
        text = _plugin_log(ctx)[start:]
        real_anim = len(_real_anim(_wrapper_lines(text))) if (hooked and who is JAB) else NEED
        if len(got) >= NEED and real_anim >= NEED and _probes_enough(who, text):
            break
    ctx.shot(f"{who['name']}-fought")
    Path(ctx.run_dir, f"{who['name']}-09-rules.log").write_text(_plugin_log(ctx), encoding="utf-8")  # the game's next start rewrites it
    return {"text": _plugin_log(ctx)[start:], "log": _plugin_log(ctx)}


def _verify_char(who: dict, text: str, hooked: bool) -> str:
    lines = _wrapper_lines(text)
    mode, cls, skill = (0xc, 6, None) if who is KICK else (0x12, 0, 10)
    got = _hit_requests(lines, mode, cls, skill)
    where = f"{who['name']} (class {cls}, mode 0x{mode:x}" + (f", skill {skill}" if skill is not None else "") + ")"
    dist = {}
    for w in lines:
        dist[(w[0], w[2], w[5])] = dist.get((w[0], w[2], w[5]), 0) + 1
    seen = ", ".join(f"(0x{k[0]:x}->0x{k[1]:x} ret {k[2]}): {v}" for k, v in sorted(dist.items()))
    want = 1 if hooked else 0
    wrong = [w for w in got if w[5] != want]
    assert len(got) >= NEED, (f"{where}: {len(got)} requests for get-hit (4) or block (9) in {NEED} needed, {len(lines)} player "
                              f"requests seen; (current mode -> requested, return): count: {seen}")
    assert not wrong, (f"{where}: {len(wrong)} of {len(got)} hit requests returned {sorted({w[5] for w in wrong})}, "
                       f"{'refused (1)' if hooked else 'accepted (0)'} was needed: {wrong[:3]}")
    if hooked:
        moved = [w for w in got if w[6] != mode]
        assert not moved, f"{where}: a refused request still changed the mode: {moved[:3]}"
    return f"{where}: {len(got)} hit requests, all returned {want}"


def _probes_enough(who: dict, text: str) -> bool:
    """True when the round loop may stop: NEED probes of every request _verify_probes asks for."""
    probes = [(int(m[1], 16), int(m[2]), int(m[3], 16)) for m in PROBE.finditer(text)]
    wanted = [(0x13, r) for r in (4, 9, 2)] + ([(0xd, r) for r in (2, 3, 7, 10)] if who["class_id"] == 0 else [])
    return (all(sum(1 for p in probes if (p[0], p[2]) == w) >= NEED for w in wanted)
            and sum(1 for _ in KB_PROBE.finditer(text)) >= NEED)


def _verify_probes(who: dict, text: str, hooked: bool) -> str:
    """Modes 0xd and 0x13, asked of D2R's functions from inside real requests and hits (see the module docstring)."""
    probes = [(int(m[1], 16), int(m[2]), int(m[3], 16), int(m[4]), bool(m[5])) for m in PROBE.finditer(text)]
    kb = [(int(m[1], 16), int(m[2]), int(m[3]), bool(m[4])) for m in KB_PROBE.finditer(text)]
    name = who["name"]
    faulted = [p for p in probes if p[4]] + [k for k in kb if k[3]]
    assert not faulted, f"{name}: a probe faulted: {faulted[:3]}"
    said = []
    for requested in (4, 9, 2):
        got = [p for p in probes if p[0] == 0x13 and p[2] == requested]
        assert len(got) >= NEED, f"{name}: {len(got)} probes of request 0x{requested:x} in mode 0x13 in {NEED} needed ({len(probes)} probes in all)"
        bad = [p for p in got if p[3] != 0]
        assert not bad, f"{name}: request 0x{requested:x} in mode 0x13 returned {sorted({p[3] for p in bad})}, 0 (allowed) was needed: {bad[:3]}"
        said.append(f"0x{requested:x}")
    assert len(kb) >= NEED, f"{name}: {len(kb)} probes of 0x34ce40 from the reaction function in {NEED} needed"
    bad = [k for k in kb if (k[1], k[2]) != (1, 0)]
    assert not bad, f"{name}: 0x34ce40 probe as mode 0x13 was not D2R 1 -> 0: {bad[:3]}"
    out = (f"{name} mode 0x13: requests {'/'.join(said)} allowed by the wrapper ({sum(1 for p in probes if p[0] == 0x13)} probes), "
           f"{len(kb)} 0x34ce40 probes from the reaction function D2R 1 -> 0")
    if who["class_id"] == 0:
        seen = {}
        for requested in (2, 3, 7, 10):
            got = [p for p in probes if p[0] == 0xd and p[1] == 0 and p[2] == requested]
            assert len(got) >= NEED, f"{name}: {len(got)} probes of request 0x{requested:x} in mode 0xd in {NEED} needed"
            seen[requested] = sorted({p[3] for p in got})
            if hooked:
                bad = [p for p in got if p[3] != 1]
                assert not bad, f"{name}: request 0x{requested:x} in mode 0xd for class 0 returned {seen[requested]}, 1 (refused) was needed: {bad[:3]}"
        out += "; mode 0xd (class 0) returns by request " + ", ".join(f"0x{r:x}: {v}" for r, v in seen.items()) + (
            "" if hooked else " (D2R alone, recorded)")
    return out


ALWAYS_PASS = (0, 1, 5, 0x11)  # requested modes 1.09d's request gate lets through whatever the current mode is


def _real_anim(lines) -> list[tuple[int, ...]]:
    """The requests the game itself made for an Amazon in the Dodge animation (mode 0xd): a walk, run, attack or a sequence
    skill (0x12), as the client sends them. Requests 0, 1, 5 and 0x11 pass 1.09d's gate, so they say nothing about the rule."""
    return [w for w in lines if w[0] == 0xd and w[1] == 0 and w[2] not in ALWAYS_PASS]


def _arms(text: str) -> str:
    """The two arms the harness may not reach: recorded, and checked when they do appear. Never counts as a pass."""
    lines = _wrapper_lines(text)
    anim = _real_anim(lines)
    anim_any = [w for w in lines if w[0] == 0xd]
    knock = [(int(m[1], 16), int(m[2], 16), int(m[3]), int(m[4])) for m in KNOCKBACK.finditer(text) if int(m[2], 16) == 0x13]
    kb_req = [w for w in lines if w[0] == 0x13]
    return (f"mode 0xd: {len(anim_any)} player requests made in Dodge, {len(anim)} that 1.09d's gate decides (requested {sorted({hex(w[2]) for w in anim})}, returns {sorted({w[5] for w in anim})}); "
            f"mode 0x13: {len(knock)} 0x34ce40 calls in knockback (answers {sorted({k[3] for k in knock})}), {len(kb_req)} "
            f"wrapper requests from it (returns {sorted({w[5] for w in kb_req})})")


def _run(ctx, hooked: bool):
    data = _check_data(ctx)
    texts = {}
    done = []
    full = ""
    proc = {}
    problems = []
    for who in (KICK, JAB):
        ctx.game.stop()
        ev = _play(ctx, who, hooked, proc)
        texts[who["name"]] = ev["text"]
        full = ev["log"]
        try:
            done.append(_verify_char(who, ev["text"], hooked))
        except AssertionError as e:  # the other character is still played: one run shows both
            problems.append(str(e))
            done.append(f"{who['name']}: FAILED")
        try:
            done.append(_verify_probes(who, ev["text"], hooked))
        except AssertionError as e:
            problems.append(str(e))
            done.append(f"{who['name']} probes: FAILED")
    if hooked:
        reaction = [(int(m[2], 16), int(m[3]), int(m[4])) for m in KNOCKBACK.finditer(full) if int(m[1], 16) == REACTION_RETURN]
        if not reaction:
            problems.append("no 0x34ce40 call from the reaction function (return address 0x44adfb) was logged: the hook cannot tell its caller")
        for mode, orig, out in reaction:
            want = 0 if mode == 0x13 else orig
            if out != want:
                problems.append(f"34ce40 from the reaction function, mode 0x{mode:x}: D2R {orig} -> {out}, want {want}")
    arms = _arms(texts[JAB["name"]])
    anim = _real_anim(_wrapper_lines(texts[JAB["name"]]))
    if hooked:  # the played 0xd arm: the game's own requests during a real Dodge animation
        if len(anim) < NEED:
            problems.append(f"intjab: {len(anim)} real requests in mode 0xd for class 0 in {NEED} needed")
        if not all(w[5] == 1 and w[6] == 0xd for w in anim):
            problems.append(f"a real request in mode 0xd for class 0 was not refused (1, mode kept): {anim[:3]}")
    for m in KNOCKBACK.finditer(texts[JAB["name"]]):
        if int(m[2], 16) == 0x13 and int(m[1], 16) == REACTION_RETURN and int(m[4]) != 0:
            problems.append(f"34ce40 in knockback answered {m[4]}, want 0")
    summary = f"{data}; {proc['proc']}; " + "; ".join(done) + f"; real, recorded: {arms}"
    ctx.log(summary)
    assert not problems, " | ".join(problems) + " || " + summary
    return summary


def _with_off_words(ctx, words: str, fn):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " " + words, encoding="utf-8")
    try:
        return fn()
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


@check("interrupt", tags=["interrupt", "game"])
def interrupt_rules(ctx):
    """With intgate on, a hit's get-hit or block request in a kick (mode 0xc) or Jab (mode 0x12) is refused by D2R's wrapper."""
    return _with_off_words(ctx, "inttrace kbtrace wraptrace intprobe kbprobe", lambda: _run(ctx, True))


@check("interrupt-control", tags=["interrupt", "game"])
def interrupt_control(ctx):
    """The same fights with intgate off: D2R accepts those requests (the hit interrupts the kick and the Jab)."""
    return _with_off_words(ctx, "intgate inttrace kbtrace wraptrace intprobe kbprobe", lambda: _run(ctx, False))


# ---- The play checks (#212): one Amazon, every real event the first checks could not make ---------------------------------------

ROUND_KINDS = ("fight", "frog", "walk", "impale")
MAX_PLAY_ROUNDS = 32
WALK_ROUNDS_CONTROL = 3  # the control has no evade start to wait for: it walks this many rounds (D2R alone never starts Evade)


def _amazon_counts(text: str) -> dict:
    """What the play checks count in a log: every number is a real request or start the game made, none a probe."""
    full = _wrapper_full(text)
    real_anim = [w for w in full if not w["move"] and w["mode"] == 0xd and w["cls"] == 0 and w["req"] not in ALWAYS_PASS]
    jab = [w for w in full if not w["move"] and w["mode"] == 0x12 and w["cls"] == 0 and w["skill"] == 10 and w["req"] in HIT_REQUESTS]
    impale = [w for w in full if not w["move"] and w["mode"] == 0x12 and w["cls"] == 0 and w["skill"] == SKILL_IMPALE
              and w["req"] in HIT_REQUESTS]
    knock_starts = [w for w in full if w["req"] == 0x13 and w["ret"] == 0]
    in_knock = [w for w in full if w["mode"] == 0x13 and w["req"] not in ALWAYS_PASS]
    starts = {sk: [w for w in full if not w["move"] and w["req"] == 0xd and w["reqskill"] == sk and w["ret"] == 0]
              for sk in (SKILL_DODGE, SKILL_AVOID, SKILL_EVADE)}
    return dict(full=full, real_anim=real_anim, jab=jab, impale=impale, knock_starts=knock_starts, in_knock=in_knock, starts=starts)


def _kind_done(kind: str, c: dict, hooked: bool, rounds_done: dict) -> bool:
    """True when the round kind has nothing left to prove (see _verify_play for what each count must satisfy)."""
    if kind == "fight":
        mine = c["real_anim"] if hooked else [w for w in c["real_anim"] if w["ret"] == 0]
        return len(c["jab"]) >= NEED and len(mine) >= NEED
    if kind == "frog":
        return len(c["in_knock"]) >= NEED and len({w["move"] for w in c["in_knock"]}) == 2
    if kind == "walk":
        return len(c["starts"][SKILL_EVADE]) >= NEED if hooked else rounds_done.get("walk", 0) >= WALK_ROUNDS_CONTROL
    return len(c["impale"]) >= NEED


def _play_amazon(ctx, hooked: bool) -> str:
    """Makes the Amazon and fights in rounds of four kinds until each kind is done (or MAX_PLAY_ROUNDS). Returns the log text."""
    who = AMAZON_PLAY
    ctx.ensure_running()
    ctx.log(lod_checks.create_save_reload(ctx, who["name"], who["cls"], class_pos=who["pos"], class_id=who["class_id"]))
    ctx.game.stop()
    _give_skills(ctx, who)
    _enter(ctx)
    ctx.shot(f"{who['name']}-entered")
    log0 = _plugin_log(ctx)
    for word in ("evade", "intgate", "knockback", "intwrap"):
        assert f"{PLUGIN}: {word} " in log0, f"09-rules logged nothing for {word}: the plugin is not loaded?"
    for word in ("evade", "intgate", "knockback"):
        want = "on" if hooked else "off"
        assert f"{PLUGIN}: {word} {want}" in log0, f"09-rules' {word} part is not {want}: {re.findall(word + ' [^\\n]*', log0)}"
    assert f"{PLUGIN}: intwrap on" in log0, "the start-wrapper trace is not on"
    for cmd in ("debug_mode", "cheat invincible 0", "cheat god 0", "cheat nokillbydamage 1"):
        ctx.game.console(cmd)
        time.sleep(0.5)
    start = len(log0)
    rounds_done: dict = {}
    for rnd in range(MAX_PLAY_ROUNDS):
        counts = _amazon_counts(_plugin_log(ctx)[start:])
        todo = [k for k in ROUND_KINDS if not _kind_done(k, counts, hooked, rounds_done)]
        if not todo:
            break
        kind = todo[rnd % len(todo)]
        rounds_done[kind] = rounds_done.get(kind, 0) + 1
        _setup(ctx, rnd)
        ctx.game.key("f2" if kind == "impale" else "f1")
        time.sleep(0.5)
        _hold_round(ctx, ROUND_SECONDS, "fight" if kind == "impale" else kind)
        c = _amazon_counts(_plugin_log(ctx)[start:])
        ctx.log(f"{who['name']} round {rnd + 1} ({kind}): jab {len(c['jab'])}, impale {len(c['impale'])}, real 0xd {len(c['real_anim'])} "
                f"(accepted {sum(1 for w in c['real_anim'] if w['ret'] == 0)}), knockback starts {len(c['knock_starts'])}, "
                f"requests in knockback {len(c['in_knock'])}, starts {({k: len(v) for k, v in c['starts'].items()})}")
    ctx.shot(f"{who['name']}-fought")
    Path(ctx.run_dir, f"{who['name']}-09-rules.log").write_text(_plugin_log(ctx), encoding="utf-8")
    return _plugin_log(ctx)[start:]


def _verify_play(text: str, hooked: bool) -> str:
    c = _amazon_counts(text)
    problems = []
    want = 1 if hooked else 0
    summary = []

    def kept(ws):
        return all(w["after"] == w["mode"] for w in ws)

    # 1. Mode 0xd: the game's own requests during a real Dodge, Avoid or Evade animation (current skill logged)
    anim = c["real_anim"]
    accepted = [w for w in anim if w["ret"] == 0]
    skills = sorted({w["skill"] for w in anim})
    if hooked:
        if len(anim) < NEED:
            problems.append(f"mode 0xd: {len(anim)} real requests in {NEED} needed")
        if not all(w["ret"] == 1 and w["after"] == 0xd for w in anim):
            problems.append(f"mode 0xd: a real request was not refused with the mode kept: {[w for w in anim if w['ret'] != 1][:3]}")
    else:
        if len(accepted) < NEED:
            problems.append(f"mode 0xd control: {len(accepted)} real requests D2R alone accepted ({len(anim)} made) in {NEED} needed")
    summary.append(f"mode 0xd: {len(anim)} real requests (current skills {skills}), returns {sorted({w['ret'] for w in anim})}, "
                   f"{len(accepted)} accepted")
    # 2. Jab and Impale (sequence mode 0x12) as before
    for name, ws in (("Jab", c["jab"]), ("Impale", c["impale"])):
        if len(ws) < NEED:
            problems.append(f"{name}: {len(ws)} hit requests in {NEED} needed")
        bad = [w for w in ws if w["ret"] != want]
        if bad:
            problems.append(f"{name}: {len(bad)} of {len(ws)} hit requests returned {sorted({w['ret'] for w in bad})}, {want} was needed")
        if hooked and not kept(ws):
            problems.append(f"{name}: a refused request still changed the mode")
        summary.append(f"{name} {len(ws)} hit requests, returns {sorted({w['ret'] for w in ws})}")
    # 3. Mode 0x13: a real knockback (an accepted request for 0x13), and the requests made inside it, by both wrappers
    ks, ik = c["knock_starts"], c["in_knock"]
    byw = {m: [w for w in ik if w["move"] == m] for m in (False, True)}
    if hooked:
        if not ks:
            problems.append("mode 0x13: no real knockback started (no accepted request for 0x13)")
        if len(ik) < NEED:
            problems.append(f"mode 0x13: {len(ik)} requests made in knockback in {NEED} needed")
        bad = [w for w in ik if w["ret"] != 0]
        if bad:
            problems.append(f"mode 0x13: {len(bad)} requests in knockback were not allowed (0): {bad[:3]}")
        if not byw[False]:
            problems.append("mode 0x13: no request reached 0x42bfb0 in knockback")
        if not byw[True]:
            problems.append("mode 0x13: no request reached 0x42ced0 in knockback (its jump-table entry is not proven)")
    else:
        if not ik:
            problems.append("mode 0x13 control: no request in knockback")
        elif all(w["ret"] == 0 for w in ik):
            problems.append(f"mode 0x13 control: D2R alone allowed all {len(ik)} requests in knockback: the difference is not shown")
    summary.append(f"mode 0x13: {len(ks)} knockback starts, {len(ik)} requests in it (0x42bfb0 {len(byw[False])}, 0x42ced0 {len(byw[True])}), "
                   f"returns {sorted({w['ret'] for w in ik})}")
    # 4. Evade: the animation starts (an accepted request for 0xd that carries skill 29; the mode field changes after the call returns)
    ev = c["starts"][SKILL_EVADE]
    others = {name: len(c["starts"][sk]) for name, sk in (("Dodge", SKILL_DODGE), ("Avoid", SKILL_AVOID))}
    if hooked and len(ev) < NEED:
        problems.append(f"Evade: {len(ev)} animation starts in {NEED} needed (Dodge and Avoid started {others})")
    if not hooked and ev:
        problems.append(f"Evade control: {len(ev)} animation starts with the evade part off")
    summary.append(f"animation starts {len(ev)} Evade, {others}")
    out = "; ".join(summary)
    assert not problems, " | ".join(problems) + " || " + out
    return out


def _play_check(ctx, hooked: bool) -> str:
    text = _play_amazon(ctx, hooked)
    summary = _verify_play(text, hooked)
    ctx.log(summary)
    return summary


@check("interrupt-play", tags=["interrupt", "game"])
def interrupt_play(ctx):
    """An Amazon with Jab, Impale, Dodge, Avoid and Evade fights zombies and frog demons: every real mode-0xd request, knockback and
    Evade start is read from the wrappers' trace (#212). All parts on."""
    return _with_off_words(ctx, "inttrace kbtrace wraptrace", lambda: _play_check(ctx, True))


@check("interrupt-play-control", tags=["interrupt", "game"])
def interrupt_play_control(ctx):
    """The same fights with `intgate`, `knockback` and `evade` off: D2R alone."""
    return _with_off_words(ctx, "intgate knockback evade inttrace kbtrace wraptrace", lambda: _play_check(ctx, False))
