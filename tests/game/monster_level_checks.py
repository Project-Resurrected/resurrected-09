"""Game check for monster level in Nightmare and Hell (#59): a monster's level is the monstats Level(N)/Level(H) as
1.09d has it, not the area level (stock D2R 3.3).

Run after the skeleton checks, which make the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <repo>/tests/game --module monster_level_checks run monster-level --slot N

The check closes the game, unlocks Hell on `lodcheck` (save progression byte 0x15, difficulty bytes 0x98-0x9a), enters
Hell with the monlevel part's `mltrace` word on, and spawns zombies in the Blood Moor. The part logs each monster init:
the three monstats levels, D2R's level after its own init, the level the part wants and the level read back. Every
read-back must be Level(H) of the record, and some monsters must have come out of D2R's init at another level (else
the check proved nothing).

The same check also reads the part's element audit (logged at the first monster init in trace mode): for every class with
an element damage in Hell the part asks D2R's stat builder 0x3a26c0 for the element and compares it with the monstats
record. noRatio is set on every record, and D2R's noRatio branch stored the elements in the wrong slots (the part patches
them), so a monster that lost its element would show as `WRONG` or as a built 0/0.

Second check, `monster-level-champion`: a champion is at Level(H) + 2 and a unique at Level(H) + 3, as 1.09d adds them
(its unique mods 4 and 16, D2R's handler 0x495390 does the same).
The spawn sequence is the one in docs/research/test-spawns.md: `cheat nominions 1`, `cheat champions`, `cheat monster
player unique:<row>` (type flags 0x0d), `cheat champions` again, the same spawn (0x09), `cheat resetnominions`.
"""
import os
import re
import sys
import time
from pathlib import Path

import game_checks
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))  # toolkit root
from modkit.saves import finalize  # noqa: E402

from skeleton_checks import CHAR, PLAY, PLUGIN, _plugin_log  # noqa: E402

HELL = (0.5, 0.542)  # in the Select Difficulty dialog after Play
ZOMBIE = "fetish1"  # Level(H) 72 in stock monstats, the Blood Moor area level in Hell is 67: the two differ
HELL_LEVEL = 72  # Level(H) of fetish1
CHAMPION_LEVEL = HELL_LEVEL + 2  # 1.09d: unique mod 16 (-1) after mod 4 (+3) = +2
UNIQUE_LEVEL = HELL_LEVEL + 3  # 1.09d: unique mod 4
ELEMENT = re.compile(r"monlevel: element class (\d+) El(\d) Hell record (-?\d+)/(-?\d+) built (-?\d+)/(-?\d+)( WRONG)?")
AUDIT = re.compile(r"monlevel: element audit: (\d+) classes, (\d+) element blocks with damage in Hell, (\d+) wrong")
ZOMBIE_ROW = 141  # monstats row of fetish1 (stock D2R 3.3 monstats.txt); the unique spawn takes the row
LINE = re.compile(r"monlevel: class (\d+) difficulty (-?\d+) pet (\d) type flags 0x([0-9a-f]+) levels (-?\d+)/(-?\d+)/(-?\d+) "
                  r"d2r (-?\d+) -> (-?\d+) now (-?\d+) \(init (\d+), moved (\d+)\)")
LATE = re.compile(r"monlevel: late class (\d+) type flags 0x([0-9a-f]+) level (-?\d+)")
AREA_LEVEL = 67  # levels.txt MonLvlEx(H) of the Blood Moor ("Act 1 - Wilderness 1"): what stock D2R gives a Hell monster there
WANT_INITS = 6


def _unlock_hell(ctx) -> None:
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{CHAR}.d2s"
    if not path.is_file():
        ctx.skip(f"no {CHAR}.d2s in the slot's saves: run the skeleton checks first")
    data = bytearray(path.read_bytes())
    data[0x15] = 0x0f
    data[0x98:0x9b] = b"\x00\x00\x80"  # Hell current, act 1
    finalize(path, data)


def _inits(ctx, mark: int) -> list[tuple[int, ...]]:
    out = []
    for m in LINE.finditer(_plugin_log(ctx)[mark:]):
        g = m.groups()
        out.append((int(g[0]), int(g[1]), int(g[2]), int(g[3], 16)) + tuple(int(v) for v in g[4:]))
    return out  # class, difficulty, pet, flags, l0, l1, l2, d2r, want, now, init, moved


def _enter_hell(ctx, words=("mltrace",), monlevel=True):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    have = (before or "").split()
    off.write_text((before or "") + "".join(f" {w}" for w in words if w not in have), encoding="utf-8")  # no word twice
    _unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(12)  # the character select screen takes a while after the plugin is up
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.shot("difficulty")
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    log = _plugin_log(ctx)
    if monlevel:
        assert f"{PLUGIN}: monlevel on" in log, "09-rules' monlevel part is not on (off-file or image?)"
        assert "tracing inits" in log or "mltrace" not in words, "09-rules did not read mltrace from its off-file"
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    return off, before


def _restore(off: Path, before) -> None:
    if before is None:
        if off.is_file():
            off.unlink()
    else:
        off.write_text(before, encoding="utf-8")


@check("monster-level", tags=["monster-level", "game"])
def monster_level(ctx):
    """In Hell a monster's level stat is its monstats Level(H), not the area level."""
    off, before = _enter_hell(ctx)
    try:
        mark = len(_plugin_log(ctx))
        for _ in range(6):
            ctx.game.console(f"cheat mspawn {ZOMBIE},6")
            time.sleep(3)
            if len(_inits(ctx, mark)) >= WANT_INITS:
                break
        ctx.shot("spawned")
        inits = _inits(ctx, mark)
        assert len(inits) >= WANT_INITS, f"{len(inits)} monster inits logged, want {WANT_INITS}"
        hell = [i for i in inits if i[1] == 2 and i[2] == 0]
        assert hell, f"no non-pet init in Hell among {inits[:3]}"
        for cls, diff, pet, flags, l0, l1, l2, d2r, want, now, n, moved in hell:
            assert want == l2 & 0xff, f"class {cls}: wanted {want}, monstats Level(H) is {l2}"
            assert now == want, f"class {cls}: level after init is {now}, monstats Level(H) {want} (D2R had {d2r})"
        differing = [i for i in hell if i[8] != AREA_LEVEL]
        assert differing, f"every Level(H) is the area level {AREA_LEVEL}: the check proved nothing"
        one = differing[0]
        # An elemental attacker still deals its element: the audit ran at the first monster init (when the game was entered)
        log = _plugin_log(ctx)
        audits = AUDIT.findall(log)
        assert audits, "no 'element audit' line in the plugin log (mltrace on, first monster init not reached?)"
        classes, blocks, wrong = (int(v) for v in audits[-1])
        lines = ELEMENT.findall(log)
        assert classes > 0 and blocks > 0, f"the audit found no class with an element damage in Hell: {audits[-1]}"
        bad = [ln for ln in lines if ln[6] or (int(ln[4]), int(ln[5])) != (int(ln[2]), int(ln[3]))]
        assert wrong == 0 and not bad, f"{wrong} element blocks built wrong, e.g. {bad[:3]}"
        zeroed = [ln for ln in lines if int(ln[4]) == 0 and int(ln[5]) == 0]
        assert not zeroed, f"element blocks built as 0/0 although the record has damage: {zeroed[:3]}"
        sample = lines[0]
        return (f"{len(hell)} Hell monsters all at monstats Level(H); {len(differing)} of them not at the area level "
                f"{AREA_LEVEL} (class {one[0]}: Level(H) {one[8]}, level read back {one[9]}); element audit: "
                f"{classes} classes, {blocks} element blocks with damage in Hell, all built as the record "
                f"(class {sample[0]} El{sample[1]}: {sample[2]}/{sample[3]})")
    finally:
        _restore(off, before)


@check("monster-level-champion", tags=["monster-level", "game"])
def monster_level_champion(ctx):
    """A champion is at Level(H) + 2 and a unique at Level(H) + 3 (1.09d has the bonus too); also proves the type-flag spawn
    sequence of docs/research/test-spawns.md."""
    off, before = _enter_hell(ctx)
    try:
        def spawn(want_flags_set, want_flags_clear):
            """Spawn one with the type flags set, then an ordinary one: the part logs the previous monster's type flags
            and level at the next init. Returns [(class, type flags, level)] of the late lines for the row."""
            mark = len(_plugin_log(ctx))
            ctx.game.console(f"cheat monster player unique:{ZOMBIE_ROW}")
            time.sleep(2)
            ctx.game.console(f"cheat mspawn {ZOMBIE},1")
            time.sleep(2)
            return [(int(c), int(f, 16), int(l)) for c, f, l in LATE.findall(_plugin_log(ctx)[mark:])
                    if int(c) == ZOMBIE_ROW]

        report = []
        steps = ("cheat nominions 1", "cheat champions")
        for cmd in steps:
            assert ctx.game.console(cmd), f"console refused {cmd!r}"
        champ = spawn(4, 0)
        if champ and not champ[-1][1] & 4:
            ctx.game.console("cheat champions")  # toggled the wrong way: toggle again and respawn
            champ = spawn(4, 0)
        assert champ, "no late line logged for the champion spawn"
        report.append(f"champion type flags 0x{champ[-1][1]:02x} level {champ[-1][2]} (want {CHAMPION_LEVEL}, Level(H) {HELL_LEVEL})")
        assert champ[-1][1] & 4, f"champion spawn has no champion bit: flags 0x{champ[-1][1]:x} (sequence failed)"
        assert champ[-1][2] == CHAMPION_LEVEL, f"champion level {champ[-1][2]}, want Level(H) + 2 = {CHAMPION_LEVEL}"

        assert ctx.game.console("cheat champions"), "console refused 'cheat champions'"
        uniq = spawn(8, 4)
        assert uniq, "no late line logged for the unique spawn"
        report.append(f"unique type flags 0x{uniq[-1][1]:02x} level {uniq[-1][2]} (want {UNIQUE_LEVEL}, Level(H) {HELL_LEVEL})")
        assert not uniq[-1][1] & 4, f"unique spawn has the champion bit: flags 0x{uniq[-1][1]:x}"
        assert uniq[-1][1] & 8, f"unique spawn has no unique bit: flags 0x{uniq[-1][1]:x}"
        assert uniq[-1][2] == UNIQUE_LEVEL, f"unique level {uniq[-1][2]}, want Level(H) + 3 = {UNIQUE_LEVEL}"
        ctx.game.console("cheat resetnominions")
        return "; ".join(report)
    finally:
        ctx.game.console("cheat resetnominions")
        _restore(off, before)
