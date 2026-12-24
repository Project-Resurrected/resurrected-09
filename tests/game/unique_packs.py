"""What a unique's pack must look like in 1.09d (#354), without the game: followers of the leader's own class at a normal monster's level and
experience with twice its life, the leader 3 levels and 5 times the experience above."""
from typing import NamedTuple


class Mon(NamedTuple):
    cls: int
    level: int
    experience: int
    max_life: int  # in life points


def judge(normal: Mon, life: tuple[int, int], leader: Mon, followers: list[Mon]) -> str:
    """`normal` is a plain monster of the leader's class, `life` its MinHP and MaxHP. Raises AssertionError on the first difference."""
    assert normal.experience > 0, f"the plain monster gives no experience: {normal}"
    assert leader[:3] == (normal.cls, normal.level + 3, normal.experience * 5), f"leader {leader}, a normal one is {normal}: want +3 levels, x5"
    assert followers, "the unique has no followers"
    for f in followers:
        assert f.cls == normal.cls, f"follower of class {f.cls}, want the leader's own {normal.cls}"
        assert f[1:3] == normal[1:3], f"follower {f}, want a normal one's level and experience: {normal}"
        assert 2 * life[0] <= f.max_life <= 2 * life[1] + 1, f"follower life {f.max_life}, want twice {life[0]} to {life[1]}"
    return (f"{len(followers)} followers of class {normal.cls} at level {normal.level} and {normal.experience} experience with double life; "
            f"leader level {leader.level}, {leader.experience} experience")
