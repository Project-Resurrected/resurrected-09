# Cold Mastery and pierce against immune monsters (issue #34)

Research only. Nothing was built. Both builds were read in Ghidra and capstone on private copies of the projects: 1.09d (D2Game, D2Common) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`). Helper scripts only dumped code and tables. The rule under test: 1.09d "do not apply", D2R 3.3 "apply". The #33 research (`docs/research/lower-resist-33.md`, PR #159) was read and corrected by its review: the D2R 1/5 for curses lives in `FUN_14055bfb0` (RVA 0x55bfb0), not here.

## Verdict

**Code, one small exe patch, and one open question that only a runtime test can close.**

- **1.09d** (`FUN_6fcae350`, D2Game RVA 0x7e350): Cold Mastery lowers a fire/lightning/cold/poison target resist only when the target total is under 100, or when the target is a player. At 100 or more on a monster it is skipped. Pure immunity stays pure. There is no item pierce in 1.09d.
- **D2R 3.3**: Cold Mastery is an attacker-side pierce stat (`passive_cold_pierce`, 335) fed through `FUN_14044f8b0` (RVA 0x44f8b0), called from the shared resist function `FUN_1404523e0` (RVA 0x4523e0). `FUN_14044f8b0` skips a non-player defender whose incoming resist is 100 or more, but **only when `ctx+0x24` is non-zero** (`0x44f8f3`). When `ctx+0x24` is zero it goes on and subtracts the pierce. Static reading does not tell what sets `ctx+0x24`, so "D2R applies" is possible but not proved. **Not settled.**
- Cold Mastery and pierce do **not** go through `FUN_14055bfb0`. Cold Mastery is a positive attacker stat, not a negative statlist entry on the target. `FUN_14055bfb0` is the curse path (#33), so #34 does not share a part with #33.
- The fix, if the test shows D2R applies: one 4-byte patch at `0x44f8f3` in the exe (below). It is its own part. The formula difference (multiplicative against subtractive) is a separate, larger divergence and is not fixed by it.

## 1.09d

`FUN_6fcae350` is the per-resist-stat loop (chart at `0x6fd03858`, D2Game RVA 0x7e350). For the stat 0x2b (cold resist), read from the decompile and the call sites:

1. `iVar8 = Ordinal_10519(defender, stat)`: the defender's current total for the stat.
2. Cold Mastery is considered only when `iVar8 >= 1`, the attacker (`piVar10`) is unit type 0 or 1 (player or monster), and `Ordinal_10487(attacker, 0x49)` is non-zero (state 0x49 = 73, `coldmastery`).
3. Then: `if (iVar8 < 100 || defender type == 0)`: take the skill record (`Ordinal_10950(1, 0x41)`, skill id 65), its level with bonuses (`Ordinal_10968`), a percent from it (`Ordinal_11034`, the interpolation `((lvl*110)/(lvl+6))*(max-min)/100+min`, capped at max, over the skill record fields `+0xf0/+0xf4`), and
   `resist = resist - (pct * resist) / 100`. So it is **multiplicative** on the current total and applied **before** the player difficulty penalty.
4. A monster at 100 or more (and any non-player defender) skips step 3 entirely. That is the immune case.
5. Clamp for monsters is [-100, 100]. No 95 cap for monsters.

Which skills.txt cells feed `+0xf0/+0xf4` for Cold Mastery was not traced to a number. **Not settled** (the formula shape is settled, the percent per level is not).

## D2R 3.3

- Skill `Cold Mastery` (Id 65): `passivestate`=`coldmastery` (state 73, which carries `sunder-res-reduce`=1), `passivestat1`=`passive_cold_pierce` (335), `passivecalc1`=`ln12`, Param1=20, Param2=5.
- The shared function `FUN_1404523e0` calls, in order, `FUN_14044f6d0` at `0x452444` (the Sunder Charm path, per the #33 review, not Cold Mastery) and `FUN_14044f8b0` at `0x452452` (pierce). It then tests `ctx+0x24` at `0x452459`; when that is zero and the stat is not 0x24 or 0x25, it adds the difficulty penalty (`[rax]`, skipped when the mode byte `+0x106` is 1). Then the caps: `MOV ECX,0x4b` at `0x4524a5`, `CMP [R14+8],0x24 / MOV EAX,0x32 / CMOVZ` at `0x4524d0`, `MOV EAX,0x5f` at `0x4524dd`, and the -100 floor `MOV ECX,0xffffff9c` at `0x4524c4` and `0x4524e7`.
- `FUN_14044f8b0`, read from the disassembly:
  - `0x44f8cf`: `CMP [RDX+0x10],-1; JE out` (a row without a pierce stat does nothing).
  - `0x44f8e5`: `CALL 0x140092a10` on the defender: non-zero is taken as a player.
  - `0x44f8ee..0x44f8f7`: for a non-player, `CMP ESI,0x64; JL go` then `CMP [RBX+0x24],0; JNE out`. So a non-player at 100 or more is skipped **if `ctx+0x24` is non-zero**, and not skipped if it is zero.
  - `0x44f90c`: `R15D` is the attacker's total of the pierce stat (`FUN_1402f5020`). Zero returns.
  - `0x44f923`: for a player defender, `ESI -= R15D` and return. No 1/5 here.
  - For a non-player, the base (`FUN_1402f48c0`) of the defender's immunity stat is tested against 100; entries of states with the `sunder-res-reduce` mask (`0x141d996d8`) count at `value/5` (truncating, `0x44f9ff`, magic `0x66666667`), other entries in full; the result is subtracted from `ESI` at `0x44fa67` or `0x44fa7b`.
- `Cold Mastery` therefore reduces by a **flat** stat value (the `ln12` level curve), not by a percent of the current resist. When the defender's base is 100 or more (an unbroken immunity), the Cold Mastery state counts at one fifth.
- Item pierce (`item_pierce_*`, 305-308) is a separate stat set in the item table; whether an item pierce stat reaches `FUN_14044f8b0` through the same row field (+0x10) as the passive stats (333-336) was **not settled**. The `item_pierce_*_immunity` stats (187-193) are inferred as the row field (+0x14) read by the immunity part; the row table and the caller of `0x4523e0` were not located, so both are inferred, not read.

## Differences

| # | Case | 1.09d | D2R 3.3 | Fix |
|---|------|-------|---------|-----|
| 1 | Monster at 100 or more, Cold Mastery or pierce | skipped | skipped if `ctx+0x24` != 0; applied if zero (not settled which) | exe patch, 4 bytes, if the test shows applied |
| 2 | Form of the reduction | `r -= pct*r/100` (multiplicative) | `r -= stat` (flat) | not data-fixable; needs a rewrite of the `ln12` result into a percent. Not settled |
| 3 | Defender base resist 100 or more, mastery state | n/a (skipped) | state counts at 1/5 | follows row 1 |
| 4 | Item pierce | none | `item_pierce_*` (305-308) stats | out of scope for 1.09d parity: items carrying them do not exist in the 1.09d set. Not settled whether they reach the same code |
| 5 | Player defender | applies, before difficulty penalty | applies, then penalty at `0x452459` | same order; formula differs as row 2 |
| 6 | Clamp | monster [-100, 100], no 95 cap | -100 floor, caps at `0x4b` / `0x5f` / `0x32` by stat | owned by `dr_cap.cpp` for the physical cap; the resist caps are not part of #34 |

## Does D2RCore.dll hold the live copy of 0x4523e0?

Read as a static check: D2RCore's hook list (31 records of 24 bytes, file `0x70f258..0x70f528`) has no record whose target is `0x4523e0`, `0x44f6d0` or `0x44f8b0`, and no code in D2RCore holds the body or the constants of the resist function (`0x4b`, `0x5f`, `0x32` beside a -100 clamp, or `0x66666667`). The exe references to `0x4523e0` are `.rdata` unwind entries, not callers. So the static answer is **the live copy is the exe's**. Whether D2RCore installs a detour at runtime on `0x4523e0` is **not settled** (the slot B entries are filled at run time). The runtime test below reads the live bytes.

## Fix design if the test shows "applied"

One part, `plugin/09-rules/pierce_immune.cpp`, patching only the exe, behind the stamp 0x6ab3782c with `PatchBytes` as in `dr_cap.cpp`:

| Site (RVA) | Expected | Patched | Meaning |
|---|---|---|---|
| `0x44f8f3` | `83 7b 24 00` (`CMP [RBX+0x24],0`) | `83 c8 01 90` (`OR EAX,1; NOP`) | ZF is 0, so the `JNE` at `0x44f8f7` is always taken for a non-player defender at 100 or more. EAX is dead here (the next read of EAX is the return of the call at `0x44f907`). |

Not changed by this: the one-fifth rule, the player path, the Sunder Charm part (`0x44f6d0`) which runs first and may already have taken the value below 100. Row 2 (the form) stays as D2R. The part does not share bytes with #33, whose fix is in `FUN_14055bfb0`.

## Settled

- 1.09d: Cold Mastery is gated on state 0x49, total at least 1, and (total under 100 or defender is a player). Pure immunity is untouched. It is multiplicative, before the player difficulty penalty.
- D2R: Cold Mastery is the pierce stat 335 from state 73 and reaches `FUN_14044f8b0` from `FUN_1404523e0`; it does not use `FUN_14055bfb0`.
- D2R: a player defender is never skipped; a non-player at 100 or more is skipped exactly when `ctx+0x24` is non-zero.
- D2RCore has no copy of the resist body.

## Not settled

- What sets `ctx+0x24`, and its value in a normal melee or spell hit on a monster. This decides row 1.
- The 1.09d percent per level (skills.txt cells into `+0xf0/+0xf4`) and the D2R `ln12` formula. Needed only for row 2.
- Whether item pierce stats reach `FUN_14044f8b0`, and the row table (+0x10 as 335, +0x14 as 187).
- Whether D2RCore detours `0x4523e0` at runtime.
- The other callers of `FUN_14055bfb0` were not re-read here.

## Runtime test (no game slots used here; run it in a test session)

1. Stamp check: read the u32 at the image timestamp; it must be 0x6ab3782c, else stop.
2. Live bytes: read 16 bytes at RVA `0x4523e0` and at `0x44f8f3`. Expected at `0x44f8f3`: `83 7b 24 00 0f 85`. If the first bytes of `0x4523e0` are not `48 89 6c 24 18 56 41 54`, D2RCore (or something else) has detoured it; stop and report.
3. Spawn a cold-immune monster (a Frozen Horror, cold immune; the console spawn procedure is in `docs/research/test-spawns.md`). Give a Sorceress Cold Mastery level 1, then 20, and cast a Frozen Orb (cold). Compare the damage against the same cast with the skill at 0 on the same monster. If equal, row 1 resolves as "skipped" and the patch is not needed.
4. Set a breakpoint or an inline log at `0x44f8f3`; log `ctx+0x24`, `ESI` and `R15D` on the first cast. `ctx+0x24` zero with `ESI >= 100` on a monster proves "applied".
5. Repeat with a monster that has 50 percent cold resist: log `ESI` before and after the call (`0x452452` and `0x452457`). The difference must equal the pierce stat total (flat) in D2R. For 1.09d compare against `r - pct*r/100`.
6. After the part is built: repeat step 3; the immune monster must take no extra damage, and the 50 percent monster must be unchanged from step 5.
