"""The 1.09d and 1.13c installs, read through d2rAI-toolkit's 1.09d reader (shared/classic_import/gen_109d_map.py)."""
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import toolkit_boot  # noqa: E402

try:
    TOOLKIT, TOOLKIT_ERROR = toolkit_boot.find(HERE), None
    sys.path.insert(0, str(TOOLKIT))
    from shared.classic_import import gen_109d_map as G  # noqa: E402
except toolkit_boot.ToolkitUnavailable as e:  # importers (the tests) skip; the scripts exit in require_toolkit()
    TOOLKIT, TOOLKIT_ERROR = None, str(e)
# The d2-patches folder: D2_PATCHES, else the one beside the toolkit.
PATCHES = Path(os.environ.get("D2_PATCHES") or (TOOLKIT or HERE.parent).parent / "d2-patches")
I109, I113 = PATCHES / "LoD" / "1.09d", PATCHES / "LoD" / "1.13c"


def require_toolkit() -> Path:
    if TOOLKIT is None:
        sys.exit(f"error: {TOOLKIT_ERROR}")
    return TOOLKIT


def installs_present() -> bool:
    return TOOLKIT is not None and all(p.exists() for p in (*(I109 / n for n in ("Patch_D2.mpq", "d2exp.mpq", "d2data.mpq")),
                                                            I113 / "Patch_D2.mpq"))


def extract() -> dict[str, dict[str, bytes]]:
    """The excel files of both installs, through the toolkit's generator (hash checks and the affix .bin proof included)."""
    require_toolkit()
    try:
        return G.extract(I109, I113 / "Patch_D2.mpq")
    except G.GenError as e:
        sys.exit(f"error: {e}")
