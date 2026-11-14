# Were-form attack frames and speed (issue #31)

Research only. Nothing was built and no game was run. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`; D2RCore 0x6ab37824). Both `animdata.d2` files were parsed. Every address below was re-read in this pass; every "same" was read by the author, and where the evidence was thin the verdict is "differs" or "not settled". The `State1`..`State3` recode problem is #188 and is only referenced. The helper `0x34a5eb`, `0x568f40` and `0x56ac00` are Whirlwind's (kept deviation, owner decision #53) and are not part of this issue.

This revision replaces an earlier thin draft. Corrections to that draft: the 430/431 class codes were swapped (430 is code `40`, Wolf; 431 is code `TG`, Bear); the double count is in 1.09d, not D2R; and the D2R 250 cap does exist on the were-form path (it is the cap handed over from #30).

Corrections after review (fix cycle 1): the rate omitted the player's base attack rate of 100 (stat 0x44), the werebear was given the werewolf's bonus, the parity step scaled the wrong term, and the tables, cap section and runtime predictions are redone on that basis. The tick convention is floor (`frames*256/speed`); the in-game count may be one higher (ceil, or counting the action frame). Both sides use the same convention, so differences between the builds are unaffected.

## Verdict

| # | Part | Verdict |
|---|------|---------|
| 1 | Frame source | differs |
| 2 | IAS / WSM application | differs (1.09d counts a weapon's IAS/WSM in `R` and again in the divisor `N`, linearly and outside the 15..175 clamp; D2R counts them once, in `R`) |
| 3 | The 250 cap (0x351466) | differs (D2R only; applies to were-forms only through `meleeonly`; it binds for a high-level wolf with heavy IAS, and with row 2 it is the main source of divergence) |
| 4 | Ratio override (0x351535) | differs (D2R only) |
| 5 | Werewolf / werebear speed stats | same (skill calc and Params match; both write stat 0x44; Wearbear has no attack-rate stat in either build) |
| 6 | States (`restrict`, `meleeonly` vs hardcoded 0x8b/0x8c) | differs (mechanism); consumers listed, some not settled |
| 7 | animdata for `40` / `TG` / `DZ` records | same (identical frames, speed and flags in both builds) |
| 8 | Stats 92/94 in 1.09d are fast / fastest attack rate | confirmed |

In short: the builds compute a were-form's attack time differently, and the difference is real in frames. The rate is `R = 100 + bonus + weapon 0x44 + DR(IAS)` in both builds (the 100 is the player's base attack rate, stat 0x44). The werewolf's bonus (68 at level 20) rides on that stat; the werebear gets none, so the bear's `R` is `100 + DR(IAS)`. With a one-handed sword and no weapon IAS or WSM, a level 20 wolf is the same in both builds at 0 and 20 gear IAS (11 and 10 ticks) and then splits: 1.09d stops at 10 ticks because `R` hits its 175 cap almost at once (8 gear IAS at level 20; none at level 60), while D2R's 250 cap lets the wolf keep going down to 7. So D2R is faster with gear IAS and with empty hands (the 16-frame hth record against 1.09d's fixed 19). 1.09d is faster only through the weapon's own IAS or WSM, which also enter the divisor `N` linearly outside the clamp (a weapon with 30 IAS gives a level 20 wolf 8 ticks in 1.09d and 9 in D2R). The bear has the same shape without the bonus: equal at 19 / 16 / 14 / 12 ticks (IAS 0 / 20 / 40 / 100) with a plain sword, D2R faster with fists and at very high gear IAS (500 gives 9 against 10), 1.09d faster with weapon IAS or WSM.

## Animdata

Record layout: 8-byte name, DWORD frames at +8, DWORD speed at +0xc (256 is normal), 144 flag bytes. Ticks per action = frames * 256 / speed. 1.09d file: 3529 records. D2R: 3631 records (102 added, all `WK` names, none relevant). Only 5 shared records differ (`WKNUHTH`, `AIA2HT1`, `AIA2HT2`, `AIS4HT1`, `AIS4HT2`); no flag byte differs anywhere.

Names are `<classtoken><modetoken><weaponclass>`. Class `40` is the Wolf (class 430), `TG` the Bear (431), `DZ` the Druid. The records for `40`, `TG` and `DZ` (11 each) are identical in both builds. Attack frames used here (speed 256 except the bear's, so ticks = frames; the bear's own record has speed 224, see below):

| Form | A1 frames | Note |
|------|-----------|------|
| Wolf (`40A1HTH`) | 13 | |
| Bear (`TGA1HTH`) | 12 | |
| Druid, one-handed sword (`DZA11HS`) | 19 | |
| Druid, two-handed sword | 21 | |
| Druid, empty hands (`DZA1HTH`) | 16 | |

The 1.09d default with no weapon is 19 (not the 16 of the fists record). `TGA1HTH` and `TGA2HTH` have speed 224, not 256, so the bear's own record alone would give `12*256/224 = 13` ticks. That does not enter the attack rate in either build: 1.09d replaces the base with the `N` path below, and D2R takes the speed from the Druid record (256).

## Form conversion

- 1.09d: hardcoded states 0x8b (wolf) and 0x8c (bear); pair table at `0x6fdc1bb8` maps 139 to 430 and 140 to 431.
- D2R: states.txt `gfxtype` / `gfxclass`, applied by `0x33a1f0` when `unit[0x128] & 8`.
- Both use the same player-to-monster mode map `[0,1,2,15,3,1,2,4,5,6,7,4,11,8,9,10,11,12,14,13]`.

## 1.09d attack time

Ordinal 10376 (`0x6fdaf390`). All of this was re-read with capstone on a private copy of D2Common.

- The player's attack rate starts at 100: D2Game `0x6fc7249e` is `push 0x64; push 0x44; push esi; call` (a thunk to D2Common ordinal 10517, SetStat), next to the same calls for stats 0x43 and 0x45. The non-shapeshifted path computes `rate * animspeed / 100`, so a base of 0 would clamp every player to 15%.
- `rate = clamp(15, 175, stat0x44 + DR(stat92 + stat93 + stat94))`, where stat 0x44 is summed over the unit's whole stat-list chain (ordinal 10519 walks `[unit+0x6c]+4` and the `+0xcc` links), so it holds the base 100, the wolf bonus (stat list of the state) and an equipped weapon's own 0x44. The stat table at `0x6fdc2038` is `[1,120,92,93,94]`. Mode 0x12 takes -30. DR is `x*120/(x+120)`.
- In a form (state 0x8b or 0x8c, `0x6fdaf9cf..0x6fdaf9f3`), the base speed comes from `FUN_6fda65c0` (Ordinal 11043): `((unit[0x15]>>8)<<8)/N`, with `unit[0x15]` the dword at offset `0x54`.
- `N` is the weapon attack-frames function (Ordinal 10878, `0x6fd92c20`): `(frames<<8) / (((100 + s92 + s93 + s94 + stat0x44 of the weapon) * speed) / 100)`, read from the weapon's own stat list (`0x6fd92da2..0x6fd92def`), or the constant 19 when 10434(unit, 0) returns null (`0x6fda65f0`). The weapon term is linear: no diminishing returns and no clamp.
- `speed = base * rate / 100`, stored to `unit[0x16]` and `unit[0x12]` (`0x6fdafa0c`).
- Steady-state ticks = `N * 100 / rate`, then wolf or bear frames scale to it.

Both `rate` and `N` see a weapon's IAS and WSM, so they are counted twice. The `rate` count is diminished and capped at 175; the `N` count is linear and is outside the clamp, so it multiplies the result. This is a reading of the code and was not runtime-verified. D2R counts them once.

## D2R attack time

`0x350b40`.

- `R = clamp(15, cap, stat0x44 + DR(stat93, const 120) + stat213)`. Stat 0x44 is read by `GetStat(unit, 0x44, 0)` at `0x35136a` / `0x3513b2`. The kind-0 table at rva `0x1d00b60` is `[1,120,93]`, so D2R's DR reads only stat 93 (see "Gap" below). The 100 base is assumed to be present in D2R as well (otherwise every unshifted player would sit at the 15 floor); the D2R init site was not located, see Not settled.
- Cap is 175, or 250 when `type == 0 && meleeonly(mask 0x27) && unit[0x128] & 8`. The 250 immediate is at `0x351466` (`mov edx,0xfa` at `0x351465`; `cmovne eax,edx` at `0x35146a`).
- Ratio block (reaches the were-form): `Q = R * Druid.speed / 100`, wolf speed `= W.frames * Q / D.frames` (+1 correction), with an assert that `(D.frames<<8)/Q == (W.frames<<8)/speed`. `imul r15d,[rax+0xc]` at `0x351535` is the override.
- So ticks = `(Druid A1 frames * 256) / Q`, with the weapon counted once, inside `R`. The Druid A1 record follows the equipped weapon class (hth when empty-handed). Wolf and Druid modes are hardcoded 4 and 7 for both A1 and A2.

## Frames per attack

The model is the block below (it is the whole calculator, floor convention). `bonus` is the Wearwolf bonus (0 for the bear), `gear` is IAS that is not on the weapon, `wias` / `w44` are the weapon's own IAS and stat 0x44 (WSM is modeled as `w44 = +20`, "faster"; the sign convention on weapons was not read).

```python
def dr(x): return x*120//(x+120) if x>0 else 0
def dm(L,lo=10,hi=80): return min(((L*110)//(L+6))*(hi-lo)//100+lo,hi)   # Wearwolf, Params 10/80
def clamp(r,cap): return max(15,min(cap,r))
def t109(DF,Wf,bonus,gear,wias=0,w44=0,fists=False):
    R=clamp(100+bonus+w44+dr(gear+wias),175)
    N=19 if fists else (DF*256)//(((100+wias+w44)*256)//100)   # linear, outside the clamp
    sp=((Wf*256)//N*R)//100
    return (Wf*256)//sp,R
def td2r(DF,Wf,bonus,gear,wias=0,w44=0,cap=250,scale=None):
    R=clamp(100+bonus+w44+dr(gear+wias),cap)
    Q=(R*256)//100
    if scale: Q=Q*scale//100                  # proposed parity (plan step 3), scale=100+wias+w44
    sp=(Wf*Q)//DF
    if (DF<<8)//Q < (Wf<<8)//sp: sp+=1
    return (Wf*256)//sp,R
```

`DF` is the Druid A1 frames (19 one-handed sword, 21 two-handed sword, 16 fists in D2R), `Wf` the form's A1 frames (wolf 13, bear 12). Level to wolf bonus: 1 gives 20, 5 gives 45, 10 gives 57, 20 gives 68, 30 gives 73, 60 gives 80.

Entries are ticks (R in brackets).

Werewolf level 20 (bonus 68), one-handed sword, gear IAS only:

| IAS | 1.09d | D2R |
|-----|-------|-----|
| 0 | 11 (168) | 11 (168) |
| 20 | 10 (175) | 10 (185) |
| 40 | 10 (175) | 9 (198) |
| 60 | 10 (175) | 9 (208) |
| 80 | 10 (175) | 8 (216) |
| 100 | 10 (175) | 8 (222) |
| 150 | 10 (175) | 8 (234) |
| 200 | 10 (175) | 7 (243) |
| 300 | 10 (175) | 7 (250) |
| 500 | 10 (175) | 7 (250) |

Werewolf level 20, fists (D2R reads the 16-frame hth record; 1.09d uses 19):

| IAS | 1.09d | D2R |
|-----|-------|-----|
| 0 | 11 | 9 |
| 20 | 10 | 8 |
| 40 | 10 | 8 |
| 60 | 10 | 7 |
| 100 | 10 | 7 |
| 200 | 10 | 6 |
| 500 | 10 | 6 |

Werewolf level 20, all IAS on the weapon (one-handed sword, no gear IAS). "Once" is what 1.09d would give if the weapon were counted only in `R`:

| Weapon IAS | 1.09d (R, N) | D2R (R) | 1.09d if counted once |
|-----------|--------------|---------|-----------------------|
| 0 | 11 (168, 19) | 11 (168) | 11 |
| 10 | 9 (175, 17) | 10 (177) | 10 |
| 30 | 8 (175, 14) | 9 (192) | 10 |
| 60 | 6 (175, 11) | 9 (208) | 10 |

Werewolf level 20, one-handed sword with WSM +20 on the weapon (modeled as `w44 = +20`):

| IAS | 1.09d | D2R |
|-----|-------|-----|
| 0 | 8 (175, N 15) | 10 (188) |
| 20 | 8 | 9 (205) |
| 40 | 8 | 8 (218) |
| 100 | 8 | 7 (242) |
| 200 | 8 | 7 (250) |

Werewolf level 1 (bonus 20), one-handed sword: both builds give 15 / 13 / 12 / 11 / 11 / 10 ticks at IAS 0 / 20 / 40 / 60 / 80 / 100 (R 120 to 174). The 175 cap does not bind at level 1 below about 100 IAS. Level 60 (bonus 80), one-handed sword: 1.09d gives 10 at every IAS (R is at the 175 cap with no IAS); D2R gives 10 / 9 / 9 / 8 / 8 / 8 at IAS 0 / 20 / 40 / 60 / 80 / 100. Two-handed sword at level 20: 1.09d is 12 at every IAS from 0 to 100; D2R is 12 / 11 / 10 / 9 at IAS 0 / 20 / 40 / 100.

Werebear (no attack-rate bonus, `R = 100 + DR(IAS)`), one-handed sword, gear IAS only:

| IAS | 1.09d | D2R |
|-----|-------|-----|
| 0 | 19 (100) | 19 (100) |
| 20 | 16 (117) | 16 (117) |
| 40 | 14 (130) | 14 (130) |
| 60 | 13 (140) | 13 (140) |
| 100 | 12 (154) | 12 (154) |
| 200 | 10 (175) | 10 (175) |
| 300 | 10 (175) | 10 (185) |
| 500 | 10 (175) | 9 (196) |

Werebear, fists: 1.09d is 19 / 16 / 14 / 12 at IAS 0 / 20 / 40 / 100; D2R is 16 / 13 / 12 / 10. Werebear, all IAS on the weapon: weapon IAS 30 gives 11 in 1.09d (R 124, N 14) against 15 in D2R; weapon IAS 60 gives 7 against 13. Werebear with WSM +20: 12 against 15 at IAS 0, 11 against 13 at IAS 20, 8 against 10 at IAS 100.

Reading:
- The bear and the wolf differ by the wolf's bonus, so a bear is slower than a wolf by a wide margin (19 against 11 ticks with a plain sword and no IAS).
- With a plain one-handed weapon and no weapon IAS, the builds agree at low IAS (wolf up to 20 gear IAS, bear up to 200) and diverge once 1.09d's 175 cap binds. The wolf hits it almost at once (level 20: 8 gear IAS; level 60: none), so for a wolf in 1.09d a plain sword gains nothing from gear IAS above about 8. D2R keeps improving down to 7 ticks.
- D2R is faster with gear IAS (the 250 cap against 175) and with empty hands (hth record 16 against 1.09d's 19): for a wolf up to 3 ticks with gear IAS (7 against 10 at 200) and 2 with fists at IAS 0; for a bear 3 ticks with fists.
- 1.09d is faster only through the weapon's own IAS or WSM, which go into `N` outside the clamp: up to 3 ticks for a wolf at weapon IAS 60 and up to 6 for a bear. A level 20 wolf with WSM +20 is held at 8 ticks whatever the gear IAS.
- "1.09d is always faster" does not hold in either direction.

## Caps

- The 175 cap binds on `R` in 1.09d. Gear IAS needed for `R >= 175` with no weapon stats: level 1 wolf about 102, level 20 wolf 8, level 60 wolf 0 (its `100 + 80` is already 180). Bear: 200.
- The 250 cap in D2R (only with `meleeonly` and the were-form flag) does bind for the wolf: `100 + bonus + DR`, where DR tops out at 119, reaches 250 at about 259 gear IAS at level 20 (R 243 at 200 IAS, 264 uncapped at 500) and at about 168 gear IAS at level 60. At level 1 the maximum is 239, so it never binds. For the bear the maximum is 219 and it never binds.
- Together this makes the cap the main difference: 1.09d clamps the rate at 175 and recovers speed only through `N`; D2R lets the rate run to 250 and has no `N`.

## Speed stats (verdict 5: same)

- 1.09d skill calc (Ordinal 11237): `((L*110)/(L+6)) * (hi-lo)/100 + lo`, capped at hi.
- D2R `dm34` (`0x33b3b0` case 3, label `0x33b46f`): the same formula.
- Both write the result to **stat 0x44** on the state list (1.09d `push 0x44` at `0x6fda5f62`, then `call 0x6fda7da0`; D2R Wearwolf `aurastat2 = attackrate`, `aurastatcalc2 = dm34`). The bonus therefore adds to the player's base 100 in the same stat that `R` sums (`R = 100 + bonus + ...`).
- Wearbear has no attack-rate stat in either build. 1.09d Wearbear Params 1..6 are damage, AC and HP; D2R Wearbear's aurastats are `damagepercent`, `skill_armor_percent`, `item_maxhp_percent` and `skill_concentration`. A werebear's `R` is `100 + DR(IAS)`.
- Merged `skills.txt` rows 223 (Wearwolf) and 228 (Wearbear): Wearwolf Params 10 / 80 (lo / hi) match 1.09d; Wearbear has no speed calc. Level to bonus: 1 gives 20, 5 gives 45, 10 gives 57, 20 gives 68, 30 gives 73, 60 gives 80. Both rows are listed in `docs/differences.md` as kept (use the D2R function, owner decision #53).

## Stat identity (verdict 8)

1.09d ItemStatCost: 92 = ITEM_FAST_ATTACKRATE, 93 = ITEM_FASTER_ATTACKRATE, 94 = ITEM_FASTEST_ATTACKRATE, 68 = attackrate. In D2R, 92 = item_levelreq, 93 = item_fasterattackrate, 94 = item_levelreqpct, 213 = passive_mastery_attack_speed. This confirms the side finding that 92 and 94 are the fast and fastest attack rate stats in 1.09d. The merge's ItemStatCost has rows for them (368 `item_fastattackrate` and 369 `item_fastestattackrate` in `merge/ids-itemstatcost.tsv`; 93 stays `item_fasterattackrate`), but the merge ships D2R's own `properties.txt` (`SHIP_D2R` in `merge/merge_109d.py`), where `swing1`, `swing2` and `swing3` are all func 8 on stat `item_fasterattackrate` (93). So an item's swing1 or swing3 property lands on stat 93, not on 368 or 369.

### Gap: D2R's kind-0 helper reads only stat 93

D2R's kind-0 DR table is `[1,120,93]` (`0x3516c0`), so merged stats 368 and 369 are never counted by `0x350b40`. If an item carried them, their IAS would be lost in every form, not only on were-forms (the same gap concerns #30). Checked on the merged data (a merge build from the earlier research pass, with `properties` taken from D2R as above): no property row references `item_fastattackrate` or `item_fastestattackrate`, and the names appear only as ItemStatCost rows. Every `swing1` / `swing3` use (uniques 21 cells, set items 14, set bonuses 1, a runeword 1, magic suffix rows 6) resolves to stat 93 and is counted. So today no merged item carries 368 or 369; the gap is latent and shows only if a property is later pointed at those stats.

## States (verdict 6)

D2R masks: restrict is index 18 (`0x336250`, table `+0x358`); meleeonly is index 0x27 (`0x336280(unit, 0x27)`, table `+0x2c8 + idx*8`). The name binding is inherited from #30 and was not re-derived.

`restrict` consumers in D2R:
- Skill gate at `0x33f49e..0x33f50e` using the skills.txt `restrict` byte (`+0x2d0`) and up to 3 required states (`+0x2d2`): 0 blocks the skill in a restrict state, 1 does no check, 2 allows it only in a restrict state that matches a listed state. Wearwolf and Wearbear both have `restrict = 1`.
- `0x33e920` clears a list of states when the unit is in a restrict state.
- The dual-wield gate excludes restrict units.

`meleeonly` consumers: the 250 cap, the ratio override, the helper at `0x34a602`, and `0x33f7e0..817` forcing a hand / weapon count to 1.

Delerium is restrict but not meleeonly, so it gets neither the 250 cap nor the ratio override.

1.09d hardcodes the form states (0x8b, 0x8c) and swaps the base in Ordinal 10376. I did not find a 1.09d skill gate that mirrors the `restrict` byte (callers around the `push 0x8b/0x8c` sites were event, target-list and revert / toggle handlers, not gates). So the mechanism differs; the 1.09d skill gating while shapeshifted is not settled.

## Open 1.09d helpers

Both were read in the decompile. `FUN_6fd44400` (Ordinal 10884, rva `0x4400`) builds the 7-character animdata record name from class token, mode token and weapon class (for example the `hth ` fallback). `FUN_6fd45470` (Ordinal 10641, rva `0x5470`) upper-cases the name, hashes it by byte sum, and walks the bucket comparing the 8-byte name; on a hit it returns record `+8` (frames) and `+0xc` (speed), and on a miss it returns the table default at `+0x40c` / `+0x410`. They are the record lookup that feeds the frame count; they apply no speed modifier, so they do not change any verdict. The full branch tree of `0x4400` (every mode and weapon-class case) was not traced, so the name formation above rests on the sampled records, not on every branch.

## Build plan

Nothing here is applied; all steps wait for the owner's decision and the runtime tests below.

1. Cap. Lowering the were-form cap at `0x351466` from 250 to 175 (the `mov edx,0xfa` at `0x351465`, to `0xaf`) is probably the main parity change, because it is what makes 1.09d's wolf stop at 10 ticks. It is also the cap in the issue's own rule ("cap +150%").
2. Add a `docs/differences.md` row for the were-form attack-frame source: the 250 cap, the empty-hand record (16 against 19), and the `N` weapon scaling. Mark it "kept" unless the owner wants 1.09d speed back.
3. If the owner wants parity, the change is in the ratio block, in this shape (not "add the weapon to `R` a second time"):
   - Scale `Q` by `(100 + wIAS + w44) / 100`, where `wIAS` and `w44` are the swing weapon's own IAS and stat 0x44. In 1.09d the second count is in the divisor `N`, linear and outside the 15..175 clamp, so it multiplies the rate (ticks = `N * 100 / R`). Adding it to `R` would diminish nothing but would be capped and would add where 1.09d multiplies: at the cap, 30 weapon IAS gives 1.09d an effective `175 * 130 / 100 = 227`, but "R + 30" gives 205.
   - Use 19 in place of the hth record's 16 when the hand is empty.
   - Cap the were-form `R` at 175 (step 1).
   - With those three, the model above (`scale = 100 + wias + w44`, cap 175, fists DF 19) matches 1.09d within one tick over the grid tried (wolf and bear, levels 1, 20, 60, one- and two-handed, fists, gear IAS 0..500, weapon IAS 0..60, `w44` of -20, 0, +20). The +1 correction at `0x35155a..0x351578` and its assert still hold for the scaled `Q`.
   - The weapon source has to be the swing weapon. For a Druid that is the same pointer 1.09d reads (see Not settled, "Which weapon").
4. Speed stats need no change (verdict 5). The werebear needs no bonus in either build.
5. Fix #188 separately.

## Runtime tests (unrun)

Each prediction is `1.09d / D2R` ticks, floor convention (the game may show one more). Levels are Wearwolf 20 (bonus 68); the bear has none.
1. Werewolf, one-handed sword, 0 gear IAS: expect 11 / 11. Then 40 gear IAS: 10 / 9; 100: 10 / 8; 200: 10 / 7. A level 20 wolf is capped at 175 in 1.09d from 8 IAS.
2. Same wolf, weapon carrying 30 IAS and no other IAS: 8 / 9 (60 IAS: 6 / 9).
3. Fists, 0 IAS: 11 / 9 (20 IAS: 10 / 8).
4. Werebear: one-handed sword at IAS 0 / 20 / 40 / 100: 19 / 16 / 14 / 12 in both. Fists at 0: 19 / 16. Weapon IAS 30: 11 / 15. Gear IAS 300: 10 / 10 (R 175 against 185). The bear does not match the wolf.
5. A weapon with WSM +20 (sign not read, so also try -20): wolf 8 / 10 at IAS 0; bear 12 / 15.
6. Check that a were-form cannot use skills with `restrict = 0` and can use `restrict = 2` skills.
7. Confirm the 250 cap by a debugger watch on `0x351466` while attacking as a werewolf with a one-handed weapon (the value used should be 250; with 100 gear IAS R is 222, above 175, which shows the cap is not 175). Watch `unit[0x54]` at the first rate call after a form change.

## Not settled

- `unit[0x15]` (offset `0x54`) in 1.09d, the numerator in `0x6fda65c0`. Read: it holds a frame count `<<8`, written at `0x6fdae9f9` (from a lookup `0x6fd636e0`), at `0x6fdaea50` and `0x6fdaeb8f` (`[[unit+0x60]+8]<<8`, the current animation record's frames) and at `0x6fdaebd4` (a per-mode class table `+0xd8 + mode*4`). At `0x6fdaea3c` and `0x6fdaeb78` the rate function is called before the write at `0x6fdaea50` / `0x6fdaeb8f`, so it sees the previous mode's value. Not settled: whether it is the were record's frames when the form is entered. The tick formulas assume it equals the `Wf` of the record they scale to; if it does not, ticks scale by their ratio. It cancels out of D2R's formula.
- Which weapon 10434(unit, 0) returns compared with the swing weapon 10434(unit, 1). Read: both calls take the same path for a Druid. The second argument is only used in the branch for player classes 4 and 6 (the predicate at `0x6fdb2640`: Barbarian and Assassin in the standard class order, not re-checked in charstats) and for some monster classes. A Druid returns what `0x6fd80eb0` found: the right-hand slot first (`[inv+0x10]`), then the left (`[inv+0x14]`), taking the first item that passes `0x6fd92720` and `0x6fd90090(item, 0x2d)`. So for a Druid `(unit,0)` and `(unit,1)` are the same pointer. Not settled: that a shield in the left hand is rejected; it is if 0x2d is the weapon type, which is the same test `N` asserts (`0x6fd92c4c`), but the item-type row for 0x2d was not read.
- The base 100 for stat 0x44 in D2R: the 1.09d site is `0x6fc7249e` (read). The D2R site was not located (two byte-pattern scans of the dump for a set-stat 0x44 / 100 pair found nothing), so the D2R columns assume 100.
- Whether the weapon's stat list is in the unit's chain for a Druid in 1.09d. The `0x6fdaf894` list swap (attach/detach calls `0x6fda99e0` / `0x6fda9190`) was read only for the dual-wield classes; the Druid case relies on the normal equip path attaching the weapon's list. The review reached the same reading.
- Whether any merged item carries stat 368 or 369: settled by data, none does (see Stat identity). Not settled is only the latent case where a later change points a property at them.
- The setter of `unit[0x128]` bit 8 in D2R.
- Re-derivation of the restrict / meleeonly mask index to name binding (inherited from #30).
- The `0x34b0f0` and `0x34b81e` restrict users.
- The `0x33e920` removal list contents.
- The 1.09d skill gating while in the were-forms.
- WSM sign and semantics of stat 0x44 on weapons (tables model WSM as `w44 = +20`).
- The floor / off-by-one convention for "frames per attack": tables use `frames*256/speed` floored; the game may show one more.
- The 1.09d double count is a code reading and not runtime-verified.
