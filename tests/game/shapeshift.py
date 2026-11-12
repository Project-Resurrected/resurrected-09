"""Shapeshift form switching (#32), without the game: reading the form out of a unit's state bits and the two models.

A unit's state bits are a dword array in its stat list (StatListEx +0xaf0): state n is bit n & 31 of dword n >> 5
(UnitHasState, rva 0x2f6220). The unit's stat list pointer is at unit +0x88 (rva 0x34b870).
1.09d: a cast of the other form's skill removes the current form and starts the cast delay; it does not morph. A second
cast, after the delay, morphs from human form.
Stock D2R (skills.txt Param12 1, rva 0x5775b0): the same cast removes the form and morphs in the same cast.
"""
WOLF, BEAR = 139, 140  # states.txt rows `wolf` and `bear`
HUMAN = "human"
WEREWOLF_SKILL, WEREBEAR_SKILL = 223, 228
FORM_OF_SKILL = {WEREWOLF_SKILL: "wolf", WEREBEAR_SKILL: "bear"}


# Form-only Druid skills (#188). skills.txt `restrict` 2: the skill needs one of its State1..3 states on the caster. 1.09d:
# Feral Rage needs the wolf, Maul the bear. The merge once wrote freeze and poison there (the form codes 1 and 2 read as
# states rows), so neither skill could be used in a form.
FERAL_RAGE_SKILL, MAUL_SKILL = 232, 233
FERAL_RAGE, MAUL = 120, 117  # states.txt rows `feralrage` and `maul`: the state the skill puts on the caster when it works
ONLY_IN = {FERAL_RAGE_SKILL: "wolf", MAUL_SKILL: "bear"}
STATE_OF_SKILL = {FERAL_RAGE_SKILL: FERAL_RAGE, MAUL_SKILL: MAUL}


def usable(skill: int, current: str) -> bool:
    """Whether a form-only skill can be cast in the form `current` (1.09d)."""
    return ONLY_IN[skill] == current


def has_state(dwords: list[int], state: int) -> bool:
    return bool(dwords[state >> 5] >> (state & 31) & 1)


def form(dwords: list[int]) -> str:
    """'wolf', 'bear' or 'human'. Both bits set is reported as 'both': the group clear should make that impossible."""
    wolf, bear = has_state(dwords, WOLF), has_state(dwords, BEAR)
    return "both" if wolf and bear else "wolf" if wolf else "bear" if bear else HUMAN


def classic(current: str, skill: int) -> str:
    """The form right after one cast of `skill` (1.09d)."""
    want = FORM_OF_SKILL[skill]
    return want if current == HUMAN else HUMAN


def d2r(current: str, skill: int) -> str:
    """The same with Param12 1 (stock D2R 3.3)."""
    want = FORM_OF_SKILL[skill]
    return HUMAN if current == want else want
