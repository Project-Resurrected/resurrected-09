# Loot filter

The Project Resurrected loot filter colors, renames and hides the labels of items on the ground. It changes only what you see:
drops are the same with it or without it. Credits and license are in [NOTICE.md](../NOTICE.md). D2R's own loot filter stays off.

## Filters that come with the mod

| Filter | What it does |
|---|---|
| LoD Default | Hides nothing. Runes are orange, gems and skulls violet |
| LoD Highlights | The same colors, and marks runes from Mal up, unique and set items and perfect gems with light beams, glows, minimap icons and a sound |
| LoD Less Clutter | The same colors as LoD Default, and hides Minor and Light potions, Stamina, Antidote and Thawing Potions, and Cracked, Crude, Damaged and Low Quality equipment |

Item labels stay off until you show them, as in 1.09d. Gold is always picked up.

## Settings

Press Esc and choose **Loot Filter**, with the mouse, the keyboard or a controller. The button is there with the new graphics only; with
the legacy graphics use the commands below. The page is in English in every language.

| Setting | What it does |
|---|---|
| Loot Filter Profile | Picks a filter: the three above, your own, or "None (Off)" |
| Minimap Icons | Marks items on the minimap |
| Light Beams | Beams of light on items |
| Light Glows | Glows on the ground under items |
| Drop Sounds | Plays a sound when an item drops |
| 3D Drop Audio | That sound comes from where the item is, and is quieter far away |
| Auto-Show Items | Turns the item labels on for you when a game starts |
| Ctrl Shows Hidden Items | Hold **Ctrl** to see and pick up what the filter hides |
| Auto-Reload Filter | Reads the filter file again when you save it |

The filter you pick decides which items get an icon, a beam, a glow or a sound; the page switches each kind on or off.

A change applies at once and is saved in `mods\Resurrected09\d2rloader\config\loot-filter.toml`.

## Commands

| Type in chat | What it does |
|---|---|
| `/filter` | Turns the filter on or off |
| `/filter status` | Shows which filter is on and how many rules it has |
| `/filter reload` | Reads the filter file again |

## Your own filter

Put a `.json` file in `mods\Resurrected09\d2rloader\config\filter\`. Do not edit the three that come with the mod, as
an install from source replaces them and `loot-filter.toml` (the launcher keeps yours): copy one instead, and pick yours on the settings page. An edited filter reloads by itself, or with `/filter reload`.

- The first rule that matches an item decides. An item no rule matches looks as usual.
- Conditions: `code`, `baseName` (weapons and armor), `itemType`, `tier` (`normal`, `exceptional`, `elite`), `rarity`, `itemLevel`, `sockets`,
  `quantity`, `identified`, `ethereal`, `sellPrice`.
- `expansion_items = true` in `loot-filter.toml` must stay: without it the filter does not know Lord of Destruction's items.
- An unknown `baseName` is an error, and the last working filter stays on. An unknown `itemType` is only a warning.
- `lightBeam`, `lightGlow`, `minimapIcon` and `dropSound` in a `show` rule mark its items: see `lod-highlights.json`. `dropSound` is the
  name of one of D2R's own sounds.

Never load a second loot filter.
