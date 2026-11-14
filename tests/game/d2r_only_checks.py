"""Game checks for #24: Terror Zones, Heralds, Sunder charms and Colossal Ancients are off.

Run in a slot you locked, after the skeleton checks made the character `lodcheck` (README.md "Game checks"):
  python <toolkit>/testing/game_checks.py --config <testing config> --path <this repo>/tests/game --module d2r_only_checks run d2r-only --slot N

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

from d2r_only import LEAVES_TOWN, TERROR_PURPLE_MIN, colossal_portals, terror_purple, zone_switches
import lod_checks
from menu_layout import PLAY
from skeleton_checks import CHAR

MPQ_DATA = ("Resurrected09.mpq", "data")
ZONES_JSON = "hd/global/excel/desecratedzones.json"
ZOMBIE = 5  # monstats row of zombie1, for the positive control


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


@check("no-terror-zone-in-game", tags=["d2r-only", "game", LEAVES_TOWN])
def no_terror_zone_in_game(ctx):
    """An LoD character, minimap overlay open, goes to the first level of every scheduled Terror Zone: no Terror Zone
    text (announcement or overlay line) shows anywhere. Then a positive control: `cheat heraldspawn` forces a level
    terrorized, and the same detector must see it."""
    if not os.path.isfile(lod_checks.save_path(ctx, CHAR)):
        ctx.skip("no lodcheck character: run the skeleton checks first")
    with open(_data(ctx, ZONES_JSON), encoding="utf-8-sig") as f:
        zones = json.load(f)["desecrated_zones"][0]["zones"]
    ctx.ensure_running()  # before require_harness: a new run starts with the game closed
    ctx.require_harness()
    time.sleep(5)
    ctx.game.click(*PLAY)
    time.sleep(12)
    assert ctx.game.console("debug_mode"), "debug_mode not handled"
    ctx.game.key("tab")  # the minimap overlay, where a terrorized level shows its line
    seen = {}
    for z in zones:
        level = z["levels"][0]["level_id"]
        ctx.game.console(f"cheat goto {level}")
        time.sleep(4)
        ctx.shot(f"zone-{level}")
        img = ctx.game.screenshot()
        seen[z["id"]] = terror_purple(img.width, img.height, img.rgb, img.box(0, 0.04, 1, 0.8))
    ctx.log(f"terror text samples per zone: {seen}")
    lit = {k: v for k, v in seen.items() if v >= TERROR_PURPLE_MIN}
    assert not lit, f"Terror Zone text in: {lit}"
    # the debug cheat terrorizes the level it runs in, whatever desecratedzones.json says: proves the detector works
    ctx.game.console(f"cheat heraldspawn {ZOMBIE}")
    time.sleep(2)
    ctx.shot("control-heraldspawn")
    img = ctx.game.screenshot()
    control = terror_purple(img.width, img.height, img.rgb, img.box(0, 0.04, 1, 0.8))
    assert control >= TERROR_PURPLE_MIN, f"positive control: the forced Terror Zone text was not seen ({control})"
    lod_checks.save_and_exit(ctx, CHAR, "zones")
    return (f"{len(zones)} zones visited, Terror Zone text samples max {max(seen.values())} (< {TERROR_PURPLE_MIN}); "
            f"positive control {control}")
