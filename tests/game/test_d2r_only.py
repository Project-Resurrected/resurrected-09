import json
import os
import unittest

from d2r_only import colossal_portals, terror_purple, zone_switches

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


class ZoneSwitches(unittest.TestCase):
    def test_all_on_lists_every_switch(self):
        self.assertEqual(len(zone_switches(all_on())), len(MODES) * len(DIFFICULTIES) * 3)

    def test_patch_turns_every_switch_off(self):
        with open(PATCH, encoding="utf-8") as f:
            ops = [op for op in json.load(f)["ops"] if op["op"] == "json"]
        doc = all_on()
        apply_json_ops(doc, ops)
        self.assertEqual(zone_switches(doc), [])


class ColossalPortals(unittest.TestCase):
    HEAD = "description\tenabled\tversion\toutput"

    def test_enabled_portal_found(self):
        text = f"{self.HEAD}\nportal\t1\t100\tRed Portal,lvl=137,qty=1\nother\t1\t100\tRed Portal,lvl=136,qty=1\n"
        self.assertEqual(colossal_portals(text), ["portal"])

    def test_disabled_portal_ignored(self):
        self.assertEqual(colossal_portals(f"{self.HEAD}\nportal\t0\t100\tRed Portal,lvl=137,qty=1\n"), [])


class TerrorPurple(unittest.TestCase):
    def test_counts_only_terror_purple(self):
        w, h = 4, 2
        rgb = bytes([150, 90, 240] * 4 + [200, 200, 200] * 4)  # top row the level-name purple, bottom row grey
        self.assertEqual(terror_purple(w, h, rgb), 2)  # every 2nd pixel of the purple row
        self.assertEqual(terror_purple(w, h, rgb, (0, 1, 4, 2)), 0)


if __name__ == "__main__":
    unittest.main()
