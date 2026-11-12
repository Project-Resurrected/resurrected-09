"""Locate d2rAI-toolkit for this repo's Python scripts, through the toolkit's own finder (toolkit docs/toolkit-finder.md).

The finder (tools/toolkit_path.py) lives in the toolkit, so it has to be found before it can be imported: D2R_TOOLKIT if
set, else the nearest `d2rAI-toolkit` folder walking up from the caller (works from a worktree). Everything after that
(the toolkit check, the toolkit.version pin and its warning) is the finder's.

Behaviour, one rule for every caller: find() returns the toolkit folder, or raises ToolkitUnavailable carrying the
finder's own one-line message (not found, D2R_TOOLKIT not a toolkit, or a pin problem under D2R_TOOLKIT_STRICT).
Importers can catch it; a script's entry point turns it into `sys.exit(str(e))`.

`prefer` is a toolkit folder the caller already runs under (the toolkit's game_checks.py): it is used instead of the
D2R_TOOLKIT / walk-up lookup, and the finder still validates it and checks the pin.
"""
import os
import sys
from pathlib import Path


class ToolkitUnavailable(Exception):
    pass


def find(start, prefer=None) -> Path:
    """The toolkit folder for a script in `start`; warns on stderr when it is not at toolkit.version."""
    start = Path(start).resolve()
    env = dict(os.environ)
    if prefer:
        env["D2R_TOOLKIT"] = str(prefer)
    given = env.get("D2R_TOOLKIT")
    tools = Path(given) / "tools" if given else next(
        (d / "d2rAI-toolkit" / "tools" for d in (start, *start.parents)
         if (d / "d2rAI-toolkit" / "tools" / "toolkit_path.py").is_file()), None)
    if tools is None:
        raise ToolkitUnavailable(f"d2rAI-toolkit not found from {start}: set D2R_TOOLKIT or put d2rAI-toolkit beside "
                                 f"this project (or a parent folder of it)")
    if not (tools / "toolkit_path.py").is_file():  # D2R_TOOLKIT set but wrong: say so, as the finder does
        raise ToolkitUnavailable(f"D2R_TOOLKIT={given} is not a toolkit folder (needs modkit/ and tools/toolkit_path.py)")
    if str(tools) not in sys.path:
        sys.path.insert(0, str(tools))
    import toolkit_path
    try:
        return toolkit_path.find_toolkit(start, env=env)
    except (toolkit_path.ToolkitNotFound, toolkit_path.PinMismatch) as e:
        raise ToolkitUnavailable(str(e)) from None
