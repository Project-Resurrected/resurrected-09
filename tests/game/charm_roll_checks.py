"""Game check for charms and the unique/set roll (#61): every charm that drops is magic, as in 1.09d.

1.09d skips the unique, set and rare rolls for an item type whose itemtypes `Rare` flag is 0 (charms), so a charm that
drops is always magic. D2R rolls unique and set for every type; a charm that wins one of those rolls falls back to magic
(no `uniqueitems` row on cm1/cm2/cm3 is enabled, no `setitems` row names a charm), so the end result is the same and no
09-rules part is needed (plugin/09-rules/charm_roll.cpp, docs/differences.md). This check shows it in game.

Run in a slot you locked, after the skeleton checks made the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <repo>/tests/game --module charm_roll_checks run charm-roll --slot N

The check unlocks Hell on `lodcheck`, enters it and runs D2R's own treasure test: `cheat testtreasure mon=<class>,num=<n>,
dif=2,del,fil=<file>` makes a monster of that class `n` times, runs its monstats treasure class through the real drop
(0x441300 -> 0x4404f0, the quality roll 0x4421b0/0x442d60 included) and writes one line per dropped item to the file:
`idx name level modtype cat`, where `modtype` is the first three letters of the quality (mag, rar, set, uni, ...). The
class is Andariel (156): her Hell treasure class has the highest chance of Jewelry A/B/C, which hold cm1, cm2 and cm3, and
a boss treasure class carries unique and set chances. Every drop whose name is a charm (or Annihilus, Hellfire Torch,
Gheed's Fortune) must be `mag`. The check proves nothing unless it saw enough charms and the same drops show non-magic
items of other types (so the quality roll was live and could have made a charm unique or set). It asks for more drops, up
to a cap, until it has seen MIN_CHARMS.
"""
import time
from collections import Counter
from pathlib import Path

from game_checks import check

from monster_level_checks import HELL  # noqa: E402  (also puts the toolkit on sys.path)
from skeleton_checks import unlock_hell  # noqa: E402  (also puts the toolkit on sys.path)
from menu_layout import PLAY  # noqa: E402
from charm_roll import HIGH, read_drops, tally  # noqa: E402

ANDARIEL = 156  # monstats class id (the data row; it sits before the Expansion separator row)
DROPS = 1000  # treasure-class runs (kills) per testtreasure call; each run drops several items
MAX_CALLS = 8
MIN_CHARMS = 100  # charms to see before the result counts (about 4 in 100 kills by the table, about 0.8 in 100 items)
MIN_OTHER_HIGH = 200  # non-charm items of quality rare, set or unique: shows the high rolls ran (the run saw 1408)
WAIT = 90.0  # seconds for one call to write its file


def _wait_file(path: Path, since: float) -> bool:
    """True when the file exists, is newer than `since` and has stopped growing."""
    deadline = time.monotonic() + WAIT
    last = -1
    while time.monotonic() < deadline:
        if path.is_file() and path.stat().st_mtime >= since:
            size = path.stat().st_size
            if size == last and size > 0:
                return True
            last = size
        time.sleep(2.0)
    return False


@check("charm-roll", tags=["charm-roll", "game"])
def charm_roll(ctx):
    """One monster (Andariel), its Hell treasure class run n times: every charm that drops is magic."""
    ctx.game.stop()
    unlock_hell(ctx)
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(12)
    ctx.game.click(*PLAY)
    time.sleep(4)
    ctx.game.click(*HELL)
    time.sleep(16)
    ctx.shot("entered")
    for cmd in ("debug_mode", "cheat invincible 0", "cheat goto 2"):
        assert ctx.game.console(cmd), f"console refused {cmd!r}"
        time.sleep(0.5)
    time.sleep(3)
    charms, other, names = Counter(), Counter(), Counter()
    calls = items = 0
    while calls < MAX_CALLS and sum(charms.values()) < MIN_CHARMS:
        calls += 1
        out = Path(ctx.run_dir) / f"testtreasure-{calls}.txt"
        out.unlink(missing_ok=True)
        since = time.time()
        line = f"cheat testtreasure mon={ANDARIEL},num={DROPS},dif=2,del,fil={out.as_posix()}"
        assert ctx.game.console(line), f"console refused {line!r}"
        if not _wait_file(out, since):
            ctx.shot("no-file")
            ctx.fail(f"{out} was not written within {WAIT:.0f} s by {line!r}")
        try:
            drops = read_drops(out.read_text("latin-1"))
        except ValueError as e:
            ctx.fail(f"{out}: {e}")
        items += len(drops)
        ctx.log(f"call {calls}: {DROPS} treasure-class runs, {len(drops)} items")
        c, o, n = tally(drops)
        charms.update(c)
        other.update(o)
        names.update(n)
    ctx.shot("done")
    total = sum(charms.values())
    ctx.log(f"charm names {dict(names.most_common(12))}; charm qualities {dict(charms)}; other qualities {dict(other)}")
    if total < MIN_CHARMS:
        ctx.fail(f"only {total} charms among {items} items from {calls * DROPS} treasure-class runs (want {MIN_CHARMS}); qualities {dict(charms)}, "
                 f"other items {dict(other)}")
    high = sum(n for q, n in other.items() if q in HIGH)
    if high < MIN_OTHER_HIGH:
        ctx.fail(f"only {high} rare, set or unique items among the other drops {dict(other)}: the high rolls did not "
                 "run, so the charms being magic proves nothing")
    bad = {q: n for q, n in charms.items() if q != "mag"}
    if bad:
        ctx.fail(f"charms that are not magic: {bad} of {total} (charm names {dict(names.most_common(12))})")
    return (f"{total} charms among {items} items from {calls * DROPS} Hell Andariel treasure-class runs, all magic; "
            f"{high} rare, set or unique items of other types among them")
