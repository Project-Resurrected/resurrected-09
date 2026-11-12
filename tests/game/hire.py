"""The model of the hireling rules (#42) and the parser of 09-rules' hiretrace lines, without the game.

Hire level. 1.09d (D2Common 0x57900): level = min(P, row.Level + rand(5)), P the player's level. D2R 3.3 (exe 0x3c17b0):
level = rand(diff) + (P - diff), at least 2, diff the row's HiringMaxLevelDifference (5 on Version 0 rows, 1 on Version 100).
The hirelevel part restores the 1.09d rule. The row Level is the one of the first row 1.09d's row finder (D2Common 0x20780, no
Version filter) takes for the hire list's Act and difficulty, so the window is exact per Act and difficulty (FIRST_LEVEL).

Gear class. 1.09d lets only the Act 5 Barbarian (monster class 560, 561) wear class-restricted gear, as a Barbarian (class 4).
D2R asks the hireling row's equivalentcharclass; on a unit that is no hireling that answer is 8 (no class). The hiregear part
answers 4 for 560 and 561 and 8 for every other unit.
"""
import csv
import re

BARBARIAN, NO_CLASS = 4, 8
BARBARIAN_CLASSES = (560, 561)
ROGUE = 271
DRAW = 5  # 1.09d's rand(5)
D2R_DIFF = {0: 5, 100: 1}  # HiringMaxLevelDifference by Version
MIN_LEVEL = 2  # D2R's floor
# (probe type = Act - 1, difficulty 0..2) -> the Level of the first 1.09d hireling.txt row for that Act and difficulty. Act 4 has none.
FIRST_LEVEL = {(0, 0): 3, (0, 1): 25, (0, 2): 49, (1, 0): 9, (1, 1): 31, (1, 2): 55,
               (2, 0): 15, (2, 1): 37, (2, 2): 61, (4, 0): 28, (4, 1): 42, (4, 2): 75}
# D2R as shipped answers the hireling row's equivalentcharclass for a unit with the hireling flag (0x200): the Rogue's is ama (0)
D2R_CLASS = {560: BARBARIAN, 561: BARBARIAN, 271: 0}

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
    lv = FIRST_LEVEL[(h["type"], h["difficulty"])]
    return {min(p, lv + d) for d in range(DRAW)}


def verify_levels(hits: list[dict], levels: dict[tuple[int, int], list[int]], patched: bool) -> dict:
    """Every hireling's level is what the rule allows; the patched rule must also show levels D2R's cannot give."""
    assert hits, "no hireling was traced"
    for h in hits:
        if patched:  # the row itself is one of the first row's Level, so a D2R-only row of another Level cannot have been taken
            assert FIRST_LEVEL[(h["type"], h["difficulty"])] in levels.get((h["version"], h["row"]), []), (
                f"row {h['row']} (version {h['version']}, type {h['type']}, difficulty {h['difficulty']}) has no row of Level "
                f"{FIRST_LEVEL[(h['type'], h['difficulty'])]}")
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
        if patched:
            want = BARBARIAN if cls in BARBARIAN_CLASSES else NO_CLASS
        else:
            want = D2R_CLASS.get(cls, NO_CLASS)
        assert got == want, f"class {cls}: the class check answers {got}, wanted {want} ({'patched' if patched else 'D2R'}; target {target})"
        assert ("the cave" in target) == patched, f"class {cls}: the call goes to {target}, patched is {patched}"
    missing = [c for c in BARBARIAN_CLASSES if c not in answers]
    assert not missing, f"no answer for class {missing}"
    assert patched or ROGUE in answers, "the baseline has no answer for the Rogue (271), whose ama class it must show"
    assert patched or (ACT2_CLASS in answers and ACT3_CLASS in answers), "the baseline has no answer for 338 or 359 (pal and sor since #42)"
    return {"classes": len(answers), "barbarian": [answers[c][0] for c in BARBARIAN_CLASSES]}


# Weapon half of the equip test (#42). hirearm-probe <class> logs the monstats arm item types of a monster class (itemtypes record
# numbers, -1 none) and, for each item in the player's inventory, whether the type test 0x373890 (the call the slot chooser 0x36e360
# makes) says the item is of the right / left arm type or under it in the Equiv closure.
ARM_LINE = re.compile(r"hirearm: class (\d+) right (-?\d+) left (-?\d+)")
ARM_ITEM = re.compile(r"hirearm: item class (\d+) right ([01]) left ([01])")
ACT2_CLASS = 338
# the item codes the check spawns, by what 1.09d's allow-list says of the Act 2 Desert Mercenary: a spear or a polearm yes, a sword no
ACT2_TAKES = {"spr": True, "bar": True, "lsd": False}


def arm_types(log: str) -> dict[int, tuple[int, int]]:
    return {int(c): (int(r), int(l)) for c, r, l in ARM_LINE.findall(log)}


def arm_items(log: str) -> list[tuple[int, bool, bool]]:
    return [(int(c), r == "1", l == "1") for c, r, l in ARM_ITEM.findall(log)]


def item_classes(excel: str) -> dict[str, int]:
    """Item code -> D2R's item class number: the record number over weapons, armor and misc in that order (the "Expansion"
    separator row is no record)."""
    out: dict[str, int] = {}
    n = 0
    for name in ("weapons", "armor", "misc"):
        with open(f"{excel}/{name}.txt", encoding="latin-1", newline="") as f:
            for row in csv.DictReader(f, delimiter="\t"):
                if row["name"] == "Expansion":
                    continue
                out.setdefault(row["code"], n)
                n += 1
    return out


def type_record(excel: str, code: str) -> int:
    """The record number of an itemtypes row the way the game counts them: from the first data row (the row of no code is 0),
    leaving out the "Expansion" divider row (the arm reader answered 105 for `sppl`, which is row 106 with that row left out)."""
    with open(f"{excel}/itemtypes.txt", encoding="latin-1", newline="") as f:
        codes = [row["Code"] for row in csv.DictReader(f, delimiter="\t") if row["ItemType"] != "Expansion"]
    return codes.index(code)


def verify_arm(log: str, classes: dict[str, int], cls: int, right_type: int, left_type: int) -> dict:
    """The monster class `cls` has `right_type` as its right arm type and the `none` type (blank in monstats) as its left one, and of the spawned items exactly the ones
    ACT2_TAKES says yes to pass the type test on the right arm; none passes on the left."""
    arms = arm_types(log)
    assert cls in arms, f"no hirearm answer for class {cls}"
    right, left = arms[cls]
    assert right == right_type, f"class {cls}: the arm reader answers right type {right}, wanted {right_type}"
    assert left == left_type, f"class {cls}: the arm reader answers left type {left}, wanted {left_type} (the `none` type: no left arm)"
    by_class = {v: k for k, v in classes.items()}
    seen: dict[str, tuple[bool, bool]] = {}
    for c, r, l in arm_items(log):
        assert c in by_class, f"inventory item of class {c} is not a weapon, armor or misc record"
        assert by_class[c] in ACT2_TAKES, f"inventory item {by_class[c]} was not spawned by the check (clearinventory missed it?)"
        seen[by_class[c]] = (r, l)
    missing = set(ACT2_TAKES) - set(seen)
    assert not missing, f"no type test line for {sorted(missing)}: the spawns did not land in the inventory"
    for code, takes in ACT2_TAKES.items():
        right_ok, left_ok = seen[code]
        assert right_ok == takes, f"class {cls}: {code} right-arm test {right_ok}, wanted {takes}"
        assert not left_ok, f"class {cls}: {code} passes the left-arm test (type {left})"
    return {"right": right, "left": left, "items": dict(sorted(seen.items()))}


# Class skill bonus and gear for the Act 2, Act 3 and Act 1 mercenaries (#42). Player class numbers as 0x3473d0 answers them.
SORCERESS, PALADIN = 1, 3
ACT3_CLASS = 359
# D2R as shipped (hirebaseline) answers the hireling row's equivalentcharclass: since #42 the merge writes pal on class 338 and sor
# on class 359 (1.09d's class skill bonus, D2Game 0xb4a60), so the unhooked callers of 0x3473d0 (0x34019b the skill level, 0x472c09
# and 0x159ef4 the item placement checks) read them. The blank cell was 8 (no class), not 0 (Amazon): hire-rules-baseline held
# 8 for 338 and 359 before the merge wrote the cell.
D2R_CLASS.update({ACT2_CLASS: PALADIN, ACT3_CLASS: SORCERESS})

# Per class, the items the check spawns and the expected type test answers (right arm, left arm, body armor or helm):
# monstats arm types act2hire sppl/none, act3hire swor/shie, roguehire bow/none. The `body` answer is the item placement checks'
# second way in (0x472b10 and 0x159e60 pass `tors` and `helm`). The refused ones are the proof: a Paladin shield (pa1, type
# ashd, class pal) and an orb (ob1, class sor) must fail every test on the merc whose class column now says pal / sor; the
# Amazon bow (am1, type abow, class ama) passes the Rogue's arm test (bow), so only the class check can refuse it.
MERC_GEAR = {
    338: {"spr": (1, 0, 0), "pa1": (0, 0, 0), "lsd": (0, 0, 0), "qui": (0, 0, 1), "cap": (0, 0, 1)},
    359: {"lsd": (1, 0, 0), "buc": (0, 1, 0), "pa1": (0, 0, 0), "ob1": (0, 0, 0), "qui": (0, 0, 1), "cap": (0, 0, 1)},
    271: {"sbw": (1, 0, 0), "am1": (1, 0, 0), "pa1": (0, 0, 0), "qui": (0, 0, 1)},
}
ARM_BODY_ITEM = re.compile(r"hirearm: item class (\d+) right ([01]) left ([01]) body ([01])")


def arm_body_items(log: str) -> list[tuple[int, int, int, int]]:
    return [(int(c), int(r), int(l), int(b)) for c, r, l, b in ARM_BODY_ITEM.findall(log)]


def arm_type_records(excel: str, cls: int) -> tuple[int, int]:
    """The itemtypes record numbers of monstats' right and left arm types for the monster whose *hcIdx is `cls`."""
    with open(f"{excel}/monstats.txt", encoding="latin-1", newline="") as f:
        row = next(r for r in csv.DictReader(f, delimiter="\t") if r["*hcIdx"] == str(cls))
    return type_record(excel, row["rightArmItemType"]), type_record(excel, row["leftArmItemType"])


def verify_merc_gear(log: str, classes: dict[str, int], cls: int, right_type: int, left_type: int) -> dict:
    """The arm types of monster class `cls`, and for each spawned item the (right, left, body) type test answers MERC_GEAR names."""
    arms = arm_types(log)
    assert cls in arms, f"no hirearm answer for class {cls}"
    assert arms[cls] == (right_type, left_type), f"class {cls}: arm types {arms[cls]}, wanted {(right_type, left_type)}"
    by_class = {v: k for k, v in classes.items()}
    seen: dict[str, tuple[int, int, int]] = {}
    for c, r, l, b in arm_body_items(log):
        assert c in by_class, f"inventory item of class {c} is not a weapon, armor or misc record"
        assert by_class[c] in MERC_GEAR[cls], f"inventory item {by_class[c]} was not spawned by the check (clearinventory missed it?)"
        seen[by_class[c]] = (r, l, b)
    missing = set(MERC_GEAR[cls]) - set(seen)
    assert not missing, f"class {cls}: no type test line for {sorted(missing)}: the spawns did not land in the inventory"
    for code, want in MERC_GEAR[cls].items():
        assert seen[code] == want, f"class {cls}: {code} type test (right, left, body) {seen[code]}, wanted {want}"
    return {"items": dict(sorted(seen.items()))}
