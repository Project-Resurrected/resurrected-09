# Hireling rules (issue #42)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game, D2Client) and the D2R build 93847 dump (stamp 0x6ab3782c). Addresses are RVAs (address minus module base). The "same" and "differs" verdicts below were read by hand in both builds where both sides are listed; where a side was not read it is marked not settled, not "same".

D2RCore.dll (stamp 0x6ab37824) was searched for records pointing at the exe functions named below (see "D2RCore"); a code patch on a function's bytes would not show in a record list.

## Verdict

| Sub-rule | D2R differs from 1.09d? | Data or code | Status |
| --- | --- | --- | --- |
| Hire level | Yes | Code (formula); `HiringMaxLevelDifference` is the data input | Settled |
| Gear requirement check | 1.09d does check (issue refuted); level same, str/dex same in effect (one condition), class check differs for the Rogue only | Code (class branch of 0x36bc50) | Partly settled |
| Rogue / Barbarian skill bonuses | Same in effect for Rogue and Barbarian; Acts 2 and 3 probably differ | Code table (1.09d) vs data column (D2R) | Rogue/Barbarian and the class mapping settled, Acts 2/3 not settled |
| One aura vs several | Data agrees (one aura per Act 2 row); code not read | Data | Data settled, code not settled |
| Act V dual-wield | Data differs (D2R-only rows); mechanism not read | Data, maybe code | Not settled |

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
- D2R has one extra rejection path: 0x36bc50 also calls 0x376110, which rejects an item whose body location conflicts with something the unit already wears. The merc call passes parameters 5 to 7 as 0, so this path runs for the merc. Its exact rejections were not tested, and 1.09d's 0x4b180 has no such test (1.09d's handling of slot conflicts was not read). Not settled whether the two builds agree on slot conflicts.
- Strength and dexterity: both builds compute the requirement from the type row, scale it by stat 0x5b, and compare it with the unit's stat. D2R adds one term, `0x33d4f0(merc, item, 0, 6)`. It was read: 0x33d4f0 goes through D2RCore (record rva 0x833070) to D2RCore function 0x3d4ab0, which returns the maximum of stat 203 (`passive_mastery_item_req_percent`) over the merc's stat list. In the D2R base ItemStatCost only the Levitate skill (383, class `war`) sets stat 203, so for a mercenary the term is 0. Verdict: same in effect, on the condition that no merc item or skill grants stat 203. That condition rests on a data extract of the vanilla D2R tables that was not produced here.
- Class difference in effect, with the merged table (Rogue `ama`, Barbarian `bar`, Desert and Eastern Sorceror empty): Barbarian same (Barbarian items only). Rogue: D2R lets her wear Amazon-only items, 1.09d does not. Desert and Eastern Sorceror: no class-restricted item in 1.09d; in D2R, empty is expected to load as -1 (default 8, no class items) but that load was not read: if empty loaded as 0 it would mean Amazon. Add to the runtime test.
- Fix: **not** clearing `equivalentcharclass` for the Rogue. That column also drives her +Amazon skill bonus (next section), which 1.09d has, so clearing it would remove the bonus. Use a code hook on the class branch of 0x36bc50 instead. At the call site 0x36c247 (`e8 84 b1 fd ff`), return 4 (Barbarian) for monster classes 560 and 561 and 8 otherwise, in place of the value from 0x3473d0 (a detour at the 0x36bc50 prologue bytes above doing the same test also works). That reproduces the 1.09d rule: only the Act 5 Barbarian wears Barbarian items, no other merc wears class-restricted items. 0x3473d0 itself must not be changed, because the skill-level code at 0x3401d6 also calls it. Plugin part. The swap handler needs no change.
- 1.09d also has, in the same D2Game handler (0x4cc37 to 0x4cd02), an allow-list keyed by monster class (271, 338, 359, 560, 561): per class it tests the item with the item-type helper 0x6fcf4c56 against a few type ids (for 271: 0x1b; for 338: 0x21, 0x22; for 359: 0x02, 0x1e plus helper 0x6fcf4cfe; for 560: 0x1e, 0x47; for 561: 0x1c, 0x47 plus 0x6fcf4cfe) and reaches the reject path when none match. The type ids were not mapped to names here. A D2R counterpart was not found: the swap handler 0x4c3dc0 and 0x36e360 contain no monster-class immediates 271, 338, 359, 560 or 561. Not settled whether D2R has an equivalent list; runtime test step 2 covers it.
- D2RCore.dll: no records for 0x4c3dc0 or 0x3c17b0 / 0x396690; records exist for 0x3af240 and 0x33d4f0 (the latter is why the stat 203 term was read in D2RCore). See "D2RCore".

## Rogue / Barbarian skill bonuses

**The 1.09d side is now read. 1.09d gives class-skill bonuses to all four merc types; D2R, with the merged table, gives them to the Rogue and Barbarian and, by the column, not to Acts 2 and 3.**

- 1.09d: the D2Game stat-apply table at 0xee4d0 (24-byte entries: stat, 2, 4, handler, class filter, 0) holds stats 0x53 to 0x57, 0xb3 and 0xb4 (the "+ class skills" stats) with class filters 0 (Amazon), 3, 2, 1, 4, 5, 6 and the handler at 0xb4a60. For a non-player unit that D2Common ordinal 11067 identifies as a mercenary, the handler maps the monster class to a character class: 271 to 0 (Amazon), 359 to 1 (Sorceress), 338 to 3 (Paladin), 560 and 561 to 4 (Barbarian); it applies the bonus when that class equals the stat's class filter (FUN_6fce3bd0, which adds through D2Common 0x653c0). Tab and all-skills stats (0x6b to 0x6d, 0x7e, 0xb5 to 0xbb and 0xbc to 0xc1) use class filter 7 (any) with other handlers. So in 1.09d the Rogue gets Amazon skills, the Act 2 Desert gets Paladin skills, the Act 3 Eastern Sorceror gets Sorceress skills and the Barbarian gets Barbarian skills from items.
- D2R: the skill-level routine (0x340100 to 0x3402bd) adds stats 0x53, 0xbc, 0x61, 0x7e and 0x6b with the class taken from 0x3473d0 (`equivalentcharclass`, default 8) for hirelings. Merged rows: Rogue (271) `ama`, Barbarian (560 and 561) `bar`, Desert (338) and Eastern Sorceror (359) empty, so the default 8 applies.
- Result: Rogue and Barbarian: same in effect (both get class skills). Acts 2 and 3: 1.09d gives the Paladin and Sorceress bonus, D2R does not (default 8 means no class, unconfirmed at runtime). Clearing `equivalentcharclass` is not a fix for anything: it would remove the Rogue and Barbarian bonus that 1.09d has.
- The class mapping (271 to Amazon, 359 to Sorceress, 338 to Paladin, 560 and 561 to Barbarian) was re-read from the 1.09d disassembly and agrees with the table of constants. The monster ids 271, 338, 359 as Rogue, Desert, Eastern Sorceror are consistent with the merged `hireling.txt` Class column. 8 in D2R is the 'no class' value returned by 0x3473d0 (see above). Not settled for Acts 2 and 3 until a runtime check.
- Fix if confirmed: the data route (set `equivalentcharclass` of the Act 2 rows to Paladin and of the Act 3 rows to Sorceress) would give the Acts 2 and 3 skill bonus, but it would also let those mercs wear Paladin/Sorceress items (the equality test above), which 1.09d does not allow. With the class-branch hook from the Gear section (returns 8 for every merc but the Act 5 Barbarian) that side effect disappears, because the hook sits only in 0x36bc50. A data-only change for the Act 2 `pal` would also not give Jab the 1.09d bonus, which depends on skill handling not read here, so the Act 2 and 3 rows are not changed on this evidence alone.

## One aura vs several

Data: in the merged `hireling.txt` every Act 2 Desert row (ids 6 to 14 plus the D2R-only 30 to 35, Version 0 and 100) has Skill1 Jab and exactly one aura in Skill2: Prayer, Defiance, Blessed Aim, Thorns, Holy Freeze or Might. Act 1 Rogue rows have Inner Sight plus Fire or Cold Arrow; Act 3 rows have the elemental spells (no aura); Act 5 rows have Bash/Stun or Frenzy/Iron Skin/Taunt. The `monstats` rows for `act2hire`, `act5hire1` and `act5hire2` all carry Skill1 `Jab` with the same sequence; none has an aura skill there. So both the aura and its source are in `hireling.txt` (Skill2 of the Act 2 row), and that is one aura per row.

Code: the place where the merc's aura skill is applied (the monster AI that casts or turns on the Skill2 aura) was not read in either build. Not settled. What the data says is that 1.09d and the merged table agree on one aura per Act 2 row, and no row has a second aura column. The issue's "several auras" claim (1.13d) is not visible in this data. It is probably about auras granted by the mercenary's items (item-granted auras), which stack with the Skill2 aura and are item data, not a hireling.txt column; that reading is a guess and was not checked.

## Act V dual-wield

Data: the merged table keeps D2R-only Version 100 Barbarian rows, ids 36, 37, 38 (class 560 act5hire1; Frenzy, Iron Skin, Taunt; levels 28 and 58 and 80 for id 36, 58 and 80 for id 37, 80 for id 38), beside 1.09d's ids 24 to 29 (class 561 act5hire2; Bash, Stun). Ids 30 to 35 are D2R-only Desert Mercenary rows (levels 43 and 75; `docs/deviations.md` line 462). Both `act5hire1` and `act5hire2` exist in `monstats` with the same Skill1 `Jab` and sequence, so the monster rows do not differ in skill. The Frenzy skill in `hireling.txt` rows is data; whether the double swing is produced by the skill/animation rows (kept by the merge) or by game code that applies only to monster class 560 was not read. Not settled.

Merge action: ids 30 to 38 are Version 100 only; the 1.09d tables have no such rows, so a faithful 1.09d table drops them. This is a table op, but the deviations file says they are kept on purpose, and dropping the ids 36 to 38 removes class 560 from the hire list only (the monster row stays). Leave as is until the deviation owner decides; if dropped, the rows to remove are `Version=100` with `Id` 30 to 38.

## D2RCore

Searched `D2RCore.dll` (stamp 0x6ab37824) for the five exe rvas. 0x36bc50 and 0x3473d0 each occur once, inside a 24-byte-stride record table ({slot, rva, slot2}, zero on disk, filled at runtime) near file offset 0x6fe868 and 0x6ff2c8; the DLL's code calls those exe functions through the slots (call-site counts are not given: an earlier count was taken from the neighbouring records). The record layout is `{slot, rva, slot2}`, 24 bytes, with the slots filled at runtime as base + rva by the thunk at D2RCore 0x1b4260. So D2RCore uses them, with no sign that it replaces them. Records also exist for 0x3af240 and 0x33d4f0; 0x33d4f0 leads to D2RCore 0x3d4ab0 (see Gear). 0x3c17b0, 0x396690 and 0x4c3dc0 (and 0x3965d0, 0x396730, 0x3977a0, 0x472b10, 0x159e60) have no record. Limit: a code patch on the bytes of a function would not appear as a record, so "not replaced" is read from the record list only.

## Do they differ (summary)

- Hire level: yes, code.
- Gear check: 1.09d does check; level same, str/dex same in effect (stat 203 term is 0 for mercs); class check differs for the Rogue only; D2R also has a body-location path (0x376110).
- Skill bonus: Rogue/Barbarian same in effect, Acts 2 and 3 probably differ.
- Auras: data agrees (one aura per Act 2 row); code not read.
- Dual-wield: data differs (D2R-only rows); mechanism not read.

## Settled

- The hire-level formulas on both sides and which Version is passed (selector byte).
- The merc equip path in 1.09d and its requirement check, and the D2R check, including the class branch, the Act column meaning of +0xc, and the stat 203 term.
- The 1.09d merc class-skill mapping (table and handler read).
- The D2RCore record list for the five exe functions.
- The merged rows for hire level, class, aura skills and the D2R-only rows.

## Not settled

1. Which game mode sets `game[0x106]` to 1 (inferred as classic).
2. How an empty `equivalentcharclass` loads in D2R (-1 expected, 0 would mean Amazon); the loader sits behind a D2RCore thunk.
3. The aura application code in both builds.
4. Whether Frenzy's double swing is skill/animation data or code, in D2R and in 1.09d.
5. (closed) The 1.09d merc class-skill mapping was confirmed from disassembly.
6. The `docs/deviations.md` gate for `hireling.txt` drops 1.09d columns that D2R lacks (Share, WType1, WType2, Head, Torso, Weapon, Shield); the inventory layout those columns held is not covered here.
7. Whether D2R has a counterpart to the 1.09d per-class item-type allow-list, and whether slot-conflict handling (0x376110) matches 1.09d.
8. The vanilla-data condition behind the str/dex verdict (no stat 203 on merc gear).

## Build plan

| Part | Owner | Work |
| --- | --- | --- |
| Hire level | Plugin (`plugin/09-rules`) | Hook 0x3c17b0 to apply `min(P, row.Level + rand(5))` and pick a random matching row. Game check: hire many times at a fixed level and compare the level distribution (statistical). |
| Gear check | Plugin | Hook the class branch of 0x36bc50 at 0x36c247: return 4 for monster classes 560/561, 8 otherwise, so only the Barbarian merc wears Barbarian items and the Rogue loses Amazon items. Do not clear `equivalentcharclass` (it drives skill bonuses) and do not change 0x3473d0. Str/dex/level need no change. Check the allow-list and slot-conflict questions in the runtime test. |
| Skill bonus | Data op after a runtime check | Keep Rogue `ama` and Barbarian `bar`; for Acts 2 and 3 consider Paladin / Sorceress only together with the gear hook (merge write, `table_gate` statement, `docs/deviations.md` row). Jab's bonus needs separate reading. |
| Auras | Research first | Read aura application code in both builds; no change expected. |
| Dual-wield | Data/patches op | Decide on dropping Version 100 ids 30 to 38 with the deviation owner after the mechanism is read. |

Blocked by #22 per the issue.

## Runtime test (not run; steps for later)

1. Hire level: at character level 10, 30 and 80, hire the same Act 1 Rogue 30 times each (leave the town and re-enter to refresh). Expected 1.09d: level is `min(P, row.Level + 0..4)`. On an unfixed build the levels cluster near the character's level. Also note the `HiringMaxLevelDifference` value in effect (1 means Version 100).
2. Gear: give a merc an item with strength above the merc's. Expected 1.09d: refused (message 0x54). Give a Rogue an Amazon-only item: expected 1.09d refused, unfixed D2R equips. Also try a bow on each merc type, a two-handed weapon plus shield, and note any refusal (allow-list and body-location path). Check an Act 2 and Act 3 merc with a class-restricted item, which should be refused.
3. Skill bonus: equip +2 Amazon skills on a Rogue, +2 Paladin on a Desert, +2 Sorceress on an Eastern Sorceror, +2 Barbarian on a Barbarian; read the skill levels. Expected 1.09d: all four gain the bonus.
4. Auras: hire each Act 2 mercenary and list the auras shown. Expected: one.
5. Dual-wield: open the Act V hire list and note the Barbarian skills offered. Expected 1.09d: Bash and Stun only, no Frenzy; also watch the swing animation of each.
