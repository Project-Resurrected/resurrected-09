"""The #24 patch turns every Terror Zone switch off. The switch scan is the toolkit's testing/d2r_only.py; what is
checked here is this mod's patch file:  python -m unittest discover -s tests/game"""
import json
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
import toolkit_boot  # noqa: E402

try:
    sys.path.insert(0, os.path.join(str(toolkit_boot.find(os.path.dirname(os.path.abspath(__file__)))), "testing"))
except toolkit_boot.ToolkitUnavailable as e:
    sys.exit(f"error: {e}")
from d2r_only import zone_switches  # noqa: E402

PATCH = os.path.join(os.path.dirname(__file__), "..", "..", "patches", "24-d2r-only-content.json")
MODES, DIFFICULTIES = ("expansion", "rotw"), ("normal", "nightmare", "hell")


def all_on() -> dict:
    """desecratedzones.json's shape with every switch on (D2R 93847 ships both flags true, rotw hell tiers 5)."""
    game = {"type": "DesecratedGameDifficultyPerGameVersion", "name": "x"}
    for mode in MODES:
        game[mode] = {"type": "t", "name": "n", **{d: {"type": "t", "ladder_enabled": True, "non_ladder_enabled": True,
                                                       "max_herald_tiers": 5} for d in DIFFICULTIES}}
    return {"desecrated_zones": [{"game_difficulties": game, "zones": []}]}


def apply_json_ops(doc, ops) -> None:
    """modkit's json op: set the value at path."""
    for op in ops:
        node = doc
        for k in op["path"][:-1]:
            node = node[k]
        node[op["path"][-1]] = op["value"]


class ZoneSwitchesPatch(unittest.TestCase):
    def test_patch_turns_every_switch_off(self):
        with open(PATCH, encoding="utf-8") as f:
            ops = [op for op in json.load(f)["ops"] if op["op"] == "json"]
        doc = all_on()
        self.assertEqual(len(zone_switches(doc)), len(MODES) * len(DIFFICULTIES) * 3)
        apply_json_ops(doc, ops)
        self.assertEqual(zone_switches(doc), [])


if __name__ == "__main__":
    unittest.main()
