"""Game checks for Lower Resist and Conviction against immune monsters as 1.09d has them (#33). 1.09d: a curse or aura leaves
each resist stat of a monster whose total is 100 or more alone (no reduction on that stat), and every other stat takes the
full amount; the curse always lands. D2R 3.3 takes a fifth (`FUN_14055bfb0`, value / 5 when the monster's base is 100 or
more) and drops the whole curse when the first stat comes out 0.

Run after the skeleton checks (README.md "Game checks"), one check per run (each makes its own character):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module curse_immune_checks run curse-immune-lr --slot N
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module curse_immune_checks run curse-immune-conviction --slot N

The check closes the game, turns on `citrace` in the 09-rules off-file, makes a Lord of Destruction Necromancer
(`curselr`, Lower Resist) or Paladin (`curseconv`, Conviction), edits the save (the skill at level 5 on F1, Hell open),
enters Hell, spawns by name (`cheat mspawn`, docs/research/test-spawns.md) a fire-immune monster (zombie4, fire 100: the
first stat of Lower Resist), a cold-immune one (frozenhorror1, cold 100) and a control with 50 in every resist
(blunderbore4), and casts or stands in the aura. 09-rules logs every stat step (tests/game/curse_immune.py): the target's
total without its own old list, the value 09-rules returned and what D2R's step returns for the same input. Asserts:
every step is 1.09d's (0 when the total is 100 or more, else the full value), D2R's own value on an immune stat is a fifth
(the baseline this part replaces), the control's totals stay 50 on a recast (its old curse is not counted), and for the
fire-immune monster the other stats of the same cast are still applied (the curse lands).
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
from modkit.saves import finalize  # noqa: E402
from modkit.tsv import Table  # noqa: E402

import curse_immune as ci  # noqa: E402
import lod_checks  # noqa: E402
from crushing_blow_checks import HELL, PLAYER  # noqa: E402
from pets_checks import HOTKEYS, _monstats_rows  # noqa: E402
from skeleton_checks import PLUGIN  # noqa: E402
from menu_layout import PLAY  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

# the create screen's portraits, left to right: Amazon, Assassin, Necromancer, Barbarian, Paladin, Sorceress, Druid
# (Barbarian 0.448, Druid 0.805 and Assassin 0.329 are measured; Necromancer and Paladin are read off the create screen: the figures stand at 0.40 and 0.61)
NECRO = ("curselr", "necromancer", (0.40, 0.46), 2, "Lower Resist")
PALADIN = ("curseconv", "paladin", (0.61, 0.46), 3, "Conviction")
SKILL_LEVEL = 5
FIRE_IMMUNE, COLD_IMMUNE, CONTROL = "zombie4", "frozenhorror1", "blunderbore4"
FIRE, COLD = 0x27, 0x2b
MAX_ROUNDS = 4
CONTROL_BASE = {0x24: 0, 0x25: 0}  # blunderbore4's other resists are 50
CONVICTION_STATS = (FIRE, 0x29, COLD)  # aurastat2-4 of Conviction: fire, lightning, cold


def _skill_row(ctx, name: str) -> tuple[int, int]:
    """(skill id, class slot) of a skill, from the installed skills.txt: the slot is the id less the class's first id."""
    path = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel" / "skills.txt"
    t = Table.parse("skills", path.read_text("latin-1"))
    jid, jcls, jn = t.header.index("*Id"), t.header.index("charclass"), t.header.index("skill")
    row = next(r for r in t.rows if r[jn] == name)
    first = min(int(r[jid]) for r in t.rows if r[jcls] == row[jcls] and r[jid].isdigit())
    return int(row[jid]), int(row[jid]) - first


def _edit_save(ctx, char: str, class_byte: int, skill: str) -> None:
    """With the game closed: the skill at SKILL_LEVEL on F1, and Hell open (the same bytes as crushing_blow_checks)."""
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{char}.d2s"
    excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
    isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
    s = saves.Save(path, saves.stat_bits(isc), 16)
    assert s.data[0x18] == class_byte, f"{char} is class {s.data[0x18]}, want {class_byte}"
    skill_id, slot = _skill_row(ctx, skill)
    s.set_class_skill(slot, SKILL_LEVEL)
    s.data[HOTKEYS:HOTKEYS + 4] = skill_id.to_bytes(4, "little")
    s.save()
    assert s.class_skills()[slot] == SKILL_LEVEL, s.class_skills().hex()
    data = bytearray(path.read_bytes())
    data[0x15] = 0x0f
    data[0x98:0x9b] = b"\x00\x00\x80"
    finalize(path, data)


def _enter_hell(ctx, spec) -> None:
    char, cls, portrait, class_byte, skill = spec
    ctx.ensure_running()
    ctx.log(lod_checks.create_save_reload(ctx, char, cls, class_pos=portrait, class_id=class_byte))
    ctx.game.stop()
    _edit_save(ctx, char, class_byte, skill)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(3)
    ctx.game.click(*HELL)
    time.sleep(14)
    log = plugin_log(ctx, PLUGIN)
    assert f"{PLUGIN}: curseimmune on:" in log, "09-rules' curseimmune part is not fully on (off-file, image or bytes?): " + \
        "; ".join(l for l in log.splitlines() if "curseimmune" in l)[-400:]
    assert "tracing" in log, "09-rules did not read citrace from its off-file"
    ctx.shot("hell")
    for cmd in ("debug_mode", "cheat god 1", "cheat nogethit 1", "cheat setmaxmana 500", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(1)
    time.sleep(4)


def _with_trace(ctx, run):
    ctx.game.stop()
    off = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / f"{PLUGIN}-off.txt"
    before = off.read_text(encoding="utf-8") if off.is_file() else None
    off.write_text((before or "") + " citrace", encoding="utf-8")
    try:
        return run(ctx)
    finally:
        if before is None:
            off.unlink()
        else:
            off.write_text(before, encoding="utf-8")


def _cast_round(ctx) -> None:
    """Right-clicks eight points around the character (a curse lands on the monsters near the click)."""
    for k in range(8):
        a = k * math.pi / 4
        ctx.game.console("cheat setmana 500")
        ctx.game.click(PLAYER[0] + 0.045 * math.cos(a), PLAYER[1] + 0.07 * math.sin(a), button="right")
        time.sleep(0.9)


def _spawn(ctx, name: str) -> None:
    ctx.game.console(f"cheat mspawn {name},1")
    time.sleep(3)


def _need_rows(ctx) -> dict[str, int]:
    rows = _monstats_rows(ctx)
    for m in (FIRE_IMMUNE, COLD_IMMUNE, CONTROL):
        assert m in rows, f"no monstats row {m!r} in the installed build"
    return rows


def _by_stat(found) -> dict[int, list]:
    out: dict[int, list] = {}
    for s in found:
        out.setdefault(s.stat, []).append(s)
    return out


def _assert_immune(found, stat: int, what: str) -> None:
    """Steps of `stat` on a monster whose total is 100: 1.09d's 0, D2R's step gives a fifth."""
    hit = _by_stat(found).get(stat)
    assert hit, f"{what}: no step for stat {stat:#x} in {[(s.stat, s.value, s.total) for s in found]}"
    for s in hit:
        assert s.total >= ci.IMMUNE, f"{what}: stat {stat:#x} total {s.total}, expected the immune {ci.IMMUNE}+"
        assert s.out == 0, f"{what}: stat {stat:#x} value {s.value} -> {s.out}, 1.09d gives 0"
        assert s.d2r == ci.d2r_value(s.value), f"{what}: D2R's step gave {s.d2r} for {s.value}, expected {ci.d2r_value(s.value)}"
        assert s.d2r != 0, f"{what}: D2R's fifth of {s.value} is 0, the check cannot tell the two apart (raise the skill level)"


def _assert_control(found, what: str) -> None:
    """Every step on the control is the full value at the monster's own resist, a recast included (the old curse is not
    counted): blunderbore4 has 50 in fire, lightning, cold and poison and 0 in physical and magic (Hell monstats)."""
    assert found, f"{what}: no steps"
    for s in found:
        base = CONTROL_BASE.get(s.stat, 50)
        assert s.total == base, f"{what}: stat {s.stat:#x} total {s.total}, the control has {base} (own {s.own}, value {s.value})"
        assert s.out == s.value and s.d2r == s.value, f"{what}: stat {s.stat:#x} value {s.value} -> {s.out} (D2R {s.d2r})"


def _lr_stage(ctx, name: str, cls: int, want):
    mark = len(plugin_log(ctx, PLUGIN))
    mine = []
    for _ in range(MAX_ROUNDS):
        _spawn(ctx, name)
        _cast_round(ctx)
        mine = [c for c in ci.casts(plugin_log(ctx, PLUGIN)[mark:]) if c.cls == cls]
        if want(mine):
            break
    return mine


@check("curse-immune-lr", tags=["curse-immune", "game"])
def curse_immune_lr(ctx):
    """Lower Resist: nothing off an immune stat, the full amount on the rest, the curse lands on a fire-immune monster
    (its first stat), and a recast does not count the old curse."""
    return _with_trace(ctx, _lr)


def _lr(ctx):
    rows = _need_rows(ctx)
    _enter_hell(ctx, NECRO)
    lr_id, _slot = _skill_row(ctx, "Lower Resist")
    ctx.game.key("f1")  # the hotkey in the save selects the curse
    time.sleep(1)
    ctx.shot("selected")
    fire = _lr_stage(ctx, FIRE_IMMUNE, rows[FIRE_IMMUNE], lambda cs: any(c.steps for c in cs))
    ctx.shot("after-first-stage")
    assert fire, f"no Lower Resist cast on {FIRE_IMMUNE} (class {rows[FIRE_IMMUNE]}); casts seen {ci.casts(plugin_log(ctx, PLUGIN)[-20000:])[:4]}"
    cold = _lr_stage(ctx, COLD_IMMUNE, rows[COLD_IMMUNE], lambda cs: any(c.steps for c in cs))
    assert cold, f"no Lower Resist cast on {COLD_IMMUNE} (class {rows[COLD_IMMUNE]})"
    ctrl = _lr_stage(ctx, CONTROL, rows[CONTROL], lambda cs: len(cs) >= 2 and all(c.steps for c in cs))
    assert ctrl, f"no Lower Resist cast on {CONTROL} (class {rows[CONTROL]})"
    ctx.shot("cast")
    for c in fire + cold + ctrl:
        assert c.skill == lr_id and c.level == SKILL_LEVEL, f"cast of skill {c.skill} level {c.level}, expected {lr_id} / {SKILL_LEVEL}"
    for c in fire + cold:
        assert c.landed == 1, f"cast on an immune monster (class {c.cls}) did not land (landed {c.landed}): the curse was dropped"
    # fire-immune: the first stat (fire) is 0, and the same cast still applied the other stats (the curse landed)
    steps = [s for c in fire for s in c.steps]
    assert not ci.wrong(steps), f"{FIRE_IMMUNE}: steps that are not 1.09d's: {ci.wrong(steps)[:4]}"
    _assert_immune(steps, FIRE, FIRE_IMMUNE)
    for c in fire:
        got = _by_stat(c.steps)
        assert len(got) >= 4, f"{FIRE_IMMUNE}: a cast with only stats {sorted(got)}: the curse was dropped after the first stat"
        for stat, ss in got.items():
            if stat != FIRE:
                assert all(s.out == s.value and s.value < 0 for s in ss), f"{FIRE_IMMUNE}: stat {stat:#x} not applied in full: {ss}"
    # cold-immune: cold 0, D2R's fifth; the rest full
    steps = [s for c in cold for s in c.steps]
    assert not ci.wrong(steps), f"{COLD_IMMUNE}: steps that are not 1.09d's: {ci.wrong(steps)[:4]}"
    _assert_immune(steps, COLD, COLD_IMMUNE)
    assert all(s.out == s.value for s in steps if s.stat != COLD), f"{COLD_IMMUNE}: a non-immune stat was reduced short"
    # control: full on every stat, at a total of 50 on every cast, so a recast did not count its own old curse
    steps = [s for c in ctrl for s in c.steps]
    _assert_control(steps, CONTROL)
    assert any(s.own != 0 for s in steps), f"{CONTROL}: no recast saw its own old list (own 0 on {len(ctrl)} casts): the state is not read"
    return (f"{FIRE_IMMUNE}: {len(fire)} casts, fire 0 (D2R {sorted({s.d2r for c in fire for s in c.steps if s.stat == FIRE})}), "
            f"other stats full; {COLD_IMMUNE}: {len(cold)} casts, cold 0 (D2R {sorted({s.d2r for c in cold for s in c.steps if s.stat == COLD})}), "
            f"rest full; {CONTROL}: {len(ctrl)} casts, all full at total 50, own seen {sorted({s.own for c in ctrl for s in c.steps})}")


def _conviction_stage(ctx, name: str, cls: int):
    mark = len(plugin_log(ctx, PLUGIN))
    _spawn(ctx, name)
    found = []
    for _ in range(8):
        time.sleep(2)
        found = [s for s in ci.steps(plugin_log(ctx, PLUGIN)[mark:]) if s.cls == cls]
        if len({s.stat for s in found}) >= 3 and len(found) >= 6:
            break
    return found


@check("curse-immune-conviction", tags=["curse-immune", "game"])
def curse_immune_conviction(ctx):
    """Conviction: nothing off an immune stat, the full amount on the rest, and a re-applied aura does not count itself."""
    return _with_trace(ctx, _conviction)


def _conviction(ctx):
    rows = _need_rows(ctx)
    _enter_hell(ctx, PALADIN)
    ctx.game.key("f1")
    time.sleep(0.5)
    ctx.game.click(PLAYER[0] + 0.1, PLAYER[1] + 0.1, button="right")  # the aura goes on
    time.sleep(3)
    cold = _conviction_stage(ctx, COLD_IMMUNE, rows[COLD_IMMUNE])
    assert cold, f"no Conviction step on {COLD_IMMUNE} (class {rows[COLD_IMMUNE]})"
    ctrl = _conviction_stage(ctx, CONTROL, rows[CONTROL])
    assert ctrl, f"no Conviction step on {CONTROL} (class {rows[CONTROL]})"
    ctx.shot("aura")
    assert not ci.wrong(cold), f"{COLD_IMMUNE}: steps that are not 1.09d's: {ci.wrong(cold)[:4]}"
    _assert_immune(cold, COLD, COLD_IMMUNE)
    assert all(s.out == s.value for s in cold if s.stat != COLD), f"{COLD_IMMUNE}: a non-immune stat was reduced short"
    assert {s.stat for s in cold} <= set(CONVICTION_STATS), f"{COLD_IMMUNE}: stats {sorted({s.stat for s in cold})}"
    _assert_control(ctrl, CONTROL)
    assert any(s.own != 0 for s in ctrl), f"{CONTROL}: no re-applied aura saw its own old list (own 0 on {len(ctrl)} steps): the state is not read"
    return (f"{COLD_IMMUNE}: {len(cold)} steps, cold 0 (D2R {sorted({s.d2r for s in cold if s.stat == COLD})}), others full; "
            f"{CONTROL}: {len(ctrl)} steps, all full at total 50, own seen {sorted({s.own for s in ctrl})}; "
            f"state {sorted({s.state for s in cold + ctrl})}")
