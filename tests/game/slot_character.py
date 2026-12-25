"""The slot's own level 99 characters (testama, testsor, ...: one per class, every skill), borrowed for a check and put back after it.

A check that needs a class uses these instead of making a character; only the skeleton check, which proves creating and saving, makes one.
They are Reign of the Warlock characters, which the mod does not play (#389): the borrowed copy is an Expansion one.
"""
import shutil
import struct
import time
from contextlib import contextmanager
from pathlib import Path

from modkit import save_items, saves
from modkit.tsv import Table

from curse_immune_checks import _skill_row
from pets_checks import HOTKEYS
from skeleton_checks import save_edit

# class -> (character, the save's class byte)
CHARACTERS = {"amazon": ("testama", 0), "sorceress": ("testsor", 1), "necromancer": ("testnec", 2), "paladin": ("testpal", 3),
              "barbarian": ("testbar", 4), "druid": ("testdru", 5), "assassin": ("testasn", 6)}
CLASS_SKILLS = 30
MERCENARY = slice(0xa3, 0xa7)  # its id, 0: none
VERSION, CLASSIC, EXPANSION, WARLOCK = 0xf8, 1, 2, 3  # the game version byte and its values
MERC_AND_GOLEM = b"jfkf\0"  # the empty mercenary and golem sections, at the end of an Expansion save; a Classic one has neither
BOUND_DEMON = b"\x01\0lf\0\0"  # the empty section only a Reign of the Warlock save has, at its end
LAST_PLAYED = slice(0x20, 0x24)  # the newest is the one the character screen has selected


def keep(path: Path, copy: Path) -> None:
    """Copies the character's files (`<name>.*`) to `copy`. A copy that is there already is the original of a run that did not end: it goes back."""
    if copy.is_dir():
        put_back(path, copy)
    part = copy.with_name(copy.name + ".part")  # renamed when complete, so `copy` never holds half a character
    shutil.rmtree(part, ignore_errors=True)
    part.mkdir(parents=True)
    for f in path.parent.glob(f"{path.stem}.*"):
        shutil.copy2(f, part / f.name)
    part.rename(copy)


def put_back(path: Path, copy: Path) -> None:
    """The game must be closed: it would write its own version over this one."""
    for f in path.parent.glob(f"{path.stem}.*"):
        if not (copy / f.name).is_file():
            f.unlink()
    for f in copy.iterdir():
        shutil.copy2(f, path.parent / f.name)
    done = copy.with_name(copy.name + ".done")  # renamed first: a delete that stops half way must not leave half an original in `copy`
    shutil.rmtree(done, ignore_errors=True)
    copy.rename(done)
    shutil.rmtree(done)


def hire(data: bytearray, kind: int, experience: int) -> None:
    """A living mercenary of that hireling.txt Id with no items, in a save that has none (the toolkit's knowledge/saves.md)."""
    at = data.rfind(b"jfkf")
    assert at > 0, "no empty mercenary section (jf) in the save"
    data[at + 2:at + 2] = b"JM\0\0"  # its item list
    struct.pack_into("<HIHHI", data, 0xa1, 0, 1, 0, kind, experience)  # dead, id, name, type, experience


def set_version(data: bytearray, version: int) -> None:
    """Makes the save a character of that game version; the caller fixes size, checksum and sidecar. The versions differ in the version byte and the sections at the end only."""
    assert data[VERSION] in (CLASSIC, EXPANSION, WARLOCK), f"version byte {data[VERSION]}"
    if data[VERSION] == WARLOCK:
        assert data.endswith(BOUND_DEMON), "no empty bound demon section (lf) at the end of the save"
        del data[-len(BOUND_DEMON):]
    if data[VERSION] == CLASSIC:
        data += MERC_AND_GOLEM
    data[VERSION] = version
    if version == CLASSIC:
        assert data.endswith(MERC_AND_GOLEM), "the save has a mercenary or an iron golem, which a Classic character cannot have"
        del data[-len(MERC_AND_GOLEM):]
    if version == WARLOCK:
        data += BOUND_DEMON


@contextmanager
def borrowed(ctx, class_name: str, skills: dict[str, int], mercenary: int | None = None):
    """The class's character, as an Expansion one, with only these skills (the rest at 0, so no passive or mastery changes a reading), the first eight on F1-F8,
    Hell open, and a level 98 mercenary of that hireling.txt Id if asked. Yields its class byte. The game is stopped before and after."""
    name, class_id = CHARACTERS[class_name]
    path = Path(ctx.cfg.save_dir(ctx.slot)) / f"{name}.d2s"
    assert path.is_file(), f"no {name}.d2s in the slot's saves: copy the level 99 test characters from another slot"
    ctx.game.stop()
    copy = Path(ctx.cfg.runs_dir) / "borrowed" / path.parent.name / name
    keep(path, copy)
    ctx.log(f"{name}: the original is in {copy} until the check ends")
    try:
        excel = Path(ctx.cfg.mod_dir(ctx.slot)) / "Resurrected09.mpq" / "data" / "global" / "excel"
        isc = Table.parse("itemstatcost", (excel / "itemstatcost.txt").read_text("latin-1"))
        s = saves.Save(path, saves.stat_bits(isc), 16)
        assert (s.data[0x18], s.data[0x1b]) == (class_id, 99), f"{name} is class {s.data[0x18]} level {s.data[0x1b]}, want {class_id} and 99"
        assert not any(s.data[MERCENARY]), f"{name} has a mercenary, whose hits would count as the skill's"
        for slot in range(CLASS_SKILLS):
            s.set_class_skill(slot, 0)
        for i, (skill, level) in enumerate(skills.items()):
            skill_id, slot = _skill_row(ctx, skill)
            s.set_class_skill(slot, level)
            if i < 8:
                s.data[HOTKEYS + 4 * i:HOTKEYS + 4 * i + 4] = skill_id.to_bytes(4, "little")
        if mercenary is not None:
            hire(s.data, mercenary, save_items.merc_exp(save_items.merc_rows(save_items.Tables(excel), mercenary), 98))
        set_version(s.data, EXPANSION)
        s.data[LAST_PLAYED] = int(time.time()).to_bytes(4, "little")
        s.save()
        save_edit.unlock_difficulties(path)
        yield class_id
    finally:
        ctx.game.stop()  # when it raises, the copy stays and the next check puts it back
        put_back(path, copy)
