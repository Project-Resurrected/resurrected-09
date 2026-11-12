# Reduce Target Defense and Ignore Target Defense on bosses (issue #35)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Game, D2Common) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`, base 0x140000000). Helper scripts only dumped code. The branches below were read by hand from the decompile and the disassembly. The 1.09d table values were read from the 1.09d MPQs.

## Verdict

**Code, not data. The issue's description of 1.09d is wrong, and the stat id in it is wrong.**

The issue says "1.09d: flat; ITD works on bosses. D2R 3.3: percentage, halved on bosses; ITD ignored by SuperUniques, act bosses and hirelings". What the code does:

- 1.09d ITD is **ignored** by every monster with the "umbrella" flag at monster data `+0x10` (champions, uniques, super uniques, promoted monsters, act and quest bosses). It works on plain monsters, minions and pets/hirelings.
- 1.09d "-% Target Defense" is a **percentage**, not flat, and has **no boss, player or pet distinction at all**.
- D2R ITD is ignored by Unique (8), Super Unique (2), the monstats boss flag and pets/hirelings. It works on champions and minions.
- D2R "-% Target Defense" removes a percentage, **halved** on bosses (boss flag), Super Uniques, pets/hirelings and players. It ignores values of 0 or less.

Stat ids (the mod's `merge/ids-itemstatcost.tsv`, D2R's `itemstatcost.txt` and the 1.09d `itemstatcost` all agree):

| Stat | Name | Property | Text |
|---|---|---|---|
| 115 (0x73) | `item_ignoretargetac` | `ignore-ac` | Ignore Target Defense |
| 116 (0x74) | `item_fractionaltargetac` | `reduce-ac` | -#% Target Defense |
| 120 | `item_damagetargetac` | `dmg-ac` | -# to Monster Defense Per Hit |

The issue names "stat 33 / item_armor_percent". Stat 33 is `armorclass_vs_hth` and 16 is `item_armor_percent`; neither is involved. The stat is 116.

Both sites live in the **exe**, not D2RCore.dll (details under "Where it lives").

## 1.09d

Function `FUN_6fcb0510` in D2Game (RVA 0x80510; fastcall, ECX attacker, EDX defender, one stack argument, the missile flag). It is the to-hit roll: defense, attack rating, `AR*100/(AR+DR)`, the `2*alvl/(alvl+dlvl)` scaling, clamp 5..95, then the roll.

1. Defense `EBX` = unit defense (D2Common Ordinal 10431, which adds dexterity/4 and the percent stats) plus stat 0x20 or 0x21.
2. `0x80579`: `MOV EAX,[ESI]; TEST; JNZ 0x6fcb0649`. Only a **player** attacker (type 0) falls through. A monster attacker (hirelings and pets are type 1) goes to `0x6fcb0649`, which reads only stat 0x13 and 0x77. So neither ITD nor the reduction applies to a monster attacker in 1.09d.
3. ITD, `0x80587`..`0x805a8`:
   ```
   PUSH 0x73 ; PUSH ESI ; CALL GetUnitStat          ; attacker stat 115
   TEST EAX,EAX ; JZ skip
   CMP [EBP],1  ; JNZ skip                          ; defender must be a monster
   MOV EAX,[EBP+0x70] ; MOV ECX,[EAX+8] ; CALL 0x6fc61810
   TEST EAX,EAX ; JNZ skip                          ; umbrella flag set: ITD refused
   XOR EBX,EBX                                      ; defense = 0
   ```
   `0x6fc61810` is `if ecx == 0 return 0; return [ecx+0x10]`. This is the same `+0x10` umbrella flag as the crushing blow boss test (see `docs/deviations.md`, the crushing blow boss row, and `plugin/09-rules/crushing_blow.cpp`). Minions (`+0x14`) are not in it. A player defender fails the `[EBP]==1` test, so its defense stays.
4. Reduce defense, `0x805aa`..`0x805cc`: if stat 116 is non-zero, `EBX = stat * EBX / 100` (`IMUL`, then the `0x51eb851f` divide-by-100 sequence). There is no monster or boss test. So the stat is the fraction of defense that **remains**; the 1.09d data stores 50 for "-50%", which leaves 50%.
5. Negative result, `0x80678`..`0x8068c`: if `EBX < 0` then `EDI -= EBX` (attack rating gains the magnitude) and `EBX = 0`. A negative stat 116 therefore acts like ITD on **any** target, bosses included, and gives attack rating. The gain is added after the AR percent step (`0x80660`..`0x80676`).

GetUnitStat (Ordinal 10520, RVA 0x67fd0) sums the stat over the stat list chain, so stat 116 from several items adds before the multiply. Two -50% items give 100, so 100% remains, which is no reduction at all. Not settled whether this is intended; it is what the code does.

## D2R 3.3

To-hit function `FUN_14044ba60` (RVA 0x44ba60, `D2Game\src\Unit\SUnitDmg.cpp`). For a player attacker it calls `FUN_1404503c0(attacker, defender, int* ar, uint* defense)` (RVA 0x4503c0), and that helper holds both effects. Predicates (same ones `crushing_blow.cpp` uses): `0x34b9d0` unit type, `0x38e870(monster, mask)` type flags (Super 2, Champion 4, Unique 8, Minion 0x10), `0x3aeff0(0, monster)` monstats boss flag, `0x3af240` pet or hireling.

- ITD (stat 0x73): `defense = 0` only if the defender is a monster **and** `!TypeQuery(10)` (not Super, not Unique) **and** `!bossFlag` **and** `!pet`.
- Reduce defense (stat 0x74): `v = stat`. If `v < 1` nothing happens. `v /= 2` if the defender is a player, or a monster with the boss flag, or Super type, or a pet. Then `v` is clamped to 0..100 and `defense -= defense * v / 100`. Here `v` is the fraction **removed**.
- Then stats 0x7b and 0x7c are added to attack rating for demons and undead (same as 1.09d's stats 0x7b/0x7c; not compared line by line).

Prologue bytes of `0x4503c0`: `48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 57 41 56 41 57 48 83 ec 20 ...`.

## Treatment by target

| Target | 1.09d ITD | D2R ITD | 1.09d -% | D2R -% |
|---|---|---|---|---|
| Plain monster | works | works | stat% remains | stat% removed |
| Minion (0x10 only) | works | works | same as plain | same as plain |
| Champion (4) | **refused** | works | full | full |
| Unique (8) | **refused** | refused | full | full unless boss flag or Super |
| Super Unique (2) | refused | refused | full | halved |
| Act and quest boss (umbrella by class, boss flag in D2R) | refused | refused | full | halved |
| Boss class mismatches from `RuleForClass` (284-288, 366, 402, 540-542 boss; 333, 543, 546-550, 559, 570 not) | follows the 1.09d umbrella | follows the D2R boss flag | no distinction | follows the D2R boss flag |
| Pet or hireling as target | works | refused | full | halved |
| Player as target | no effect | no effect | full | halved |
| Attacker is a monster, pet or hireling | not applied | not applied | not applied | not applied |

Both builds apply the effects to a player attacker only (D2R guards the call with the unit type check at `0x44ba60`; 1.09d with the `[ESI]` test above). Not settled: the D2R guard was read from the decompile only, not the disassembly.

## Differences and fixes

1. **ITD on champions: 1.09d refuses, D2R allows.** Code.
2. **ITD on pets/hirelings as targets: 1.09d allows, D2R refuses.** Code. Only reachable through a player attacker, i.e. PvP-style cases with a hireling target; low value, but it falls out of the same rewrite.
3. **ITD on Unique, Super, boss-flag classes:** both refuse, but through different sets. 1.09d refuses every umbrella monster; D2R refuses on `Super|Unique`, the boss flag and pet. The boss-flag differences already settled for the crushing blow (class rule table) apply here too.
4. **-% on bosses, Super Uniques, pets, players:** 1.09d full, D2R halved. Code.
5. **-% formula direction:** 1.09d `remain = stat%`, D2R `removed = stat%`. The same at 50 (all the 1.09d items with this stat use 50), but different for any other value.
6. **Negative stat 116 (Eth Rune, `gems.txt` weapon mod, -25):** 1.09d zeroes defense and adds attack rating; D2R ignores it (`v < 1`). Code.
7. **Stacking:** 1.09d sums to a remaining fraction, so two -50% leave 100%; D2R clamps `v` to 100 and removes up to everything. Code.

Data: no table change fixes any of these. The 1.09d property rows come through the merge unchanged, so D2R receives 50 and -25. Not settled: the exact merged D2R rows for `reduce-ac` (assumed to carry the 1.09d values because `merge/merge_109d.py` builds them from the 1.09d tables).

## Fix plan (a `plugin/09-rules` part)

Replace `FUN_1404503c0` (exe RVA 0x4503c0) with a hook that has the signature `void(void* attacker, void* defender, int* ar, uint32_t* defense)`. The plugin API hooks the game image, and this function is in the exe, so no hand-made D2RCore hook is needed (`crushing_blow.cpp` needs one only because its sink is in D2RCore). The hook should:

1. ITD: `if stat115 != 0 && type(defender)==1 && !umbrella(defender)` then `*defense = 0`, with `umbrella = (TypeQuery(defender, Super|Champion|Unique) != 0) || BossFlagFor(RuleForClass(classId), monstatsFlag)`, i.e. the crushing-blow boss definition (`BossTypeFlags` plus the class rule). Drop the pet test.
2. Reduce: `if stat116 != 0`, `*defense = stat116 * *defense / 100` in signed 64-bit arithmetic, with no halving and no monster test. If the result is negative, `*ar -= result` and `*defense = 0`.
3. Copy the stat 0x7b and 0x7c demon and undead lines unchanged.

Not settled before building:

- The AR-gain ordering. In 1.09d the gain is added after the AR percent step. Where D2R's caller applies AR percent is not read yet, so the Eth rune gain may be slightly off even after the hook. The effect is small (25% of the target's defense, in AR).
- Whether the umbrella flag of 1.09d is exactly `Super|Champion|Unique` plus promoted monsters. The crushing-blow research settled the boss set, and this reuses it, but the ITD refusal was read only from the single flag test above.
- Whether D2RCore.dll or the loader patches `0x4503c0` or `0x44ba60`. The dump shows ordinary code at both, and a byte scan of D2RCore.dll for the two RVAs found no reference (the one hit is inside unrelated data). The dump may have been taken before the loader patched the image, so a runtime check of the first bytes is still advised.
- Stat 120 (`dmg-ac`, "-# to Monster Defense Per Hit"; the 1.09d values are -10 to -100): its per-hit handling was not read in either build.
- Other readers of stats 115 and 116 beyond the to-hit function (skills, the monster-attacks-player path). Both builds gate the to-hit effects on a player attacker; no other reader was found, but a full cross-reference of the stats was not completed.

## Where it lives

The exe: `FUN_1404503c0` and its caller `FUN_14044ba60`. The stat getter `FUN_1402f5c60` is a trampoline (`jmp [0x143e2a220]`) provided by the loader, not by D2RCore's crushing blow code. D2RCore.dll is not involved so far (see above for the remaining doubt).

## Runtime test (needed before building; not run)

Spawn commands are in `docs/research/test-spawns.md`. Aim: a hit rate that is far from the 5%..95% clamp, so a change in defense shows.

1. Make a character whose attack rating gives a hit rate near 50% against the target, using `hit% = AR/(AR+DR) * 2*alvl/(alvl+dlvl)` with the clamp. Note the target's defense from the monstats row (class, difficulty and level).
2. For each target, swing at least 200 times (a stationary target, no minions around: `cheat nominions 1`) with each of four loadouts: none, one ITD item, one -50% item, one -50% item plus another -50% item. Count hits.
   - Plain monster: `cheat mspawn <class>,1`.
   - Champion: `cheat champions` then a plain class.
   - Unique: `cheat monster player unique:<row>`.
   - Super Unique or act boss: for example `cheat monster player !284` (a boss-flag class) and one of 333, 543, 546 (not boss) to confirm the class rule.
3. Expected 1.09d: ITD raises the hit rate on plain monsters only; the champion and unique rows stay at the baseline. -50% raises it on every target by the same amount; two -50% items change nothing. Expected D2R (before the fix): ITD also works on champions; -50% is half as strong on bosses and Super Uniques; two -50% items are stronger than one.
4. With the trace word `mltrace` on, check whether the log shows the defense or the hit roll; if it does, one swing per case is enough. Not settled whether it does.
5. Eth Rune: socket it in a weapon and repeat on a plain monster. 1.09d: hit rate rises (defense 0). D2R before the fix: no change.

This pass ran no game slots.
