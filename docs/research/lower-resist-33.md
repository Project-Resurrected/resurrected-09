# Lower Resist and Conviction against immune monsters (issue #33)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Game, D2Common) and the D2R build 93847 dump (stamp 0x6ab3782c, D2RLoader dump). The 1.09d side was read by hand to the instruction. The D2R side was re-read in fix cycle 1 on a private copy of the D2R project (decompile and disassembly of every function named below).

## Verdict

**The issue text is wrong about 1.09d.** Lower Resist and Conviction do not have "full effect and break immunity" in 1.09d. The curse and aura code adds the resist reduction to a monster only if that monster's current total for that resist is below 100. On a monster at 100 or more (immune) they do nothing at all, per stat. They cannot break immunity. The same holds for the -% enemy resist item stats (they have no effect in 1.09d, and Facets and skillers do not exist) and for Cold Mastery (#34).

**D2R is different.** When the curse or aura lands, D2R's `FUN_14055bfb0` (RVA 0x55bfb0) stores 1/5 of a negative resist value instead of skipping the stat. It tests the target's **base** resist (at or above 100), not the current total as 1.09d does, and it truncates the division. So D2R lets these effects count against an immune monster at a reduced rate, and a curse can break the immunity (base 110 under Conviction level 20 ends at 85). That does not match 1.09d (zero). The issue's premise is wrong in both directions: 1.09d does not break immunity, and 1.09d also skips a monster whose base is under 100 but whose total is 100 or more, where D2R applies the curse in full.

**Fix: a code patch in the exe plus two data cells.** No states.txt value reproduces "no effect on immune" (`sunderfull` is not read on this path). The immune rule needs a patch at `FUN_14055bfb0` (plan below; candidate only, bytes not worked out, runtime test first). Two smaller differences are data and go through the merge's `SKILL_CELLS`: Conviction's 150 cap and Lower Resist's missing magic resist (see Fix).

**Ownership.** #33's fix is at apply time (`FUN_14055bfb0`, RVA 0x55bfb0) and is independent of #34. It is not in the 0x4523e0 / 0x44f6d0 / 0x44f8b0 family. #34 keeps `FUN_14044f8b0` (pierce, Cold Mastery `sunder-res-reduce`); the sunder path in `FUN_14044f6d0` has no 1.09d counterpart (no sunder charms there). 1.09d's `FUN_6fcae350` (resist chart loop) matters to #34 only (the Cold Mastery gate). There is no shared hook and no ordering between the two issues.

## 1.09d: how reductions reach a monster

- Damage function: `FUN_6fcae350` (D2Game, SUnitDmg). ECX = damage struct, EDX = attacker, first stack arg = defender. A 12-row chart at 0x6fd03858, 36 bytes per row, gives per damage type: damage field offset, resist stat, max-resist stat, reduction index, minimum, flag. Fire 0x27/0x28, light 0x29/0x2a, cold 0x2b/0x2c, magic 0x25/0x26, physical 0x24. The row has no pierce stat.
- Per row: the defender's total resist is a plain sum over his stat lists (Ordinal_10519, no clamp). Players and mercenaries then take the difficulty penalty and the max-resist cap (min(75 + max stat, 95)). Monsters are not capped at 95. The value is clamped to [-100, 100] and damage = (100 - resist) * damage / 100.
- Cold only: if the total is above 0, the attacker is a player or monster, the attacker has state 0x49 (coldmastery), and (total < 100 or the defender is a player), the total is cut by the Cold Mastery percent. Not applied to monsters at 100 or more. That is #34's "do not apply" side.
- Lower Resist (skill 91): srvdo `FUN_6fceaae0` runs the area-curse function `FUN_6fcee8a0` with callback `FUN_6fceab20`. The callback validates the target (`FUN_6fce8c90`), computes -Ordinal_11036(level, 0x5b) (interpolation of Param5 = 25 and Param6 = 70), creates a state-0x3d (61) statlist (`FUN_6fcebf30`) and adds the negative value to stats 0x29, 0x2b, 0x2d, 0x27 and 0x25 (light, cold, poison, fire, magic). Each stat is added only if the target's current total of that stat is below 100, or the target is a player, or a mercenary.
- Conviction (skill 123): srvdo `FUN_6fcf23f0` runs the area affect with callback `FUN_6fcf2480` and creates a state-0x1c aura for 200 frames. The callback creates a state-0x1d (convicted) statlist, adds stat 0xab (skill armor percent) = -Ordinal_11036(level, 0x7b) (Param5 40 / Param6 100), and adds -Ordinal_10997(0x7b, level) = -(30 + 5 * (level - 1)) to fire 0x27, light 0x29 and cold 0x2b. Same per-stat condition as Lower Resist (current total below 100, or player, or mercenary). No poison or magic reduction. The decompiler printed a bogus -167 constant; the disassembly at 0x6fcf2480 shows the value comes from Ordinal_10997.
- Order: each stat is checked against the total at that moment, so an earlier curse that lowered a resist below 100 lets a later one apply. A monster at 100 or more is skipped for every stat that is still at 100 or more.
- Item pierce stats: itemstatcost has `item_pierce_cold/fire/ltng/pois` (IDs 305 to 308, no save bits) and properties `pierce-cold/fire/ltng/pois`. No unique, rune or gem in the 1.09d tables uses them, and D2Game's damage function reads no stat 305 to 308 (no pierce column in the chart; a scan of D2Game for those values found only unrelated constants). Facets and skillers do not exist. Net: item -% enemy resist has no effect in 1.09d.

## D2R build 93847: how reductions reach a monster

- Data. skills.txt row `Lower Resist`: srvdofunc 30, aurafilter 3, auratargetstate `lowerresist`, aurastat1 to 4 = fireresist, lightresist, coldresist, poisonresist, each with calc `-dm56`. Param1 7, Param3 500, Param4 50, Param5 25, Param6 70. No magic resist (1.09d also lowers magic, stat 0x25).
- skills.txt row `Conviction`: srvdofunc 66, aurafilter 42371, aurastate and auratargetstate `conviction`, aurastat1 = skill_armor_percent `-dm56`, aurastat2 to 4 = fireresist, coldresist, lightresist with calc `-min(ln34,150)`. The 150 cap is new; 1.09d has none in what was read.
- The effect is data-driven up to the stat values. The D2R srvdo functions (index 30 at 0x55c840, index 66 at 0x5630e0) read skills.txt and apply the statlist through generic area code (callbacks `FUN_14055a7e0`, `FUN_1405616f0`, `FUN_140561280`). The 1.09d per-stat "< 100" test is not in those callbacks; the scaling is in the shared helper below.
- states.txt (both `excel/` and `excel/base/`) has new columns `sunderfull` and `sunder-res-reduce`. `sunderfull` = 1 on amplifydamage (9), terror (56), decrepify (60). `sunder-res-reduce` = 1 on coldmastery (73). `lowerresist` (61), `conviction` (28), `convicted` (29) have both blank.
- Item stats: itemstatcost has `item_pierce_cold/fire/ltng/pois` (305 to 308), `passive_*_pierce` (333 to 336, 358, 366) and `item_pierce_*_immunity` (187 to 193). The Rainbow Facets carry `pierce-fire/cold/ltng/pois` 3 to 5 in uniqueitems.txt. These are read through the pierce path (`FUN_14044f8b0`, #34).
- **The 1/5 site: `FUN_14055bfb0(attacker, target, stat, value)` (RVA 0x55bfb0).** Read in disassembly and decompile:
  ```c
  if (FUN_140092a10() == 0) {   // FUN_140092a10 is "return 0": the branch always runs
    switch (stat) { case 0x24: case 0x25: case 0x27: case 0x29: case 0x2b: case 0x2d:
      if (value < 1 && unittype(target) != 0 /* not a player, FUN_14034b9d0 */
          && FUN_1403af240(target) == 0 /* monster-record field at +0xc is zero */
          && FUN_1402f48c0(target, stat, 0) >= 100)   // BASE resist
        return value / 5;   // IMUL by 0x66666667, truncating toward zero
    } }
  return value;
  ```
  So the 1/5 is applied when the stat is written into the statlist, to negative values only, on non-player, non-hireling targets whose **base** resist is 100 or more. `FUN_1402f48c0` is the base getter and `FUN_1402f5020` the total: `FUN_14044f8b0` asserts `total == base + sum of the statlist entries` for the same unit and stat. Covered stats: 0x24 physical, 0x25 magic, 0x27 fire, 0x29 light, 0x2b cold, 0x2d poison. `FUN_1403af240` returns a field (+0xc) of the monster record; I did not trace which record flag that is (the review names it the hireling test), so the hireling part is the review's reading.
  - Callers (disassembly): `FUN_14055a7e0` (Lower Resist's callback) at 0x55a86b and 0x55aae5; the paladin aura stat code `FUN_1405616f0` at 0x561b5b; `FUN_14051e4b0` at 0x51e5b6 and 0x51e66f (a generic skill-record stat path: stat id from record +0x74 and more at +0x76 onward; which skills reach it was not traced); `FUN_14055ac40` at 0x55ae15 (SkillNec.cpp, another statlist applier; skills not traced).
  - In `FUN_14055a7e0` the first call (0x55a86b) is a gate: a zero result makes the callback return 0 before it does anything else. A patch that returns 0 therefore skips the whole target for that first stat, not just one stat. The second call (0x55aae5, in the loop over the remaining stats) only skips that stat.
  - At damage time `FUN_1404523e0` reads the total, with the stored 1/5 included. Nothing on the curse path undoes the 1/5.
- Resist function: `FUN_1404523e0(ctx, row, flag)` (RVA 0x4523e0). It calls `FUN_14044f6d0` and `FUN_14044f8b0`, then applies the 50/75 cap with 95 ceiling (0x4524a5, 0x4524d0, 0x4524dd; #26's `dr_cap` patches 0x4524d0) and the -100 floor.
- `FUN_14044f6d0` is the **Sunder Charm path**, not the curse path. It returns the incoming total unchanged unless all three hold: `row+0x14 != -1`, `ctx+0x24 != 0`, and the attacker has the `row+0x14` stat (read through `FUN_1402f5020` at 0x44f718; zero returns early). Then it splits the defender's negative statlist entries into R14 (entries with a state id, defender base resist >= 100, and the state record's byte +0x15 ANDed with global `0x141d996d4` non-zero; read as the `sunderfull` states) and R15 (all other negatives), computes `EBP = max(95, raw - attacker stat)` and subtracts `mult * R14 + R15`, where mult is 5 when EBP < 100 and 1 otherwise (0x44f826 to 0x44f84d). So a `sunderfull` state under a sunder stat gets its stored 1/5 restored to full effect, and all other negatives count at 1x. With no sunder stat on the attacker this function does nothing to Lower Resist or Conviction.
- `FUN_14044f8b0` (positive pierce): for the attacker's pierce stat, entries from states with the byte +0x15 flag `0x141d996d8` (`sunder-res-reduce`) are added at value/5 (multiply by 0x66666667, shift) when the defender's base is >= 100, else in full. Cold Mastery is the user (#34).
- Pointers to 0x4523e0: the exe holds two aligned data words with that value, at 0x142125db0 and 0x142125dc0. Both are `.rdata` unwind entries (`RUNTIME_FUNCTION` pairs 0x4523e0 / 0x452417), not callers. No direct `E8` or `E9` caller was found. D2RCore.dll holds 0x4523e0 at file offset 0x70f378, in a list of 24-byte entries (an RVA followed by 20 zero bytes); 0x70f348 in that list is the 0x581bd0 entry. 0x55bfb0 is **not** in D2RCore's list (searched the file) and is reached by direct calls inside the exe. Whether D2RCore detours 0x4523e0 is a #34 / #26 question, not this one.

## Do they differ

| Item | 1.09d | D2R | Differ |
|---|---|---|---|
| Lower Resist on a monster at resist 100 or more | no effect (skipped per stat) | stored at 1/5 (truncated) by `FUN_14055bfb0` when the monster's **base** is 100 or more | yes |
| Conviction on a monster at 100 or more | no effect (skipped per stat) | stored at 1/5 when base is 100 or more (level 20: -25 per stat) | yes |
| Can break immunity | no | yes: base 110 with Conviction level 20 ends at 85 | yes |
| Monster whose base is under 100 but whose total is 100 or more (resist aura or enchant) | skipped (1.09d tests the total) | full effect (D2R tests base, so no 1/5) | yes |
| Lower Resist stats | fire, light, cold, poison, magic | fire, light, cold, poison | yes (magic resist) |
| Conviction fire/light/cold amount | 30 + 5 per level, no cap | `min(ln34, 150)`; `ln34` is 1.09d's formula (Param3 + (level - 1) * Param4), so only the cap differs, from level 25 up | yes (cap) |
| Players and mercenaries | always apply | exempt from the 1/5 too (the test is on non-player targets), so full effect | same |
| Hirelings | exempt (the five hireling classes only; golems, Valkyries and other pets are gated) | exempt from the 1/5 (record field read by `FUN_1403af240`) | same (1.09d half per the review) |
| Item -% enemy resist (pierce) | no effect | active, via pierce path | yes; owned by #34 |
| Cold Mastery on immune | no (below 100 only) | yes, at 1/5 | yes; owned by #34 |

## Fix

No states.txt value reproduces "no effect on immune". Rejected: `sunderfull` = 1 on rows 61, 28 and 29 of states.txt (not read on the curse path, and it only matters under a sunder stat); clearing `aurastat2` to `aurastat4` (breaks non-immune monsters); NOPing 0x44f84d in `FUN_14044f6d0` (that code is only reached with a sunder stat, so it does nothing for this issue).

**Code patch (candidate, not settled, bytes not worked out).** The site is `FUN_14055bfb0` at RVA 0x55bfb0, in the exe. To match 1.09d it must:
- return 0 instead of `value / 5` (at 0x55c01c to 0x55c02a); and
- test the target's current **total** (`FUN_1402f5020`, instead of the base getter `FUN_1402f48c0` called at 0x55c012).

The function has other callers and covers stats 0x24 and 0x25 (physical, magic) as well as the elemental four: `FUN_14051e4b0` (0x51e5b6, 0x51e66f), `FUN_14055ac40` (0x55ae15), Conviction's `FUN_1405616f0` (0x561b5b) and Lower Resist's `FUN_14055a7e0` (0x55a86b, 0x55aae5). A blanket patch changes all of them. It needs a filter (by caller or by skill), or the 1.09d counterparts of those callers must be read first; that has not been done. The first call in `FUN_14055a7e0` also uses a zero result as "skip this target", which differs from skipping one stat. 0x55bfb0 is not in D2RCore's list, so the patch belongs in the exe (a `plugin/09-rules` part in the pattern of `dr_cap.cpp`, PatchBytes behind stamp 0x6ab3782c checks), not in D2RCore. It is independent of #34 and of the 0x4523e0 family.

**Data part (merge `SKILL_CELLS` in `merge/table_gate.py`).** The merged `skills.txt` takes `aurastatcalc` from D2R and the Params from 1.09d. Two cells differ from 1.09d and are not covered by the patch:
- Conviction: `aurastatcalc2` to `aurastatcalc4` (fire, cold, light) are `-min(ln34,150)`. Set them to `-ln34` to drop the 150 cap (1.09d has none; the cap only bites from level 25).
- Lower Resist: the merged row lowers fire, light, cold and poison only (`-dm56` each). Add a fifth aurastat `magicresist` with `aurastatcalc5` `-dm56` (1.09d lowers stat 0x25 too).

Both go in as new `SKILL_CELLS` entries, stated the way the Valkyrie's `aurastat` cells are.

## Settled

- 1.09d Lower Resist and Conviction skip any stat whose current total is 100 or more (monsters only). Read in `FUN_6fceab20` and `FUN_6fcf2480`.
- 1.09d item pierce stats exist in itemstatcost but nothing reads them; Facets and skillers are absent.
- 1.09d Cold Mastery does not apply to a monster at 100 or more.
- 1.09d Conviction lowers fire, light, cold and armor only; Lower Resist lowers fire, light, cold, poison and magic.
- D2R applies the 1/5 in `FUN_14055bfb0` (RVA 0x55bfb0), at apply time, for stats 0x24, 0x25, 0x27, 0x29, 0x2b and 0x2d, negative values, non-player targets, base resist at or above 100; truncating division.
- `FUN_14044f6d0` is the Sunder Charm path (needs the attacker's `row+0x14` stat); it is not the curse path.
- D2R states 61, 28 and 29 have `sunderfull` blank; states 9, 56, 60 have it set; state 73 has `sunder-res-reduce` set.
- D2R skills.txt data for both skills (above); `ln34` is 1.09d's formula and the cap is the only difference.
- The two pointers to 0x4523e0 in the exe are `.rdata` unwind entries; D2RCore.dll lists 0x4523e0 at file offset 0x70f378 and does not list 0x55bfb0.

## Not settled

- Which skills reach `FUN_14051e4b0` and `FUN_14055ac40`, and what their 1.09d counterparts do (needed for the patch filter).
- The exact patch bytes, and what skipping the target at the first call in `FUN_14055a7e0` does.
- Which record field `FUN_1403af240` returns (taken as the hireling test from the review). Players are exempt by the unit-type test, which is read.
- The meaning of the row table in `FUN_14044f6d0` (+0x10 and +0x14 stats), and that globals `0x141d996d4` and `0x141d996d8` are the `sunderfull` and `sunder-res-reduce` masks. Inferred from use and from the data guide; not on #33's path.
- Which stat the Rainbow Facet `pierce-*` properties set in D2R (305 to 308 or 333 to 336) (#34).
- Whether D2RCore detours 0x4523e0 (#34 and #26).
- The 1.09d hireling classes (271, 338, 359, 560, 561) and the "current total" reading of Ordinal 10519 come from the PR review, which read them by hand; this write-up re-read the 1.09d callbacks, not those ordinals.

## Runtime test

Needs a game slot; not run here. Build 93847, Hell, a character with Lower Resist (or a Paladin with Conviction), a fixed-damage fire source, one fire-immune monster (any Hell monster with fire resist 100 or more) and one non-immune of the same class.

1. Hit the immune monster with a fixed fire hit (a stable-damage weapon with fire damage, or a Fire Wall tick) and record the damage over 10 hits. Expect near zero.
2. Curse it with Lower Resist level 20 (and, separately, stand in Conviction level 20). Repeat 10 hits. Any non-zero damage proves the D2R "applies on immune" path; compare with 1/5 of the nominal reduction (Lower Resist at level 20 is 62 points, so 12 after truncation; Conviction at level 20 is 125, so 25). Also run one monster whose base resist is under 100 but whose total is 100 or more: expect full effect in D2R and none in 1.09d.
3. Repeat with a Facet-equipped character (pierce 3 to 5) to see the pierce path for #34.
4. Repeat on the non-immune monster as a control.
5. After the patch is built: repeat steps 1 and 2. Expected: zero damage in both, and an unchanged control. Also confirm that skills reaching 0x55bfb0 through the other callers (for example Amplify Damage on physical immunity) still behave as before; that checks the filter.
