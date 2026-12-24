import struct
import unittest

import server_units as su

BASE = 0x140000000


class Memory:
    """A sparse fake of the game's memory; an address nobody wrote cannot be read."""

    def __init__(self):
        self.blocks: dict[int, bytearray] = {}

    def put(self, addr: int, size: int, *fields: tuple[int, str, tuple]) -> int:
        block = self.blocks.setdefault(addr, bytearray(size))
        for offset, fmt, values in fields:
            struct.pack_into(fmt, block, offset, *values)
        return addr

    def read(self, addr: int, n: int) -> bytes:
        for start, block in self.blocks.items():
            if start <= addr and addr + n <= start + len(block):
                return bytes(block[addr - start:addr - start + n])
        raise OSError(hex(addr))


class ServerUnitsTest(unittest.TestCase):
    HANDLE, NODE, GAME = 0x7001, 0x50000, 0x50010

    def setUp(self):
        self.m = m = Memory()
        m.put(BASE + su.GAME_MAP, 0x20, (0, "<Q", (0x10000,)), (su.FIRST_HANDLE - su.GAME_MAP, "<Q", (self.HANDLE,)))
        m.put(0x10000, 16, (0, "<2Q", (2, 0x20000)))
        m.put(0x20000, 16, (0, "<2Q", (0, 0x40000)))
        m.put(0x40000, 16, (0, "<2Q", (self.NODE, 0x9999)))  # another game in the same bucket
        m.put(self.NODE, 0x4000, (0, "<2Q", (0, self.HANDLE)), (0x10 + 0x2630 + 8 * 5, "<Q", (0x100000,)), (0x10 + 0x3230, "<Q", (0x300000,)))

    def unit(self, addr, kind, cls, uid, mode, following=0, stats=0):
        self.m.put(addr, 0x160, (0, "<4I", (kind, cls, uid, mode)), (su.UNIT_DATA, "<Q", (addr + 0x1000,)),
                   (su.UNIT_PATH, "<Q", (addr + 0x2000,)), (su.UNIT_STATS, "<Q", (stats,)), (su.UNIT_NEXT, "<Q", (following,)))
        self.m.put(addr + 0x1000, 0x20, (su.MONSTER_TYPES, "<H", (9,)))
        self.m.put(addr + 0x2000, 8, (2, "<H", (1234,)), (6, "<H", (4321,)))
        return su.Unit(addr, uid, cls, mode)

    def stat_list(self, addr, entries, flags=0x80000000, states=()):
        words = [0] * su.STATE_DWORDS
        for n in states:
            words[n >> 5] |= 1 << (n & 31)
        self.m.put(addr, 0xc00, (su.LIST_FLAGS, "<I", (flags,)), (su.FULL_STATS, "<Q", (addr + 0x1000,)), (su.FULL_COUNT, "<Q", (len(entries),)),
                   (su.STATE_BITS, f"<{su.STATE_DWORDS}I", tuple(words)))
        self.m.put(addr + 0x1000, 16 * len(entries), *((16 * i, "<4i", (*e, 0)) for i, e in enumerate(entries)))
        return addr

    def test_finds_the_game_by_its_handle(self):
        self.assertEqual(su.find_game(self.m.read, BASE), self.GAME)

    def test_level(self):
        unit = self.unit(0x100000, 0, 1, 1, 1)
        self.assertEqual(su.level(self.m.read, unit), 0)  # no room yet
        self.m.put(0x102000 + su.PATH_ROOM, 8, (0, "<Q", (0x60000,)))
        self.m.put(0x60000, 0x20, (0x18, "<Q", (0x61000,)))
        self.m.put(0x61000, 0x98, (0x90, "<Q", (0x62000,)))
        self.m.put(0x62000, 0x200, (0x1f8, "<I", (2,)))
        self.assertEqual(su.level(self.m.read, unit), 2)

    def test_no_game(self):
        for handle in (0, 0xFFFFFFFFFFFFFFFF, 0x1234):
            struct.pack_into("<Q", self.m.blocks[BASE + su.GAME_MAP], su.FIRST_HANDLE - su.GAME_MAP, handle)
            self.assertEqual(su.find_game(self.m.read, BASE), 0)

    def test_units_by_kind_follow_the_list_and_stop_at_a_freed_one(self):
        self.unit(0x100000, 1, 5, 133, 1, following=0x200000)
        self.unit(0x200000, 1, 6, 5, 12, following=0xdead)
        self.unit(0x300000, 3, 56, 7, 0)
        got = su.units(self.m.read, self.GAME, su.MONSTER)
        self.assertEqual({u: (x.cls, x.mode) for u, x in got.items()}, {133: (5, 1), 5: (6, 12)})
        self.assertEqual([x.cls for x in su.units(self.m.read, self.GAME, su.MISSILE).values()], [56])

    def test_stats_add_layers_and_keep_the_sign(self):
        u = self.unit(0x100000, 1, 5, 133, 1, stats=self.stat_list(0x400000, [(0, 25, -33), (1, 342, 20), (2, 342, 8)], states=(19, 156)))
        self.assertEqual(su.stats(self.m.read, u), {25: -33, 342: 28})
        self.assertEqual([su.in_state(self.m.read, u, n) for n in (19, 20, 156)], [True, False, True])
        self.assertEqual((su.position(self.m.read, u), su.types(self.m.read, u)), ((1234, 4321), 9))

    def test_a_unit_that_went_reads_as_nothing(self):
        u = self.unit(0x100000, 1, 5, 133, 1, stats=self.stat_list(0x400000, [(0, 6, 256)], states=(19,)))
        other = u._replace(uid=134)  # its memory now holds another unit
        self.assertEqual((su.stats(self.m.read, other), su.in_state(self.m.read, other, 19)), ({}, None))
        gone = u._replace(ptr=0x999000)
        self.assertEqual((su.stats(self.m.read, gone), su.position(self.m.read, gone), su.types(self.m.read, gone)), ({}, None, 0))

    def test_a_plain_list_has_no_totals(self):
        u = self.unit(0x100000, 1, 5, 133, 1, stats=self.stat_list(0x400000, [(0, 6, 256)], flags=0))
        self.assertEqual(su.stats(self.m.read, u), {})


if __name__ == "__main__":
    unittest.main()
