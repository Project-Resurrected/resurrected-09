"""Game check for Atma (#50): she does not heal on talk, as in 1.09d (D2R: she does).

The rule has no random part, so the check reads the NPC table the running game executes.
1.09d D2Game.dll 0x6fcb8d60 heals only for NPC classes 148, 178, 255, 405 and 513. D2R 0x53fc50 heals when byte +6 of
the NPC's record is set; the records are a built-in table of 43 x 0x1c bytes at 0x237ea60 (class id u16 at +0). Stock
D2R sets the flag for those five plus Atma (176). 09-rules' atma part clears Atma's.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module atma_checks run atma --slot 9
"""
import ctypes
import os
import struct
import sys
from ctypes import wintypes

import game_checks
import game_ctl
from game_checks import check

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
import toolkit_boot  # noqa: E402

# The toolkit root is the one running game_checks.py (game_checks was imported from its testing/ folder), so a toolkit
# worktree never mixes with the main checkout; the finder still validates it and checks toolkit.version.
try:
    sys.path.insert(0, str(toolkit_boot.find(os.path.dirname(os.path.abspath(__file__)),
                                             prefer=os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))))
except toolkit_boot.ToolkitUnavailable as e:
    sys.exit(f"error: {e}")
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, psapi, read  # noqa: E402

from skeleton_checks import PLUGIN  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

STAMP = 0x6ab3782c  # D2R 3.3.0 build 93847 under D2RLoader 1.3.1
TABLE = 0x237ea60
COUNT = 43
SIZE = 0x1c
HEALERS_109D = {148, 178, 255, 405, 513}
ATMA = 176


def _image(pid: int, spans: list[tuple[int, int]]) -> tuple[int, list[bytes]]:
    """PE stamp of the running game's main module and the bytes at each (rva, size) span."""
    h = k32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, pid)
    assert h, f"OpenProcess({pid}) failed ({ctypes.get_last_error()})"
    try:
        mods = (ctypes.c_void_p * 1)()
        needed = wintypes.DWORD()
        assert psapi.EnumProcessModulesEx(h, mods, ctypes.sizeof(mods), ctypes.byref(needed), 0x03), \
            "EnumProcessModulesEx"
        base = mods[0]
        head = read(h, base, 0x400)
        stamp = struct.unpack_from("<I", head, struct.unpack_from("<I", head, 0x3C)[0] + 8)[0]
        return stamp, [read(h, base + rva, size) for rva, size in spans]
    finally:
        k32.CloseHandle(h)


def healers(table: bytes) -> set[int]:
    """Class ids whose record has the heal flag (byte +6) set."""
    recs = [table[i * SIZE:(i + 1) * SIZE] for i in range(COUNT)]
    return {struct.unpack_from("<H", r)[0] for r in recs if r[6]}


@check("atma-no-heal", tags=["atma", "game"])
def atma_no_heal(ctx):
    """The running game's NPC table lets only 1.09d's healers heal on talk: Atma (176) does not."""
    ctx.ensure_running()
    game_ctl.wait_for(lambda: "environment" in plugin_log(ctx, PLUGIN), 90, 2.0, "09-rules' parts installed")
    line = next((ln.strip() for ln in plugin_log(ctx, PLUGIN).splitlines() if "09-rules: atma" in ln), "no atma line")
    stamp, (table,) = _image(ctx.game.pids()[0], [(TABLE, COUNT * SIZE)])
    assert stamp == STAMP, f"game image stamp 0x{stamp:x}, the addresses are for 0x{STAMP:x} (build 93847)"
    ids = {struct.unpack_from("<H", table, i * SIZE)[0] for i in range(COUNT)}
    assert ATMA in ids and HEALERS_109D <= ids, "the NPC table is not the one the addresses are for"
    got = healers(table)
    assert ATMA not in got, f"Atma (176) still heals on talk (D2R's rule); healers {sorted(got)}; plugin: {line}"
    assert got == HEALERS_109D, f"healers {sorted(got)}, 1.09d's are {sorted(HEALERS_109D)}; plugin: {line}"
    assert "atma on" in line, line
    return f"only {sorted(got)} heal on talk, Atma (176) does not; {line}"
