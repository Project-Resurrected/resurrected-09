# 1.09d vs 1.13c excel table columns

Research for [#16](https://github.com/Project-Resurrected/resurrected-09/issues/16). Checked 2026-11-07. Machine-readable map: `109d-to-113c-column-map.json` (per table, per 1.09d column: targets, kind, transform; plus value maps) and the flat `109d-to-113c-column-map.tsv` (`table, column_109d, table_113c, column_113c, kind, transform`).

## Answer

- **1.10 rebuilt the data layer, and 1.13c inherits it.** 75 `.txt` tables ship in 1.09d and 92 in 1.13c. No table is 1.09d-only. 17 tables exist only in 1.13c, and 1.09d's DLLs don't even contain their names: `compcode events misscalc monai monequip monlvl monplace monpreset monprop monseq monsounds monstats2 monumod pettype sets skillcalc skilldesc`. In 1.09d that data is hardcoded or folded into other tables.
- **42 tables have identical columns** (listed [below](#unchanged-tables)). About 30 change. The big ones are `monstats` (graphics moved to `monstats2`, and HP/AC/Exp/damage/to-hit changed from absolute values to percentages of `monlvl.txt`), `skills` (159 new columns: 1.09d skill behaviour was hardcoded by skill ID), `setitems` (one row per set becomes `sets.txt` plus one `setitems` row per item), `itemstatcost` (16 to 53 columns), `missiles`, `levels`, `states` (1 to 72 columns) and `uniqueitems`.
- **1.09d references rows by number, and 1.13c by name.** `monstats.BaseId/Skill*/Miss*`, `superuniques.Class`, `levels.M*/U*/C*`, `missiles.Skill`, `skills.State*`, `charstats.StartSkill` and `itemstatcost.Target Stat` all hold row numbers in 1.09d. 1.13c holds keys there. Row keys changed style too: `STATS_STRENGTH` became `strength`, `STATE_NONE` became `none` and `ESOUND_*` became lower-case names. The map flags each of these as `recode`.
- **Changed units, verified in the data:** `skills.SrcDam` and `missiles.SrcDamage` go from eighths (8 = 100%) to 128ths (multiply by 16). Skill and missile damage per level goes from 3 brackets (`LevDam1-3`, `ELev1-3`) to 5 brackets split into min and max. The monstats stat block goes from absolute values to percentages ([Phrozen Keep MonStats guide](https://d2mods.info/forum/kb/viewarticle?a=360): "(minHp * Hp from MonLvl.txt)/100"). Several level and monster settings became per-difficulty; the map copies the single 1.09d value into the `(N)` and `(H)` columns.
- **Row IDs that matter for remapping.** Rows 0..n-1 keep their identity for `levels` (133/137), `lvlprest` (1090/1091), `lvlwarp`, `objects`, `objgroup`, `itemtypes`, `weapons`, `armor`, `misc` (139/151), `gems`, `automagic`, `rareprefix`, `raresuffix`, `magicsuffix` (741/747) and `superuniques`. The tables that diverge are `uniqueitems` (from row 301; 1.13c dropped or reordered 1.09d rows 301-383), `runes` (reordered from row 24; match by `Name`), `setitems` (restructured), `hireling` (1.13c doubles the rows into Version 0 and 100), `treasureclassex` (from row 672; referenced by name, so harmless) and `montype` (unrelated table). See [Row identity](#row-identity).
- **Stat IDs are stable.** `itemstatcost` IDs mean the same thing in both versions. Names changed, and 1.10 collapsed 1.09d's multi-slot stats into one stat with a parameter. The slot stats are class skill points (83-87, 179-180), `SINGLESKILL1-3`, `SKILLONATTACK1-3`, `SKILLONHIT1-3`, `SKILLONGETHIT1-3` and `CHARGED_SKILL0-9`. 1.13c keeps 1.09d's item save layout in its own `1.09-Save Bits`/`1.09-Save Add` columns, with values identical by ID. This matters for the extended-save format ([ADR 0003](early-design/0003-use-extended-saves-from-the-start.md)).
- **Cannot be mapped** (detail [below](#cannot-be-mapped)): the 17 1.13c-only tables, 697 new columns in shared tables (plus every column of the 17 new tables) whose 1.09d behaviour lives in code, and about 240 dropped 1.09d columns. Several recodes need a lookup table that the data alone doesn't fully give: `monstats.SkillNSeq`, `skills.itemclassN`, `properties.ModFuncOffset` and `levels.S*`.

## Sources and method

- **1.09d:** `<repos>/d2-patches/LoD/1.09d`. Read in game priority order: `Patch_D2.mpq` (SHA-256 `5dd67faf…`, matching `09-baseline.json`), then `d2exp.mpq`, then `d2data.mpq`. 55 tables come from the patch MPQ and 90 from `d2exp.mpq`. `d2data.mpq` overrides nothing.
- **1.13c:** `d2-patches/LoD/1.13c` has only `Patch_D2.mpq` (`b976e784…`) and no base MPQs. As the [issue comment](https://github.com/Project-Resurrected/resurrected-09/issues/16) asked, that patch was used, over the base `d2exp.mpq` and `d2data.mpq` from a local 1.13c-based install (no mod data). Those two base MPQs are **byte-identical** to 1.09d's (`04e35bff…` and `5cbfb794…`). That install's `patch_d2.mpq` (`81470b76…`) has a different hash but identical excel tables (all 127 compared byte for byte).
- **Reader:** pd2-resurrected `tools/mpq.py`, imported, not copied. Neither patch MPQ has a usable listfile for the excel folder (1.13c has none at all), so every table name was probed as `.txt` and `.bin`. The candidates were the listfile names plus every known 1.13c table name.
- **`.bin` vs `.txt`:** both versions ship a `.bin` beside nearly every `.txt`. A `.bin` is a uint32 record count followed by fixed-size records. In 1.09d, every `.bin` record count equals its `.txt` data-row count, less the `Expansion` marker row. This is evidence the 1.09d `.txt` files are the data the `.bin` files were compiled from, not stale leftovers. **`.bin` only:** `leveldefs.bin` in both versions, plus `itemscode.bin` and `misscode.bin` in 1.13c (compiled formula bytecode, not tables). **`.txt` only:** `aiparms`, `monname`, `soundenviron`, `sounds`, `treasureclass` and `weaponclass` in 1.09d.
- **Caveat on 1.13c `.txt`:** for `automagic`, `rareprefix` and `raresuffix`, 1.13c's patch ships only a new `.bin` (record size 132 to 144 and 60 to 72 bytes). The `.txt` therefore falls through to the base `d2exp.mpq` copy, which is 1.09d's file. 1.13c's real columns for these three tables are wider than what is compared here. Use the 1.13c `.txt` that pd2-resurrected already maps. `inventory` and `plrmode` have the opposite split (patch `.txt`, base `.bin`).
- **Renames:** found by name, by case-insensitive name, and by value similarity of row-aligned columns, then confirmed by sampling values. Each curated rule in the map was checked against a real 1.09d column when it was generated.
- **External sources:** the [Phrozen Keep MonStats.txt guide](https://d2mods.info/forum/kb/viewarticle?a=360) for the monstats percentages, the `monstats2` split and the `montype` rework. The [official 1.10 beta change list](https://classic.battle.net/diablo2exp/beta/patchchanges.shtml) supports per-difficulty level sizes ("levels of The Forgotten Tower are now larger in Nightmare and Hell"), stronger high-level skill damage, the hireling changes and the partial set bonus changes. No high-trust page documenting the SrcDam unit change was found. The ×16 factor comes from the data alone: 1.09d's values are 8, 6 and 4, 1.13c's are 128, 96, 64 and 48, and Attack = 8 vs 128.

## Table presence

| Status | Tables |
|---|---|
| Both, identical columns | 42 (see [below](#unchanged-tables)) |
| Both, changed | armor, books, charstats, cubemain, difficultylevels, experience, hireling, inventory, itemstatcost, itemtypes, levels, lvlmaze, misc, missiles, monmode, monstats, montype, overlay, plrmode, properties, runes, setitems, skills, sounds, states, superuniques, treasureclassex, uniqueappellation, uniqueitems, uniqueprefix, uniquesuffix, uniquetitle, weapons |
| 1.13c only | compcode, events, misscalc, monai, monequip, monlvl, monplace, monpreset, monprop, monseq, monsounds, monstats2, monumod, pettype, sets, skillcalc, skilldesc |
| 1.09d only | none |

### Unchanged tables

Same column set (row counts may differ): aiparms, arena, armtype, automagic\*, automap, belts, bodylocs, chartemplate, colors, composit, cubemod (13 to 12 rows), cubetype, elemtypes (12 to 13), gamble, gems, hiredesc, hitclass, itemratio, lowqualityitems, lvlprest (1090 to 1091), lvlsub, lvltypes, lvlwarp, magicprefix (667 to 669), magicsuffix (741 to 747), monitempercent, monname, npc, objects, objgroup, objmode, objtype, playerclass, plrtype, qualityitems, rareprefix\*, raresuffix\*, shrines, soundenviron, storepage, treasureclass, weaponclass. \* See the 1.13c `.txt` caveat above.

## Per-table changes

Row counts are game rows (`.bin` count). "Cols" counts `.txt` headers. The full per-column list is in the JSON and TSV.

| Table | Cols | Rows | 1.09d to 1.13c |
|---|---|---|---|
| armor, weapons, misc | 158/165/147 to 164/166/168 | 202, 306, 139 to 151 | `sound` (item sound-class number) becomes `dropsound` + `usesound` names. The value map is fully consistent: 6 = `item_cap`, 21 = `item_platearmor`, and so on. `misc.namco` becomes `*name`. New: `namestr`, `type2`, `dropsfxframe`, `StrBonus`/`DexBonus` (armor), `questdiffcheck`, and the `misc` spell/stat columns. |
| books | 11 to 11 | 3 | `SpellOffset`/`SkillScrollOffset`/`SkillBookOffset` (all 0 in 1.09d) become `pSpell`/`ScrollSkill`/`BookSkill`. Take 1.13c's values. |
| charstats | 63 to 79 | 7 | `StartSkill` changes from a row number to a name. New: `StatPerLevel`, `Skill 1-10`, `StrAllSkills`, `StrSkillTab1-3`, `StrClassOnly`, all hardcoded in 1.09d. |
| cubemain | 46 to 105 | 99 to 151 | `start day`/`stop day`/`weekday` dropped (unused); `term` becomes `*eol`. New: `ladder`, `op`/`param`/`value`, and the `output b`/`output c` blocks. |
| difficultylevels | 18 to 23 | 3 | `ExtraUniqueMonsters` has no 1.13c home. New: `MonsterCEDamagePercent`, `GambleRare/Set/Unique/Uber/Ultra`. |
| experience | 8 to 9 | 101 | New `ExpRatio` (the high-level penalty in 1.13c's data). |
| hireling | 72 to 73 | 60 to 120 | 1.13c adds `Version` and doubles the rows (0 = classic, 100 = expansion). 1.09d's rows correspond to the Version 100 set. `ChancePerLevelN` becomes `ChancePerLvlN`. |
| inventory | 73 | 32 | `gridRows`/`gridCols` become `gridX`/`gridY`, with identical values. |
| itemstatcost | 16 to 53 | 329 to 359 | `Stat` row keys are renamed (STATS_ prefix dropped). `Save Bits`/`Save Add` map to `1.09-Save Bits`/`1.09-Save Add`. `Percent` + `Target Stat` become `op 13` + `op stat1`, `PerLevel` + `PerLevelShift` become `op 2` + `op param`, and `ByTime` becomes `op 6`. New: `Send*`, `Saved`, `CSv*`, `fCallback`, `fMin`, `MinAccr`, `keepzero`, `op base`, `op stat2/3`, `direct`, `maxstat`, `itemevent*`, `desc*` and `dgrp*` (1.09d stat descriptions and events were hardcoded). |
| itemtypes | 36 to 37 | 103 | `*eol` only. |
| levels | 175 to 140 | 133 to 137 | `M1-8`/`U1-8` (monstats row numbers) become `mon1-8` (copied into `nmon1-8`)/`umon1-8` (monstats Id). `C1-4`/`CA1-4`/`CD1-4` become `cmon`/`cpct`/`camt`. `Mtot`/`Utot`/`S1-25`/slot 5 dropped. `SizeX`/`SizeY`/`MonDen`/`MonUMin`/`MonUMax` are copied into `(N)`/`(H)`. New: `QuestFlag`, `QuestFlagEx`, `Teleport`, `NumMon`, `rangedspawn`. |
| lvlmaze | 7 to 9 | 79 to 81 | New `Rooms(N)`/`Rooms(H)`. |
| missiles | 72 to 171 | 644 to 684 | `LevDam1-3`/`ELev1-3` split into `Min`/`Max` across 5 brackets. `SrcDamage` ×16. `Skill` changes from a row number to a name. `Param1/2 Comment` become `*param1/2 desc`. `Open`/`Beta` dropped. New: client/server function and calc columns, `Param3-5`, sound, overlay and sub-missile names, and flags (`Town`, `Holy`, `NoMultiShot`, …). |
| monmode, plrmode, overlay | +1 | same | Case-only renames. New `code`/`Code`/`version`. |
| monstats | 239 to 255 | 575 to 734 | 82 graphics/selection columns move to `monstats2`, naming the row through `MonStatsEx`. `Class` becomes `NameStr`, `Descriptor` becomes `DescStr` and `Type` becomes `MonType`. `BaseId`/`Skill1-5`/`Miss*` change from row numbers to keys. `SkillNSeq` becomes `SkNmode` (lookup). `AIParam1-5` become `aip1-5` per difficulty. `*Resist` become `Res*`, `*ToHit` become `*TH`, the `e*` flags become `lUndead`/`demon`/…, and `El*` becomes `El1*`. **`MinHP`…`S1MaxD` change from absolute values to percentages of monlvl.** New: `Id`, `hcIdx`, `NextInClass`, `TransLvl`, `MonProp`, `AI`, spawn/minion/party columns, `MonSound`, `Skill6-8`, `Drain`, `El2/El3`, `TCQuestId`/`TCQuestCP`. |
| montype | 18 to 7 | 575 to 59 | **Same name, different table.** 1.09d's file is a per-monster direction table (`DT_Dir`…`RN_Dir`) that becomes `monstats2.dDT`…`dRN`. 1.13c's file is the new type hierarchy (`type`, `equiv1-3`, `strsing`, `strplur`). |
| properties | 8 to 36 | 244 to 268 | Comment columns are starred. `ModFuncOffset` (a hardcoded function name) becomes 1.10's `set/val/func/stat1-7`. Take 1.13c's row for the same `code`. |
| runes | 47 to 49 | 169 | `*runes`/`eol` added. Rows reordered from row 24. |
| setitems (+ sets) | 255 to 94 (+ sets 69) | 32 sets to 32 sets + 127 items | Restructured; see `restructure` in the JSON. Item properties `INCode1-2` become `prop1-2`, the per-item partial bonuses `INCodeA-E` become `aprop1a-5a` (A = 2 items worn is an **assumption**), `PCode2-5` become `sets.PCode2a-5a`, `FCode1-6` become `sets.FCode1-6`, and `transformcolor` becomes `chrtransform` (colors code). |
| skills | 98 to 256 | 319 to 357 | `LevDam`/`ELev` brackets as for missiles. `SrcDam` ×16. `anim`/`monanim` become mode codes (value map: cast = SC, seq = SQ, attack = A1, throw = TH, kick = KK, aura/none = blank). `State1-3` change from numbers to names. `isaura` becomes `aura`, `leftskl` becomes `leftskill` and `SearchMonsterNear` becomes `SearchEnemyNear`. `SkillPage`/`SkillRow`/`SkillColumn`/`IconCel` move to `skilldesc`. `itemclass1-6` become `itypea/b` (lookup). Bookkeeping columns dropped. 159 new columns (functions, aura/passive/summon blocks, calcs, sounds and overlays, `maxlvl`, `restrict`, …). |
| sounds | 25 | 4698 to 4699 | `Handle` (`ESOUND_X`) becomes `Sound` (lower-case). |
| states | 1 to 72 | 160 to 185 | 1.09d has only the name column; all state behaviour was hardcoded. 2 shared rows were repurposed (97, 111). |
| superuniques | 13 to 21 | 66 | `Class` changes from a monstats row number to an Id. New: `Superunique` key, `hcIdx`, `MonSound`, `Replaceable`, `Utrans*`. |
| treasureclassex | 33 to 33 | 774 to 853 | `SumDrop`/`Better` (spreadsheet calcs) become `group`/`level`. |
| uniqueitems | 55 to 70 | 384 to 401 | `name` becomes `index`, `completed` becomes `enabled`, `Level`/`LevelReq` become `lvl`/`lvl req`, `ItemModN*` become `prop/par/min/maxN`, and `transformcolor` (colors row) becomes `chrtransform` (colors code; value map checked: 14 = `dyel`). New: `ladder`, `nolimit`, `carry1`, `prop11-12`, art/sound columns. |
| uniqueappellation/prefix/suffix/title | 37/38 to 1/2 | same | 1.09d's `MonType1-36` restrictions are dropped. |

## Row identity

The game numbers rows without the `Expansion` marker row. These are compared on the key column (normalized case and prefix).

| Table | 1.09d to 1.13c | Shared rows that differ |
|---|---|---|
| skills | 319 to 357 | 311, 312 (renamed `mon inferno/death sentry`); otherwise identical, and new rows are appended |
| states | 160 to 185 | 97 (`ITEMFULLSET` to `skel_mastery`), 111 (`STATE_111` to `golem_mastery`) |
| itemstatcost | 329 to 359 (by `ID`) | the multi-slot stats above (83-87, 107-109, 179-213, 323-326 shuffled) |
| missiles | 644 to 684 | 30 renamed rows from 32 (`Andrial` to `andarielspray`, …): check before remapping |
| monstats | 575 to 734 | 333 (`unused` to `Diablo`); 8 `Code` changes (244-246, 333, 435, 520, 568-569) |
| uniqueitems | 384 to 401 | 286 renamed, then **301 onward shifted** (1.13c dropped/reordered rows such as Horazon's Chalice and Blood Chalice) |
| runes | 169 to 169 | reordered from 24 (117 rows): match by `Name` |
| setitems | 32 sets to 127 items | restructured |
| properties | 244 to 268 | 125 (`passives` to `aura`), 232-234 (pierce order fire/ltng/cold) |
| magicprefix | 667 to 669 | 530 (`Screaming` to `Gritty`) |
| objects | 573 to 573 | 74 is a spelling change only |
| armor | 202 | 198 code `nec` to `neg` |
| levels, lvlprest, lvlwarp, objgroup, itemtypes, weapons, misc, gems, automagic, rareprefix, raresuffix, magicsuffix, superuniques, lvlmaze/lvltypes/lvlsub, inventory | | identical; 1.13c only appends |

## Cannot be mapped

1. **The 17 1.13c-only tables.** 1.09d has no data for them. 1.09d's equivalents are hardcoded in D2Common/D2Game, except `monstats2` (fed from monstats graphics columns + 1.09d `montype`), `skilldesc` (fed only `SkillPage/Row/Column/IconCel`) and `sets` (fed from 1.09d `setitems`). Reproducing 1.09d behaviour there means reading the 1.09d code or keeping 1.13c's rows.
2. **New 1.13c columns with no 1.09d source** (the `new_in_113c` list per table in the JSON): most of skills, missiles, states and itemstatcost. Their 1.09d values are code behaviour, not data.
3. **Dropped 1.09d columns** (`kind: drop`, 239): mostly comments and bookkeeping. These carry real 1.09d behaviour with no 1.13c column: `difficultylevels.ExtraUniqueMonsters`, `levels.S1-25`, the `unique*` `MonType1-36` restrictions, `monstats.ElOver/Spawned/CanStealFrom/eMagicUsing/SpawnPctBonus/Switch`, `skills.Shiver`, and `monstats.PopulateId` (replaced by `NextInClass`).
4. **Recodes that need a lookup table** the data doesn't fully give:
   - `monstats.SkillNSeq`: 1.09d sequence numbers map to monmode codes or `monseq` names. The value map is derived from shared rows; several numbers are ambiguous (0, 1, 20, 30).
   - `skills.itemclassN` (weapon-class codes) to `itypea/b`.
   - `properties.ModFuncOffset` to `func`/`stat`.
   - `books` offsets.
5. **Units that can be converted but not mechanically to the same result:** monstats percentages need 1.13c's `monlvl.txt` (inverse: 100 × v / monlvl base, rounded), and 1.10 rebalanced those values anyway. The `(N)`/`(H)` copies assume that 1.09d didn't scale those settings in code; this is unverified.
6. **The true 1.13c columns of `automagic`, `rareprefix` and `raresuffix`** were not compared (see the `.txt` caveat).

## Open checks

- Confirm the `setitems` `INCodeA-E` to `aprop1a-5a` bracket assumption against 1.09d D2Common, or with an in-game test.
- Confirm `skills.SelectDead` to `TargetCorpse` (all 0 in 1.09d, so harmless either way).
- The missiles renames from row 32 were not individually confirmed to be the same missile.
