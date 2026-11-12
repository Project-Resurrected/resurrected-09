# Cold Mastery and pierce against immune monsters (issue #34)

Research only. Nothing was built. Both builds were read in Ghidra and capstone on private copies of the projects: 1.09d (D2Game, D2Common) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`). Helper scripts only dumped code and tables. The rule under test: 1.09d "do not apply", D2R 3.3 "apply". The #33 research (`docs/research/lower-resist-33.md`, PR #159) was read and corrected by its review: the D2R 1/5 for curses lives in `FUN_14055bfb0` (RVA 0x55bfb0), not here.

## Verdict

**D2R very likely matches 1.09d for an unbroken immunity on a monster (settled statically, to be confirmed at runtime). The one real deviation is the form of the reduction (flat against percent), which is code.**

- **1.09d** (`FUN_6fcae350`, D2Game RVA 0x7e350): Cold Mastery lowers a fire/lightning/cold/poison target resist only when the target total is at least 1, and under 100 or the target is a player. A monster at 100 or more is skipped (a hireling too, it is unit type 1). Pure immunity stays pure. There is no item pierce in 1.09d.
- **D2R 3.3**: Cold Mastery is an attacker-side pierce stat (`passive_cold_pierce`, 335) fed through `FUN_14044f8b0` (RVA 0x44f8b0), called from the shared resist function `FUN_1404523e0` (RVA 0x4523e0). `FUN_14044f8b0` skips a defender whose incoming resist is 100 or more when `ctx+0x24` is non-zero (`0x44f8f3`).
- **`ctx+0x24` is the "defender is a non-hireling monster" flag.** Its four uses (table below) match the four conditions 1.09d keys on the monster test. The code that builds the ctx has no static caller (see the D2RCore section), so this is read from the uses, not from the setter. Runtime step 4 confirms it. So D2R skips Cold Mastery and pierce on a monster whose total is 100 or more, as 1.09d does, and row 1 is **not** a deviation.
- Cold Mastery and pierce do **not** go through `FUN_14055bfb0`. Cold Mastery is a positive attacker stat, not a negative statlist entry on the target. `FUN_14055bfb0` is the curse path (#33), so #34 does not share a part with #33.
- **No exe patch is proposed.** The 0x44f8f3 patch from the first draft is dropped: by the flag reading it would only change defenders with `ctx+0x24 == 0` (players and hirelings), making a player with 100 or more raw resist ignore pierce, which 1.09d never does. It is not needed if step 4 shows `ctx+0x24 != 0` on monsters.
- The remaining deviation is row 2 (flat against percent). Build plan below.

### `ctx+0x24` against 1.09d's monster test

Read from the disassembly of both (`FUN_1404523e0`, `FUN_14044f6d0`, `FUN_14044f8b0` on the dump; `FUN_6fcae350` in D2Game).

| Use of `ctx+0x24` | D2R | 1.09d counterpart (`FUN_6fcae350`) |
|---|---|---|
| Difficulty resist penalty | added only when `ctx+0x24 == 0` (0x452459) | added only for a player or hireling defender (0x7e52a: `[EBP]==0`, else the hireling test `0x6fcf4bfc`) |
| Max-resist cap `min(75 + max stat, 95)` | only when `ctx+0x24 == 0` (0x45249c) | only when `[EBP] != 1` or hireling (0x7e570) |
| Sunder "to 95" (`FUN_14044f6d0`, `JE` out at 0x44f707) | only when `ctx+0x24 != 0` | no counterpart; Sunder charms affect monsters only |
| Pierce skip at total 100 or more (0x44f8f3) | only when `ctx+0x24 != 0` | skipped for any non-player (0x7e4dc: `CMP EDI,0x64; JL go; CMP [EBP],0; JNZ skip`) |

Known, accepted difference: a **hireling**. 1.09d skips pierce on a hireling at 100 or more (unit type 1, not 0); D2R treats it as `ctx+0x24 == 0` and pierces it. Not worth a patch.

## 1.09d

`FUN_6fcae350` is the per-resist-stat loop (chart at `0x6fd03858`, D2Game RVA 0x7e350). For the stat 0x2b (cold resist), read from the decompile and the call sites:

1. `iVar8 = Ordinal_10519(defender, stat)`: the defender's current total for the stat.
2. Cold Mastery is considered only when `iVar8 >= 1`, the attacker (`piVar10`) is unit type 0 or 1 (player or monster), and `Ordinal_10487(attacker, 0x49)` is non-zero (state 0x49 = 73, `coldmastery`).
3. Then: `if (iVar8 < 100 || defender type == 0)`: take the skill record (`Ordinal_10950(1, 0x41)`, skill id 65), its level with bonuses (`Ordinal_10968`), a percent from it (`Ordinal_11034`, the interpolation `((lvl*110)/(lvl+6))*(max-min)/100+min`, capped at max, over the skill record fields `+0xf0` (min) and `+0xf4` (max)), and
   `resist = resist - (pct * resist) / 100`. So it is **multiplicative** on the current total and applied **before** the player difficulty penalty.
4. A monster at 100 or more (and any non-player defender) skips step 3 entirely. That is the immune case.
5. Clamp for monsters is [-100, 100]. No 95 cap for monsters.

`Ordinal_11034` (D2Common export 11034, read from the asm) is the diminishing curve `min + ((lvl*110)/(lvl+6)) * (max-min) / 100`, capped at `max`. By the #159 offsets (Param3/4 at `+0xf8/+0xfc`, Param5/6 at `+0x100/+0x104`; not re-read here) record `+0xf0/+0xf4` are **Param1/Param2**. D2R's `ln12` is `par1 + (lvl-1)*par2` over the same two cells, and the merge takes 1.09d's cells (Param1 = 10, Param2 = 100, not D2R's 20/5) but keeps `passivecalc1=ln12` (found by the cycle-2 review of #164). So until #172 the merged game gave a flat pierce of `10 + 100*(lvl-1)`: 110 at level 2 and 1910 at level 20, and every non-immune monster went to the -100 floor. Built in #172 (below): 23 at level 1, 85 at level 20.

## D2R 3.3

- Skill `Cold Mastery` (Id 65): `passivestate`=`coldmastery` (state 73, which carries `sunder-res-reduce`=1), `passivestat1`=`passive_cold_pierce` (335), `passivecalc1`=`ln12`, Param1=20, Param2=5.
- The shared function `FUN_1404523e0` calls, in order, `FUN_14044f6d0` at `0x452444` (the Sunder Charm path, per the #33 review, not Cold Mastery) and `FUN_14044f8b0` at `0x452452` (pierce). It then tests `ctx+0x24` at `0x452459`; when that is zero and the stat is not 0x24 or 0x25, it adds the difficulty penalty (`[rax]`, skipped when the mode byte `+0x106` is 1). The call at `0x452484` is the same `return 0` stub, so the `[diff+0x80]` floor at `0x45248d` is dead and the `0x4524c0` branch is always taken. Then the caps: `MOV ECX,0x4b` at `0x4524a5`, `CMP [R14+8],0x24 / MOV EAX,0x32 / CMOVZ` at `0x4524d0`, `MOV EAX,0x5f` at `0x4524dd`, and the -100 floor `MOV ECX,0xffffff9c` at `0x4524c4` and `0x4524e7`.
- `FUN_14044f8b0`, read from the disassembly:
  - `0x44f8cf`: `CMP [RDX+0x10],-1; JE out` (a row without a pierce stat does nothing).
  - `0x44f8e5`: `CALL 0x140092a10` on the defender. `FUN_140092a10` is a shared stub, `XOR AL,AL; RET` (`return 0`, 200+ callers, folded). It is **not** a player test. The `TEST AL,AL; JNZ` at `0x44f8ea` is never taken.
  - `0x44f8ee..0x44f8f7`: for every defender, `CMP ESI,0x64; JL go` then `CMP [RBX+0x24],0; JNE out`. So a defender at 100 or more is skipped **if `ctx+0x24` is non-zero** (a monster, per the table above), and not skipped if it is zero (a player or hireling).
  - `0x44f90c`: `R15D` is the attacker's total of the pierce stat (`FUN_1402f5020`). Zero returns.
  - `0x44f91a..0x44f923`: a second call to the same stub; the `ESI -= R15D` branch at `0x44f923` is dead code. There is no separate player path.
  - For every defender that gets here, the base (`FUN_1402f48c0`) of the defender's immunity stat is tested against 100; entries of states with the `sunder-res-reduce` mask (`0x141d996d8`) count at `value/5` (truncating, `0x44f9ff`, magic `0x66666667`; the test is the `SETGE R12B` at `0x44f980`, on the **base**), other entries in full; the result is subtracted from `ESI` at `0x44fa67` or `0x44fa7b`.
- `Cold Mastery` therefore reduces by a **flat** stat value (the `ln12` level curve), not by a percent of the current resist. When the defender's **base** is 100 or more, the Cold Mastery state counts at one fifth. On a monster that needs total under 100 to reach the loop at all (a broken immunity), because an unbroken one is skipped before it.
- Item pierce (`item_pierce_*`, 305-308) is a separate stat set in the item table; whether an item pierce stat reaches `FUN_14044f8b0` through the same row field (+0x10) as the passive stats (333-336) was **not settled**. The `item_pierce_*_immunity` stats (187-193) are inferred as the row field (+0x14) read by the immunity part; the row table and the caller of `0x4523e0` were not located, so both are inferred, not read.

## Differences

| # | Case | 1.09d | D2R 3.3 | Fix |
|---|------|-------|---------|-----|
| 1 | Monster at 100 or more, Cold Mastery or pierce | skipped | skipped (`ctx+0x24 != 0` on a monster, by the table above) | none; **same**, confirm with runtime step 4. Hireling edge: 1.09d skips at 100 or more, D2R pierces; known, accepted |
| 2 | Form of the reduction | `r -= pct*r/100` (multiplicative), only when total is at least 1 (0x7e4c1 `TEST EDI,EDI; JLE`) | `r -= stat` (flat); also pushes a resist of 0 or below further down, to the -100 floor (`0x4524c4`) | code; not data-fixable. Build plan below |
| 3 | Defender **base** 100 or more but total under 100 (a broken immunity), mastery state | gates on the total, so Cold Mastery applies in full | the state counts at 1/5 (`SETGE R12B` at 0x44f980) | differs if reachable. After #33's fix (curses skip at total 100 or more) a monster in this state should be unreachable from curses; whether any other source reaches it is not settled. No part of its own; depends on #33 |
| 4 | Item pierce | none | `item_pierce_*` (305-308) stats | out of scope for 1.09d parity: items carrying them do not exist in the 1.09d set. Not settled whether they reach the same code |
| 5 | Player defender (`ctx+0x24 == 0`) | applies (type 0 is never skipped), before the difficulty penalty | pierce is applied first, then the penalty at `0x452459`: same order. There is no separate player path (`FUN_140092a10` is a stub), so a player with base 100 or more gets row 3's 1/5 where 1.09d applies in full | formula as row 2. The 1/5 for a player is narrow (PvP, or a monster with a pierce stat against 100+ raw resist) and not settled |
| 6 | Clamp | monster [-100, 100], no 95 cap | -100 floor, caps at `0x4b` / `0x5f` / `0x32` by stat | the resist caps are not part of #34 |

## Does D2RCore.dll hold the live copy of 0x4523e0?

Static checks, redone on the dump and on `D2RCore.dll` (stamp 0x6ab37824):

- D2RCore holds a list of 24-byte records (file `0x70f258..0x70f528`, 31 records, in `.data`), each an RVA followed by 20 zero bytes at rest. The record at file **0x70f378 holds RVA 0x4523e0**. Its neighbours are the rest of the damage family: 0x44ce80, 0x451820, 0x451570, 0x452240, 0x44a9b0, then 0x581bd0 and 0x426d20 just before it, 0x48b720 and 0x48b890 just after it. `0x44f6d0` and `0x44f8b0` are not in the list. (The first draft said the list had no record for `0x4523e0`; that was wrong.)
- **0x4523e0 has no static caller in the exe.** On the whole dump: no `E8`/`E9` rel32 to it, no RIP-relative reference to it, and the only words with that value are the `.rdata`/`.pdata` unwind entries (`0x2125db0`, `0x2125dc0`) plus unaligned byte matches. The ctx is built by code that is not visible statically.
- Per the review (not redone here): no RIP-relative reference to the list slot in `D2RCore.dll`'s `.text`.
- D2RCore `.text` holds no -100 clamp with `0x4b` and `0x5f` nearby (searched). `0x66666667` itself occurs 42 times in D2RCore `.text`, as ordinary divide-by-10 code, so it is not a marker.

So the exe body is the only copy of the code, but who calls it, and whether D2RCore detours it through the list at run time, is **not settled**. Runtime step 2 (entry bytes) only shows the bytes are intact; it does **not** prove the function runs. Only the step 4 breakpoint hit does.

## Build plan for row 2 (flat against percent)

Not built. Code: one part `plugin/09-rules/cold_mastery_pct.cpp` plus a data cell. Owner: synpoox, as the ticket assignee (the orchestrator dispatches it).

1. Data: set the `passivecalc1` of Cold Mastery so stat 335 carries the 1.09d percent: `min + ((lvl*110)/(lvl+6)) * (max-min) / 100`, capped at `max`, with `min`/`max` = Param1/Param2. Whether the skills.txt calc grammar can express this (integer division, the cap) is not checked.
2. Code: in `FUN_14044f8b0`, replace the flat subtraction for stat 335 (the live sites are `0x44fa67` / `0x44fa7b`; `0x44f923` is dead) with `ESI -= pct*ESI/100`, and skip when `ESI < 1`. Gate on the stamp 0x6ab3782c and check the expected bytes with `PatchBytes`. Keep the one-fifth rule as D2R has it (row 3).
3. Check that the other pierce rows (fire, lightning, poison, items 305-308) are unchanged, since they share the code.
4. Test: runtime steps 5 and 6 below.

## Settled

- 1.09d: Cold Mastery is gated on state 0x49, total at least 1, and (total under 100 or defender is a player). Pure immunity on a monster or hireling is untouched. It is multiplicative, before the player difficulty penalty. The percent is `Ordinal_11034` over the skill record `+0xf0/+0xf4`.
- D2R: Cold Mastery is the pierce stat 335 from state 73 and reaches `FUN_14044f8b0` from `FUN_1404523e0`; it does not use `FUN_14055bfb0`.
- D2R: `FUN_140092a10` is a `return 0` stub; there is no player path in `FUN_14044f8b0`.
- D2R: a defender at 100 or more is skipped exactly when `ctx+0x24` is non-zero, and the four uses of `ctx+0x24` match 1.09d's monster test, so it reads as the non-hireling-monster flag (to confirm at runtime).
- D2RCore's list holds the record for `0x4523e0` (file 0x70f378); D2RCore has no copy of the resist body.

## Not settled

- What builds the ctx and sets `ctx+0x24` (no static caller of `0x4523e0`), and its value on a normal hit on a monster. Runtime step 4 confirms the reading above.
- Whether D2RCore detours `0x4523e0` at run time.
- The D2R `ln12` formula, and the per-level percent. Needed only for row 2.
- Whether item pierce stats reach `FUN_14044f8b0`, and the row table (+0x10 as 335, +0x14 as 187).
- Row 3 and the player case in row 5: whether the state is reachable apart from curses.
- The other callers of `FUN_14055bfb0` were not re-read here.

## Runtime test (no game slots used here; run it in a test session)

1. Stamp check: read the u32 at the image timestamp; it must be 0x6ab3782c, else stop.
2. Live bytes: read 16 bytes at RVA `0x4523e0` and at `0x44f8f3`. Expected at `0x44f8f3`: `83 7b 24 00 0f 85`. If the first bytes of `0x4523e0` are not `48 89 6c 24 18 56 41 54`, D2RCore (or something else) has detoured it; stop and report. This only shows the bytes are intact. It does not show the function runs.
3. Spawn a cold-immune monster (a Frozen Horror, cold immune; the console spawn procedure is in `docs/research/test-spawns.md`). Give a Sorceress Cold Mastery level 1, then 20, and cast a Frozen Orb (cold). Compare the damage against the same cast with the skill at 0 on the same monster. **Expected: equal** (skipped, as 1.09d). If the damage is higher, `ctx+0x24` is zero on monster hits and row 1 is a real deviation; stop and report, no patch is proposed here.
4. Set a breakpoint or an inline log at `0x44f8f3`; log `ctx+0x24`, `ESI` and `R15D` on the first cast. **Expected: `ctx+0x24` non-zero with `ESI >= 100` on the monster.** This hit is the only proof the function runs on this path. A zero is the contrary result of step 3.
5. Repeat with a monster that has 50 percent cold resist: log `ESI` before and after the call (`0x452452` and `0x452457`). The difference must equal the pierce stat total (flat) in D2R. For 1.09d compare against `r - pct*r/100`.
6. After the row 2 part is built: repeat steps 3 and 5; the immune monster must still take no extra damage, and the 50 percent monster must drop by `pct*r/100`.

## Built in #172 (row 2)

- **Data.** The merge writes `min(par1+((110*lvl)/(lvl+6)*(par2-par1)/100),par2)` to Cold Mastery's `passivecalc1` (and `calc1`, which the skill tab's `desccalca1` reads as `clc1`), the shape Energy Shield ships as `ES_ABSORB`: 23 at level 1, 34 at level 2, 85 at level 20, 100 from level 60.
- **Code.** `plugin/09-rules/cold_mastery_pct.cpp` hooks the entry of `FUN_14044f8b0` (0x44f8b0, bytes checked by the inline hook; a mismatch leaves it off). A mid-body patch at the two `SUB`s cannot gate on the stat, because RBP (the row pointer) is reused inside the body. For row stat 335 the hook calls the original and takes `pct = incoming - returned` (the original subtracts exactly `EDI+EBP`, or nothing when it skipped), then returns `incoming - pct*incoming/100` when `incoming >= 1`, otherwise `incoming` unchanged. Immune monsters (original skipped, `pct = 0`) come out unchanged.
- **Item pierce.** `properties.txt` maps item "-% enemy cold resistance" (`pierce-cold`) to the same stat 335, so it takes the same percent path. No merged item carries it.
- **Kept from D2R.** The 1/5 weight when the defender's base resist is 100 or more (row 3, practically unreachable), and a hireling at 100 or more is pierced (row 1 edge).
- **Game check** (`tests/game/cold_mastery_checks.py`, run `pr172`): a 50% cold resist monster went 50 -> 39 at level 1 (23%) and 50 -> 8 at level 20 (85%); a cold-immune Frozen Horror (resist 100) came out 100.
