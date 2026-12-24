"""The judge of 09-rules' chargeup trace (#243), without the game.

A use starts at a `call ... calls=0` line. The attacks of a use are its call lines (D2R 0x570650 does one attack per call), its hits
the hit reaction lines up to the next use. 1.09d: two attacks per use for every loadout that can use the skill. D2R: two with two
claws (its sequence has two action frames), one otherwise. The attack count never goes above the wanted number; an attack may
miss (at most 95% hit chance) or a sequence be cut short, so only a share of the uses has to reach it.
"""
import re

CALL = re.compile(r"chargeup: call unit=(\S+) skill=(\d+) calls=(-?\d+)")
HIT = re.compile(r"chargeup: hit unit=(\S+) target=(\S+) flags=0x[0-9a-f]+")
MIN_USES = 8
MIN_SHARE = 0.7  # both hits landing: 0.95 * 0.95 = 0.9


def uses(log: str) -> list[dict]:
    """The uses in log order: {unit, skill, attacks, hits}. A call that is not the first of a use before any use is dropped."""
    out: list[dict] = []
    for line in log.splitlines():
        if m := CALL.search(line):
            if m.group(3) == "0":
                out.append({"unit": m.group(1), "skill": int(m.group(2)), "attacks": 1, "hits": 0})
            elif out and out[-1]["unit"] == m.group(1):
                out[-1]["attacks"] += 1
        elif (m := HIT.search(line)) and out and out[-1]["unit"] == m.group(1):
            out[-1]["hits"] += 1
    return out


def want(patched: bool, two_claws: bool) -> int:
    return 2 if patched or two_claws else 1


def judge(found: list[dict], skill: int, number: int) -> list[str]:
    """Problems with the uses of one skill under one loadout; empty when it passed."""
    out = []
    if len(found) < MIN_USES:
        return [f"{len(found)} uses, want {MIN_USES}"]
    if wrong := sorted({u["skill"] for u in found} - {skill}):
        out.append(f"uses of other skills {wrong}")
    for key in ("attacks", "hits"):
        got = [u[key] for u in found]
        if max(got) > number:
            out.append(f"a use with {max(got)} {key}, want {number}")
        share = got.count(number) / len(got)
        if share < MIN_SHARE:
            out.append(f"{key} == {number} in {share:.0%} of {len(got)} uses (counts {sorted(set(got))})")
    return out
