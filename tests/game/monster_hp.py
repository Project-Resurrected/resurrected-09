"""Monster life and experience by the number of players, as 1.09d does it (#60, #354).

1.09d (D2Game 0x6fc59e30, read from the disassembly): the life percent for n players is 0 for 1, then 100, 200, 275, 350,
425, 475, 525 for 2 to 8 players (the table at 0x6fd02d38), and 525 + 50 per player past the 9th for more. The init rolls
the life in 1/256 points, then adds hp * percent / 100. D2R rolls whole points (the same range) and does the same sum:
roll + roll * percent / 100, shifted left by 8 into the stat. The experience percent is the second column of that table.
"""

PERCENT = (0, 0, 100, 200, 275, 350, 425, 475, 525)  # index = players, 1..8 (0 reads as 1)
EXP_PERCENT = (0, 0, 75, 150, 225, 275, 300, 325, 350)


def percent(players: int) -> int:
    """1.09d's life percent for this many players."""
    players = max(players, 1)
    if players < 9:
        return PERCENT[players]
    return PERCENT[8] + 50 * (players - 9)


def exp_percent(players: int) -> int:
    """1.09d's experience percent for this many players."""
    players = max(players, 1)
    if players < 9:
        return EXP_PERCENT[players]
    return EXP_PERCENT[8] + 5 * (players - 9)


def life(roll: int, players: int) -> int:
    """The life in whole points a monster with this rolled base life has in a game of `players` (the stat is this << 8)."""
    return roll + roll * percent(players) // 100


def possible(low: int, high: int, players: int) -> set[int]:
    """Every life a monster whose base life is rolled in [low, high] can have."""
    return {life(r, players) for r in range(low, high + 1)}
