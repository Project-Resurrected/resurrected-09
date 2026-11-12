"""Locate d2rAI-toolkit for this repo's Python scripts, through the toolkit's own finder (toolkit docs/toolkit-finder.md).

The finder (tools/toolkit_path.py) lives in the toolkit, so it has to be found before it can be imported: D2R_TOOLKIT if
set, else the nearest `d2rAI-toolkit` folder walking up from the caller (works from a worktree). Everything after that
(the toolkit check, the toolkit.version pin and its warning) is the finder's.
"""
import os
import sys
from pathlib import Path


def find(start) -> Path:
    """The toolkit folder for a script in `start`; warns on stderr when it is not at toolkit.version."""
    start = Path(start).resolve()
    given = os.environ.get("D2R_TOOLKIT")
    tools = Path(given) / "tools" if given else next(
        (d / "d2rAI-toolkit" / "tools" for d in (start, *start.parents)
         if (d / "d2rAI-toolkit" / "tools" / "toolkit_path.py").is_file()), None)
    if tools is None or not (tools / "toolkit_path.py").is_file():
        sys.exit(f"d2rAI-toolkit not found from {start}: set D2R_TOOLKIT or put d2rAI-toolkit beside this project")
    sys.path.insert(0, str(tools))
    from toolkit_path import find_toolkit
    return find_toolkit(start)
