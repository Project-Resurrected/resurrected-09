"""Lines of 09-rules' curseimmune trace (#33) and what 1.09d and D2R make of them.

With the `citrace` word in the off-file the part logs, for every covered resist stat a curse or aura callback hands the
stat-value step (D2R 0x55bfb0):
    curseimm: stat <id> value <v> class <monster class> total <t> own <o> out <out> d2r <d> state <s>
and after every curse cast (0x55a7e0):
    curseimm: curse skill <id> level <l> state <s> first stat <id> class <c> landed <r>
`total` is the target's total resist without its own old same-state list (`own` is what that list holds), `out` the value
the part returned, `d2r` what D2R's own step returns for the same input (value / 5, truncated, when the BASE resist is 100
or more).

1.09d: a covered stat of a monster whose total is 100 or more gets no reduction; every other stat gets the full value.
"""
from __future__ import annotations

import re
from typing import NamedTuple

STAT = re.compile(r"curseimm: stat (\d+) value (-?\d+) class (\d+) total (-?\d+) own (-?\d+) out (-?\d+) d2r (-?\d+) "
                  r"state (-?\d+)")
CURSE = re.compile(r"curseimm: curse skill (\d+) level (\d+) state (-?\d+) first stat (-?\d+) class (-?\d+) landed (-?\d+)")
RESISTS = (0x24, 0x25, 0x27, 0x29, 0x2b, 0x2d)  # physical, magic, fire, lightning, cold, poison
IMMUNE = 100


class Step(NamedTuple):
    stat: int
    value: int
    cls: int
    total: int
    own: int
    out: int
    d2r: int
    state: int


class Cast(NamedTuple):
    skill: int
    level: int
    state: int
    first_stat: int
    cls: int
    landed: int
    steps: tuple  # the Steps of this cast, in order


def steps(text: str) -> list[Step]:
    return [Step(*(int(v) for v in m.groups())) for m in STAT.finditer(text)]


def casts(text: str) -> list[Cast]:
    """The curse casts in the log: the stat steps since the previous cast line belong to the cast whose line follows."""
    out, pending = [], []
    for line in text.splitlines():
        s, c = STAT.search(line), CURSE.search(line)
        if s:
            pending.append(Step(*(int(v) for v in s.groups())))
        elif c:
            out.append(Cast(*(int(v) for v in c.groups()), tuple(pending)))
            pending = []
    return out


def d2r_value(value: int) -> int:
    """D2R's step for a covered negative value on a monster whose base resist is 100 or more: value / 5, toward zero."""
    return -(-value // 5) if value < 0 else value // 5


def rule(step: Step) -> int:
    """1.09d's value for one step: 0 when the monster's total (without its own old list) is 100 or more, else the value."""
    return 0 if step.total >= IMMUNE and step.value < 1 else step.value


def wrong(found: list[Step]) -> list[Step]:
    """The steps that are not 1.09d's."""
    return [s for s in found if s.out != rule(s)]
