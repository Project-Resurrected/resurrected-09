"""Where a character's items sit in a .d2s (#127): read and set an item's stored page and x/y cell.

The .d2s stores no grid size. Each item stores its own location, page and cell, so a 10x10 stash is only proven by an
item at column 9 / row 9 surviving a load and save by the game. toolkit knowledge/saves.md ("Items") gives the layout of
an item (bit-packed, LSB first, each item starts on a byte): 32 flag bits, an 8-bit 0x05, a 3-bit version, then
location (3), equipped slot (4), x (4), y (4) and page (3). Reading the full item list needs D2R's Huffman tree for item
codes, which the toolkit does not have, so items are found by that fixed header instead: the byte 0x05 at +4, then the
fields at bit 43 on. Looking for one exact (location 0, page, x, y) is 29 fixed bits and is not found by chance in a
character file; the starter belt and inventory items in the Classic test character decode as expected (see the tests).
"""
from pathlib import Path

LOC_STORED = 0
PAGE_INVENTORY, PAGE_CUBE, PAGE_STASH = 1, 4, 5
_MARK = 4  # byte offset of the 0x05 that precedes the version
_FIELDS_BIT = 43  # location starts here, counted from the item's first byte


def _get(data, start: int, bit: int, n: int) -> int:
    v = 0
    for k in range(n):
        b = start * 8 + bit + k
        v |= ((data[b >> 3] >> (b & 7)) & 1) << k
    return v


def _put(data: bytearray, start: int, bit: int, n: int, value: int) -> None:
    for k in range(n):
        b = start * 8 + bit + k
        if (value >> k) & 1:
            data[b >> 3] |= 1 << (b & 7)
        else:
            data[b >> 3] &= ~(1 << (b & 7)) & 0xFF


def _fields(data, start: int) -> dict:
    return {"location": _get(data, start, 43, 3), "slot": _get(data, start, 46, 4), "x": _get(data, start, 50, 4),
            "y": _get(data, start, 54, 4), "page": _get(data, start, 58, 3)}


def items_start(data) -> int:
    i = bytes(data).find(b"JM")
    if i < 0:
        raise ValueError("no items section ('JM')")
    return i + 4


def find_items(data) -> list[tuple[int, dict]]:
    """(byte offset, fields) of every place after 'JM' where an item header fits: 0x05 at +4, a stored/equipped/belt/
    cursor/socketed location, and a page of 0-5. Few false hits; ask for an exact cell with items_at()."""
    data = bytes(data)
    out = []
    o = items_start(data)
    while o < len(data) - 8:
        if data[o + _MARK] == 0x05:
            f = _fields(data, o)
            if f["location"] in (0, 1, 2, 4, 6) and f["page"] <= 5:
                out.append((o, f))
                o += 8  # the version bits at +5 would read as another header; the shortest item is longer
        o += 1
    return out


def items_at(path, page: int, x: int, y: int) -> list[int]:
    """Byte offsets of items stored (location 0) on `page` at cell (x, y)."""
    data = Path(path).read_bytes()
    return [o for o, f in find_items(data) if f["location"] == LOC_STORED and (f["page"], f["x"], f["y"]) == (page, x, y)]


def stash_cells(path) -> list[tuple[int, int]]:
    """(x, y) of every item stored on the personal stash page, in file order."""
    data = Path(path).read_bytes()
    return [(f["x"], f["y"]) for _o, f in find_items(data) if f["location"] == LOC_STORED and f["page"] == PAGE_STASH]


def move_item(path, offset: int, page: int, x: int, y: int) -> None:
    """Set the stored page and cell of the item at byte `offset` (as find_items gives it); same size, so only the
    checksum and the D2RL sidecar need updating (modkit.saves.finalize). Game closed, save backed up first."""
    from modkit.saves import finalize
    path = Path(path)
    data = bytearray(path.read_bytes())
    for bit, n, v in ((43, 3, LOC_STORED), (46, 4, 0), (50, 4, x), (54, 4, y), (58, 3, page)):
        _put(data, offset, bit, n, v)
    finalize(path, data)


def inventory_items(path) -> list[int]:
    """Offsets of the items stored on the inventory page."""
    data = Path(path).read_bytes()
    return [o for o, f in find_items(data) if f["location"] == LOC_STORED and f["page"] == PAGE_INVENTORY]


def header_for_test(page: int, x: int, y: int, location: int = LOC_STORED) -> bytes:
    """A 12-byte item header with the given fields (flags and the rest zero), for tests."""
    b = bytearray(12)
    b[_MARK] = 0x05
    for bit, n, v in ((40, 3, 5), (43, 3, location), (46, 4, 0), (50, 4, x), (54, 4, y), (58, 3, page)):
        _put(b, 0, bit, n, v)
    return bytes(b)

