"""Lines of 09-rules' `absentee` trace (#49). With `absenteetrace` in the off-file the part logs every missile hit on a
monster made while the missile's owner stood in town:
    absentee: owner in town, missile <class> hits monster <class> id <id>: life <before> -> <after>
1.09d deals that damage; D2R (the `absenteebaseline` word) does not, so there the life does not move.
"""
from __future__ import annotations

import re
from typing import NamedTuple

LINE = re.compile(r"absentee: owner in town, missile (\d+) hits monster (\d+) id (\d+): life (-?\d+) -> (-?\d+)")


class Hit(NamedTuple):
    missile: int
    monster: int
    unit: int
    before: int
    after: int


def hits(text: str) -> list[Hit]:
    return [Hit(*(int(v) for v in m.groups())) for m in LINE.finditer(text)]


def damaging(found: list[Hit]) -> list[Hit]:
    return [h for h in found if h.after < h.before]
