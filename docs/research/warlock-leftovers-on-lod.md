# Warlock-era content that still reaches LoD characters

Research for [#14](https://github.com/Project-Resurrected/resurrected-09/issues/14). Target: D2R 3.3 build 93847 with Reign of
the Warlock (RotW) installed, an LoD-checkbox character, and 1.09d tables in place of D2R's. The game was not launched;
every claim below comes from table files, Blizzard's data guide or the sibling repos, and claims about code-side
features are marked unverified.

## Answer

D2R already keeps almost all RotW content out of LoD mode in its own data. LoD characters read a separate table bank,
and in that bank the Warlock-era rows are disabled placeholders that exist only so row numbers match across modes.
So the 1.09d swap removes little that LoD can actually reach. What needs work is narrower:

| # | Leftover | Where it lives | Work |
|---|---|---|---|
| 1 | Warlock placeholder rows in the LoD bank (class row, 30 skills, item types, 15 grimoires, 4 uniques, 2 sets, 5 runewords, Warlock summons, Colossal monsters and objects, `Warlock` columns) | `data/global/excel/base/*.txt` | Keep them as disabled stubs when 1.09d replaces the tables. Dropping them shifts indexed rows and the item-type numbers D2R's code tests. The table-diff gate whitelists them |
| 2 | The whole RotW bank, which the swap does not touch | `data/global/excel/*.txt` | A character converted from LoD to RotW (or opened in RotW mode) plays D2R's RotW tables, Warlock content included. Write the same 1.09d-derived tables to both banks, or block conversion. Whether offline conversion is offered was not checked in game |
| 3 | `sounds.txt` and `soundenviron.txt`, read from the RotW bank in every mode | `data/global/excel/` | No gameplay effect: they hold 18 RotW-only sounds (Warlock skills, Worldstone shards, desecrated-zone cues). Write the RotW bank's copies if 1.09d sounds are ever wanted |
| 4 | Chronicle, Loot Filter and stackable advanced-stash tabs (RotW DLC features) | Game code and UI. In data, the stackable stash flag is set only in the RotW bank and `disableChronicle` exists only there | Check in game whether they appear in LoD mode, then a keep or cut decision for each (the map's rule for D2R conveniences in code) |
| 5 | Warlock strings, HD art, skill-tree layout entry and overlays | `data/local/lng/strings/*.json`, `data/hd/...`, `data/global/ui/layouts/skillstreepanelhd.json` (shared by all modes) | None. They are unreachable once no table row points at them. Leave in place |
| 6 | Character select refusing the Warlock in LoD | Game code (owner-confirmed) | None |

Nothing else Warlock-era reaches an LoD character: no item drops, runeword, set, unique, vendor or gamble entry, cube
recipe, area or monster.

## How D2R splits the modes

Blizzard's data guide (`data/global/dataguide/docs/game-mode-split.html`, build 93847) says that from 3.0
"Classic\Expansion modes use files in the /excel/base/ folder" and RotW uses `/excel/`, with no inheritance between
them. The exceptions, always read from `/excel/`, are `sounds.txt` and `soundenviron.txt`. It also requires matching
indices across modes, because a character upgraded from Classic/Expansion to RotW keeps its row numbers.

The toolkit's notes say the same (`d2rAI-toolkit/knowledge/tables.md`,
"Two banks"): 177 tables in `base/`, 184 in `excel/`. Both banks have the Warlock class and its 30 skills in
`skills.txt`.

pd2-resurrected went the other way: its ADR 0001 (`pd2-resurrected/docs/adr/0001-rotw-mode-only.md`) writes
only the RotW bank and leaves `excel/base/` vanilla. Resurrected 09 is the reverse case: its tables go into
`excel/base/`.

## What the LoD bank holds (93847)

Source: `d2rAI-toolkit/d2r-data/93847/data/global/excel/` (toolkit commit `ec5b2e3`), comparing `base/` with the RotW
bank row by row on each table's first column. Placeholder means the row exists but is switched off.

### Warlock-era rows: placeholders in LoD, live in RotW

| Table | LoD bank (`base/`) | RotW bank |
|---|---|---|
| charstats | `Warlock` row present | Same, plus `HealthPotionPercent` 150 and `TwoHandedOffHandRestrictItemType` `grim` (column absent in base) |
| skills | All 30 Warlock skills present with `InGame` and `reqlevel` blank. RotW-only rows `Korlic's Bash`, `HeraldThorns` missing | `InGame` 1 |
| skilldesc | The 31 Warlock descriptions missing (`summon goatman` through `levitate`) | Present |
| itemtypes | `Warlock Item`, `Grimoire` present with no `Class`/`StaffMods`; `Knife` has no `StaffMods` | `Class` `war`; `Crafted Sunder Charm` type added |
| armor | 15 grimoire bases (`Old Book` through `Blasphemous Grimoire`) present with blank stats, level and name | Full rows |
| uniqueitems | Measured Wrath, Ars Dul'Mephistos, Ars Tor'Baalos, Ars Al'Diablolos present with no `code`, not spawnable | Spawnable on `wa6`, `wac`, `wae`, `waf` |
| setitems | Bane's Garments (3 items) and Horazon's Splendor (5 items, incl. Horazon's Secrets on `wad`) present with `disabled` 1 and no set or base | Enabled and spawnable |
| runes | Authority, Void, Coven, Vigilance (grimoire), Ritual (knife) present but incomplete, no runes | Complete |
| monstats | `wargoatman`, `warbighead`, `warputriddefiler` (Warlock summons) and the Colossal Ancients set (`colossal1-3`, `colbarb*`) with `enabled` 0 | Enabled |
| monpet | 5 rows | 179 rows (summon limits for the Warlock's and others' pets) |
| objects | Colossal altar and statues present with no name or token | Named |
| levels | No Colossal Summit (138 rows) | `Act 5 - Colossal Summit` at id 137 |
| missiles, overlay | Miasma bolt maker, the Herald missiles and the `herald` overlay missing | Present |
| experience | `Warlock` column present | Values differ |
| cubemain | 155 recipes | 72 more: Worldstone-shard crafting (Virulent, Gelid, Magnetic, Incendiary, Breaching, Mystical) and Sunder Charm upgrades |
| treasureclassex | 1138 classes, no Terrorize consumables, Herald charms, Ancient Statues or Worldstone shards | 220 more |
| misc | Worldstone shards present, not spawnable; no `Crafted Sunder Charm` | Spawnable; 91 items flagged `AdvancedStashStackable` (0 in base) |
| gamble | Dagger, Dirk, Kriss, Blade present | Removed |

### Post-1.09d content LoD does keep

The LoD bank is D2R's LoD, not 1.09d. It still has 1.10 to 2.6 content: newer uniques and set items, the 2.4/2.6
runewords (Hustle, Mosaic, Metamorphosis, Ground, Temper, Hearth, Cure, Bulwark, with no ladder end season), Sunder
Charm uniques (not spawnable, dropped through Terror Zone treasure classes), the "Desecrated" boss treasure classes for
Terror Zones, and the uber-boss rows. This is not Warlock-era, and the 1.09d tables replace it like any other
post-1.09d row ([map #12](https://github.com/Project-Resurrected/resurrected-09/issues/12), Notes). Terror Zones themselves also
depend on code and on a zone config outside these tables, which this research did not cover.

## Why the placeholders must survive the swap

The data guide requires matching indices across modes. The toolkit's notes add that indexed tables (skills, states,
missiles, monstats, objects, overlay, levels and more) are addressed by row number, that saves store
uniqueitems/setitems/runes row indexes, and that D2R's code tests item-type numbers, for example `warl` at row 67
(`d2rAI-toolkit/knowledge/tables.md`, indexed-vs-keyed table;
`d2rAI-toolkit/knowledge/porting-classic-mods.md`, itemtypes example).
1.09d has none of these rows. A wholesale 1.09d table loses them and moves every row after them. Resurrected 09's
[technical approach](early-design/technical-approach.md) already says to preserve required identifiers rather than replace
tables wholesale. These rows are the concrete list for that rule. Keep them disabled (blank `InGame`, `enabled` 0,
`disabled` 1, not spawnable, no recipe), as D2R does.

pd2-resurrected's Warlock work is RotW-only and does not apply here: `patches/030-warlock-item-rules.json` sets Hellfire
Torch and Spirit Ward to roll classes 0-7 and raises the Warlock affix frequencies, all in the RotW bank
(`pd2-resurrected/docs/warlock.md`, WL1). In the LoD bank D2R's Hellfire Torch row is
unchanged. In 1.09d, Hellfire Torch and Annihilus do not exist.

## Code and shared files the swap does not touch

- **Character select.** Owner-confirmed: LoD cannot create a Warlock. This is code, and it holds as long as the
  Warlock row stays in charstats.
- **Mode conversion.** The data guide plans for Classic/Expansion characters being "upgraded" to RotW. Blizzard's
  [Ladder Season 16 notes](https://news.blizzard.com/en-us/article/24316567/diablo-ii-resurrected-ladder-season-16)
  end conversion for Expansion (LoD) online characters from November 16. Nothing found says whether offline
  conversion goes away. pd2-resurrected's cheat list notes that the `expansion` command changes a character's version
  for good when it saves (`docs/agents/cheat-commands.md`). A converted character reads `excel/`, which the swap leaves
  as D2R's RotW tables.
- **Chronicle, Loot Filter, stash tabs.** Blizzard sells these as part of the RotW DLC
  ([launch article](https://news.blizzard.com/en-us/article/24243863)). Whether they show in LoD mode on a DLC-owning
  install was not established: the patch notes found (3.1.1, 3.1.2) give no game mode for any feature. The data points
  to RotW only for the stash stacking flag and the Chronicle column. The pickup and loot-filter code paths were not
  traced.
- **Strings.** `data/local/lng/strings/*.json` has one set for every mode
  (`d2rAI-toolkit/knowledge/strings.md`). Warlock skill and item names remain but
  nothing in LoD references them.
- **HD and UI files.** `data/hd/` (Warlock skill icons `warlock/waskillicon`, the `warlock` overlay folder) and
  `data/global/ui/layouts/` (the skill tree layout lists eight classes, Warlock included) are shared and not banked
  (`d2rAI-toolkit/knowledge/hd-graphics.md`,
  `d2rAI-toolkit/knowledge/ui-layouts.md`). They cannot be reached without a
  Warlock or an enabled row.

## Not verified

- In-game behaviour of everything above: the game was not launched.
- Whether Chronicle, Loot Filter and the stackable stash tabs appear in LoD mode.
- Whether D2R 3.3 offers LoD-to-RotW conversion offline or for mod characters under D2RLoader.
- The comparison keyed rows on the first column. Tables with repeated keys (`itemratio`) were not compared row by row.
