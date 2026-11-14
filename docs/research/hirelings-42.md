# Hireling rules (issue #42)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game, D2Client) and the D2R build 93847 dump (stamp 0x6ab3782c). Addresses are RVAs (address minus module base). The "same" and "differs" verdicts below were read by hand in both builds where both sides are listed; where a side was not read it is marked not settled, not "same".

D2RCore.dll (stamp 0x6ab37824) was searched for records pointing at the exe functions named below (see "D2RCore"); a code patch on a function's bytes would not show in a record list.

## Verdict

| Sub-rule | D2R differs from 1.09d? | Data or code | Status |
| --- | --- | --- | --- |
| Hire level | Yes | Code (formula); `HiringMaxLevelDifference` is the data input | Settled |
| Gear requirement check | 1.09d does check (issue refuted); level same, str/dex same in effect (one condition), class check differs for the Rogue only (hook built) | Code (class branch of 0x36bc50) | Settled |
| Rogue / Barbarian skill bonuses | Rogue and Barbarian same in effect; Acts 2 and 3 differ (1.09d gives Paladin / Sorceress skills, D2R does not) | Code table (1.09d) vs data column (D2R) | Settled (empty-cell load assumed, see below) |
| One aura vs several | Data agrees (one aura per Act 2 row); aura application code not read in either build | Data | Data settled, code not settled |
| Act V dual-wield | D2R-only: class 560 (ids 36 to 38, owner decision). Mechanism is data in `monstats` (`rightArmItemType` / `leftArmItemType` / `canNotUseTwoHandedItems`) read by the slot chooser 0x36e360; 1.09d has no class 560 hireling | Data | Settled for the mechanism; the two-hand test sits behind a D2RCore thunk (not read) |
| Per-class item-type allow-list | Same for 271 and 561 and 359 on the weapon side; **differs for 338** in the merged data (spears and polearms do not match D2R's `sppl`); 560 differs but is unreachable; non-weapon slots not settled | Code (1.09d) vs data (D2R) | Settled except the non-weapon slots and the two-hand test |
| D2R body-location test 0x376110 | Not a body-location test: the D2R-only `Restricted` socket-filler rule; no 1.09d counterpart; unreachable in a 1.09d game | Code (D2R) | Settled |

## Hire level

**Differs, in code.** Data alone cannot reproduce 1.09d.

| | 1.09d | D2R build 93847 |
| --- | --- | --- |
| Routine | D2Common 0x57900 (ordinal 11082), hire stat generation | exe 0x3c17b0 (hire-list stats), row finder 0x396690 |
| Row choice | A random row among those matching (type, difficulty) | The row finder takes (version, type, difficulty) |
| Level | `min(P, row.Level + rand(5))`, P = player level | `level = rand(diff) + (P - diff)`, floor 2 (`if level < 2 then level = 2`), where `diff` is `HiringMaxLevelDifference` |
| Level delta used for stats | n/a | `level - row.Level` (row +0x1c) |
| Row pool | Rows matching (type, difficulty) | Rows matching (version, type, difficulty); both builds then choose only among rows with the same Level as the first match |

So 1.09d's level is tied to the row's own `Level` and capped by the player, which makes hirelings in a low-level game weaker than the player and in a high-level game capped at row level plus 4. D2R's level sits within `diff` levels of the player, whatever the row's level.

Data side (merged `hireling.txt`, one `merge_109d.py` run): `HiringMaxLevelDifference` is 5 for Version 0 rows and 1 for Version 100 rows. The 1.09d formula has no such parameter, and no setting of `diff` gives `min(P, row.Level + rand(5))`. Setting `diff` large changes the shape but not the row-level anchor.

Fix: a code hook on the D2R level computation (0x3c17b0) that applies the 1.09d formula. Plugin part.


Which Version the game selects at hire (read in D2R, 0x53d350 and the list builder 0x53d030): both pass `game[0x106] != 1` as the `version` argument of 0x3c17b0 (and of the row-list finder 0x396800). The row finder 0x396690 maps non-zero to Version 100 (`(version != 0) & 100`) and zero to Version 0. So the Version is chosen by one byte of the game object; Version 0 rows are used only when that byte is 1. That byte being 1 for a classic game (and so Version 100 for every expansion game, `HiringMaxLevelDifference` 1) is the natural reading but the byte's creation site was not read, so the mapping is inferred. Settled for the selector, not settled for which game mode sets the byte to 1.

## Gear requirement check

**1.09d does check mercenary gear. The issue's "no gear requirement check" is refuted. Level is the same; strength and dexterity are the same in effect (one condition below); the class check differs for the Rogue only.**

- 1.09d: the D2Game item-to-merc handler (the one that calls the merc getter `FUN_6fc72240(game, player, 7)` at 0x4ca34) ends, at 0x4cd04 to 0x4cd25, with `D2Common ordinal 10756 (0x4b180)(item, merc, 0, 0, 0, 0)`. A zero result sends message code 0x54 and aborts; a non-zero result calls the equip routine (0x6fc7cda0, which calls the inner equip with the skip-requirement flag set because the check was already done), then messages 0x55/0x56. So the check is called with the merc as the unit. 0x4b180 handles a monster unit: strength is stat 0, dexterity stat 2, level stat 0xc, and the requirement is scaled by stat 0x5b (item_req_percent) as `req * pct / 100`.
- 1.09d class rule (read in disassembly, D2Common 0x4b6a7 to 0x4b70e): the item type row's class byte (`+0x25`) is compared. 0xff (none) or 7 passes. For a monster unit (type 1): classes 560 or 561 (Act 5 Barbarian) pass only for item class 4 (Barbarian); any other monster class fails. For a player (type 0) the item class must equal the player's class.
- D2R: the merc swap handler (exe 0x4c3dc0) calls `0x36bc50(item, merc, 0, 0)`. Prologue bytes at 0x36bc50: `4c 89 4c 24 20 44 89 44 24 18 55 56 57 48 83 ec 60 33 f6`. It checks strength, dexterity and level, then the class in the branch 0x36c1f3 to 0x36c254. The item class is `byte [typeRow+0x20]` (0x36c21c); a value of 8 or more (`cmp al,8; jae`) passes. For a monster unit the branch calls 0x3af240 (0x36c23b), which returns the hireling row's `+0xc` field. That field is the row's **Act column** (1, 2, 3 or 5, never 0 in the data), so for a hired mercenary the result is never 0 and the class check is never skipped. The check is `call 0x3473d0` at 0x36c247 (bytes `e8 84 b1 fd ff`), then `cmp ebx,eax; sete sil`: the item class must equal `equivalentcharclass` (row `+0x8c`). 0x3473d0 returns 8 when the unit lacks flag 0x200 at `unit+0x124`, when the row is not found, or when the byte is negative; 8 never equals an item class below 8, so such a merc wears no class-restricted item.
- D2R has one extra rejection path: 0x36bc50 also calls 0x376110 for the item's BodyLoc1 and BodyLoc2 (itemtypes row +10 and +0xb); a conflict returns 0 only when both calls report one. **0x376110 (item, unit, ignoreBodyLoc) is not a body-location test.** It builds the set V of item-type ids (item record +0x12e) of the new item's socketed fillers (children from 0x371fe0, counted only where 0x375fa0 is true, which needs itemtypes row +0xe6 != 0). Row +0xe6 is the D2R-only column `Restricted` (loader 0x318690, type 4, offset 0xe6). For each of the unit's body slots 1 to 12 other than the new item's (items via 0x34a360 and 0x3886d0), it asks 0x373300 whether the equipped item already holds a filler of a type in V, and reports a conflict if so. The rule is: one Restricted socket-filler type per unit. In the merged data only itemtypes row 108 `cjwl` (Colossal Jewel) has Restricted = 1, and its only item, misc `cjw`, has `spawnable` 0, no treasure class, cube, gem or rune row names it, and only the six D2R-only (Version 100) uniques use it. 1.09d has no counterpart: D2Common 0x4b180 (read in full) and the equip routine D2Game 0x4cda0 (read in full) contain no filler-type test. Verdict: differs in code, unreachable in play, not a deviation.
- Strength and dexterity: both builds compute the requirement from the type row, scale it by stat 0x5b, and compare it with the unit's stat. D2R adds one term, `0x33d4f0(merc, item, 0, 6)`. It was read: 0x33d4f0 goes through D2RCore (record rva 0x833070) to D2RCore function 0x3d4ab0, which returns the maximum of stat 203 (`passive_mastery_item_req_percent`) over the merc's stat list. In the D2R base ItemStatCost only the Levitate skill (383, class `war`) sets stat 203, so for a mercenary the term is 0. Verdict: same in effect, on the condition that no merc item or skill grants stat 203. That condition rests on a data extract of the vanilla D2R tables that was not produced here.
- Class difference in effect, with the merged table (Rogue `ama`, Barbarian `bar`, Desert and Eastern Sorceror empty): Barbarian same (Barbarian items only). Rogue: D2R lets her wear Amazon-only items, 1.09d does not. Desert and Eastern Sorceror: no class-restricted item in 1.09d; in D2R, empty is expected to load as -1 (default 8, no class items) but that load was not read: if empty loaded as 0 it would mean Amazon. Add to the runtime test.
- Fix: **not** clearing `equivalentcharclass` for the Rogue. That column also drives her +Amazon skill bonus (next section), which 1.09d has, so clearing it would remove the bonus. Use a code hook on the class branch of 0x36bc50 instead. At the call site 0x36c247 (`e8 84 b1 fd ff`), return 4 (Barbarian) for monster classes 560 and 561 and 8 otherwise, in place of the value from 0x3473d0 (a detour at the 0x36bc50 prologue bytes above doing the same test also works). That reproduces the 1.09d rule: only the Act 5 Barbarian wears Barbarian items, no other merc wears class-restricted items. 0x3473d0 itself must not be changed, because the skill-level code at 0x3401d6 also calls it. Plugin part. The swap handler needs no change.
- 1.09d allow-list (D2Game handler 0x4ca34, read by hand, ids from the compiled `itemtypes.bin` of Patch_D2.mpq, 103 records, so the txt row numbers do not apply from `jewl` on). Pre-step at 0x4cc13 to 0x4cc2f: an item of type 3 (`tors`) or 0x25 (`helm`) sets the pass flag `[esp+0x18]` for every merc. Then by monster class `[ESI+4]`:
  - 271: bow (0x1b).
  - 338: spear (0x21) or polearm (0x22).
  - 359: shield (2); sword (0x1e) only if D2Common ordinal 10765 (0x4c360, item byte +0x1b1 = weapons `2handed`) returns 0, so one-hand swords only.
  - 560: axe (0x1c) only if not two-handed (same helper); `phlm` (0x47, Primal Helm) directly.
  - 561: sword (0x1e) with no two-hand test (any sword); `phlm` (0x47) directly.
  Anything else without the pass flag is rejected with message 0x54 (healing, antidote and thawing potions, 0x4c / 0x51 / 0x50, branch off to the use-on-merc path 0x4cd6f). The earlier text of this file had 560 and 561 swapped and omitted the pre-step. Consequence: a 1.09d merc wears only body armor, helms, its class weapon and shield, and the Barbarian also Primal Helms; boots, gloves, belts, rings and amulets are rejected. Class 560 does not occur in the 1.09d `hireling.txt` (classes 271, 338, 359, 561 only, from the Patch_D2.mpq and d2exp.mpq copies), so its branch is dead in 1.09d data.
- D2R has no such list in code; it is `monstats` data. The swap handler 0x4c3dc0 calls the slot chooser `0x36e360(merc, item, &slot, 1)`. For a monster whose item uses a hand slot (BodyLoc 4 or 5) it reads the monstats record (`0x3aeb70` via `0x976e0`, shorts at +0x80 and +0x82 = `rightArmItemType` and `leftArmItemType`) and tests the item against each with the type-or-descendant test `0x373890` (a bit matrix indexed by the item's type +0x12e and type2 +0x130). No match returns 0. Two-hand handling goes through a D2RCore thunk (0x143e2b616, not read) and a test against type 0x36 (`seco`, Second Hand). Merged values (D2R's own, unchanged): 271 `bow` / `none`; 338 `sppl` / `none`; 359 `swor` / `shie`, `canNotUseTwoHandedItems` 1; 560 `swor` / `swor`, flag 1; 561 `swor` / `none`.
- Comparison: 271 same (bow). 561 same (sword in the right hand, no two-hand flag). 359 same by data (sword plus shield, flag 1 = one-hand swords only), the flag's code is behind the D2RCore thunk. 560: D2R swor/swor with the flag against 1.09d axe; differs, but only D2R-only rows (ids 36 to 38) have class 560. **338 differs in the merged data:** D2R's `sppl` ("Spears and Polearms", itemtypes row 106, Equiv1 `mele`) is the parent of `spea` and `pole` only through D2R's own Equiv1 (`spea` and `pole` both have Equiv1 `sppl` in D2R's itemtypes), but the merge writes 1.09d's Equiv1 `mele` on those two rows, so no item type is under `sppl` and 0x373890 never matches: the Act 2 Desert Mercenary refuses every spear and polearm at the swap handler. Static read of the merged table and of the matrix test; not run in game.
- Patch plan, 338: data only, in `merge/merge_109d.py` keep D2R's Equiv1 `sppl` on itemtypes rows `spea` (33) and `pole` (34) (the chain `spea` -> `sppl` -> `mele` keeps the 1.09d membership in `mele`). Add the cell to the `table_gate` statement and the deviations row. Alternative with no merge change: set monstats `act2hire` `rightArmItemType` to `mele` (looser: also accepts swords, axes and so on, so worse). Check in game: put a spear on an Act 2 merc.
- Not settled: how D2R rejects boots, gloves, belts, rings and amulets for a merc. 0x36e360 and 0x373ec0 (returns itemtypes row +9 when BodyLoc1 or 2 is non-zero) only check the item's own slots; nothing there looks at the unit class. Candidate places: the slot lookup `0x3886d0` (the unit has no such body slot in the merc inventory) or the D2Game side. Primal Helm: D2R relies on the class check (`phlm` has class `barb`), and the `hiregear` hook returns 4 for 560 and 561, so Barbarians wear it and no other merc does, as in 1.09d; the pre-step (body armor and helms for every merc) is the same rule as D2R's generic BodyLoc test. Runtime test step 2 should try one pair of boots, a belt, a ring and an amulet on each merc.
- D2RCore.dll: no records for 0x4c3dc0 or 0x3c17b0 / 0x396690; records exist for 0x3af240 and 0x33d4f0 (the latter is why the stat 203 term was read in D2RCore). See "D2RCore".

## Rogue / Barbarian skill bonuses

**The 1.09d side is now read. 1.09d gives class-skill bonuses to all four merc types; D2R, with the merged table, gives them to the Rogue and Barbarian and, by the column, not to Acts 2 and 3.**

- 1.09d: the D2Game stat-apply table at 0xee4d0 (24-byte entries: stat, 2, 4, handler, class filter, 0) holds stats 0x53 to 0x57, 0xb3 and 0xb4 (the "+ class skills" stats) with class filters 0 (Amazon), 3, 2, 1, 4, 5, 6 and the handler at 0xb4a60. For a non-player unit that D2Common ordinal 11067 identifies as a mercenary, the handler maps the monster class to a character class: 271 to 0 (Amazon), 359 to 1 (Sorceress), 338 to 3 (Paladin), 560 and 561 to 4 (Barbarian); it applies the bonus when that class equals the stat's class filter (FUN_6fce3bd0, which adds through D2Common 0x653c0). Tab and all-skills stats (0x6b to 0x6d, 0x7e, 0xb5 to 0xbb and 0xbc to 0xc1) use class filter 7 (any) with other handlers. So in 1.09d the Rogue gets Amazon skills, the Act 2 Desert gets Paladin skills, the Act 3 Eastern Sorceror gets Sorceress skills and the Barbarian gets Barbarian skills from items.
- D2R (read by hand, this pass): the skill-level routine (0x340100 to 0x3402bd; the entry 0x3400a0 is only a jump through a D2RCore thunk) takes, for a monster unit with flag `0x34fba0`, the class from `call 0x3473d0` at 0x34019b. Result EBX below 8 and `[skillRow+0x2c]` (the skill's class byte) equal to EBX adds stat 0x53 (+all skills of the class, `0x1402f5020(unit, 0x53, skillId)`) and, through the skill tab, stat 0xbc; any other class value (8) skips them. 0x3473d0 returns 8 unless the unit is a player-flagged monster (type 1, `unit[0x49] & 0x200`) with a row found by `0x396730`, where `row+0x8c` (the `equivalentcharclass` byte) is non-negative. Merged rows: Rogue (271) `ama`, Barbarian (560 and 561) `bar`, Desert (338) and Eastern Sorceror (359) empty, so they get 8 and no class bonus. D2R's own `hireling.txt` ships the same blanks on all 45 Desert and 36 Eastern Sorceror rows (toolkit d2r-data 93847), which is the intended "no class" value; the empty-cell load itself sits in a D2RCore parser (type 0xd, offset 0x8c, row size 0x150) and was not read.
- Result: Rogue and Barbarian: same in effect (both get class skills). Acts 2 and 3: **differs**: 1.09d gives the Paladin and Sorceress bonus, D2R does not. Clearing `equivalentcharclass` is not a fix: it would remove the Rogue and Barbarian bonus.
- The class mapping (271 to Amazon, 359 to Sorceress, 338 to Paladin, 560 and 561 to Barbarian) was re-read from the 1.09d disassembly (handler 0xb4a60, D2Game table 0xee4e0, 23 entries) and agrees with the constants. Class bonus compared on both sides: 1.09d D2Game 0xb4a60 / 0xb3bd0, D2R 0x3401d6 with 0x3473d0.
- Patch plan (data only, no code): in `merge/merge_109d.py` write `equivalentcharclass` = `pal` on every merged hireling row of class 338 and `sor` on every row of class 359 (Version 0 and 100, 45 and 36 rows in D2R, the 1.09d rows are the same ids). The gear hook is unaffected: `hiregear` replaces only the call at 0x36c247 in 0x36bc50, while the skill-level call is at 0x34019b and still sees the column. Without the hook the data change would also let these mercs wear Paladin / Sorceress items, so it must not ship without it (the hook is built). Add the cell to the `table_gate` statement and flip the deviations row from "not yet" to "cut" only when the merge writes it. Caveat: Jab's own bonus is not part of this. Check in game: `+1 Paladin skills` on an Act 2 merc and read the Defiance level.

## One aura vs several

Data: in the merged `hireling.txt` every Act 2 Desert row (ids 6 to 14 plus the D2R-only 30 to 35, Version 0 and 100) has Skill1 Jab and exactly one aura in Skill2: Prayer, Defiance, Blessed Aim, Thorns, Holy Freeze or Might. Act 1 Rogue rows have Inner Sight plus Fire or Cold Arrow; Act 3 rows have the elemental spells (no aura); Act 5 rows have Bash/Stun or Frenzy/Iron Skin/Taunt. The `monstats` rows for `act2hire`, `act5hire1` and `act5hire2` all carry Skill1 `Jab` with the same sequence; none has an aura skill there. So both the aura and its source are in `hireling.txt` (Skill2 of the Act 2 row), and that is one aura per row.

Code: the place where the merc's aura skill is applied (the monster AI that casts or turns on the Skill2 aura) was not read in either build. Read this pass: the 1.09d D2Game stat-apply table at 0xee4e0 (class-skill stats) holds no aura entry, and the D2R skill-level routine has no aura term, so neither is where item auras are applied. Not settled. What the data says is that 1.09d and the merged table agree on one aura per Act 2 row and no row has a second aura column. The issue's "several auras" (1.13d) is probably auras granted by items, which stack with the Skill2 aura; that is item data (`item_aura` stat 151 is a D2R-only placeholder in the merge) and was not checked. Read plan: find the D2R handler of stat 151 (ItemStatCost row 151, its event or function column) and the 1.09d D2Common stat handlers for the aura skill-event, then compare how many auras a merc unit holds.

## Skill levels per level, and aura application (static pass 2)

Both builds set a merc's stats and skills from the hireling row in one routine that runs when the merc is created or loaded. 1.09d: D2Game 0x2a5a0 (callers 0x2a270, 0x521d0, 0x81440, 0x4fd40; row lookup D2Common ordinal 10583, highest row with Level <= merc level). D2R: exe 0x544f60, called from the merc builder 0x544ac0 (reached from 0x53bd30). Both were read in full for the skill loop.

**Verdict (b), skill level per merc level: same.** Both loop over the six skill slots and stop at the first empty slot. With `L` the merc level and `R` the matched row's `Level`:

| Item | 1.09d (0x2a5a0, asm 0x2a838 to 0x2a8ae) | D2R (0x544f60) |
| --- | --- | --- |
| Skill id | row +0x74 + 4i, stop if <= 0 | row +0x90 + 4i, stop if < 1 |
| Mode check | byte at row +0xbc + i must be < 16 (assert) | byte at row +0xd8 + i must be <= 15 (assert) |
| Gate | skill record byte +0x98 (reqlevel) <= L, else slot skipped | skill record short +0x214 (reqlevel) <= L, else skipped |
| Level | `Level_i + ((LvlPerLvl_i * (L - R)) >> 5)`, bytes at row +0xc2+i and +0xc8+i | same formula, bytes at row +0xde+i and +0xe4+i |
| Floor | add only if the result is > 0 | add only if the result is > 0 |
| Ceiling | clamp to 32 | none for monsters (the max-level assert in 0x433910 runs only for non-monster units) |
| Add | `FUN_6fceebb0(merc, id, level, 0)` | `FUN_140433910(merc, id, level, 0)` |

Every D2R row offset is the 1.09d offset plus 0x1c. Only the ceiling differs, and it cannot bite: evaluating `Level_i + (LvlPerLvl_i * (99 - R) >> 5)` over the merged `hireling.txt` for every row and slot gives a maximum of 32 (Act 3 Ice Blast and Inferno on Normal) and nothing above. So both builds give the same level for every row at every merc level. `Chance_i`, `ChancePerLvl_i` and `Mode_i` are not used by this routine in either build (they feed the AI). Cosmetic: 1.09d loads `Level_i` and `LvlPerLvl_i` as unsigned bytes, D2R as signed chars; no row has a value above 127.

Re-read check of the "same": the 1.09d side was taken from the disassembly (the decompiler had mis-rendered the reqlevel compare), the D2R side from the decompile of 0x544f60; the stat block just above the skill loop in both routines uses the same `(x * delta) >> 3` shape already recorded for the hire level.

**Acts 2 and 3.** There is no separate Act 2/3 skill bonus in the per-level routine: Jab, the auras and the elemental spells are ordinary slots, scaled as above in both builds. The only Act 2/3 difference is the item class-skill bonus (see "Rogue / Barbarian skill bonuses"), unchanged: differs, data patch `pal` / `sor` in `equivalentcharclass`. The empty-cell load is still unread.

**Verdict (a), hireling auras.**

- Aura chosen: same. It is the row's Skill2 on Act 2 (`Mode2` 1), identical in 1.09d and the merged table, and it goes through the loop above in both builds.
- Level: same (the skill level the merc holds, from the loop above).
- Switch-on, 1.09d: found. Adding the skill does not start it: 0x2a5a0 calls only `FUN_6fceebb0` (add skill), which ends in D2Common 0x61ff0 (ordinal 10953, set skill level; it runs only the passive-skill table at D2Common 0x9d84c, which has no aura ids). Starting an aura is `FUN_6fced840` (D2Game 0xbd840, set active skill; EDX 0 = right skill): it sets the state from the skill-state table at D2Game 0xef0b8 (stride 12: skill, state, pass-on function) and calls the dispatcher `FUN_6fced3a0`. It has 33 direct call sites (a raw `E8` scan; Ghidra's reference list showed 27, the rest sit in unanalysed code). Besides item equip (0x13dc0, 0x19a70) and the monster aura table (0xda700, via 0x31db0), the one that serves the merc is the combat skill chooser at D2Game 0x90f70 (reached from the approach/attack function 0x90840 in the Hireable AI neighbourhood, think 0x90490). After rolling a skill from the row's chance fields it tests skill record byte +0xb4 at 0x910e5; if set it pushes -1, the skill id, EDX 0 and calls 0xbd840 at 0x910f6, so the aura becomes the merc's right skill. Otherwise it calls 0x6fcbd1e0 with mode `[row+0xbc+i]`. An earlier check on skill record +0xac skips the aura when the unit already has that state. So the aura is switched on during the merc's combat skill roll, not at hire or load.
- 0x4fd40 is not the merc path: it is the player save loader; its calls to 0xbd840 (0x50080, 0x50096) restore the player's saved left and right skills, and it also calls 0x2a5a0.
- Switch-on, D2R: not pursued (owner decision 2026-11-12: leave auras unchanged, keep 3.3 behaviour). 0x433910 (add skill) does not start an aura either: it calls 0x33efb0 and 0x33f830 (plus 0x5005a0 for players), then runs a per-skill callback table `DAT_14238e710` indexed by a word at skill record +0x4c (entries below 0x5b). The D2R chooser equivalent to 0x90f70 was not located. The record-driven aura srvdo is 0x563d90 (srvdofunc 65): aurastate at record +0xa0, target state at +0xa2, stat lists at +0x74 and +0x88, the area effect through `FUN_140432ae0` with callback `FUN_1405616f0`, and state 0x55 toggled by mana. Its radius and recipients, and the 1.09d aura srvdo equivalents, were not compared.
- Offsets: "+0x1c on every offset" holds only for the skill block. The hireling row Level is at +0x18 in 1.09d and +0x1c in D2R.
- Stat 151 (`item_aura`): the 1.09d stat-apply table (0xee4e0) has no entry for it, as before; the D2R handler (ItemStatCost row 151 names `ModitemAura`) was not read.
- Result: aura chosen and level same; 1.09d activation found (chooser 0x90f70 -> 0xbd840); D2R side not pursued (owner decision 2026-11-12). The "one aura per mercenary" row is `kept`.

## Act V dual-wield

Data: the merged table keeps D2R-only Version 100 Barbarian rows, ids 36, 37, 38 (class 560 act5hire1; Frenzy, Iron Skin, Taunt), beside 1.09d's ids 24 to 29 (class 561 act5hire2; Bash, Stun). 1.09d's `hireling.txt` has no class 560 row at all (classes 271, 338, 359 and 561 only), though its handlers (0xb4a60 and the allow-list) name 560.

Mechanism (read this pass): dual-wield is monstats data, not skill or animation code. `act5hire1` has `rightArmItemType` `swor`, `leftArmItemType` `swor` and `canNotUseTwoHandedItems` 1; `act5hire2` has `swor` / `none` and no flag. The slot chooser 0x36e360 (called by the merc swap handler 0x4c3dc0) tests a hand item against both types with 0x373890, so a one-hand sword fits either hand of `act5hire1`; the two-hand flag and the second-hand type (`seco`, 0x36) sit behind the D2RCore thunk 0x143e2b616, not read. Frenzy as a skill is data in `hireling.txt` Skill1 (row ids 36 to 38) and in `skills.txt`. So a faithful 1.09d table has nothing to patch except dropping the D2R-only class 560 rows.

Patch plan if the owner removes dual-wield: data only. In `merge/merge_109d.py` drop the Version 100 hireling rows of class 560 (ids 36 to 38); `act5hire1` in `monstats` can stay (no hireling row reaches it). Nothing in code. If the owner keeps them, no change; the Act 5 Normal hire list then has candidates 24, 25 and 36 as the deviations row says. Not decided here (id 36 is the owner's call).

Merge action: ids 30 to 38 are Version 100 only; the 1.09d tables have no such rows, so a faithful 1.09d table drops them. This is a table op, but the deviations file says they are kept on purpose, and dropping the ids 36 to 38 removes class 560 from the hire list only (the monster row stays). Leave as is until the deviation owner decides; if dropped, the rows to remove are `Version=100` with `Id` 30 to 38.

## D2RCore

Searched `D2RCore.dll` (stamp 0x6ab37824) for the five exe rvas. 0x36bc50 and 0x3473d0 each occur once, inside a 24-byte-stride record table ({slot, rva, slot2}, zero on disk, filled at runtime) near file offset 0x6fe868 and 0x6ff2c8; the DLL's code calls those exe functions through the slots (call-site counts are not given: an earlier count was taken from the neighbouring records). The record layout is `{slot, rva, slot2}`, 24 bytes, with the slots filled at runtime as base + rva by the thunk at D2RCore 0x1b4260. So D2RCore uses them, with no sign that it replaces them. Records also exist for 0x3af240 and 0x33d4f0; 0x33d4f0 leads to D2RCore 0x3d4ab0 (see Gear). 0x3c17b0, 0x396690 and 0x4c3dc0 (and 0x3965d0, 0x396730, 0x3977a0, 0x472b10, 0x159e60) have no record. Limit: a code patch on the bytes of a function would not appear as a record, so "not replaced" is read from the record list only.

## Do they differ (summary)

- Hire level: yes, code.
- Gear check: 1.09d does check; level same, str/dex same in effect (stat 203 term is 0 for mercs); class check differs for the Rogue only (hook built); 0x376110 is the D2R-only Restricted socket-filler rule, no 1.09d counterpart, unreachable in play.
- Skill bonus: Rogue/Barbarian same in effect; Acts 2 and 3 differ (data patch: `pal` on class 338, `sor` on class 359).
- Auras: data agrees (one aura per Act 2 row); aura chosen and level same; switch-on code, radius and recipients not found in either build.
- Skill level per merc level: same in 1.09d (0x2a5a0) and D2R (0x544f60); the 1.09d ceiling of 32 never binds on the table.
- Dual-wield: data (monstats right/left item types and a two-hand flag on `act5hire1`); class 560 is D2R-only; nothing to patch unless the owner drops ids 36 to 38.
- Allow-list: 271, 359 (by data) and 561 same; 338 differs in the merged data (`spea` / `pole` are not under `sppl`); 560 differs but unreachable; non-weapon slots not settled.

## Settled

- The hire-level formulas on both sides and which Version is passed (selector byte).
- The merc equip path in 1.09d and its requirement check, and the D2R check, including the class branch, the Act column meaning of +0xc, and the stat 203 term.
- The 1.09d merc class-skill mapping (table and handler read).
- The D2RCore record list for the five exe functions.
- The merged rows for hire level, class, aura skills and the D2R-only rows.

## Not settled

1. Which game mode sets `game[0x106]` to 1 (inferred as classic).
2. How an empty `equivalentcharclass` loads in D2R (-1 expected, supported by D2R shipping the same blanks; 0 would mean Amazon); the loader sits behind a D2RCore thunk.
3. Where the merc aura is switched on, its radius and recipients, and the D2R stat 151 handler (aura choice and level are settled).
4. Whether Frenzy's double swing is skill/animation data or code, in D2R and in 1.09d.
5. (closed) The 1.09d merc class-skill mapping was confirmed from disassembly.
6. The `docs/differences.md` gate for `hireling.txt` drops 1.09d columns that D2R lacks (Share, WType1, WType2, Head, Torso, Weapon, Shield); the inventory layout those columns held is not covered here.
7. How D2R rejects boots, gloves, belts, rings and amulets for a merc, and the D2RCore two-hand test (thunk 0x143e2b616) that backs `canNotUseTwoHandedItems`. (The allow-list counterpart and 0x376110 are settled above.)
8. The vanilla-data condition behind the str/dex verdict (no stat 203 on merc gear).

## Build plan

| Part | Owner | Work |
| --- | --- | --- |
| Hire level | Plugin (`plugin/09-rules`) | Hook 0x3c17b0 to apply `min(P, row.Level + rand(5))` and pick a random matching row. Game check: hire many times at a fixed level and compare the level distribution (statistical). |
| Gear check | Plugin | Hook the class branch of 0x36bc50 at 0x36c247: return 4 for monster classes 560/561, 8 otherwise, so only the Barbarian merc wears Barbarian items and the Rogue loses Amazon items. Do not clear `equivalentcharclass` (it drives skill bonuses) and do not change 0x3473d0. Str/dex/level need no change. Check the allow-list and slot-conflict questions in the runtime test. |
| Skill bonus | Merge op (data) | `equivalentcharclass` `pal` on class 338 rows, `sor` on class 359 rows, together with the existing `hiregear` hook; `table_gate` statement and deviations row. |
| Allow-list | Merge op (data) | Keep D2R's Equiv1 `sppl` on itemtypes `spea` and `pole` so the Act 2 mercenary accepts spears and polearms. |
| Auras | Research first | Read aura application code in both builds; no change expected. |
| Dual-wield | Owner decision, then merge op | Drop Version 100 hireling rows of class 560 (ids 36 to 38) if the owner wants 1.09d's list; no code. |

Blocked by #22 per the issue.

## Runtime test (not run; steps for later)

1. Hire level: at character level 10, 30 and 80, hire the same Act 1 Rogue 30 times each (leave the town and re-enter to refresh). Expected 1.09d: level is `min(P, row.Level + 0..4)`. On an unfixed build the levels cluster near the character's level. Also note the `HiringMaxLevelDifference` value in effect (1 means Version 100).
2. Gear: give a merc an item with strength above the merc's. Expected 1.09d: refused (message 0x54). Give a Rogue an Amazon-only item: expected 1.09d refused, unfixed D2R equips. Also try a bow on each merc type, a two-handed weapon plus shield, and note any refusal (allow-list and body-location path). Check an Act 2 and Act 3 merc with a class-restricted item, which should be refused.
3. Skill bonus: equip +2 Amazon skills on a Rogue, +2 Paladin on a Desert, +2 Sorceress on an Eastern Sorceror, +2 Barbarian on a Barbarian; read the skill levels. Expected 1.09d: all four gain the bonus.
4. Auras: hire each Act 2 mercenary and list the auras shown. Expected: one.
5. Dual-wield: open the Act V hire list and note the Barbarian skills offered. Expected 1.09d: Bash and Stun only, no Frenzy; also watch the swing animation of each.
