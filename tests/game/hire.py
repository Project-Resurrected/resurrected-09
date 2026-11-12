"""The model of the hireling rules (#42) and the parser of 09-rules' hiretrace lines, without the game.

Hire level. 1.09d (D2Common 0x57900): level = min(P, row.Level + rand(5)), P the player's level. D2R 3.3 (exe 0x3c17b0):
level = rand(diff) + (P - diff), at least 2, diff the row's HiringMaxLevelDifference (5 on Version 0 rows, 1 on Version 100).
The hirelevel part restores the 1.09d rule.

Gear class. 1.09d lets only the Act 5 Barbarian (monster class 560, 561) wear class-restricted gear, as a Barbarian (class 4).
D2R asks the hireling row's equivalentcharclass; on a unit that is no hireling that answer is 8 (no class). The hiregear part
answers 4 for 560 and 561 and 8 for every other unit.
"""
import csv
import re

BARBARIAN, NO_CLASS = 4, 8
BARBARIAN_CLASSES = (560, 561)
DRAW = 5  # 1.09d's rand(5)
D2R_DIFF = {0: 5, 100: 1}  # HiringMaxLevelDifference by Version
MIN_LEVEL = 2  # D2R's floor

LEVEL_LINE = re.compile(r"hirelevel: row (-?\d+) level (-?\d+) player (-?\d+) \(version (\d+) type (\d+) difficulty (\d+)\)")
GEAR_LINE = re.compile(r"hiregear: probe class (\d+) -> (\d+) \(target ([^)]*)\)")


def hirings(log: str) -> list[dict]:
    return [{"row": int(r), "level": int(lv), "player": int(p), "version": 100 if int(v) else 0, "type": int(t), "difficulty": int(d)}
            for r, lv, p, v, t, d in LEVEL_LINE.findall(log)]


def gear_answers(log: str) -> dict[int, tuple[int, str]]:
    return {int(c): (int(r), t) for c, r, t in GEAR_LINE.findall(log)}


def row_levels(path: str) -> dict[tuple[int, int], list[int]]:
    """(Version, Id) -> the Level values of the hireling.txt rows with that Id."""
    out: dict[tuple[int, int], list[int]] = {}
    with open(path, encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f, delimiter="\t"):
            out.setdefault((int(row["Version"]), int(row["Id"])), []).append(int(row["Level"]))
    return out


def allowed_levels(h: dict, levels: dict[tuple[int, int], list[int]], patched: bool) -> set[int]:
    p = h["player"]
    if not patched:
        diff = D2R_DIFF[h["version"]]
        return {max(MIN_LEVEL, p - diff + d) for d in range(diff)}
    rows = levels.get((h["version"], h["row"])) or [lv for (v, _), ls in levels.items() if v == h["version"] for lv in ls]
    return {min(p, lv + d) for lv in rows for d in range(DRAW)}


def verify_levels(hits: list[dict], levels: dict[tuple[int, int], list[int]], patched: bool) -> dict:
    """Every hireling's level is what the rule allows; the patched rule must also show levels D2R's cannot give."""
    assert hits, "no hireling was traced"
    for h in hits:
        ok = allowed_levels(h, levels, patched)
        assert h["level"] in ok, (f"row {h['row']} (version {h['version']}, type {h['type']}, difficulty {h['difficulty']}): level "
                                  f"{h['level']} at player level {h['player']}, the {'1.09d' if patched else 'D2R'} rule allows {sorted(ok)}")
    d2r = [h for h in hits if h["level"] in allowed_levels(h, levels, False)]
    if patched:
        assert len(d2r) < len(hits), "every level is also one D2R's rule gives; the player's level is too low to tell the rules apart"
    return {"hirings": len(hits), "d2r_range": len(d2r), "min": min(h["level"] for h in hits), "max": max(h["level"] for h in hits),
            "player": hits[0]["player"]}


def verify_gear(answers: dict[int, tuple[int, str]], patched: bool) -> dict:
    for cls, (got, target) in sorted(answers.items()):
        want = BARBARIAN if patched and cls in BARBARIAN_CLASSES else NO_CLASS
        assert got == want, f"class {cls}: the class check answers {got}, wanted {want} ({'patched' if patched else 'D2R'}; target {target})"
        assert ("the cave" in target) == patched, f"class {cls}: the call goes to {target}, patched is {patched}"
    missing = [c for c in BARBARIAN_CLASSES if c not in answers]
    assert not missing, f"no answer for class {missing}"
    return {"classes": len(answers), "barbarian": [answers[c][0] for c in BARBARIAN_CLASSES]}
