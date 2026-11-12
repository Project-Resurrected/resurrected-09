# Lower Resist and Conviction against immune monsters (issue #33)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Game, D2Common) and the D2R build 93847 dump (stamp 0x6ab3782c, D2RLoader dump). The 1.09d side was read by hand to the instruction. The D2R side was read to the helper level; its formula is a tentative reading (see "Not settled").

## Verdict

**The issue text is wrong about 1.09d.** Lower Resist and Conviction do not have "full effect and break immunity" in 1.09d. The curse and aura code adds the resist reduction to a monster only if that monster's current total for that resist is below 100. On a monster at 100 or more (immune) they do nothing at all, per stat. They cannot break immunity. The same holds for the -% enemy resist item stats (they have no effect in 1.09d, and Facets and skillers do not exist) and for Cold Mastery (#34).

**D2R is different.** Lower Resist (state `lowerresist`, 61) and Conviction (states `conviction` 28 and `convicted` 29) have `sunderfull` blank in states.txt. The data guide says that reapplies negative resist stats at 1/5 efficiency when an immunity has been broken. So D2R lets these effects count against an immune monster at a reduced rate. That does not match 1.09d (zero).

**Fix: code, not data.** No states.txt value reproduces "no effect on immune". Setting `sunderfull` = 1 on rows 61, 28 and 29 gives full effect, which is further from 1.09d, not nearer. A match needs a patch in the D2R resist helper (plan below). The patch is a candidate only; it needs the runtime test before it is built.

**Shared function with #34.** Both issues run through D2R `FUN_1404523e0` (RVA 0x4523e0) and its helpers `FUN_14044f6d0` (negative stats, this issue) and `FUN_14044f8b0` (pierce, #34). In 1.09d it is `FUN_6fcae350` (D2Game, resist chart loop). Issue #34 should own the hook (the pierce path is the larger change and the one D2R documents); #33 adds its bytes to the same `plugin/09-rules` part once #34 lands. If #33 lands first, it owns the part and #34 extends it.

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
- The effect is data-driven. The D2R srvdo functions (index 30 at 0x55c840, index 66 at 0x5630e0) read skills.txt and apply the statlist through generic area code (callbacks `FUN_14055a7e0`, `FUN_1405616f0`, `FUN_140561280`). Neither contains a "skip if immune" test; the 1.09d per-stat < 100 check is not there. The callbacks themselves were not read.
- states.txt (both `excel/` and `excel/base/`) has new columns `sunderfull` and `sunder-res-reduce`. `sunderfull` = 1 on amplifydamage (9), terror (56), decrepify (60). `sunder-res-reduce` = 1 on coldmastery (73). `lowerresist` (61), `conviction` (28), `convicted` (29) have both blank.
- Item stats: itemstatcost has `item_pierce_cold/fire/ltng/pois` (305 to 308), `passive_*_pierce` (333 to 336, 358, 366) and `item_pierce_*_immunity` (187 to 193). The Rainbow Facets carry `pierce-fire/cold/ltng/pois` 3 to 5 in uniqueitems.txt. These are read through the pierce path (`FUN_14044f8b0`, #34).
- Resist function: `FUN_1404523e0(ctx, row, flag)` (RVA 0x4523e0). It calls `FUN_14044f6d0` and `FUN_14044f8b0`, then applies the 50/75 cap with 95 ceiling (0x4524a5, 0x4524d0, 0x4524dd; #26's `dr_cap` patches 0x4524d0) and the -100 floor.
- `FUN_14044f6d0` (negative stats of the defender): splits the defender's negative entries into R14 (entries with a state id, defender base resist >= 100, and the state record's byte +0x15 ANDed with global `0x141d996d4` non-zero; read as the `sunderfull` states) and R15 (all other negatives). If the sum passes 95 it computes EBP = max(95, raw - attacker pierce stat) and subtracts `mult * R14 + R15`, where mult is 5 when EBP < 100 and 1 otherwise (disassembly 0x14044f826 to 0x14044f850). So `sunderfull` states get five times the rate of the others, which matches the guide's "1/5 unless sunderfull".
- `FUN_14044f8b0` (positive pierce): for the attacker's pierce stat, entries from states with the byte +0x15 flag `0x141d996d8` (`sunder-res-reduce`) are added at value/5 (multiply by 0x66666667, shift) when the defender's base is >= 100, else in full. Cold Mastery is the user (#34).
- Callers of 0x4523e0: none found in the dump (no E8/E9 hit and no pointer). D2RCore.dll holds a table of exe RVAs (24-byte stride near file offset 0x70f348) that includes 0x4523e0, so it reaches this function through D2RCore. Not settled.

## Do they differ

| Item | 1.09d | D2R | Differ |
|---|---|---|---|
| Lower Resist on a monster at resist 100 or more | no effect (skipped per stat) | applied at 1/5 rate through `FUN_14044f6d0` (tentative) | yes |
| Conviction on a monster at 100 or more | no effect (skipped per stat) | applied at 1/5 rate (tentative) | yes |
| Can break immunity | no | yes, by D2R's design (immunity is "broken" when the sum goes below 100) | yes |
| Lower Resist stats | fire, light, cold, poison, magic | fire, light, cold, poison | yes (magic resist) |
| Conviction fire/light/cold amount | 30 + 5 per level, no cap | `min(ln34, 150)` | not settled whether ln34 is the same formula |
| Players and mercenaries | always apply | not read | not settled |
| Item -% enemy resist (pierce) | no effect | active, via pierce path | yes; owned by #34 |
| Cold Mastery on immune | no (below 100 only) | yes, at 1/5 | yes; owned by #34 |

## Fix

No data value reproduces "no effect on immune". Rejected: `sunderfull` = 1 on rows 61, 28 and 29 of states.txt (full effect, wrong direction); clearing `aurastat2` to `aurastat4` (breaks non-immune monsters).

Code patch plan (candidate, not settled), a `plugin/09-rules` part named e.g. `resist_apply.cpp`, in the pattern of `dr_cap.cpp` (PatchBytes behind stamp 0x6ab3782c checks):

- Site: RVA 0x44f84d, in `FUN_14044f6d0`, the `SUB EBP,R15D` after the multiplier. Expected bytes `41 2b ef`; patched `90 90 90`. This removes the non-`sunderfull` negative entries (curses, Lower Resist, Conviction) when the defender's resist sum is above 95.
- Risk: R15 also holds negative entries with state id 0 (equipment, not a state), so those would stop counting too. In 1.09d such entries do count. A narrower patch would have to test the state id and the defender-is-monster flag; the exact bytes are not worked out.
- The same function family is where #34 would change the 1/5 factor in `FUN_14044f8b0` (the `IMUL ... 0x66666667` path, around 0x14044f935). Keep both edits in one part.
- Install must also confirm 0x4523e0 is really reached in the game (see runtime test); the `dr_cap` game check proves code bytes only.

## Settled

- 1.09d Lower Resist and Conviction skip any stat whose current total is 100 or more (monsters only). Read in `FUN_6fceab20` and `FUN_6fcf2480`.
- 1.09d item pierce stats exist in itemstatcost but nothing reads them; Facets and skillers are absent.
- 1.09d Cold Mastery does not apply to a monster at 100 or more.
- 1.09d Conviction lowers fire, light, cold and armor only; Lower Resist lowers fire, light, cold, poison and magic.
- D2R states 61, 28 and 29 have `sunderfull` blank; states 9, 56, 60 have it set; state 73 has `sunder-res-reduce` set.
- D2R skills.txt data for both skills (above).
- The shared functions: D2R 0x4523e0 with 0x44f6d0 and 0x44f8b0; 1.09d 0x6fcae350.

## Not settled

- The exact D2R formula: which entries land in R14 and R15, and what the row +0x10 and +0x14 stats are. The reading of `FUN_14044f6d0` above is tentative. The row table was not located.
- That globals `0x141d996d4` and `0x141d996d8` are the `sunderfull` and `sunder-res-reduce` masks, and that state record byte +0x15 holds those bits. Inferred from use and from the data guide.
- Whether D2R actually lets Lower Resist or Conviction lower an immune monster's damage taken, and by how much. The 1/5 is the guide's wording, not measured.
- Which stat the Rainbow Facet `pierce-*` properties set in D2R (305 to 308 or 333 to 336).
- How D2RCore reaches 0x4523e0, and so whether a patch there takes effect.
- Players and mercenaries on D2R, the Conviction `ln34` formula, and the D2R magic-resist omission in Lower Resist.
- The D2R area callbacks were not read.

## Runtime test

Needs a game slot; not run here. Build 93847, Hell, a character with Lower Resist (or a Paladin with Conviction), a fixed-damage fire source, one fire-immune monster (any Hell monster with fire resist 100 or more) and one non-immune of the same class.

1. Hit the immune monster with a fixed fire hit (a stable-damage weapon with fire damage, or a Fire Wall tick) and record the damage over 10 hits. Expect near zero.
2. Curse it with Lower Resist level 20 (and, separately, stand in Conviction level 20). Repeat 10 hits. Any non-zero damage proves the D2R "applies on immune" path; compare with 1/5 of the nominal reduction (Lower Resist at level 20 is 70 percent, so about 14 points).
3. Repeat with a Facet-equipped character (pierce 3 to 5) to see the pierce path for #34.
4. Repeat on the non-immune monster as a control.
5. After the patch is built: repeat steps 1 and 2. Expected: zero damage in both, and an unchanged control. Also confirm Amplify Damage still breaks physical immunity (the `sunderfull` states).
