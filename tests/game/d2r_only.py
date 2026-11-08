"""What the #24 game checks read in the installed mod: the Terror Zone switches and the Colossal Summit portal recipe.
No game imports, so test_d2r_only.py runs without the toolkit."""

COLOSSAL_SUMMIT = 137  # levels Id of Act 5 - Colossal Summit (Reign of the Warlock table set only)


def zone_switches(doc) -> list[str]:
    """Every Terror Zone switch in desecratedzones.json that is still on, as 'config/mode/difficulty: field=value'."""
    on = []
    for n, config in enumerate(doc["desecrated_zones"]):
        for mode, difficulties in config["game_difficulties"].items():
            if not isinstance(difficulties, dict):
                continue  # the "type"/"name" strings next to the modes
            for name, d in difficulties.items():
                if not isinstance(d, dict):
                    continue
                for field in ("ladder_enabled", "non_ladder_enabled", "max_herald_tiers"):
                    if d.get(field):
                        on.append(f"{n}/{mode}/{name}: {field}={d[field]}")
    return on


def colossal_portals(cubemain_text: str) -> list[str]:
    """Enabled cube recipes whose output is a portal to the Colossal Summit."""
    lines = cubemain_text.splitlines()
    head = lines[0].split("\t")
    enabled, output = head.index("enabled"), head.index("output")
    return [r[0] for r in (line.split("\t") for line in lines[1:])
            if len(r) > output and f"lvl={COLOSSAL_SUMMIT}" in r[output] and r[enabled] == "1"]
