"""Parsing and judging the 09-rules trace of the cow level portal check (the `cowportal` part with the `cowtrace` word,
#163); no game needed.

The hook logs every operate of a portal in the Rogue Encampment to the cow level: the portal's class, level and
destination, whether it is the player's own pair, the quest state (1 done, 0 not, -1 no record), D2R's own verdict for the
same portal and ours.
"""
import re
from typing import NamedTuple

LINE = re.compile(r"cowportal: class (-?\d+) level (-?\d+) dest (-?\d+) own (\d) quest (-?\d+) d2r (allow|refuse) ours (allow|refuse)")


class Operate(NamedTuple):
    cls: int
    level: int
    dest: int
    own: int
    quest: int
    d2r: str
    ours: str


def operates(log: str) -> list[Operate]:
    return [Operate(int(g[0]), int(g[1]), int(g[2]), int(g[3]), int(g[4]), g[5], g[6]) for g in (m.groups() for m in LINE.finditer(log))]


def wrong(ops: list[Operate]) -> list[Operate]:
    """The lines whose verdict is not the rule's: ours is refuse exactly when the quest is not done."""
    return [o for o in ops if o.ours != ("allow" if o.quest == 1 else "refuse")]


def gap(ops: list[Operate]) -> list[Operate]:
    """The lines that tell the part from stock D2R: quest not done, D2R allows, we refuse."""
    return [o for o in ops if o.quest != 1 and o.d2r == "allow" and o.ours == "refuse"]
