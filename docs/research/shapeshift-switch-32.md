# Shapeshift switching through human form (issue #32)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Game) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`). Every "same" and every "differs" below was read by hand from the decompile in both builds. Helper scripts only dumped code and table cells.

## Verdict

**Data.** D2R already contains 1.09d's behavior as the other branch of the same function. The switch is chosen by one skills.txt cell, `Param12`, on the two shapeshift skills, and the merged table has it set the D2R way.

- **1.09d:** casting Werebear while a werewolf (or Werewolf while a werebear) removes the current form and does **not** start the new one. The cast returns 0 and the skill's `Delay` (25 frames) is started. A second cast, after that delay, morphs from human form. So it is two casts and a 25-frame (1 second) lock between them.
- **D2R:** the same function removes every state in the same `states.txt` `group` (wolf and bear are both group 3) and then, if skills.txt `Param12` ("Allow Instant Direct Transformation", skill record `+0x1e4`) is 1 and the unit was not already in the cast skill's own form, morphs in the same cast. With `Param12` 0 it takes the 1.09d branch: remove only, delay, return 0.
- **Merged tables today:** `Wearwolf` and `Wearbear` carry `Param12` 1, so the merged build switches directly, like D2R 2.7. `Param12` is a D2R-only column, so the merge keeps D2R's cell.

**Fix:** set `Param12` to 0 on skill rows 223 (Wearwolf) and 228 (Wearbear). No code change and no plugin part. Owner: `merge/merge_109d.py`, with the matching statement in `merge/table_gate.py` and a row in `docs/differences.md`. See "Build plan".

**Not settled** (listed in full at the end): the 1.09d client side (`cltstfunc` 45), where D2R starts the delay after a direct switch, and a side finding about how the merge writes `State1`..`State3`.

## 1.09d: the skill functions

D2Game. Skill ids: Wearwolf 223 (0xdf), Wearbear 228 (0xe4). Form states: wolf 0x8b, bear 0x8c. The two server functions:

- `FUN_6fcdeac0(game, unit)`, Wearwolf (rva `0xaeac0`);
- `FUN_6fcdecd0(game, unit)`, Wearbear (rva `0xaecd0`).

Both do the same thing with the own skill id swapped. Read from the decompile of both:

1. Set bit `0x40` in the unit flag word (`param_2[0x3a] |= 0x40`).
2. If the unit has neither state 0x8b nor 0x8c: **morph**. Compute the form duration (`Ordinal_11235`), create the timer (`Ordinal_10470`), call `FUN_6fc34830` with `0xc`, run the `Ordinal_10487` assert (it checks that the target form state is **not** set yet, see the note below), apply the form and **return 1**.
3. If the unit has state 0x8b: call `Ordinal_11230` (D2Common `0x66010`: clears 0x8b, frees its stat list, rescales life and stamina), then an `Ordinal_10487` assert that 0x8c is **not** set. Then `FUN_6fced0e0(game, unit, own skill id)` and **return 0**.
4. If the unit has state 0x8c: call `Ordinal_11229` (D2Common `0x66340`: clears 0x8c, rescales life), then an assert that 0x8b is **not** set. Same tail: `FUN_6fced0e0(game, unit, own skill id)` and **return 0**.

Steps 3 and 4 do not look at which skill was cast, and neither starts a form. So a Werewolf casting Werebear lands in the "has 0x8b" branch of `FUN_6fcdecd0`: the wolf is removed, no bear is started, the function returns 0. Casting the skill of the form you are in (revert) is the same branch. The only difference between revert and switch is which skill's `Delay` is applied in the tail; both skills have `Delay` 25.

The tail, `FUN_6fced0e0(game, unit, skill id)` (rva `0xbd0e0`): looks up the skill record (`Ordinal_10594`) and calls `FUN_6fced110(game, unit, rec+0xd0)`, the `Delay` field. `FUN_6fced110` (rva `0xbd110`) is the shared cast delay: unit state 0x79, one timer per player, not keyed by skill. It is the same timer [casting-delay-39.md](casting-delay-39.md) covers. The can-use check refuses (code 8) while state 0x79 is set, so the second cast cannot start until the 25 frames have run.

Raw 1.09d `skills.txt` (read from the MPQs): Wearwolf and Wearbear both have `Delay` 25 and `InTown` 1.

So in 1.09d, switching forms takes: cast 1 (removes the form, starts the 25-frame lock), wait, cast 2 (morphs). There is no extra animation and no single-cast path.

## D2R 3.3 (93847): the skill function

`FUN_1405775b0(game, unit, skill id, skill level)` (rva `0x5775b0`) is the function behind D2R's Wearwolf and Wearbear (`srvdofunc` 116 for both). Read from the decompile:

```
iVar3 = FUN_1403351b0(unit, rec->aurastate);        // already in the cast skill's own form?
iVar4 = FUN_1404370b0(unit, rec->aurastate, 1);     // remove every state in the same states.txt group, incl. self
if (iVar4 == 0 || (iVar3 == 0 && skillrec->Param12 == 1)) {   // Param12 at skill record +0x1e4
    morph: form duration, timer, stat scaling (0x15e/0x15f), return 1;
} else {
    FUN_140436c70(game, unit, skill, level);        // apply globaldelay (+0x234) and localdelay (+0x238)
    return 0;
}
```

- `rec` is the skill's own record (`FUN_140097790`); `rec+0xa0` is the `aurastate` index (the form state, `wolf` or `bear`).
- `FUN_1404370b0(unit, state, include_self)` (rva `0x4370b0`): reads the state's `group` (`states` record `+0x1e`, a short); if it is 0, returns 0. Otherwise it walks every state and clears each one in the same group that the unit has (the cast state itself too when `include_self` is 1), removing its timer. Returns 1 if it cleared any.
- `states.txt` `group`: `wolf` (139) and `bear` (140) are both group 3, together with `maul`, `feralrage`, `monsterset` and `delerium`. The merged `states.txt` equals D2R's. So casting either form removes the other.
- `FUN_140436c70` (rva `0x436c70`) reads the skill's `globaldelay` and `localdelay` and starts them (`FUN_140439470` and `FUN_140439500`).

The three cases, with `Param12` 1 and 0:

| Unit state before the cast | `iVar3` | `iVar4` | `Param12` 1 | `Param12` 0 |
|---|---|---|---|---|
| no form | 0 | 0 | morph, return 1 | morph, return 1 |
| in the cast skill's own form (revert) | 1 | 1 | delay, return 0 | delay, return 0 |
| in the other form (switch) | 0 | 1 | **morph, return 1** | delay, return 0 |

The last row is the whole difference. With `Param12` 0, D2R does what 1.09d does: remove the form, start the delay, return 0, so a second cast morphs. The revert case already uses the same removal call in D2R, so there is no new code path.

## Do they differ

Yes, in the merged build today, by data.

| | Casting the other form's skill while shapeshifted |
|---|---|
| 1.09d | removes the form, returns 0, applies the 25-frame `Delay`; the next cast morphs |
| D2R 3.3, `Param12` 1 (merged build today) | removes the form and morphs in the same cast |
| D2R 3.3, `Param12` 0 | removes the form, applies the delay, returns 0 (same as 1.09d) |

| Item | 1.09d | D2R 3.3 |
|---|---|---|
| Wearwolf server function | `FUN_6fcdeac0` (rva `0xaeac0`) | `FUN_1405775b0` (rva `0x5775b0`) |
| Wearbear server function | `FUN_6fcdecd0` (rva `0xaecd0`) | `FUN_1405775b0` |
| Switch decision | none: other form -> remove only | `Param12` (skill record `+0x1e4`) |
| States a cast removes | the two form states | every state in the same `group` (wolf, bear, maul, feralrage, monsterset, delerium) |
| Delay after a remove-only cast | `Delay` (`rec+0xd0`) via `FUN_6fced0e0`, state 0x79 | `globaldelay` (`+0x234`) and `localdelay` (`+0x238`) via `FUN_140436c70` |
| Merged cells (rows 223, 228) | `Delay` 25 | `Param12` 1, `globaldelay` 25, `localdelay` 0, `restrict` 1, `State2` freeze, `State3` poison |

The merged `Wearwolf` and `Wearbear` rows (from a `merge_109d.py` run, `global/excel/skills.txt`) hold `Param12` 1 in both. The merge keeps D2R-only columns as D2R has them, and `Param12` is one.

## Overlap with other tickets

- **#39 (casting delay):** the 25-frame lock between the two casts is the shared unit-state 0x79 timer that #39 maps to `globaldelay`. Werewolf and Werebear already hold `globaldelay` 25, so once the switch goes through the remove-only branch the lock is right with no further change. Not repeated here.
- **#30 (shapeshift rate cap) and #31 (Werewolf/Werebear frames):** not touched. Neither depends on whether the switch is one cast or two.
- `docs/differences.md` rows for 223 and 228 ("Druid skill code differs ... uses the D2R function, owner decision #53") say the 1.09d code is not ported. This fix is consistent with that: it keeps D2R's function and selects its 1.09d-shaped branch through data.

## Build plan

One part, data only. Owner: the merge (not a plugin part, not a `patches` op).

1. In `merge/merge_109d.py`, after the skills table is merged, set the `Param12` cell of the rows named `Wearwolf` and `Wearbear` (records 223 and 228) to `0`. Write `0`, not blank: the merge already uses `0` for a cleared numeric cell, and D2R compares the cell as an integer against 1.
2. In `merge/table_gate.py`, add the matching statement (the gate states the merge's deliberate writes independently of the merge): `skills` rows 223 and 228, column `Param12`, value `0`.
3. Add a row to `docs/differences.md` next to the 223 and 228 rows: Werewolf and Werebear `Param12` 0, so casting the other form removes the current form and a second cast morphs (1.09d), instead of switching in one cast. Decision: cut (D2R 2.7 behavior removed). Link this doc and #32.
4. Run `merge/test_merge_109d.py` and `merge/test_table_gate.py`, adding a cell test for these two rows.

The ticket's "D2R 2.7 switches directly" is exactly `Param12` 1.

## Runtime test

Run as game check `shapeshift` (`tests/game/shapeshift_checks.py`, no plugin part): it reads the `wolf` and `bear` state bits of the client's player unit through a cast sequence and fails on stock D2R's one-cast switch. The original plan follows.

No game slot is used; local character, Druid with Werewolf and Werebear.

1. Build the merged tables with the change and load them. Give the character 1 point in Werewolf and 1 in Werebear, mana full.
2. Cast Werewolf from human form: the character becomes a werewolf. Cast Werebear: the character returns to human form and does **not** become a bear. Record the frame of each.
3. Press Werebear again at once (inside the 25-frame lock): refused (no mana spent, no change). After about 1 second (25 frames) cast Werebear: the character becomes a werebear.
4. Mirror: from werebear cast Werewolf, expect human form, then wolf on the second cast.
5. Revert: from werewolf cast Werewolf, expect human form with the 25-frame lock before the next cast.
6. Control with `Param12` 1 (the current merged tables): step 2 should switch directly in one cast. This confirms the cell is the switch.
7. Cast Feral Rage while a werewolf, then switch forms, and check no stray state icon is left (the group clear).
8. Check the skill bar icon and the shapeshift state icon after each step. The client reads `cltstfunc` 45 and the state, so a wrong icon points at the client question below.

## Not settled

- **1.09d client.** Settled in the review of #186: both clients (1.09d `0x6fabf3e0`/`0x6fabf420`, D2R `0x2b22e0`) pick the "undo" overlay only when the unit already has the cast skill's own form state, and neither reads `Param12`; a switch cast plays the target form's "into" overlay in both builds, so this is not a deviation.
- **D2R delay on the direct switch.** With `Param12` 1 the morph branch returns 1 and the delay is started elsewhere (the cast wrapper); where was not read. It does not matter for this fix, because the plan takes the `Param12` 0 branch, whose delay call `FUN_140436c70` was read.
- **What `Ordinal_11229` and `Ordinal_11230` do** (the 1.09d form-removal functions). Settled in the review of #186: the `Ordinal_10487` asserts after them check that the *other* form state is unset (after 11230 it checks 0x8c, after 11229 it checks 0x8b, after the morph it checks that the target state is not set yet); they do not show the removal. The removal is the ordinals themselves: `0x66010` (11230) clears 0x8b, frees its stat list and rescales life (stat 6) and stamina (10); `0x66340` (11229) clears 0x8c and rescales life. Not compared: whether D2R's group clear undoes the stats D2R scales on the form (0x15e, 0x15f); D2R's own revert goes through `FUN_1404370b0`, which the plan reuses.
- **Group removal beyond the two forms.** D2R's group clear also removes Maul and Feral Rage when a form is cast; 1.09d's two functions touch only the form states. Not compared in the Maul and Feral Rage skill code.
- **Merge `State1`..`State3` side finding (fixed in #188).** The converter (d2rAI-toolkit's `from_109d.py`) now writes 1.09d's form codes as `wolf` and `bear` (0 stays blank); the gate states every skill's cells (`FORM_STATES` in `merge/table_gate.py`) and the game check `formonly` casts Feral Rage and Maul in each form. What follows is the original finding. 1.09d's `State1`..`State3` cells for these two skills hold raw form codes (`0`, `1`, `2`). The merged rows hold `State2` freeze and `State3` poison, so the merge maps codes 1 and 2 to state names, while D2R's `restrict` and `State1`..`State3` columns mean "states the caster needs or must not have". That may make the merged rows refuse the cast in a state the 1.09d code did not look at. Not traced; out of scope here and needs its own look.
- **D2RCore.dll** was not searched for records pointing at the functions named here; the skill function is reached through `srvdofunc` 116 in the skills table.
