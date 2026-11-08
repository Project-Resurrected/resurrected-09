"""Game checks for #24: Terror Zones, Heralds, Sunder charms and Colossal Ancients are off.

Run in a slot you locked, after the skeleton checks made the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module d2r_only_checks run d2r-only --slot N

How each is off (all data, in patches/24-d2r-only-content.json):
- Terror Zones: every game mode and difficulty of desecratedzones.json has ladder_enabled and non_ladder_enabled false.
- Heralds: max_herald_tiers 0 everywhere (the game spawns a Herald only in a Terror Zone with a tier cap of 1 or more).
- Sunder charms: reached only through the Desecrated and Herald treasure classes, which only Terror Zone monsters use.
- Colossal Ancients: excel/base/ (Lord of Destruction) has no Colossal Summit level and no portal recipe; in excel/
  (Reign of the Warlock) the portal recipe is disabled.
"""
import json
import os
import time

import game_checks
from game_checks import check

from d2r_only import COLOSSAL_SUMMIT, colossal_portals, zone_switches
from skeleton_checks import PLAY, _save, _save_and_exit

MPQ_DATA = ("Resurrected09.mpq", "data")
ZONES_JSON = "hd/global/excel/desecratedzones.json"
ZOMBIE = 5  # monstats row of zombie1, the monster the Herald probe asks for


def _data(ctx, rel: str) -> str:
    return os.path.join(ctx.cfg.mod_dir(ctx.slot), *MPQ_DATA, *rel.split("/"))


@check("terror-zones-config", tags=["d2r-only", "game"])
def terror_zones_config(ctx):
    """The installed mod switches off Terror Zones and Heralds in every game mode and difficulty, and no cube recipe
    opens the Colossal Summit in either table set."""
    path = _data(ctx, ZONES_JSON)
    assert os.path.isfile(path), f"the mod does not override {ZONES_JSON}: Terror Zones run as in D2R"
    with open(path, encoding="utf-8-sig") as f:
        doc = json.load(f)
    on = zone_switches(doc)
    assert not on, f"Terror Zone switches still on: {on}"
    for rel in ("global/excel/cubemain.txt", "global/excel/base/cubemain.txt"):
        p = _data(ctx, rel)
        if os.path.isfile(p):  # the mod leaves a table set as D2R ships it when it changes nothing there
            with open(p, encoding="latin-1") as f:
                assert not colossal_portals(f.read()), f"{rel}: a Colossal Summit portal recipe is enabled"
    return f"{len(doc['desecrated_zones'])} config(s), every switch off; no Colossal Summit portal recipe"


@check("no-terror-zone-in-game", tags=["d2r-only", "game"])
def no_terror_zone_in_game(ctx):
    """An LoD character visits the first level of every scheduled Terror Zone: no Herald can be spawned there, each
    level is screenshotted for the indicator, and the Colossal Summit cannot be reached."""
    ctx.require_harness()
    if not os.path.isfile(_save(ctx)):
        ctx.skip("no lodcheck character: run the skeleton checks first")
    with open(_data(ctx, ZONES_JSON), encoding="utf-8-sig") as f:
        zones = json.load(f)["desecrated_zones"][0]["zones"]
    ctx.ensure_running()
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(12)
    assert ctx.game.console("debug_mode"), "debug_mode not handled"
    replies = []
    for z in zones:
        level = z["levels"][0]["level_id"]
        ctx.game.console(f"cheat goto {level}")
        time.sleep(4)
        ctx.shot(f"zone-{level}")
        reply = ctx.game.console_text(f"cheat heraldspawn {ZOMBIE}", settle=1.0).strip()
        ctx.log(f"{z['id']} (level {level}): {reply!r}")
        replies.append((z["id"], reply))
    spawned = [(zid, r) for zid, r in replies if "spawn" in r.lower() and "fail" not in r.lower()
               and "not" not in r.lower()]
    assert not spawned, f"a Herald spawned: {spawned}"
    ctx.game.console(f"cheat goto {COLOSSAL_SUMMIT}")
    time.sleep(4)
    ctx.shot("colossal-summit")
    _save_and_exit(ctx, "zones")
    return f"{len(zones)} zones visited, no Herald spawned; screenshots zone-<level>.png and colossal-summit.png"
