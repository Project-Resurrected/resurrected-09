"""The model of the Mana Burn unique mod (#354) and the parser of 09-rules' manaburntrace lines, without the game.

1.09d (D2Game 0x6fc62000): mana drain = 4 * the attack's physical damage * 90/75/66 %, min and max apart; Extra Strong
before Mana Burn makes the damage 2 * damage * percent first. The hit's roll then takes the difficulty's ResistPenalty on a
player (0x6fcae350, 0/-40/-100): x1, x1.4, x2. The `manaburn` part (mana_burn.cpp) logs under `manaburntrace`:
  manaburntrace: mode class=<n> damage=<min>..<max> strong=<0|1> percent=<n> drain=<min>..<max>
  manaburntrace: hit target=<unit type> physical=<n> drain=<n> mana=<before>-><after> life=<before>-><after>
The damage and drain of a `mode` line are whole points, those of a `hit` line and life and mana 1/256 points.
"""
import re

MODE = re.compile(r"manaburntrace: mode class=\d+ damage=(-?\d+)\.\.(-?\d+) strong=([01]) percent=(\d+) drain=(-?\d+)\.\.(-?\d+)")
HIT = re.compile(r"manaburntrace: hit target=(\d+) physical=(-?\d+) drain=(-?\d+) mana=(-?\d+)->(-?\d+) life=(-?\d+)->(-?\d+)")


def drain_109d(damage: int, strong: bool, percent: int) -> int:
    """The drain the mod gives an attack that drains nothing by itself."""
    if strong:
        damage = 2 * damage * percent // 100
    return 4 * damage * percent // 100


PENALTY = {90: 0, 75: 40, 66: 100}  # 1.09d difficultylevels ResistPenalty, by the difficulty's percent above


def on_player(drain: int, percent: int) -> int:
    """What a drain (1/256 points) takes off a player: no resist stat, but the difficulty's resist penalty."""
    return drain * (100 + PENALTY[percent]) // 100


def mana_after(mana: int, drain: int) -> int:
    """Both games: less than one whole point left is 0."""
    left = mana - drain
    return left if left >= 256 else 0


def verify(log: str, percent: int) -> dict:
    """Every attack's drain follows 1.09d, and every hit on a player takes such a drain off the mana. Returns the counts."""
    ranges, hits, full = [], [], 0
    for line in log.splitlines():
        if m := MODE.search(line):
            lo, hi, strong, pct, dlo, dhi = map(int, m.groups())
            assert pct == percent, f"percent {pct}, this difficulty has {percent}: {line}"
            want = drain_109d(lo, bool(strong), pct), drain_109d(hi, bool(strong), pct)
            assert (dlo, dhi) == want, f"drain {dlo}..{dhi}, 1.09d gives {want[0]}..{want[1]}: {line}"
            ranges.append((on_player(dlo * 256, pct), on_player(dhi * 256, pct)))
        elif m := HIT.search(line):
            target, physical, drain, mana, after, life, life_after = map(int, m.groups())
            if target != 0 or drain == 0:
                continue  # not a player, or a miss
            assert any(a <= drain <= b for a, b in ranges), f"drain {drain} is outside every attack's range {ranges}: {line}"
            assert after == mana_after(mana, drain), f"mana {mana} -> {after}, want {mana_after(mana, drain)}: {line}"
            full += mana - drain >= 256
            hits.append((mana - after, life - life_after, physical))
    assert ranges, "no manaburntrace mode line: no Mana Burn unique attacked"
    assert full, "no hit on a player with mana to spare"
    return {"attacks": len(ranges), "hits": hits, "full": full}
