"""Game check for crushing blow (#28, #117): the divisors are 1.09d's. A boss, champion or unique loses life / 10 (stock
D2R: life / 8 for a boss, life / 4 for a champion or unique), any other monster life / 4, less the target's damage
resist percent. D2RCore's sink rounds the resist step of a blow of 0x100001 or more as (blow / 100) * resist, not 1.09d's
blow * resist / 100 (#155); 09-rules patches the jl at 0x3cedec into a jmp, so every blow is compared against
`crushing_blow.classic`, exact 1.09d. A big blow was logged once in game, on a unique in PR #146's
run rev146 (the unit test's life 19469256 comes from it); run pr155 logged none (max life seen 135168). The exact step of a
big blow is pinned by the unit test (tests/game/test_crushing_blow.py), the running process is checked for the patched
branch, and a big blow, if one is logged, is counted and compared like any other; a run need not reach one.

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module crushing_blow_checks run crushing-blow --slot N

The check closes the game, unlocks Hell on `lodcheck`, enters Hell, sets crushing blow 100% (the roll is D2R's own and
untouched, so a certain proc makes every hit a sample) and a big max life, hits plain zombies (no boss fight, no Andariel: at most 3 rounds of 8 swings, 9 minutes), then with `cheat nominions 1` spawns a
plain Putrid Defiler (spawned at the character with `cheat mspawn <Id>,2` or `cheat monster player !547`, hit where the character stands, no search or walk) and a Maggot Queen (walked to), then toggles
`cheat champions` and spawns `cheat monster player unique:5` for a champion, toggles it again for a unique (respawning when the
other kind comes out), each hit with shift-attacks, and `cheat resetnominions`. 09-rules' crushing_blow part logs each blow (cbtrace in the off-file): target type, class id, pet, boss, the monster
type flags (2 super unique, 4 champion, 8 unique, 0x10 minion), the base fed to D2R's code, the life around it and the target's resist. Every logged blow is checked exactly against the model.

Required, each exactly on the model: normal-monster blows (type flags 0, life / 4), a champion blow (bit 4 set, life / 10) and
a unique blow (bit 8 set, bits 2 and 4 clear, life / 10). The type flags are tested by bit, never by equality: a unique made
by the console carries 1|8, a champion 1|4|8. The hook queries D2R's 0x38e870 once per flag, and it answers a bool; a run
where no champion or no unique was hit fails.
A plain Defiler blow (class 546-550, no type flags: life / 4, not flagged by 1.09d) and a Maggot Queen blow (class 284-288:
life / 10, fed base 10) are required too. The console spawns the queen with type flag 8, so her blow proves the divisor and
the fed base, not the class rule, which only the C++ unit test covers. An act boss is not fought. The check also reads the running process instead (as dr_cap_checks.py does): D2RCore's stamp,
the `ff 25` jump at the sink's entry into the 09-rules DLL, the three D2RCore import slots the sink calls its boss
predicates through (they must be the D2R functions the hook calls), the boss doubling `add ebx, ebx`, the player
count term's imm8 (0) and the resist branch (`eb 1a`).
"""
import ctypes
import math
import os
import re
import struct
import sys
import time
from ctypes import wintypes
from pathlib import Path

import game_checks
import game_ctl
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit.saves import finalize  # noqa: E402

import crushing_blow  # noqa: E402
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, psapi, read  # noqa: E402
from skeleton_checks import CHAR, PLAY, PLUGIN, _plugin_log  # noqa: E402

HELL = (0.5, 0.542)  # in the Select Difficulty dialog after Play
PLAYER = (0.5, 0.45)  # the character on screen
CHANCE = 100
MAX_LIFE, LIFE = 100000, 50000
WANT_NORMAL, WANT_TYPED = 5, 1  # blows on a monster with type flags 0; per wanted kind (champion, unique)
UNIQUE_ROW = 5  # monstats row of zombie1, a plain land monster, for `cheat monster player unique:<row>`
MAX_SPAWNS = 3  # respawns per kind
MAX_SECONDS = 540  # hard wall-clock cap from the start of the run (the whole check stays under 10 minutes)
MAX_ROUNDS = 3  # 8 attacks each: at most 24 swings
TYPE_SUPER, TYPE_CHAMPION, TYPE_UNIQUE = 0x2, 0x4, 0x8  # D2R monster type flags (0x38e870); 0x10 is a minion
TYPE_BOSS = TYPE_SUPER | TYPE_CHAMPION | TYPE_UNIQUE
# Class ids (#139) where 1.09d's boss set and the monstats boss flag differ, with 1.09d's answer for a monster without type
# flags. 1.09d D2Game 0x6fc5f9b0 switches on the head of a class's BaseId run, so it flags 284-288, 366, 402 and 540-542
# (life / 10); the merged boss flag also marks the rest (life / 4 in 1.09d).
CLASS_BOSS = {284: True, 285: True, 286: True, 287: True, 288: True, 366: True, 402: True, 540: True, 541: True, 542: True,
              333: False, 543: False, 546: False, 547: False, 548: False, 549: False, 550: False, 559: False, 570: False}
# Spawns for the class rule. `cheat monster player <number>` does not take the engine's class id: in the runs `monster player
# 548` came out as class 551 (Painworm), 281 as class 281 and 545/543/547/282/285 as other classes, so no number is a
# reliable way to a Defiler or a Maggot Queen. `cheat mspawn <name>,<count>` takes the monstats Id, as `mspawn zombie1,6` does
# for the zombies, which the check hits; `cheat mspawn 547,1` (a number) was accepted in the first run and no blow on a
# Defiler or Queen was logged. So the class monsters are spawned by name (UNPROVEN in game: the three runs of this fix cycle
# were spent finding out that the numbers do not work), Putrid Defilers (class 546-550, boss flag set but not flagged by
# 1.09d: /4) and Maggot Queens (class 284-288: 1.09d flags the run, the merged boss flag does not: /10). Each is (name,
# the names to give in turn, the classes the blow may be on).
DEFILER_CLASSES, QUEEN_CLASSES = frozenset(range(546, 551)), frozenset(range(284, 289))
# A Defiler is spawned at the character (docs/research/test-spawns.md: `mspawn <Id>` and `monster player !<class>` need no
# isSpawn row and put the monster at the character's spot + 5) and fought where the character stands: no walking, no search
# (the run before walked east off the monster and logged no Defiler blow). Each spawn is a console command; the commands are
# tried in turn, each hit with shift-attacks all round. A Queen is also spawned at the character but is a stationary
# monster seen about 470 px east in an earlier run, so only the Queen is walked to. The check accepts a blow on any class of
# the run (546-550): all are plain (type flags 0) and take life / 4 in 1.09d, which is the NotBoss direction under test.
SPAWNS = (("defiler", ("cheat mspawn putriddefiler2,2", "cheat monster player !547", "cheat mspawn putriddefiler1,2",
                       "cheat mspawn putriddefiler3,2"), DEFILER_CLASSES, False),
          ("queen", ("cheat mspawn maggotqueen1,2",) * 3, QUEEN_CLASSES, True))
CHASE = ((0.6, 0.45), (0.68, 0.45), (0.72, 0.45))  # screen points east of the character, where the monster stands
CORE_STAMP = 0x6ab37824  # D2RCore.dll of D2RLoader 1.3.1
SINK, BOSS_DOUBLE, PLAYER_TERM, RESIST_BRANCH = 0x3cec90, 0x3ced0e, 0x3ced39, 0x3cedec
SLOTS = ((0x707ff8, 0x38e870), (0x7080d0, 0x3af240), (0x7080e8, 0x3aeff0))  # D2RCore import slot -> D2R function RVA
LINE = re.compile(r"crushblow: target (-?\d+) class (-?\d+) pet (\d) boss (\d) types (\d+) base (-?\d+) -> (-?\d+) player (-?\d+) pet divisor "
                  r"(-?\d+) missile (-?\d+) players (-?\d+) resist (-?\d+) life (-?\d+) -> (-?\d+) result (-?\d+)")


def _unlock_hell(ctx) -> None:
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    if not path.is_file():
        ctx.skip(f"no {CHAR}.d2s in the slot's saves: run the skeleton checks first")
    data = bytearray(path.read_bytes())
    data[0x15] = 0x0f
    data[0x98:0x9b] = b"\x00\x00\x80"
    finalize(path, data)


def _blows(ctx, mark: int) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in m.groups()) for m in LINE.finditer(_plugin_log(ctx)[mark:])]


def _attack_round(ctx) -> None:
    hn = ctx.game.need_harness()
    for k in range(8):
        a = k * math.pi / 4
        hn.set_mods(["shift"])
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a))
        time.sleep(0.4)
    hn.set_mods([])


def _chase_round(ctx) -> None:
    """Walks east of the character (a stationary queen was seen about 470 px east in the run); a click on the ground walks,
    a click on a monster attacks it."""
    for x, y in CHASE:
        ctx.game.click(x, y)
        time.sleep(0.8)


def _modules(h) -> dict[str, tuple[int, int]]:
    """Lower-cased module name -> (base, size) of the process."""
    mods = (ctypes.c_void_p * 1024)()
    needed = wintypes.DWORD()
    psapi.EnumProcessModulesEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD,
                                           ctypes.POINTER(wintypes.DWORD), wintypes.DWORD]
    psapi.GetModuleBaseNameW.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_wchar_p, wintypes.DWORD]
    assert psapi.EnumProcessModulesEx(h, mods, ctypes.sizeof(mods), ctypes.byref(needed), 0x03), "EnumProcessModulesEx"
    out = {}
    for m in mods[: needed.value // ctypes.sizeof(ctypes.c_void_p)]:
        name = ctypes.create_unicode_buffer(260)
        psapi.GetModuleBaseNameW(h, m, name, 260)
        head = read(h, m, 0x400)
        image = struct.unpack_from("<I", head, struct.unpack_from("<I", head, 0x3C)[0] + 0x50)[0]
        out[name.value.lower()] = (m, image)
    return out


def _check_patch(ctx) -> str:
    """The running process holds the hook and the patch where the boss branch needs them."""
    h = k32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, ctx.game.pids()[0])
    assert h, f"OpenProcess failed ({ctypes.get_last_error()})"
    try:
        mods = _modules(h)
        exe = next(v for k, v in mods.items() if k.startswith("d2r") and k.endswith(".exe"))[0]
        core, _ = mods["d2rcore.dll"]
        rules, rules_size = mods["09-rules.dll"]
        head = read(h, core, 0x400)
        stamp = struct.unpack_from("<I", head, struct.unpack_from("<I", head, 0x3C)[0] + 8)[0]
        assert stamp == CORE_STAMP, f"D2RCore stamp 0x{stamp:x}, expected 0x{CORE_STAMP:x}"
        entry = read(h, core + SINK, 14)
        target = struct.unpack_from("<Q", entry, 6)[0]
        assert entry[:6] == bytes.fromhex("ff2500000000"), f"sink entry {entry.hex()} is not ff 25 00000000 <addr>"
        assert rules <= target < rules + rules_size, (
            f"sink jumps to 0x{target:x}, outside 09-rules.dll (0x{rules:x}+0x{rules_size:x})")
        for slot, rva in SLOTS:
            got = struct.unpack("<Q", read(h, core + slot, 8))[0]
            assert got == exe + rva, f"D2RCore+0x{slot:x} is 0x{got:x}, expected exe+0x{rva:x} = 0x{exe + rva:x}"
        assert read(h, core + BOSS_DOUBLE, 2) == bytes.fromhex("01db"), "boss doubling is not add ebx, ebx"
        term = read(h, core + PLAYER_TERM, 3)
        assert term == bytes.fromhex("6bca00"), f"player-count term is {term.hex()}, expected 6b ca 00 (imul ecx,edx,0)"
        branch = read(h, core + RESIST_BRANCH, 2)
        assert branch == bytes.fromhex("eb1a"), f"resist branch is {branch.hex()}, expected eb 1a (jmp to the exact step)"
        return (f"D2RCore stamp ok, resist branch jmp 0x3cee08, sink 0x{SINK:x} jumps into 09-rules (0x{target:x}), predicate slots = exe+"
                f"{'/'.join(hex(r) for _, r in SLOTS)}, boss doubling add ebx,ebx, player term imul ecx,edx,0")
    finally:
        k32.CloseHandle(h)


def _kind(types: int) -> str:
    """Bit tests, never equality (every unique-made monster also carries bit 1, a champion 1|4|8)."""
    if types & TYPE_CHAMPION:
        return "champion"
    if types & TYPE_UNIQUE and not types & (TYPE_SUPER | TYPE_CHAMPION):
        return "unique"
    if types & TYPE_SUPER:
        return "super"
    return "minion" if types else "normal"


def _verify(blows) -> dict[str, int]:
    """Asserts each monster blow is 1.09d's: life / 10 for a champion, unique or super unique, life / 4 for a normal
    monster or minion. Returns the number of checked blows by kind (normal, champion, unique, super, minion)."""
    count = dict.fromkeys(("normal", "champion", "unique", "super", "minion", "class", "defiler", "queen", "queen_plain", "big"), 0)
    for target, cls, pet, is_boss, types, base, fed, player, petdiv, missile, players, resist, l0, l1, result in blows:
        if target != 1 or pet or l0 <= 0 or players != 1:
            continue
        kind = _kind(types)
        assert bool(is_boss) or not types & TYPE_BOSS, f"type flags {types:#x} but boss {is_boss}: the hook missed a boss kind"
        assert not (kind == "normal" and is_boss and not CLASS_BOSS.get(cls)), (
            f"a normal monster (types 0, class {cls}) took the boss divisor (boss {is_boss})")
        if not types & TYPE_BOSS and cls in CLASS_BOSS:
            assert bool(is_boss) == CLASS_BOSS[cls], f"class {cls} (types {types:#x}): boss {is_boss}, 1.09d has {CLASS_BOSS[cls]}"
            count["class"] += 1
            count["defiler"] += cls in DEFILER_CLASSES
            count["queen_plain"] += cls in QUEEN_CLASSES
        want = crushing_blow.classic(l0, resist, boss=bool(is_boss), missile=missile)
        stock = crushing_blow.d2r(l0, resist, boss=bool(is_boss), missile=missile)
        assert l1 == want, (f"{kind} types {types:#x} class {cls} boss {is_boss} life {l0} resist {resist} missile {missile}: life "
                            f"became {l1}, 1.09d leaves {want}, unpatched sink "
                            f"{crushing_blow.unpatched_sink(l0, resist, boss=bool(is_boss), missile=missile)}, stock D2R {stock}")
        count["big"] += resist > 0 and (l0 // crushing_blow.fed_divisor(bool(is_boss), missile)) >= crushing_blow.LARGE_BLOW
        count[kind] += 1
        count["queen"] += cls in QUEEN_CLASSES
    return count


def _class_blow(blows, classes) -> bool:
    """A blow on a monster of one of the classes."""
    return any(b[1] in classes and b[0] == 1 and b[12] > 0 for b in blows)


def _fight_typed(ctx, mark: int, want: str, toggle: bool) -> int:
    """Spawns a unique-row monster next to the character and hits it until a blow of the wanted kind ("champion": bit 4
    set; "unique": bit 8 set, bits 2 and 4 clear) is logged. `cheat champions` is a toggle whose state cannot be read,
    so when the other kind came out the toggle is flipped and the monster respawned. Returns the new log mark."""
    for _ in range(MAX_SPAWNS):
        mark = len(_plugin_log(ctx))
        if toggle:
            ctx.game.console("cheat champions")
        for cmd in (f"cheat stat hitpoints,{LIFE}", f"cheat monster player unique:{UNIQUE_ROW}"):
            ctx.game.console(cmd)
        time.sleep(3)
        for _ in range(2):
            _attack_round(ctx)
            if _verify(_blows(ctx, mark))[want]:
                return mark
        toggle = True  # the other kind: flip and respawn
    return mark


@check("crushing-blow", tags=["crushing-blow", "game"])
def crushing_blow_divisors(ctx):
    """A crushing blow takes life / 4 off a monster and life / 10 off a boss, champion or unique, less its resist."""
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " cbtrace", encoding="utf-8")
    try:
        return _run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _run(ctx):
    begin = time.time()
    _unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(15)  # the main menu answers clicks late after a fresh install (a click at 5 s did nothing in the run before)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    mark = len(_plugin_log(ctx))
    log = _plugin_log(ctx)
    assert f"{PLUGIN}: crushblow on" in log, "09-rules' crushblow part is not on (off-file, image or D2RCore bytes?)"
    patch = _check_patch(ctx)
    assert "tracing blows" in log, "09-rules did not read cbtrace from its off-file"
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2",
                f"cheat stat maxhp,{MAX_LIFE}", f"cheat stat item_crushingblow,{CHANCE}"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    for _ in range(MAX_ROUNDS):  # normal monsters first: plain zombies, type flags 0
        if time.time() - begin > MAX_SECONDS:
            break
        for cmd in (f"cheat stat hitpoints,{LIFE}", "cheat mspawn zombie1,6"):
            ctx.game.console(cmd)
        time.sleep(3)
        _attack_round(ctx)
        if _verify(_blows(ctx, mark))["normal"] >= WANT_NORMAL:
            break
    ctx.game.console("cheat nominions 1")  # no minions or pack mates around the queen, the defiler or the typed monster
    for name, spawn_cmds, classes, chase in SPAWNS:  # classes where 1.09d's boss set differs from the boss flag
        for spawn_cmd in spawn_cmds:
            if time.time() - begin > MAX_SECONDS or _class_blow(_blows(ctx, mark), classes):
                break
            for cmd in (f"cheat stat hitpoints,{LIFE}", spawn_cmd):
                ctx.game.console(cmd)
            time.sleep(2)
            ctx.shot(f"spawned-{name}")
            if chase:
                _chase_round(ctx)
            _attack_round(ctx)
            if not chase:
                _attack_round(ctx)
        ctx.shot(f"fought-{name}")
    try:
        if time.time() - begin < MAX_SECONDS:
            _fight_typed(ctx, mark, "champion", toggle=True)  # forced champion roll on
        if time.time() - begin < MAX_SECONDS:
            _fight_typed(ctx, mark, "unique", toggle=True)  # the roll off again
    finally:
        ctx.game.console("cheat resetnominions")
    ctx.shot("fought")
    blows = _blows(ctx, mark)
    assert blows, "no blow logged by 09-rules' crushblow part"
    count = _verify(blows)
    kinds = sorted({b[4] for b in blows})
    assert count["champion"] >= WANT_TYPED, (
        f"no champion blow (bit 4) of {len(blows)} logged (type flags seen: {[hex(k) for k in kinds]}): the widened boss set is not shown")
    assert count["unique"] >= WANT_TYPED, (
        f"no unique blow (bit 8, bits 2 and 4 clear) of {len(blows)} logged (type flags seen: {[hex(k) for k in kinds]})")
    assert count["defiler"] >= WANT_TYPED, (
        f"no blow on a plain Putrid Defiler (class 546-550, no type flags) of {len(blows)} logged "
        f"(classes seen: {sorted({b[1] for b in blows})}): the NotBoss direction is not shown")
    assert count["queen"] >= WANT_TYPED, (
        f"no blow on a Maggot Queen (class 284-288) of {len(blows)} logged (classes seen: {sorted({b[1] for b in blows})})")
    assert count["normal"] >= WANT_NORMAL, f"{count['normal']} normal-monster blows of {len(blows)} logged, want {WANT_NORMAL}"
    return (f"{len(blows)} blows logged: {count['normal']} normal monster blows all life/4 less resist, "
            f"{count['champion']} champion blows and {count['unique']} unique blows all life/10, {count['super']} super unique "
            f"(life/10), {count['class']} class-corrected blows (classes {sorted({b[1] for b in blows} & set(CLASS_BOSS))}: {count['defiler']} plain Defiler, {count['queen']} Maggot Queen), {count['minion']} minion (life/4), {count['big']} big blows (0x100001 or more, a run need not reach one); boss-by-class not shown in game, unit test only; type flags seen {[hex(k) for k in kinds]}; {patch}")
