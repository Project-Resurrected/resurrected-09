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


TERROR_PURPLE_MIN = 40  # purple samples that mean Terror Zone text; calibrated on 93847: 0 without it, 114+ with it


def terror_purple(width: int, height: int, rgb: bytes, box: tuple[int, int, int, int] | None = None) -> int:
    """Samples (every 2nd pixel each way) in the colour of the Terror Zone level names ("Corrupted tremors strike
    <levels>", the overlay's terrorized line)."""
    l, t, r, b = box or (0, 0, width, height)
    n = 0
    for y in range(t, b, 2):
        row = (y * width) * 3
        for x in range(l, r, 2):
            i = row + x * 3
            red, green, blue = rgb[i], rgb[i + 1], rgb[i + 2]
            if blue >= 200 and 110 <= red <= 200 and blue - green >= 90 and red - green >= 20:
                n += 1
    return n
