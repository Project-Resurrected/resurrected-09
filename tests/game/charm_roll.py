"""Reading a `cheat testtreasure` file for the charm roll check (#61): charm names and their qualities.

The file D2R 3.3 writes (handler 0x40b730, PlrMsgCheats.c) starts with `idx\tname\tlevel\tmodtype\tcat` and has one line
per dropped item; `modtype` is the first three letters of the quality (any, low, nor, hig, mag, set, rar, uni, cra, tem).
"""
from __future__ import annotations

import re
from collections import Counter

CHARM = re.compile(r"charm|annihilus|torch|gheed|^cm[123]$", re.I)
HIGH = frozenset({"rar", "set", "uni", "cra"})


def read_drops(text: str) -> list[tuple[str, str]]:
    """(name, quality) of every item line after the header. Blank lines are ignored; any other line with fewer than 4
    fields is counted and makes the read fail (ValueError), so a truncated or garbled file cannot pass quietly."""
    out, bad = [], 0
    for line in text.splitlines()[1:]:
        if not line.strip():
            continue
        f = line.split("\t")
        if len(f) >= 4:
            out.append((f[1].strip(), f[3].strip().lower()))
        else:
            bad += 1
    if bad:
        raise ValueError(f"{bad} line(s) with fewer than 4 fields")
    return out


def is_charm(name: str) -> bool:
    return CHARM.search(name) is not None


def tally(drops) -> tuple[Counter, Counter, Counter]:
    """(charm qualities, other items' qualities, charm names)."""
    charms, other, names = Counter(), Counter(), Counter()
    for name, quality in drops:
        if is_charm(name):
            charms[quality] += 1
            names[name] += 1
        else:
            other[quality] += 1
    return charms, other, names
