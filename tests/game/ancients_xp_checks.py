"""Game check for Ancients experience (#51): the quest grants its whole difficulty budget, as in 1.09d (D2R: one level's worth).

The grant has no random part, so the check reads the code the running game executes. 1.09d D2Game 0x6fca7530 starts its
experience loop from the difficulty budget (1.4M / 20M / 40M). D2R 0x550c20 clamps that budget once with
0x550cdb CMP ESI,EBX / CMOVLE EBX,ESI (min(budget, one level)); 09-rules' ancientsxp part makes those 5 bytes
MOV EBX,ESI / NOP x3.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module ancients_xp_checks run ancientsxp --slot 9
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

try:
    sys.path.insert(0, str(toolkit_boot.find(os.path.dirname(os.path.abspath(__file__)),
                                             prefer=os.path.dirname(os.path.dirname(os.path.abspath(game_checks.__file__))))))
except toolkit_boot.ToolkitUnavailable as e:
    sys.exit(f"error: {e}")
from tools.dump_image import PROCESS_QUERY_INFORMATION, PROCESS_VM_READ, k32, psapi, read  # noqa: E402

from skeleton_checks import PLUGIN  # noqa: E402
from check_helpers import plugin_log  # noqa: E402

STAMP = 0x6ab3782c  # D2R 3.3.0 build 93847 under D2RLoader 1.3.1
SITE = 0x550cdb     # the clamp: CMP ESI,EBX / CMOVLE EBX,ESI
CLAMP = bytes.fromhex("3bf30f4ede")
BUDGET = bytes.fromhex("8bde909090")  # MOV EBX,ESI / NOP x3
CONTEXT_BEFORE = (0x550cd9, bytes.fromhex("2bd8"))  # SUB EBX,EAX
CONTEXT_AFTER = (0x550ce0, bytes.fromhex("85db"))   # TEST EBX,EBX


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


@check("ancients-xp-budget", tags=["ancientsxp", "game"])
def ancients_xp_budget(ctx):
    """The running game starts the Ancients' experience loop from the whole budget, not D2R's one-level clamp."""
    ctx.ensure_running()
    game_ctl.wait_for(lambda: "environment" in plugin_log(ctx, PLUGIN), 90, 2.0, "09-rules' parts installed")
    line = next((ln.strip() for ln in plugin_log(ctx, PLUGIN).splitlines() if "09-rules: ancientsxp" in ln), "no ancientsxp line")
    stamp, (before, code, after) = _image(ctx.game.pids()[0], [(CONTEXT_BEFORE[0], len(CONTEXT_BEFORE[1])),
                                                              (SITE, len(CLAMP)),
                                                              (CONTEXT_AFTER[0], len(CONTEXT_AFTER[1]))])
    assert stamp == STAMP, f"game image stamp 0x{stamp:x}, the addresses are for 0x{STAMP:x} (build 93847)"
    assert before == CONTEXT_BEFORE[1], f"0x{CONTEXT_BEFORE[0]:x}: {before.hex()} (not the expected D2R code)"
    assert after == CONTEXT_AFTER[1], f"0x{CONTEXT_AFTER[0]:x}: {after.hex()} (not the expected D2R code)"
    assert code != CLAMP, f"the Ancients grant is still clamped to one level (D2R's rule): 0x{SITE:x} {code.hex()}; plugin: {line}"
    assert code == BUDGET, f"0x{SITE:x}: unexpected code {code.hex()}; plugin: {line}"
    assert "ancientsxp on" in line, line
    return f"the Ancients grant their whole budget (0x{SITE:x} {code.hex()}); {line}"
