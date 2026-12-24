"""A monster's to-hit roll as 1.09d makes it (#367) and as stock D2R does, and the verdict over the rolls 09-rules' `monsterar`
part logs (`artrace`). 1.09d: D2Game 0x6fcb0510; D2R: 0x44ba60 (docs/differences.md, "Monster attack rating")."""
import re
from math import sqrt

LINE = re.compile(r"monsterar: class (?P<cls>-?\d+) level (?P<level>-?\d+) rating (?P<rating>-?\d+) base (?P<base>-?\d+) "
                  r"dex (?P<dex>-?\d+) bonus (?P<bonus>-?\d+) -> (?P<used>-?\d+) missile (?P<missile>\d+) kept (?P<kept>\d) "
                  r"target (?P<target>\d+) level (?P<tlevel>-?\d+) defense (?P<ac>-?\d+) dex (?P<tdex>-?\d+) hit (?P<hit>\d)")


def rolls(log: str) -> list[dict]:
    return [{k: int(v) for k, v in m.groupdict().items()} for m in LINE.finditer(log)]


def chance(rating: int, defense: int, level: int, target_level: int) -> int:
    """Percent: both builds' formula, integer steps and the 5..95 clamp (no percent stats, no negative values)."""
    pct = rating * 100 // (rating + defense) if rating + defense else 100
    return max(5, min(95, 2 * level * pct // (level + target_level)))


def classic(r: dict) -> int:
    return chance(r["bonus"] + 4 * r["rating"], r["ac"] + r["tdex"] // 4, r["level"], r["tlevel"])


def stock(r: dict) -> int:
    return chance(r["bonus"] + r["rating"] + 5 * r["dex"], r["ac"] + r["tdex"] // 4, r["level"], r["tlevel"])


def pick_defense(r: dict) -> int:
    """The defense (stat 31) at which 1.09d hits about half the time; at least the rating, so that stock D2R stays apart."""
    ar = 4 * r["rating"]
    return max(ar, ar * (3 * r["level"] - r["tlevel"]) // (r["level"] + r["tlevel"])) - r["tdex"] // 4


def kept_summon(rs: list[dict], cls: int, want: int) -> str:
    """Asserts at least `want` rolls of the summon class, each left as D2R's: a base rating, and the bonus unchanged."""
    rs = [r for r in rs if r["cls"] == cls]
    assert len(rs) >= want, f"{len(rs)} rolls of class {cls}, want {want}"
    for r in rs:
        assert r["base"] > 0 and r["kept"] and r["used"] == r["bonus"], f"a summon D2R rates from monlvl was changed: {r}"
    return f"{len(rs)} rolls of class {cls} left as D2R's (base rating {rs[0]['base']})"


def verdict(rs: list[dict], ratings: tuple[int, ...], want: int) -> str:
    """Asserts at least `want` melee rolls, each at one of the table's `ratings` and with 1.09d's bonus, whose hit rate is
    1.09d's within 3 standard deviations, and that stock D2R's rate is outside them."""
    rs = [r for r in rs if r["target"] == 0 and not r["missile"]]
    assert len(rs) >= want, f"{len(rs)} melee rolls against the player, want {want}"
    for r in rs:
        assert r["rating"] in ratings, f"rating {r['rating']} is not a table value {ratings}: {r}"
        assert not r["kept"] and r["used"] == r["bonus"] + 3 * r["rating"] - 5 * r["dex"], f"not 1.09d's bonus: {r}"
    n = len(rs)
    p = [classic(r) / 100 for r in rs]
    expected, tolerance = sum(p) / n, 3 * sqrt(sum(q * (1 - q) for q in p)) / n
    d2r, seen = sum(stock(r) for r in rs) / 100 / n, sum(r["hit"] for r in rs) / n
    text = f"{n} rolls: hit {seen:.1%}, 1.09d {expected:.1%} +- {tolerance:.1%}, stock D2R {d2r:.1%}"
    assert abs(d2r - expected) > tolerance, f"the setup cannot tell the builds apart: {text}"
    assert abs(seen - expected) <= tolerance, f"not 1.09d's hit rate: {text}"
    return text
