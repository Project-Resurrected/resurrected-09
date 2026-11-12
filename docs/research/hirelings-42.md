# Hireling rules (issue #42)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game, D2Client) and the D2R build 93847 dump (stamp 0x6ab3782c). Addresses are RVAs (address minus module base). The "same" and "differs" verdicts below were read by hand in both builds where both sides are listed; where a side was not read it is marked not settled, not "same".

D2RCore.dll (stamp 0x6ab37824) was searched for records pointing at the exe functions named below (see "D2RCore"); a code patch on a function's bytes would not show in a record list.

## Verdict

| Sub-rule | D2R differs from 1.09d? | Data or code | Status |
| --- | --- | --- | --- |
| Hire level | Yes | Code (formula); `HiringMaxLevelDifference` is the data input | Settled |
| Gear requirement check | 1.09d does check (issue refuted); str/dex/level same, class check differs | Code (class rule) | Partly settled |
| Rogue / Barbarian skill bonuses | Same in effect for Rogue and Barbarian; Acts 2 and 3 probably differ | Code table (1.09d) vs data column (D2R) | Rogue/Barbarian settled, Acts 2/3 not settled |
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

So 1.09d's level is tied to the row's own `Level` and capped by the player, which makes hirelings in a low-level game weaker than the player and in a high-level game capped at row level plus 4. D2R's level sits within `diff` levels of the player, whatever the row's level.

Data side (merged `hireling.txt`, one `merge_109d.py` run): `HiringMaxLevelDifference` is 5 for Version 0 rows and 1 for Version 100 rows. The 1.09d formula has no such parameter, and no setting of `diff` gives `min(P, row.Level + rand(5))`. Setting `diff` large changes the shape but not the row-level anchor.

Fix: a code hook on the D2R level computation (0x3c17b0) that applies the 1.09d formula. Plugin part.


Which Version the game selects at hire (read in D2R, 0x53d350 and the list builder 0x53d030): both pass `game[0x106] != 1` as the `version` argument of 0x3c17b0 (and of the row-list finder 0x396800). The row finder 0x396690 maps non-zero to Version 100 (`(version != 0) & 100`) and zero to Version 0. So the Version is chosen by one byte of the game object; Version 0 rows are used only when that byte is 1. That byte being 1 for a classic game (and so Version 100 for every expansion game, `HiringMaxLevelDifference` 1) is the natural reading but the byte's creation site was not read, so the mapping is inferred. Settled for the selector, not settled for which game mode sets the byte to 1.

## Gear requirement check

**1.09d does check mercenary gear. The issue's "no gear requirement check" is refuted for strength, dexterity and level; the class check differs.**

- 1.09d: the D2Game item-to-merc handler (the one that calls the merc getter `FUN_6fc72240(game, player, 7)` at 0x4ca34) ends, at 0x4cd04 to 0x4cd25, with `D2Common ordinal 10756 (0x4b180)(item, merc, 0, 0, 0, 0)`. A zero result sends message code 0x54 and aborts; a non-zero result calls the equip routine (0x6fc7cda0, which calls the inner equip with the skip-requirement flag set because the check was already done), then messages 0x55/0x56. So the check is called with the merc as the unit. 0x4b180 handles a monster unit: strength is stat 0, dexterity stat 2, level stat 0xc. Class: for an item whose class code is not 0xff and not 7, if the unit is a monster of class 560 or 561 (Act 5 Barbarian) and the item class code is 4 (Barbarian), it passes; any other monster unit fails; for players it compares the class.
- D2R: the merc swap handler (exe 0x4c3dc0) calls `0x36bc50(item, merc, 0, 0)`. It checks strength, dexterity and level (with an extra adjustment and stat 0x5b), and the class: for a monster unit, if the hireling-row flag read by 0x3af240 (row +0xc) is 0 the class check is skipped (returns 1); otherwise the item class is compared with `equivalentcharclass` (0x3473d0, row +0x8c, default 8 when unset).
- Difference: strength, dexterity and level checks are the same in both builds. The class check differs: 1.09d lets only the Act 5 Barbarian wear Barbarian-only items and no other merc wear any class-restricted item; D2R lets a merc wear items of its `equivalentcharclass` (a Rogue wears Amazon items) and may skip the class check for rows whose +0xc flag is 0. What the +0xc flag is in the data was not read. Not settled: the meaning of that flag, which rows have it 0.
- Fix if the class rule must match: clear `equivalentcharclass` for the Rogue (data), but the Barbarian row must keep `bar` because 1.09d lets that merc wear Barbarian items; the +0xc flag needs checking before the Rogue change is sure. No change to the swap handler is needed for the str/dex/level checks.
- D2RCore.dll: no records for 0x4c3dc0 or 0x3c17b0 / 0x396690. See "D2RCore".

## Rogue / Barbarian skill bonuses

**The 1.09d side is now read. 1.09d gives class-skill bonuses to all four merc types; D2R, with the merged table, gives them to the Rogue and Barbarian and, by the column, not to Acts 2 and 3.**

- 1.09d: the D2Game stat-apply table at 0xee4d0 (24-byte entries: stat, 2, 4, handler, class filter, 0) holds stats 0x53 to 0x57, 0xb3 and 0xb4 (the "+ class skills" stats) with class filters 0 (Amazon), 3, 2, 1, 4, 5, 6 and the handler at 0xb4a60. For a non-player unit that D2Common ordinal 11067 identifies as a mercenary, the handler maps the monster class to a character class: 271 to 0 (Amazon), 359 to 1 (Sorceress), 338 to 3 (Paladin), 560 and 561 to 4 (Barbarian); it applies the bonus when that class equals the stat's class filter (FUN_6fce3bd0, which adds through D2Common 0x653c0). Tab and all-skills stats (0x6b to 0x6d, 0x7e, 0xb5 to 0xbb and 0xbc to 0xc1) use class filter 7 (any) with other handlers. So in 1.09d the Rogue gets Amazon skills, the Act 2 Desert gets Paladin skills, the Act 3 Eastern Sorceror gets Sorceress skills and the Barbarian gets Barbarian skills from items.
- D2R: the skill-level routine (0x340100 to 0x3402bd) adds stats 0x53, 0xbc, 0x61, 0x7e and 0x6b with the class taken from 0x3473d0 (`equivalentcharclass`, default 8) for hirelings. Merged rows: Rogue (271) `ama`, Barbarian (560 and 561) `bar`, Desert (338) and Eastern Sorceror (359) empty, so the default 8 applies.
- Result: Rogue and Barbarian: same in effect (both get class skills). Acts 2 and 3: 1.09d gives the Paladin and Sorceress bonus, D2R does not (if default 8 means none, unconfirmed). The earlier plan to clear `equivalentcharclass` is withdrawn; it would remove the Rogue and Barbarian bonus that 1.09d has.
- Caveats: the argument passed to the class-skill adder is garbled in the decompile, so the class mapping is read from the table of constants and not confirmed from disassembly. The monster ids 271, 338, 359 as Rogue, Desert, Eastern Sorceror are consistent with the merged `hireling.txt` Class column. The meaning of 8 in D2R was not read. Not settled for Acts 2 and 3 until a runtime check.
- Fix if confirmed: set `equivalentcharclass` of the Act 2 rows to the Paladin class and of the Act 3 rows to the Sorceress class (merge write plus `table_gate` statement plus `docs/deviations.md` row). That would also change the class item check above for those mercs (D2R would let them wear Paladin/Sorceress items, 1.09d does not), so the +0xc flag and the check must be read together before choosing; for that reason the Act 2 and 3 rows are not changed on this evidence alone.

## One aura vs several

Data: in the merged `hireling.txt` every Act 2 Desert row (ids 6 to 14 plus the D2R-only 30 to 35, Version 0 and 100) has Skill1 Jab and exactly one aura in Skill2: Prayer, Defiance, Blessed Aim, Thorns, Holy Freeze or Might. Act 1 Rogue rows have Inner Sight plus Fire or Cold Arrow; Act 3 rows have the elemental spells (no aura); Act 5 rows have Bash/Stun or Frenzy/Iron Skin/Taunt. The `monstats` rows for `act2hire`, `act5hire1` and `act5hire2` all carry Skill1 `Jab` with the same sequence; none has an aura skill there. So both the aura and its source are in `hireling.txt` (Skill2 of the Act 2 row), and that is one aura per row.

Code: the place where the merc's aura skill is applied (the monster AI that casts or turns on the Skill2 aura) was not read in either build. Not settled. What the data says is that 1.09d and the merged table agree on one aura per Act 2 row, and no row has a second aura column. The issue's "several auras" claim (1.13d) is not visible in this data.

## Act V dual-wield

Data: the merged table keeps D2R-only Version 100 Barbarian rows, ids 36, 37, 38 (class 560 act5hire1; Frenzy, Iron Skin, Taunt; levels 28 and 58 and 80 for id 36, 58 and 80 for id 37, 80 for id 38), beside 1.09d's ids 24 to 29 (class 561 act5hire2; Bash, Stun). Ids 30 to 35 are D2R-only Desert Mercenary rows (levels 43 and 75; `docs/deviations.md` line 462). Both `act5hire1` and `act5hire2` exist in `monstats` with the same Skill1 `Jab` and sequence, so the monster rows do not differ in skill. The Frenzy skill in `hireling.txt` rows is data; whether the double swing is produced by the skill/animation rows (kept by the merge) or by game code that applies only to monster class 560 was not read. Not settled.

Merge action: ids 30 to 38 are Version 100 only; the 1.09d tables have no such rows, so a faithful 1.09d table drops them. This is a table op, but the deviations file says they are kept on purpose, and dropping the ids 36 to 38 removes class 560 from the hire list only (the monster row stays). Leave as is until the deviation owner decides; if dropped, the rows to remove are `Version=100` with `Id` 30 to 38.

## D2RCore

Searched `D2RCore.dll` (stamp 0x6ab37824) for the five exe rvas. 0x36bc50 and 0x3473d0 each occur once, inside a 24-byte-stride record table ({slot, rva, slot2}, zero on disk, filled at runtime) near file offset 0x6fe868 and 0x6ff2c8; the DLL's code calls those exe functions through the slots (29 call sites for 0x36bc50, 21 for 0x3473d0). So D2RCore uses them, with no sign that it replaces them. 0x3c17b0, 0x396690 and 0x4c3dc0 (and 0x3965d0, 0x396730, 0x3977a0, 0x472b10, 0x159e60) have no record. Limit: a code patch on the bytes of a function would not appear as a record, so "not replaced" is read from the record list only.

## Do they differ (summary)

- Hire level: yes, code.
- Gear check: 1.09d does check; str/dex/level same; class check differs.
- Skill bonus: Rogue/Barbarian same in effect, Acts 2 and 3 probably differ.
- Auras: data agrees (one aura per Act 2 row); code not read.
- Dual-wield: data differs (D2R-only rows); mechanism not read.

## Settled

- The hire-level formulas on both sides and which Version is passed (selector byte).
- The merc equip path in 1.09d and its requirement check, and the D2R check.
- The 1.09d merc class-skill mapping (table and handler read).
- The D2RCore record list for the five exe functions.
- The merged rows for hire level, class, aura skills and the D2R-only rows.

## Not settled

1. Which game mode sets `game[0x106]` to 1 (inferred as classic).
2. Meaning of the hireling row flag +0xc (class check skip in D2R) and the meaning of `equivalentcharclass` 8.
3. The aura application code in both builds.
4. Whether Frenzy's double swing is skill/animation data or code, in D2R and in 1.09d.
5. The class arguments in the 1.09d merc class-skill adder (read from the table, not from clean disassembly).
6. The `docs/deviations.md` gate for `hireling.txt` drops 1.09d columns that D2R lacks (Share, WType1, WType2, Head, Torso, Weapon, Shield); the inventory layout those columns held is not covered here.

## Build plan

| Part | Owner | Work |
| --- | --- | --- |
| Hire level | Plugin (`plugin/09-rules`) | Hook 0x3c17b0 to apply `min(P, row.Level + rand(5))` and pick a random matching row. Game check: hire many times at a fixed level and compare the level distribution (statistical). |
| Gear check | Plugin or data | Str/dex/level already match; only the class check differs. Read the +0xc flag first, then decide between a data change and a hook on 0x36bc50 so that only the Barbarian merc passes Barbarian items. |
| Skill bonus | Data op after a runtime check | Keep Rogue `ama` and Barbarian `bar`; consider Paladin for Act 2 and Sorceress for Act 3 (merge write, `table_gate` statement, `docs/deviations.md` row). |
| Auras | Research first | Read aura application code in both builds; no change expected. |
| Dual-wield | Data/patches op | Decide on dropping Version 100 ids 30 to 38 with the deviation owner after the mechanism is read. |

Blocked by #22 per the issue.

## Runtime test (not run; steps for later)

1. Hire level: at character level 10, 30 and 80, hire the same Act 1 Rogue 30 times each (leave the town and re-enter to refresh). Expected 1.09d: level is `min(P, row.Level + 0..4)`. On an unfixed build the levels cluster near the character's level. Also note the `HiringMaxLevelDifference` value in effect (1 means Version 100).
2. Gear: give a merc an item with strength above the merc's. Expected 1.09d: refused (message 0x54). Give a Rogue an Amazon-only item: expected 1.09d refused, unfixed D2R equips.
3. Skill bonus: equip +2 Amazon skills on a Rogue, +2 Paladin on a Desert, +2 Sorceress on an Eastern Sorceror, +2 Barbarian on a Barbarian; read the skill levels. Expected 1.09d: all four gain the bonus.
4. Auras: hire each Act 2 mercenary and list the auras shown. Expected: one.
5. Dual-wield: open the Act V hire list and note the Barbarian skills offered. Expected 1.09d: Bash and Stun only, no Frenzy; also watch the swing animation of each.
