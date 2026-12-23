# Treasure classes of guest monsters (issue #46)

Research only. Nothing was built and the game was not run. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Game, D2Common) and the D2R build 93847 dump (stamp 0x6ab3782c, image base 0x140000000, RVAs below). D2RCore.dll (stamp 0x6ab37824) was read from disk with a PE disassembler. The merged tables were checked by running the merge into a scratch directory.

## Verdict

**1.09d picks a monster's treasure class straight from monstats and never recomputes it.** The drop function reads the TC name column for the monster's type (normal, champion, unique or minion, superunique) and the game difficulty. The TC record lookup (`Ordinal_10659`) takes only the TC id. There is no level input and no upgrade, so a guest monster (a monster placed in an area above its own level, as in Nightmare and Hell) drops from the same TC as at home.

**D2R 1.10+ adds a level-based upgrade, and it is data-driven.** After the base TC is chosen, D2R's TC lookup (`FUN_140397290`, RVA 0x397290) is given the monster's level. treasureclassex rows carry a `group` and a `level`. Within a group the lookup walks forward to the last row whose `level` is at or below the monster's level. So a monster with a raised level moves up the chain ("Act 1 H2H A" to "Act 1 (N) H2H A" to "Act 1 (H) H2H A").

**The difference is code-gated data, and the repo already switches it off.** The upgrade is skipped when the monster's monstats `noRatio` flag (mask 0x04 at record +0x3c) or `boss` flag (mask 0x40) is set, unless the monster has state 189 (desecrated, Terror Zone). The 09-rules part `monlevel` (#59, `plugin/09-rules/monster_level.cpp`) sets `noRatio` on every record of every monstats table, and Terror Zones are cut by `patches/24-d2r-only-content.json`. So #46's rule ("TC is not recomputed at the guest's level") already holds whenever `monlevel` is installed. **No new plugin code is needed.** What is missing is a deviations row, a game check, and the decision on an optional data-only backstop (see Fix).

## 1.09d: how the TC is picked

| Step | Function (D2Game base 0x6fc30000, D2Common 0x6fd40000) | What it does |
|---|---|---|
| Monster drop | `FUN_6fc5b8f0` (0x2b8f0, Monster.cpp) | Gets the monstats record (`Ordinal_10582`) and the game difficulty (game+0x6d). |
| TC choice | same function | Superunique: `Ordinal_10668(id)+0xd8+diff*4`. Champion (`FUN_6fc617d0`, reads +0xc): record +0x30c + diff*0x10. Unique (`FUN_6fc61810`, reads +0x10, the unique flag): record +(diff+0x31)*0x10. A minion carries its own flag at +0x14 (`FUN_6fc61820`), which this function never reads, so a minion takes the regular column. Otherwise: record +0x308 + diff*0x10. |
| Wrapper | `FUN_6fc4fea0` (0x1fea0) | Calls `Ordinal_10659(tc)`, then the drop `FUN_6fc4f250` (0x1f250, Items.cpp). |
| TC record | `Ordinal_10659` (D2Common 0x1e1d0) | `base + id*0x28` with a bounds check. No level argument. Record stride 0x28 (0x150 in D2R). |
| Item level | `FUN_6fc4e5d0` (0x1e5d0) | For a monster (unit type 1): stat 0xc (level), clamped to 1..99. |
| Monster level | `FUN_6fc59710` (0x29710) | Sets stat 0xc from the monstats byte at +0x1c4+diff (Level, Level(N), Level(H)). No area-level adjustment for regular monsters. |

`FUN_6fc637f0` (0x337f0) sets stat 0xc from the area level (`Ordinal_11247`) only for monster ids 0x146 to 0x171, and no caller was found. The object and chest TC path `FUN_6fc6df80` (0x3df80, `Ordinal_10660(diff, act, tier)`) is unrelated. The treasureclassex file in 1.09d has no `group` or `level` column. 1.09d never selects the monstats Quest TC in the monster drop.

## D2R 3.3 (93847): how the TC is picked

| Step | Function (RVA) | What it does |
|---|---|---|
| Death handler | 0x4479a0 (MonsterMode.cpp) and wrapper 0x446e80 | Reach the monster drop. |
| Monster drop | `FUN_140447b80` (0x447b80) | Base TC id from `FUN_143e2b45a(game, monster, difficulty, desecrated)` (call at 0x447c81). That is a `jmp [0x143e2aa60]`; the pointer holds D2RCore RVA 0x40e7a0, a Herald (Terror Zone) TC override. Then the quest override: if monstats +0xf0 is set, +0xc6+diff*0x10 is non-zero, there is a killer player, and that player lacks the quest (`FUN_140325c50`), the TC becomes the monstats Quest TC. |
| TC step | `FUN_140441300` (0x441300) | Calls `FUN_140397290(dataFlag, tcId, level)`, then the TC drop `FUN_1404404f0` (0x4404f0, "Spawn From %d"). |
| TC record | `FUN_140397290` (0x397290) | Stride 0x150. ushort +0 is `group`, ushort +2 is `level`. With level above 0 and group non-zero it walks forward through consecutive rows of the same group and returns the last whose level is at or below the argument. It never moves backward. |
| Level argument | in 0x441300 | The monster's stat 0xc (plus a `FUN_140542ea0` bonus when monster type flags 0x200|0x400 is set), only for unit type 1. **Zero (no upgrade) when** game byte `game+0x106 == 1`, **or** difficulty `game+0x104 == 0`, **or** no monstats record, **or** monstats byte +0x3c has mask 4 (`noRatio`) or 0x40 (`boss`) — in each case unless the unit has state 0xbd (189, desecrated; `FUN_1403af200`). |
| Nested picks | 0x4404f0 at 0x4408e8 and 0x440d36 | Call the TC lookup with level 0, so nested TCs get no upgrade. |
| Monster level | `FUN_140543b50` (0x543b50) | Expansion, difficulty above 0, neither `noRatio` nor `boss`: the area level (`FUN_140508f80`). Otherwise the monstats Level at +0xfc+diff*2. Desecrated: `FUN_140508da0`. |
| Item level | `FUN_14043e8a0` (0x43e8a0) | Stat 0xc for a monster, same as 1.09d. |
| Base TC pick | D2RCore 0x40e7a0, then `FUN_140447070` (0x447070) | The D2RCore body is plain code on disk. If a Herald override entry applies (looked up through a table getter, slot 0x702068, that was not identified), it returns a TC id from that entry at +0xcc, +0xdc or +0xec by difficulty (log: "A Herald replacement treasure-class source had no terrorized unique entry for the current difficulty."). When no override applies it calls D2R's own pick through slot 0x707e18, which D2RCore's table fills with RVA 0x447070 (value at 0x707e20). For a unit with type flag 0x200 whose monstats record has the boss bit (+0x3c mask 0x40), it also calls 0x447070 (second call, 0x40e958). 0x447070(game, unit, difficulty, desecrated) takes no level: superunique record (+0x2e/+0x30), else by unit type flags 0x200 (+0xce), 4 champion (+0xc2), 8 unique (+0xc4), otherwise regular (+0xc0); the desecrated columns (+0xc8, +0xca, +0xcc) only when `desecrated` is set. A minion (1.09d flag +0x14) has no branch and takes the regular column. |

The gate is duplicated in `FUN_14043df20` (0x43df20). Other users of the TC lookup: the TestTreasure console command (0x40b730, calls 0x441300), the PlrMsgCheats cheat command (0x415310, calls both 0x441300 and 0x43df20) and the chest and object TC `FUN_1405930b0` (0x5930b0, tier by area level). The monstats flag bits (loader `FUN_14039db30`, 0x39db30) are isSpawn 0, isMelee 1, noRatio 2, openDoors 3, SetBoss 4, BossXfer 5, boss 6, primeevil 7.

## Do they differ

| Point | 1.09d | D2R 3.3 | Differs |
|---|---|---|---|
| Source of the base TC | monstats column by type and difficulty | same columns (0x447070, no level input), reached through a D2RCore Herald override that calls 0x447070 when no override applies, plus a quest-TC override and a flag-0x200 column | yes for the quest override and the 0x200 column; otherwise same, except the open point on minions below |
| Level input to the TC lookup | none | monster level | yes |
| Upgrade within a `group` | none (no columns) | forward walk to the last row at or below the level | yes |
| Minion TC | regular column (flag +0x14 is not read) | regular column (no minion branch) | same; review evidence ([PR #173 review](https://github.com/Project-Resurrected/resurrected-09/pull/173#issuecomment-6825883202)): D2R never sets flag 8 on a minion, so a minion cannot reach the unique column |
| Upgrade for nested TCs | none | none (level 0) | same |
| Monster level of a guest | monstats Level by difficulty | area level in Nightmare and Hell, unless `noRatio` or `boss` | yes; owned by #59 |
| Item level | monster stat 0xc | monster stat 0xc | same |
| Upgrade skipped for | always | `noRatio`, `boss`, Normal, game byte 1; not for desecrated | yes |

## Data or code

The mechanism is code, but every input to it is data, and the repo already controls those inputs.

- **Merged tables keep D2R's `group` and `level`.** The merge run (scratch) gives 1358 treasureclassex rows; 946 carry a group, and 657 of those are named in the 1.09d tables. 2931 cells in the 1.09d monstats TC columns name a TC that carries a group. Example: skeleton1 uses "Act 1 H2H A" (group 7, level 0); "Act 1 (N) H2H A" is group 7, level 38; "Act 1 (H) H2H A" is group 7, level 63. The "ActN Equip A/B/C" chain is group 1, levels 0 to 85. Without a gate, a Hell skeleton at level 63 or more would be moved to the Hell row of its chain.
- **The gate flag is already set.** `plugin/09-rules/monster_level.cpp` (part `monlevel`, `plugin.cpp` line 95, off-switch word `monlevel`) sets `noRatio` on every monstats record of every table and re-sets it on the monster's own record before each init (wrap of 0x543120). With `noRatio` set, 0x441300 passes level 0, so the TC is the one monstats names. That is the 1.09d result.
- **Desecrated is the only bypass**, and Terror Zones are cut (`patches/24-d2r-only-content.json`, desecratedzones.json), so state 189 is not set in play.
- **docs/differences.md** has no row for the TC upgrade. The only TC rows are the treasureclassex gate and essence rows (lines 443, 444, 509, 514). The #59 row (line 94, "Monster level in Nightmare and Hell (D2R)") says the tables alone keep the area level; the same is true here: the tables alone keep the upgrade.

## Fix

**Plugin: none.** #46 is a side effect of #59. Keep the dependency explicit.

**Docs (owner: whoever lands the next deviations change).** Add a deviations row: "Treasure class upgrade by monster level (D2R)": 1.09d never recomputes the TC; D2R does, via `group`/`level`; held off by `monlevel` (`noRatio`) and by cutting Terror Zones; without `monlevel` the upgrade is active. `monlevel` leaves the gate off in four cases: the off-switch word `monlevel`; the monster-init hook bytes at 0x543120 differ (FAILED, hook not installed); any of the six element-store byte checks in 0x3a26c0 fails (FAILED, "noRatio is not set, nothing changed"); and, for a short time, before the monstats tables load (noRatio is set at install, or at the first monster init if no table appears in 120 s). Say all four in the text. Or extend the #59 row. Cross-reference the tables-alone note.

**Optional data backstop (patches op, not proven safe).** A `set` op that clears `group` (or `level`) on every treasureclassex row would make the rule hold without the plugin and in a desecrated zone. Not recommended until every reader of those columns is known: the TC lookup 0x397290 is the only one found, but readers were not enumerated. If it is done, it should not clear the columns on rows the game reads for other purposes.

**Quest TC override (separate, not in #46's scope).** D2R switches to the monstats Quest TC for monsters with +0xf0 set when the killer lacks the quest. 1.09d has no such path. If the monstats Quest TC columns are populated in the merge, this may need its own check; it is not a guest-monster matter.

## Not settled

- Whether D2RCore detours 0x4479a0 or other drop functions at runtime. The D2RCore table lists 0x447070 (0x707e20), 0x543b50 (0x707f28), 0x4479a0 (0x707e80) and others, and the call at 0x447c81 is the D2RCore detour of the base pick, so that part is settled. It has no entry for 0x447b80, 0x4404f0, 0x441300, 0x397290, 0x43e8a0 or 0x3af200. D2RCore also detours the monster level function 0x543b50, which this doc reads from the dump; any D2RCore change to it is not read. The 0x40e7a0 body was read through the first return path only.
- Other readers of treasureclassex `group` and `level`. Only the TC lookup was found.
- What `game+0x106 == 1` selects. `game+0x106` is the data-set selector (the first argument of every table getter: 0x976e0, 0x397290, 0x300a90), not a game-type byte. Which data set is 1 was not read; the level is 0 for it, so if the mod runs on that set the upgrade is off there anyway.
- What monster type flags 0x200|0x400 and the `FUN_140542ea0` bonus are (a level bonus added when the flag is set).
- Whether 1.09d adjusts a guest's level anywhere else. None was found.
- Whether the `monlevel` part is on in every shipped configuration, and whether its report line reads "on" in every run (see game check step 0).
- Minions: settled. 1.09d sends only the unique flag (+0x10) to the unique TC; minions keep the regular column, and 0x447070 has no minion branch either. The review evidence ([PR #173 review](https://github.com/Project-Resurrected/resurrected-09/pull/173#issuecomment-6825883202)): D2R never sets flag 8 on a minion.

## Runtime test (needs a game slot; not run)

Build 93847, Hell, a character able to run console commands (`testtreasure mon=<id>,num=<count>` and `treasureroller mon=<id>,rol=<rolls>,ech=<echo>`, see the toolkit's cheat-commands).

0. Read the `monlevel` report line in the plugin log and require "on". "FAILED" (hook bytes or an element store differ) means no `noRatio` was set and the upgrade is live, so steps 1 to 3 must not be run as a pass.
1. With `monlevel` on: run `treasureroller` over a monster whose TC sits in a group (skeleton1, "Act 1 (H) H2H A" chain) for a few thousand rolls. Record which TC names are hit. Expect only the monstats TC and its children, never a later row of the same group.
2. Repeat with `monlevel` off (word `monlevel` in the off-switch). Expect the later row of the group to appear for a monster whose level is at or above its `level`. That proves the upgrade is live and that step 1 is the plugin's doing.
3. Repeat on a boss (`boss` flag) and on a Normal difficulty monster as controls: no upgrade either way.
4. Confirm a Terror Zone cannot be entered (state 189 never set).
5. If the data backstop is built: repeat step 2 with `monlevel` off; expect no upgrade.
