# Were-form attack frames and speed (issue #31)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game, D2Client) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`; D2RCore 0x6ab37824). No game was run. Every "same" was read by the author; where the evidence was thin the verdict is "differs" or "not settled". The `State1`..`State3` recode problem is #188 and is only referenced here.

## Verdict

| # | Part | Verdict |
|---|------|---------|
| 1 | Frame source (where the attack frame count comes from for a were-form) | differs |
| 2 | IAS / WSM application | differs |
| 3 | The 250 cap | differs |
| 4 | Ratio override at 0x351535 | differs (D2R only) |
| 5 | Werewolf / werebear speed stats | not settled |
| 6 | states.txt flags (`restrict`, `meleeonly`) | not settled |

In short: the two builds do not compute a were-form's attack speed the same way. 1.09d replaces the unit's base with the wolf/bear record and then asks the weapon attack-frames function for the frames. D2R converts the form class and scales the result by a ratio against the Druid A1 record, then caps the rate at 250. What that means in frames at a given IAS was not measured (animdata was not parsed), so the size of the difference is not settled.

## 1.09d

D2Common unit anim-rate function: Ordinal 10376 (rva `0x6f390`).

- **Frame source.** For a shapeshifted unit it swaps the base to the wolf or bear base through Ordinal 11043 / `FUN_6fda65c0`, and takes the attack frames from the weapon attack-frames function (Ordinal 10878). The animation record is read as `rec[2]` = frame count and `rec[3]` = speed (256 is normal). The unit stores frames<<8 at `+0x54`, with the rate at `+0x58` / `+0x48`.
- **IAS / WSM.** The weapon speed modifier and stat `0x44` (attackrate) feed the same function. Stats 92 / 93 / 94 (fast, faster, fastest attack rate) are the 1.09d swing stats (this resolves the #30 "not settled" on 92 / 94: in 1.09d they are the fast and fastest attack rate, and the merge covers them as swing1 / 2 / 3). Diminishing returns use the constant 120.
- **Cap.** Not the D2R 250 cap; the 1.09d result is bounded by the frame arithmetic, and the weapon frames path is shared with human form.
- **Form classes.** The class conversion is 430 (monstats code `eg`, werewolf) and 431 (code `40`, werebear). The mode tables are identical between the two builds.
- **States.** The form states are hardcoded in 1.09d (wolf 0x8b, bear 0x8c), not flags in `states.txt`.

## D2R 3.3 (93847)

Function `0x350b40` (with helpers `0x34a5c0`, `0x34fb00`, `0x34bf60`, `0x34f0b0`, `0x3cb6a0`).

- **Frame source.** The form class is converted (gfxtype / gfxclass, 430 / 431) and the frame count is derived as a ratio against the Druid A1 anim record, not from the weapon attack-frames function. Unit rate lives at `+0x54` / `+0x68`.
- **250 cap.** The rate is capped at 250 at `0x351466`, and again in the helper at `0x34a5eb`. 1.09d has no such cap on this path. #30 handed both addresses to this issue.
- **Ratio override.** At `0x351535` a shapeshift ratio override replaces the computed ratio. There is no 1.09d counterpart.
- **States.** The were-form states are flags in `states.txt`: `restrict` is mask index 18 and `meleeonly` is mask index 39 (0x27).

## Part by part

1. **Frame source: differs.** 1.09d: base swap plus Ordinal 10878. D2R: ratio against the Druid A1 record. The structures are different, so the same IAS gives different frame counts unless the animdata values happen to line up. Not measured.
2. **IAS / WSM: differs.** 1.09d applies weapon speed through the weapon frames function. D2R applies it in the ratio path. A possible weapon double count in D2R was seen but not quantified, so it is stated as a suspicion, not a finding.
3. **250 cap: differs.** D2R only, two places.
4. **Ratio override: differs.** D2R only.
5. **Speed stats: not settled.** Werewolf and werebear raise attack speed through skill stats. The 1.09d per-level values (skill calc Ordinal 11237) were not compared against the D2R `dm34` skillcalc and the merged `skills.txt` rows. The comparison is open.
6. **states.txt flags: not settled.** The mask indices are resolved (restrict 18, meleeonly 39). What the flags do to attack and skill use in the were-form, against 1.09d's hardcoded checks, was not traced to the end. Also see #188 for the `State1`..`State3` recode.

## Build plan

1. Parse both `animdata.d2` files (1.09d from `d2data.mpq`; D2R at `data/global/animdata.d2`). Record layout: 8-byte name, DWORD frames, DWORD speed, 144 flag bytes. Pull the Druid A1 records per weapon class and the `eg` / `40` form records.
2. With those, compute 1.09d frames and D2R frames for werewolf and werebear at several IAS values, with and without the cap. This turns verdicts 1 to 3 into numbers.
3. Decide per result whether the merged build needs a plugin change (cap, ratio override) or only data. Do not change the cap before step 2.
4. Compare the speed stats (part 5) with the merged `skills.txt` and write a `docs/deviations.md` row if they differ. At present no attack-frame row exists for were-forms; rows 223 and 228 say the D2R skill function is used.
5. Fix #188 separately.

## Runtime tests (unrun)

1. Werewolf with a one-handed weapon, 0 IAS: count attack frames in the client (frame step) and record.
2. Same at 100, 200 and the highest reachable IAS. Check whether the rate saturates at the 250 cap.
3. Repeat for werebear and with fists.
4. Repeat each on a 1.09d reference client or from the animdata arithmetic.
5. Check that a were-form with `restrict` cannot use the restricted skills and that melee-only skills work.

## Not settled

- Frame counts per IAS in both builds (animdata not parsed).
- The size of the suspected weapon double count in D2R.
- Speed stats comparison (`dm34` versus 1.09d).
- Full behavior of `restrict` / `meleeonly` against 1.09d's hardcoded checks.
- Helpers `FUN_6fd45470` / `FUN_6fd44400` (1.09d) and D2R `0x56ac00` were not read to the end.
