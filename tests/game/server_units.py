"""The server's own units of a running single-player game, read-only: stats, states and missiles the client never gets.

The client knows a monster's life only as a percent and none of its other stats. Single player runs the server in the same
process, so unit_probe's reader reaches it: D2R's game lookup (0x4061e0 slot -> handle, 0x4062f0 handle -> game) is a hash map
of nodes {next, handle, game...}; the game holds 128 lists per unit type, by the same unit fields as the client.
A stat list keeps the unit's totals as a sorted array of {i32 layer, stat, value, extra} (toolkit rvas_93847/stats.h; seen in the game). `calibrate` in
skill_batch_checks proves the layout in every session before a check trusts it. Addresses are the loader image 0x6ab3782c's.
"""
import struct
from typing import NamedTuple

from shapeshift import has_state

GAME_MAP, FIRST_HANDLE = 0x2a9c010, 0x2a9c020  # RVAs: -> {u64 bucket count, buckets}; the handle of game slot 1
NODE_GAME = 0x10
LISTS = {0: 0x2230, 1: 0x2630, 3: 0x3230}  # unit type (player, monster, missile) -> its lists in the game
BUCKETS, MAX_LIST = 128, 4096
UNIT_DATA, UNIT_PATH, UNIT_STATS, UNIT_NEXT = 0x10, 0x38, 0x88, 0x158
PATH_ROOM = 0x20
MONSTER_TYPES = 0x1a  # u16 in the monster data: 2 super unique, 4 champion, 8 unique, 0x10 minion
LIST_FLAGS, FULL_STATS, FULL_COUNT, STATE_BITS, STATE_DWORDS = 0x1c, 0xa8, 0xb0, 0xaf0, 16
MAX_STATS = 511
DEAD = (0, 12)  # monmode death and dead
PLAYER, MONSTER, MISSILE = 0, 1, 3


class Unit(NamedTuple):
    ptr: int
    uid: int
    cls: int
    mode: int


def _u64(read, addr: int) -> int:
    return struct.unpack("<Q", read(addr, 8))[0]


def find_game(read, base: int) -> int:
    """The address of the running game, 0 when there is none."""
    handle, games = _u64(read, base + FIRST_HANDLE), _u64(read, base + GAME_MAP)
    if handle in (0, 0xFFFFFFFFFFFFFFFF) or not games:
        return 0
    count, buckets = struct.unpack("<2Q", read(games, 16))
    if not buckets or not 0 < count <= 0x10000:
        return 0
    for node in struct.unpack(f"<{count}Q", read(buckets, 8 * count)):
        for _ in range(MAX_LIST):
            if not node:
                break
            following, key = struct.unpack("<2Q", read(node, 16))
            if key == handle:
                return node + NODE_GAME
            node = following
    return 0


def units(read, game: int, kind: int) -> dict[int, Unit]:
    out: dict[int, Unit] = {}
    for ptr in struct.unpack(f"<{BUCKETS}Q", read(game + LISTS[kind], BUCKETS * 8)):
        for _ in range(MAX_LIST):
            if not ptr:
                break
            try:
                found, cls, uid, mode = struct.unpack("<4I", read(ptr, 16))
                following = _u64(read, ptr + UNIT_NEXT)
            except OSError:
                break  # freed while we walked it
            if found == kind:
                out[uid] = Unit(ptr, uid, cls, mode)
            ptr = following
    return out


def stats(read, unit: Unit) -> dict[int, int]:
    """stat id -> total, its layers added up; {} when the unit has gone. Life, mana and stamina are in 1/256."""
    try:
        if struct.unpack("<4I", read(unit.ptr, 16))[2] != unit.uid:
            return {}
        lst = _u64(read, unit.ptr + UNIT_STATS)
        if not lst or struct.unpack("<i", read(lst + LIST_FLAGS, 4))[0] >= 0:
            return {}
        array, count = _u64(read, lst + FULL_STATS), _u64(read, lst + FULL_COUNT)
        if not array or not 0 < count <= MAX_STATS:
            return {}
        out: dict[int, int] = {}
        for _layer, stat, value, _extra in struct.iter_unpack("<4i", read(array, 16 * count)):
            out[stat] = out.get(stat, 0) + value
        return out
    except OSError:
        return {}


def in_state(read, unit: Unit, state: int) -> bool | None:
    """None when it cannot be read: neither "in the state" nor "out of it"."""
    try:
        if struct.unpack("<4I", read(unit.ptr, 16))[2] != unit.uid:
            return None
        lst = _u64(read, unit.ptr + UNIT_STATS)
        return has_state(list(struct.unpack(f"<{STATE_DWORDS}I", read(lst + STATE_BITS, 4 * STATE_DWORDS))), state) if lst else None
    except OSError:
        return None


def position(read, unit: Unit) -> tuple[int, int] | None:
    """(x, y) in subtiles of a unit that moves."""
    try:
        path = _u64(read, unit.ptr + UNIT_PATH)
        return struct.unpack("<xxHxxH", read(path, 8)) if path else None
    except OSError:
        return None


def level(read, unit: Unit) -> int:
    """The levels.txt id of the level a unit that moves stands in, as D2R's 0x2efc10 (room) reads it; 0 when it cannot be read."""
    try:
        room = _u64(read, _u64(read, unit.ptr + UNIT_PATH) + PATH_ROOM)
        return struct.unpack("<I", read(_u64(read, _u64(read, room + 0x18) + 0x90) + 0x1f8, 4))[0]
    except OSError:
        return 0


def types(read, unit: Unit) -> int:
    """A monster's type flags."""
    try:
        data = _u64(read, unit.ptr + UNIT_DATA)
        return struct.unpack("<H", read(data + MONSTER_TYPES, 2))[0] if data else 0
    except OSError:
        return 0
