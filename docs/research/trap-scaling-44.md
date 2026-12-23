# Assassin trap scaling (issue #44)

Answers the research half of [#44](https://github.com/Project-Resurrected/resurrected-09/issues/44) ("1.09d scaling" against D2R's "traps use +% elemental skill damage"). Static read in Ghidra only (private copies of the 1.09d projects and of the D2R dump, stamp `0x6ab3782c`); nothing was run in game. Where a link was not read to the bottom it says **not settled**. 1.09d addresses are virtual addresses (D2Game base `0x6fc30000`, D2Common base `0x6fd40000`); D2R addresses are RVAs. Names: D2R "Fire Trauma" is 1.09d Fire Blast (skill 251), "Shock Field" is Shock Web (256), "Inferno Sentry" is Wake of Inferno (272). The summon level, hit points and defense of the sentries are the existing `docs/differences.md` rows for skills 261, 262, 271, 272 and 276 (owner decision #53) and are not repeated here.

## Verdict

**Settled: D2R adds the owner's +% elemental skill damage to the sentries, 1.09d does not, and the merged build currently has the D2R behaviour. It is a data difference, one set of cells.**

- D2R copies the summoning skill's `passivestat`/`passivecalc` list onto each sentry when it is created (generic code, `0x55ef80`). Charged Bolt Sentry, Lightning Sentry, Wake of Fire Sentry, Inferno Sentry and Death Sentry carry `passive_ltng_mastery` / `passive_fire_mastery` (stats 330 / 329) there, so the sentry holds the owner's value, and the missile damage code multiplies the sentry's missile damage by `100 + that stat`. That is the "+% elemental skill damage" of the D2R note.
- 1.09d has no such stat or step. Trap damage is the skill row's `EMin`/`EMax` with its level brackets, shifted by `HitShift`, plus the creator's flat elemental damage stats. It reads no stat 329-332.
- The merge keeps D2R's `passivestat`/`passivecalc` cells on those five rows (checked against `merge_109d.py` output: the cells are identical to D2R's), and the two stats stay D2R's rows (`merge/placeholders-109d.tsv` lines 317-318). So today a merged-build sentry whose owner has stat 329 or 330 does more damage than a 1.09d one.
- Blank those cells (the Valkyrie rows already do the same in `merge/merge_109d.py`, `VALKYRIE_CELLS`) and the difference is gone without any plugin code. How often the stat reaches an Assassin in the merged build is the first "not settled" item.
- The other D2R scaling on traps is the synergy (`EDmgSymPerCalc`, e.g. Fire Trauma gets +% per level of the other traps). The merge already blanks it everywhere because 1.09d has none (`docs/differences.md`, the line that says 1.09d has no synergies). No new row needed for that.

## 1.09d: how a trap damages

1. Cast. Each sentry skill is a summon: thin wrappers (`0x6fcd7710`, `0x6fcd7460`, `0x6fcd7790`, `0x6fcdb3d0`, `0x6fcdb440`) call the one summon creator `0x6fcd74d0`. It copies the owner's level (stat 0xc) to the sentry, sets its life stats 6 and 7 to skill level times one D2Common constant and its defense (stat 0x1f) the same way, then gives the sentry its monster attack skill with `0x6fceebb0(unit, skill, level, 0)`. Fire Blast and Shock Web (`0x6fcd7390`, `0x6fcd73c0`) are direct ground missiles by the player.
2. Missile. The sentry's attack skills (`sentrychargedbolt` 495, `sentryspikeonground` 497, wake of destruction 517/518, inferno sentry 523/524, `sentrylightningbolt` 526; Fire Blast `bomb on ground` 386, Shock Web `shock field on ground` 389) fire missiles whose `Skill` column points back at the player's trap row. The missile rows themselves hold no damage.
3. Damage. D2Common `0x6fdabc20` (asserts on `hUnit`, `ptMissStats`, `ptSkill`) builds the damage struct. If the missile record's `Skill` is 0 it uses the missile's own columns; otherwise it reads the skill row: shift, `SrcDam`, the level terms, element type, `EMin`/`EMax` and `ELen`, with the level terms from `0x6fda3fc0`, `0x6fda4040`, `0x6fda40c0`. Result is `(level term + min) << shift` plus source damage. It then adds the creator's flat stats 0x30-0x3b (the elemental min and max from items), 0x146, 0x3c, 0x3e and 0x13b-0x13d. There is no synergy term and no read of 329-332 anywhere in that function.

Merged rows (1.09d absolute values), e.g. Charged Bolt Sentry `ltng 2/14`, brackets 3/4/6, shift 7; Lightning Sentry `10/20`, brackets 5/7/10, shift 8; Inferno Sentry `fire 20/50`, brackets 18/22/28, shift 4; Death Sentry `ltng 20/30`, shift 8; Wake of Fire Sentry `fire 5/10`, shift 8; Fire Trauma `fire 6/8`, shift 7; Shock Field `ltng 10/12`, shift 7. `SrcDam` 0, `EDmgSymPerCalc` blank.

## D2R build 93847: how a trap damages

1. Cast. Sentries go through skill function 45 (`0x5714e0`, SkillNec.cpp) to the summon creator `0x56e6a0`. Afterwards `0x55fb50` sets the sentry level (stat 0xc = min(owner level, max(1, 3*owner level/4 + skill level))) and its life and defense stats from a table, and `0x55ef80` does three things from the skill row: (a) for each of 14 `passivestat`/`passivecalc` pairs it evaluates the calc in the **owner's** context (`0x3b5160`) and writes the value onto the sentry (`0x2f34f0`); (b) adds the `sumskill1-6` skills at their calc level; (c) the `petmax` calc.
2. Missile. The missile create `0x5371a0` calls the D2Common damage builder `0x3bf9b0` with the creator unit. For a record with a `Skill` it calls the elemental getters `0x3387d0` (min) and `0x338340` (max) with flag 1. These compute `(level calc + EMin) << HitShift`, add the `EDmgSymPerCalc` synergy (`0x3b5160`), and with flag 1 and a creator, multiply by `100 + 0x337f40(creator, element)`. `0x337f40` maps element fire/ltng/magic/cold/poison to stat 329/330/357/331/332 (others 0). Then `0x3c08a0` adds the creator's flat stats 0x30-0x3b and applies the same mastery again by element.
3. The creator of a sentry missile is the sentry, not the player, which is why step 1(a) matters: it is the only way the sentry holds the owner's stat 329/330. Fire Trauma and Shock Field are player-created, so the player's own stat is read directly.
4. Hit side `0x45bc40` -> `0x465d60` (MissMode.cpp) builds from the missile's own stats 0x30-0x3b plus the mastery helper `0x465b40`.

D2R data (shipped `skills.txt`): all five sentry rows carry the `passivestat` list above (`item_pierce_*`, `passive_*_pierce`, `passive_*_mastery`) and `EDmgSymPerCalc` synergies; Fire Trauma and Shock Field carry the synergies but no `passivestat`.

## Do they differ

| Item | 1.09d | D2R | Differ |
|---|---|---|---|
| Base trap damage | skill row `EMin`/`EMax`, level brackets, `HitShift`, via D2Common `0x6fdabc20` | same columns, getters `0x3387d0`/`0x338340`, builder `0x3bf9b0` | Same shape; D2R's numbers differ (data, already merged as 1.09d's) |
| Synergy | none | `EDmgSymPerCalc` through `0x3b5160` | Differs; blanked by the merge, no work |
| Owner's +% elemental skill damage (stats 329-332) | not read anywhere in the damage path | multiplier in `0x3387d0`/`0x338340`/`0x3c08a0` via `0x337f40` | **Differs** |
| How the sentry gets the owner's stat | not done | `0x55ef80` copies `passivestat`/`passivecalc` onto the pet | **Differs**, driven by data cells |
| Pierce on sentry missiles (`passive_*_pierce`, `item_pierce_*`) | none | same copy mechanism, other cells | Differs; belongs with #33/#34, flagged below |
| Fire Trauma / Shock Field with owner's stat | not read | player's own stat read by the same getters | **Differs**, only if the player has the stat |
| Sentry level, life, defense | owner level; life and defense from skill level | 3/4 owner level formula; table | Differs; existing deviation rows (#53) |
| Flat item elemental damage added to trap hits | creator stats 0x30-0x3b | same stats, same addition | Same |

## Fix

Owner: **data patch** in `merge/merge_109d.py`; no plugin part for the damage itself.

1. Blank `passivestat*`/`passivecalc*` on skill rows 261, 262, 271, 272 and 276 (the mastery pairs at minimum; the pierce pairs ride the same copy and should go with them unless #33/#34 decide otherwise, so blank the whole list on those rows and record it once). This mirrors `VALKYRIE_CELLS` and needs the same `table_gate.py` cell statement, tests, and one `docs/differences.md` row. Result: the sentries carry nothing from the owner and their missiles are 1.09d's `EMin`/`EMax` plus the creator's flat stats.
2. No change to `0x55ef80`, `0x3bf9b0` or the mastery getters. They stay generic and unreached by these rows.
3. Stats 329-332 themselves stay as D2R rows (placeholders file). Whether to stop the player from ever holding them is #34 (Cold Mastery and pierce) and the D2R-only item affixes; see "Not settled".
4. If, after the data fix, a runtime test still shows owner-scaled sentry damage, the remaining path is the player's stat via Fire Trauma / Shock Field (owner-created) and the stat getter thunk; the fix then becomes a code patch in `0x337f40` returning 0 for the creator's stat for these skills. Not needed on the evidence read.

## Settled

- 1.09d `0x6fdabc20` builds trap damage from the skill row and the creator's flat stats; no 329-332 read, no synergy term.
- D2R mastery reaches a sentry only through the `passivestat` copy in `0x55ef80` (the sentry is the missile creator); the getters then apply it.
- The merged `skills.txt` keeps D2R's `passivestat`/`passivecalc` cells on all five sentry rows, identical to the shipped D2R file, so the merged build has the D2R behaviour. `EDmgSymPerCalc` is blank and the `sumsk2-5calc` cells are 0 in the merged rows.
- No existing `docs/differences.md` row covers the passive cells on the sentries; this is new.

## Not settled

- How often an Assassin holds stat 329/330 in the merged build. Sources found in the merged tables: properties `extra-fire` / `extra-ltng` used by uniqueitems rows Rainbow Facet, Ars Al'Diablolos, Guardian's Thunder, Defender's Fire and runeword row `Runeword173`. I did not check which of those rows are enabled or reachable, nor whether 1.09d's own Rainbow Facet has the same property (the merged prop columns are D2R's where 1.09d has no column). If none is reachable, the live difference for an Assassin is zero today and the data fix is hygiene.
- 1.09d's Sorceress Fire/Lightning Mastery: how it is applied in the 1.09d damage path. The merged `skills.txt` gives them `passive_fire_mastery` / `passive_ltng_mastery` like D2R. Out of scope for traps but it decides whether a player-cast Fire Trauma / Shock Field should keep any mastery (see #34).
- The 1.09d missile create function and the creator and level it passes into `0x6fdabc20` (candidate `0x6fc52a00` decompiled, not read). The flat-stat source being the sentry rather than the player is inferred, not read.
- The D2R stat getter `0x2f5020` is a thunk (`jmp [0x143e2a218]`); where it lands, and whether D2RCore.dll (stamp `0x6ab37824`) hooks it or any of `0x55ef80`, `0x3bf9b0`, `0x337f40`, `0x3387d0`, `0x338340`, `0x437d00`, was not traced. D2RCore was not searched for records pointing at these.
- Other callers of `0x337f40` (`0x338a80`, `0x338c10`, `0x28f1b0`) and the `0x3b5160` calc evaluator were not read.
- Pierce cells on the sentry rows: left to #33/#34.

## Blade Sentinel (issue #192)

Skill 257 (`summon bladecreeper`, `pettype assassintrap`) uses skill function 44 (srvdo `0x56f370`, D2R dump stamp `0x6ab3782c`, read with capstone). It reaches the same owner-to-pet copy as the sentries. `0x56f370` checks the skill record (`0x97790`), the target (`0x433800`, `0x432b70`), then calls the shared summon creator `0x56e6a0` at `0x56f455` with the same argument layout as the sentries' function 45 (`0x5714e0`, call at `0x571565`): caller, owner, then on the stack the skill record, skill id, skill level and a count. `0x56e6a0` calls `0x55fb50` at `0x56e989` and `0x55ef80` at `0x56e9b0` for every pet it creates, with no test on the skill. `0x55ef80` then runs its 14-slot loop over the skill record's stat ids (record `+0xba`) and calcs (`+0xd8`), evaluating each calc in the owner's context (`0x3b5160`) and writing the value onto the pet (`0x2f34f0`, `0x438570`). So the creeper holds the owner's `tohit`, `item_pierce_*_immunity`, `passive_*_mastery` and `passive_*_pierce` values, and 1.09d has no such step and no passive columns. The merge blanks all 14 pairs on row 257 (`SENTRY_CELLS`); the gate states them. The masteries probably do nothing on a physical creeper (`0x337f40` maps that element to 0, see above), but `tohit` and the physical-immunity pierce differ from 1.09d, so the whole list goes. Not run in game: like the sentries the difference is latent.

## Runtime test

Written, not run. Use a build with the data fix and one without (or toggle the cells), same character, same target.

1. Create a Level 30 Assassin with Charged Bolt Sentry at 10 and no other trap points. Use a target with no lightning resist (training dummy-like, e.g. a Normal Act 1 zombie) and the debug option to read the missile hit values.
2. Equip an item that gives +% Lightning Skill Damage (spawn Guardian's Thunder via the item spawn command in `docs/research/test-spawns.md`, or a runeword with `extra-ltng`). Record stat 330 on the character (`/stat` or the stat panel).
3. Cast the sentry at a wall, let it fire 20 bolts, record min, max and average damage per bolt. Repeat with the item removed before the cast (the stat is a snapshot at cast, so unequipping after does nothing).
4. Expected before the fix: with the item the average is about (100 + value)% of without. Expected after the fix: the two averages are equal, and equal to the 1.09d number for skill level 10.
5. Repeat with Wake of Fire Sentry and fire (`extra-fire`), Inferno Sentry, Lightning Sentry and Death Sentry (both elements). Add Fire Trauma and Shock Field with the item to answer the player-cast question in "Not settled".
6. Confirm no change to sentry life, defense or level versus the current merged build, and that a 1.09d client with the same skill level shows the same average with the item removed.
