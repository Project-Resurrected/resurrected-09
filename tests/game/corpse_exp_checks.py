"""Game check for corpse experience (#41): a corpse holds 50% of the experience lost at death, as in 1.09d (D2R: 75%).

The rule has no random part, so the check reads the code the running game executes. 1.09d D2Game.dll 0x435ae-0x435cd
(PlrModes.cpp): corpse experience (stat 0xd) = lost experience / 2, with no difficulty test. D2R 0x42c71d is
IMUL R9,RCX,0x4b (x 75, then / 100 by the reciprocal that follows); 09-rules' corpseexp part rewrites the 0x4b to 0x32.

Run in a slot you locked (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module corpse_exp_checks run corpseexp --slot 9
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
IMUL = 0x42c71d     # IMUL R9,RCX,<percent>
IMUL_CODE = "4c6bc9{:02x}"
RECIPROCAL = (0x42c713, bytes.fromhex("48b80bd7a3703d0ad7a3"))  # MOV RAX, the signed /100 reciprocal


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


@check("corpse-exp-50", tags=["corpseexp", "game"])
def corpse_exp_50(ctx):
    """The running game credits a corpse with 50% of the lost experience, not D2R's 75%."""
    ctx.ensure_running()
    game_ctl.wait_for(lambda: "environment" in plugin_log(ctx, PLUGIN), 90, 2.0, "09-rules' parts installed")
    line = next((ln.strip() for ln in plugin_log(ctx, PLUGIN).splitlines() if "09-rules: corpseexp" in ln), "no corpseexp line")
    stamp, (recip, code) = _image(ctx.game.pids()[0], [(RECIPROCAL[0], len(RECIPROCAL[1])), (IMUL, 4)])
    assert stamp == STAMP, f"game image stamp 0x{stamp:x}, the addresses are for 0x{STAMP:x} (build 93847)"
    assert recip == RECIPROCAL[1], f"0x{RECIPROCAL[0]:x}: {recip.hex()} (not the expected D2R code)"
    for pct in (50, 75):
        if code == bytes.fromhex(IMUL_CODE.format(pct)):
            assert pct == 50, f"corpse experience {pct}% (D2R's rule): 0x{IMUL:x} {code.hex()}; plugin: {line}"
            assert "corpseexp on" in line, line
            return f"corpse holds 50% of the lost experience (0x{IMUL:x} {code.hex()}); {line}"
    raise AssertionError(f"0x{IMUL:x}: unexpected code {code.hex()}; plugin: {line}")
