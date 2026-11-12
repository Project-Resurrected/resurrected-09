"""Game check for the physical damage-reduction cap (#26): 75% on players and hirelings, as in 1.09d (D2R: 50%).

The cap has no random part, so the check reads the code the running game executes rather than counting hits.
1.09d D2Game.dll 0x7e580-0x7e59e: a resist with no max-resist stat gets 0 + 75, at most 95, so damageresist (36)
caps at 75. D2R 0x4523e0 does the same (0x4524a5 MOV ECX,75; 0x4524dd 95) but at 0x4524d0 swaps in 50 for stat 36.
09-rules' drcap part rewrites that 50 to 75.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module dr_cap_checks run drcap --slot 9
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

from skeleton_checks import _plugin_log  # noqa: E402

STAMP = 0x6ab3782c  # D2R 3.3.0 build 93847 under D2RLoader 1.3.1
BASE_CAP = (0x4524a5, bytes.fromhex("b94b000000"))  # MOV ECX,75: the cap for a resist with no max-resist stat
CEILING = (0x4524dd, bytes.fromhex("b85f000000"))   # MOV EAX,95
STAT36 = 0x4524d0  # CMP dword [R14+8],36 / MOV EAX,<cap> / CMOVZ ECX,EAX
STAT36_CODE = "41837e0824b8{:02x}0000000f44c8"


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


@check("dr-cap-75", tags=["drcap", "game"])
def dr_cap_75(ctx):
    """The running game caps physical damage reduction (stat 36) at 75%, not D2R's 50%."""
    ctx.ensure_running()
    game_ctl.wait_for(lambda: "environment" in _plugin_log(ctx), 90, 2.0, "09-rules' parts installed")
    line = next((ln.strip() for ln in _plugin_log(ctx).splitlines() if "09-rules: drcap" in ln), "no drcap line")
    stamp, (base_cap, ceiling, code) = _image(ctx.game.pids()[0], [(BASE_CAP[0], len(BASE_CAP[1])),
                                                                   (CEILING[0], len(CEILING[1])), (STAT36, 13)])
    assert stamp == STAMP, f"game image stamp 0x{stamp:x}, the addresses are for 0x{STAMP:x} (build 93847)"
    for (rva, want), got in ((BASE_CAP, base_cap), (CEILING, ceiling)):
        assert got == want, f"0x{rva:x}: {got.hex()} (not the expected D2R code)"
    for cap in (75, 50):
        if code == bytes.fromhex(STAT36_CODE.format(cap)):
            assert cap == 75, f"stat 36 capped at {cap}% (D2R's rule): 0x{STAT36:x} {code.hex()}; plugin: {line}"
            assert "drcap on" in line, line
            return f"physical damage reduction capped at 75% (0x{STAT36:x} {code.hex()}); {line}"
    raise AssertionError(f"0x{STAT36:x}: unexpected code {code.hex()}; plugin: {line}")
