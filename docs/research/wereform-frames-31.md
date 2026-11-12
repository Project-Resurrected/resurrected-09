# Were-form attack frames and speed (issue #31)

Research only. Nothing was built and no game was run. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`; D2RCore 0x6ab37824). Both `animdata.d2` files were parsed. Every address below was re-read in this pass; every "same" was read by the author, and where the evidence was thin the verdict is "differs" or "not settled". The `State1`..`State3` recode problem is #188 and is only referenced. The helper `0x34a5eb`, `0x568f40` and `0x56ac00` are Whirlwind's (kept deviation, owner decision #53) and are not part of this issue.

This revision replaces an earlier thin draft. Corrections to that draft: the 430/431 class codes were swapped (430 is code `40`, Wolf; 431 is code `TG`, Bear); the double count is in 1.09d, not D2R; and the D2R 250 cap does exist on the were-form path (it is the cap handed over from #30).

## Verdict

| # | Part | Verdict |
|---|------|---------|
| 1 | Frame source | differs |
| 2 | IAS / WSM application | differs (1.09d counts a weapon's IAS/WSM twice; D2R once) |
| 3 | The 250 cap (0x351466) | differs (D2R only; applies to were-forms only through `meleeonly`) |
| 4 | Ratio override (0x351535) | differs (D2R only) |
| 5 | Werewolf / werebear speed stats | same (skill calc and Params match; Wearbear has none) |
| 6 | States (`restrict`, `meleeonly` vs hardcoded 0x8b/0x8c) | differs (mechanism); consumers listed, some not settled |
| 7 | animdata for `40` / `TG` / `DZ` records | same (identical frames, speed and flags in both builds) |
| 8 | Stats 92/94 in 1.09d are fast / fastest attack rate | confirmed |

In short: the builds compute a were-form's attack time differently, and the difference is real in frames only when the weapon has IAS or WSM, or the hand is empty. With no weapon speed bonus and a one-handed weapon the two builds give the same ticks at every IAS tested. A weapon IAS or WSM makes 1.09d faster than D2R (double count). The 250 cap never binds below 1000+ gear IAS because diminishing returns cap the IAS term at 119, so the cap is not the practical difference; the 175 cap in 1.09d binds at 200 to 1000 gear IAS depending on level and WSM (see Caps).

## Animdata

Record layout: 8-byte name, DWORD frames at +8, DWORD speed at +0xc (256 is normal), 144 flag bytes. Ticks per action = frames * 256 / speed. 1.09d file: 3529 records. D2R: 3631 records (102 added, all `WK` names, none relevant). Only 5 shared records differ (`WKNUHTH`, `AIA2HT1`, `AIA2HT2`, `AIS4HT1`, `AIS4HT2`); no flag byte differs anywhere.

Names are `<classtoken><modetoken><weaponclass>`. Class `40` is the Wolf (class 430), `TG` the Bear (431), `DZ` the Druid. The records for `40`, `TG` and `DZ` (11 each) are identical in both builds. Attack frames used here (speed 256, so ticks = frames):

| Form | A1 frames | Note |
|------|-----------|------|
| Wolf (`40A1HTH`) | 13 | |
| Bear (`TGA1HTH`) | 12 | |
| Druid, one-handed sword (`DZA11HS`) | 19 | |
| Druid, two-handed sword | 21 | |
| Druid, empty hands (`DZA1HTH`) | 16 | |

The 1.09d default with no weapon is 19 (not the 16 of the fists record); that is the only place the fists case differs.

## Form conversion

- 1.09d: hardcoded states 0x8b (wolf) and 0x8c (bear); pair table at `0x6fdc1bb8` maps 139 to 430 and 140 to 431.
- D2R: states.txt `gfxtype` / `gfxclass`, applied by `0x33a1f0` when `unit[0x128] & 8`.
- Both use the same player-to-monster mode map `[0,1,2,15,3,1,2,4,5,6,7,4,11,8,9,10,11,12,14,13]`.

## 1.09d attack time

Ordinal 10376 (`0x6fdaf390`).

- `rate = clamp(15, 175, stat0x44 + DR(stat92 + stat93 + stat94))`. The stat table at `0x6fdc2038` is `[1,120,92,93,94]`. Mode 0x12 takes -30.
- DR is `x*120/(x+120)`.
- Base speed comes from `FUN_6fda65c0` (Ordinal 11043): `((unit[0x15]>>8)<<8)/N`.
- N is the weapon attack-frames function (Ordinal 10878): `(frames<<8) / (((s92 + 100 + s93 + s94 + stat0x44 of weapon) * speed) / 100)`, or 19 with no weapon.
- `speed = base * rate / 100`, stored to `unit[0x16]` and `unit[0x12]`.
- Steady-state ticks = `N * 100 / rate`, then wolf or bear frames scale to it.

Because the weapon's stats are summed through the linked stat lists (`FUN_6fda7ec0` / `FUN_6fda7fd0`), a weapon's own WSM (stat 0x44) and IAS (92..94) enter N and then enter the unit rate again. This is a reading of the code, not runtime-verified. D2R counts them once.

## D2R attack time

`0x350b40`.

- `R = clamp(15, cap, stat0x44 + DR(stat93, const 120) + stat213)`. The kind-0 table at rva `0x1d00b60` is `[1,120,93]`.
- Cap is 175, or 250 when `type == 0 && meleeonly(mask 0x27) && unit[0x128] & 8`. The 250 immediate is at `0x351466` (`mov edx,0xfa` at `0x351465`).
- Ratio block (reaches the were-form): `Q = R * Druid.speed / 100`, wolf speed `= W.frames * Q / D.frames` (+1 correction), with an assert that `(D.frames<<8)/Q == (W.frames<<8)/speed`. `imul r15d,[rax+0xc]` at `0x351535` is the override.
- So ticks = `(Druid A1 frames * 256) / Q`. The Druid A1 record follows the equipped weapon class (hth when empty-handed). Wolf and Druid modes are hardcoded 4 and 7 for both A1 and A2.

## Frames per attack

`calc.py` in the scratch dir. Ticks are `frames*256/speed` rounded down. "IAS" is gear IAS that is not on the weapon (it goes through DR once in both builds). Wolf / bear are shown for 1.09d; D2R has one number because it uses the Druid record. Level 20 wolf bonus is 68 (see Speed stats); level 1 is 20.

Werewolf level 20, one-handed sword (Druid A1 19 frames):

| IAS | 1.09d rate | 1.09d wolf / bear | D2R rate | D2R |
|-----|-----------|-------------------|----------|-----|
| 0 | 68 | 27 / 28 | 68 | 27 |
| 20 | 85 | 22 / 22 | 85 | 22 |
| 40 | 98 | 19 / 19 | 98 | 19 |
| 60 | 108 | 17 / 17 | 108 | 17 |
| 80 | 116 | 16 / 16 | 116 | 16 |
| 100 | 122 | 15 / 15 | 122 | 15 |
| 150 | 134 | 14 / 14 | 134 | 14 |
| 200 | 143 | 13 / 13 | 143 | 13 |
| 300 | 153 | 12 / 12 | 153 | 12 |
| 500 | 164 | 11 / 11 | 164 | 11 |

Werewolf level 20, fists (D2R reads the 16-frame hth record; 1.09d uses 19):

| IAS | 1.09d | D2R |
|-----|-------|-----|
| 0 | 27 / 28 | 23 |
| 20 | 22 / 22 | 18 |
| 40 | 19 / 19 | 16 |
| 60 | 17 / 17 | 14 |
| 80 | 16 / 16 | 13 |
| 100 | 15 / 15 | 13 |
| 150 | 14 / 14 | 11 |
| 200 | 13 / 13 | 11 |

Werewolf level 20, one-handed sword with WSM +20 on the weapon (1.09d counts it twice):

| IAS | 1.09d | D2R |
|-----|-------|-----|
| 0 | 17 / 17 | 21 |
| 20 | 14 / 14 | 18 |
| 40 | 12 / 12 | 16 |
| 60 | 11 / 11 | 14 |
| 80 | 11 / 11 | 13 |
| 100 | 10 / 10 | 13 |
| 200 | 9 / 9 | 11 |
| 500 | 8 / 8 (rate 175, capped) | 10 (rate 184) |

Werewolf level 20, all IAS on the weapon (the double-count case from `calc2.py`):

| Weapon IAS | 1.09d N | 1.09d wolf / bear | D2R | 1.09d if counted once |
|-----------|---------|-------------------|-----|----------------------|
| 0 | 19 | 27 / 28 | 27 | 27 |
| 30 | 14 | 15 / 15 | 20 | 20 |
| 60 | 11 | 10 / 10 | 17 | 17 |

Level 1 (bonus 20) has the same shape: one-handed sword ticks 95 / 51 / 38 / 31 / 27 / 25 at IAS 0 / 20 / 40 / 60 / 80 / 100 in D2R and 95 / 52 / 38 / 31 / 27 / 25 in 1.09d (bear is 96 / 52 / 38 / 32 / 28 / 25 in 1.09d). Two-handed sword at level 20 differs by at most 1 tick between builds, at IAS 0 and 80 (31 vs 30 at IAS 0, 18 vs 18 elsewhere).

Reading: with a plain one-handed weapon the builds agree to within one tick. They diverge by 3 to 7 ticks when the hands are empty, and by up to 7 ticks when a weapon carries IAS or WSM. In every divergent case 1.09d is faster.

## Caps

- The 175 cap (both builds) binds on the rate. With a level 20 wolf bonus, rate reaches 175 at about 988 gear IAS with WSM 0 and about 317 with WSM +20; at level 60 it is about 456 and 200. At level 1 it does not bind.
- The 250 cap in D2R (only with `meleeonly` and the were-form flag) never binds in range because the IAS term tops out at 119 and the other terms are small. It lets WSM and the bonus go past 175, so it matters only for extreme WSM stacks. The practical effect for the merge is small.

## Speed stats (verdict 5: same)

- 1.09d skill calc (Ordinal 11237): `((L*110)/(L+6)) * (hi-lo)/100 + lo`, capped at hi.
- D2R `dm34` (`0x33b3b0` case 3, label `0x33b46f`): the same formula.
- Merged `skills.txt` rows 223 (Wearwolf) and 228 (Wearbear): Wearwolf Params 10 / 80 (lo / hi) match 1.09d; Wearbear has no speed calc. Level to bonus: 1 gives 20, 5 gives 45, 10 gives 57, 20 gives 68, 30 gives 73, 60 gives 80. Both rows are listed in `docs/deviations.md` as kept (use the D2R function, owner decision #53).

## Stat identity (verdict 8)

1.09d ItemStatCost: 92 = ITEM_FAST_ATTACKRATE, 93 = ITEM_FASTER_ATTACKRATE, 94 = ITEM_FASTEST_ATTACKRATE, 68 = attackrate. In D2R, 92 = item_levelreq, 93 = item_fasterattackrate, 94 = item_levelreqpct, 213 = passive_mastery_attack_speed. This confirms the side finding that 92 and 94 are the fast and fastest attack rate stats in 1.09d. The merge carries them as swing1 / 2 / 3 (368 `item_fastattackrate` and 369 `item_fastestattackrate` in `merge/ids-itemstatcost.tsv`; 93 stays `item_fasterattackrate`).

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

1. No cap change now. The 250 cap and the ratio override are D2R behavior that the merge already uses for were-forms through the kept skills deviation (#53). The tables show they do not change frames in normal play.
2. Add a `docs/deviations.md` row for the were-form attack-frame source and the weapon IAS / WSM double count (1.09d faster than D2R when the weapon carries IAS or WSM, and with fists). Mark it "kept" unless the owner wants 1.09d speed back; matching 1.09d would require re-adding the weapon-stat double count in the D2R rate function, which has no data-only path.
3. If the owner wants parity, the minimum plugin change is in the `0x350b40` ratio block: add the weapon's stat 0x44 and 92..94 to R a second time for were-forms. This needs the runtime tests below first; do not change it on this reading alone.
4. Speed stats need no change (verdict 5).
5. Fix #188 separately.

## Runtime tests (unrun)

1. Werewolf level 20 with a one-handed sword, 0 IAS: step the attack frame by frame in the client and count ticks. Expect 27.
2. Same with a weapon carrying 30 IAS. D2R predicts 20; 1.09d predicts 15.
3. Fists at 0 IAS. D2R predicts 23.
4. Repeat 1..3 for werebear (D2R uses the same Druid record, so the numbers match werewolf).
5. A weapon with WSM +20 (a faster base item): D2R predicts 21 at IAS 0.
6. Check that a were-form cannot use skills with `restrict = 0` and can use `restrict = 2` skills.
7. Confirm the 250 cap by a debugger watch on `0x351466` while attacking as a werewolf with a one-handed weapon; the value used should be 250.

## Not settled

- Stale `unit[0x15]` at the first rate call in 1.09d: `unit[0x15]` is set after the rate call in the mode-set function `0x6fdae8d0` (Ordinal 10349). Not traced.
- The setter of `unit[0x128]` bit 8 in D2R.
- Re-derivation of the restrict / meleeonly mask index to name binding (inherited from #30).
- The `0x34b0f0` and `0x34b81e` restrict users.
- The `0x33e920` removal list contents.
- The 1.09d skill gating while in the were-forms.
- WSM sign and semantics of stat 0x44 on weapons.
- The floor / off-by-one convention for "frames per attack": tables use `frames*256/speed` floored; the game may round differently by one tick.
- The 1.09d double count is a code reading and not runtime-verified.
