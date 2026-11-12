# Hireling rules (issue #42)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game, D2Client) and the D2R build 93847 dump (stamp 0x6ab3782c). Addresses are RVAs (address minus module base). The "same" and "differs" verdicts below were read by hand in both builds where both sides are listed; where a side was not read it is marked not settled, not "same".

D2RCore.dll (stamp 0x6ab37824) was not searched for records pointing at the functions named below. The exe functions named here were read directly, but a D2RCore hook that replaces or wraps any of them would not show in this reading. See "Not settled".

## Verdict

| Sub-rule | D2R differs from 1.09d? | Data or code | Status |
| --- | --- | --- | --- |
| Hire level | Yes | Code (formula); the `HiringMaxLevelDifference` column is the data input | Settled |
| Gear requirement check | D2R has it; 1.09d side unverified | Code | Not settled |
| Rogue / Barbarian skill bonuses | Probably (D2R reads `equivalentcharclass`) | Code reads a data column | Not settled |
| One aura vs several | Not read in code | Data (rows) at least | Not settled |
| Act V dual-wield | Data differs (extra Barbarian rows); the double swing itself not read | Data, maybe code | Not settled |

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

Which Version (0 or 100) the game uses at hire time is not determined; the version argument to 0x396690 is non-zero for expansion.

## Gear requirement check

- D2R: the merc item swap handler (exe 0x4c3dc0) calls the requirement check 0x36bc50 with (item, merc, 0, 0). The check covers strength, dexterity, level and class. The client (0x159e60) and server (0x472b10) can-wear checks exist as well.
- 1.09d: the equivalent requirement check exists as D2Common 0x4b180 (ordinal 10756), with D2Game callers 0x120d0, 0x13dc0, 0x14270, 0x14750, 0x15060, 0x15400, 0x18770 and 0x194c0. A path from the mercenary equip handler to it was not found.

Verdict: not settled. The issue (and `classic-109d-vs-d2r.md`) say 1.09d has no check for hirelings; code did not confirm or refute that. If 1.09d truly skips the check for mercs, the fix is a code hook on 0x4c3dc0 (and the client check 0x159e60 so the UI agrees) to skip the 0x36bc50 call. If it does not skip it, the rule is "same" and the deviation row goes.

## Rogue / Barbarian skill bonuses

- D2R: the skill-level routine (code around 0x340100 to 0x3402bd) adds the class-skill bonus (stat 0x53), tab bonus (0xbc) and similar stats for a hireling, with the class taken from the getter 0x3473d0 (`equivalentcharclass`, hireling record +0x8c, default 8). The merged table sets Rogue to the Amazon class and Barbarian to the Barbarian class, and Acts 2 and 3 empty.
- 1.09d: the merc stats set-up (D2Game 0x2a5a0) has no class bonus. The routine that adds item skill bonuses for a merc was not found.

Verdict: probably differs, since D2R reads a column 1.09d has no equivalent of and the merged table keeps D2R's values. Not settled, because the 1.09d side was not located. Data fix if confirmed: clear `equivalentcharclass` (merge write, no code), which drops the class bonus; whether the default 8 then means "none" in D2R's routine needs a runtime check.

## One aura vs several

The merged `hireling.txt` rows hold one aura per Act 2 row, as 1.09d rows do. Neither build's aura code was read here. Not settled. The "multiple auras" note in the issue (1.13d) most likely means the skill columns on the row; if D2R rows carry extra aura columns that the merge fills only from 1.09d, the data side is already 1.09d's.

## Act V dual-wield

Data differs. The merged table keeps D2R-only Version 100 Barbarian rows (ids 36 to 38, class 560 act5hire1: Frenzy, Iron Skin, Taunt, levels 28, 58, 80) beside 1.09d's ids 24 to 29 (class 561 act5hire2: Bash, Stun). Frenzy is the dual-wield skill, so D2R offers a Barbarian that 1.09d does not. D2R-only Desert Mercenary ids 30 to 35 (levels 43, 75) are also kept (`docs/deviations.md` line 462). Whether the double swing is code or animation data was not read. Not settled.

The data part is a table op: remove the D2R-only rows from the hire list. Their `Version`, ids and the effect on the row count shown in the hire UI need checking, since the deviations file says they are kept on purpose.

## Do they differ (summary)

Hire level: yes, code. Gear check, skill bonus, auras, dual-wield: not shown either way by code alone, though the merged data already carries D2R-only values for the last two.

## Settled

- The hire-level formulas on both sides (above).
- The D2R requirement check path and the `equivalentcharclass` skill bonus path.
- The merged data for hire level, class and the D2R-only Barbarian rows.

## Not settled

1. 1.09d merc equip path (does a requirement check run for mercs?). Searched D2Game callers of 0x4b180 without finding the merc handler.
2. 1.09d routine for skill bonus on mercs.
3. Aura and dual-wield code in both builds.
4. D2RCore.dll records pointing at the functions named (0x3c17b0, 0x396690, 0x36bc50, 0x4c3dc0, 0x3473d0).
5. Which hireling `Version` the game selects at hire.
6. The `docs/deviations.md` gate for `hireling.txt` drops 1.09d columns that D2R lacks (Share, WType1, WType2, Head, Torso, Weapon, Shield); the inventory layout those columns held is not covered here.

## Build plan

| Part | Owner | Work |
| --- | --- | --- |
| Hire level | Plugin (`plugin/09-rules`) | Hook 0x3c17b0 to apply `min(P, row.Level + rand(5))` and pick a random matching row. Game check: hire many times at a fixed level and compare the level distribution (statistical). |
| Gear check | Plugin, after research item 1 | Skip the 0x36bc50 call in 0x4c3dc0 and the client check if 1.09d skips it. |
| Skill bonus | Data/patches op, after item 2 | Clear `equivalentcharclass` in the merge (`merge/merge_109d.py`, plus a matching `merge/table_gate.py` statement and a `docs/deviations.md` row). |
| Auras | Data, after item 3 | Compare row columns; no code change expected. |
| Dual-wield | Data/patches op | Drop the D2R-only Barbarian and Desert rows if the deviation owner agrees. |

Blocked by #22 per the issue.

## Runtime test (not run; steps for later)

1. Hire level: at character level 10, 30 and 80, hire the same Act 1 Rogue 30 times each (leave the town and re-enter to refresh). Expected 1.09d: level is `min(P, row.Level + 0..4)`. On an unfixed build the levels cluster near the character's level.
2. Gear: give a merc a Hellforge-grade item whose strength is above the merc's. Expected 1.09d (if the claim holds): equips anyway. Unfixed D2R refuses.
3. Skill bonus: equip +2 Amazon skills on a Rogue, a Barbarian and a Desert merc; read the skill levels in the merc panel. Expected 1.09d: no class-based bonus (unconfirmed).
4. Auras: hire each Act 2 mercenary and list the auras shown. Expected 1.09d: one.
5. Dual-wield: open the Act V hire list and note the Barbarian skills offered. Expected 1.09d: Bash and Stun only, no Frenzy.
