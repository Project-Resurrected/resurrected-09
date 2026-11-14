# Dual-wield attack rate and the shapeshift rate cap (issue #30)

Research only. Nothing was built. Static reading only; the game was not run. One caveat on method: the binaries were read with pefile and capstone (disassembly dumped to text and read by hand) on private copies kept in the agent's scratchpad, not in Ghidra projects. The binaries are 1.09d `D2Common.dll` (stamp 0x3c06fdcc, base 0x6fd40000), the D2R dump `D2RLoader_6ab3782c_dump.exe` (stamp 0x6ab3782c, base 0x140000000; raw = virtual, so RVA = file offset; all D2R addresses below are RVAs) and `D2RCore.dll` (stamp 0x6ab37824). Every "same" below was read by hand in both builds (and re-read in the fix cycle after review). Anything not read, or not proven, is under "Not settled" and marked so in the table. 1.09d `D2Game.dll` (stamp 0x3c06fed8, base 0x6fc30000) was also read, for the frame estimator question only.

## Verdict

**Code.** The rule in the issue is right in outline, with corrections from the reading and from review.

1. **Dual-wield formula: it differs for both hands.** Both builds have one function that sets a unit's animation rate: 1.09d D2Common Ordinal 10376 (`0x6f390`, VA `0x6fdaf390`) and D2R `0x350b40`. Both start from `stat 0x44 (attackrate) + diminished sum of the attack-speed stats`, and both then apply a dual-wield step to Barbarians and Assassins holding two melee weapons. Write `A`, `B` for the right-hand and left-hand weapon's own stat 0x44, `s = A + B`, `r_h` for everything else in the rate when hand `h` is the only weapon counted (gear, skills and that weapon's own IAS after diminishing), and `v_h = r_h + (A or B)` for hand `h`'s full single-hand rate.
   - **1.09d** counts only the swing weapon's stat list. `0x6fdaf894` re-attaches the swing weapon with `0x6fda9190(unit, item, 1)` (flag 1 clears list flag `0x400`, flag 0 sets it, i.e. disabled) and the inventory's active weapon (`0x6fd802e0`) with flag 0, when the two differ. When the swing weapon is the active one, no swap happens and the other hand is disabled by the previous call (see below). The sum then adds `trunc(s/2) - A` (`cdq/sub/sar`, toward zero), where `A` is always the slot-4 item, whatever hand swings. Result: **right swing `r_R + trunc(s/2)`; left swing `r_L + B - A + trunc(s/2)`**. In both cases that is `v_swing - A + trunc(s/2)`.
   - The swap is undone only after the rate is stored: `0x6fdafa12` calls `0x6fdb1c00(unit, 1)`, which re-attaches the active weapon with flag 1 and, if the swing weapon differs, detaches it and re-attaches it with flag 0. `0x6fdb1b60` is the same swap as a standalone function. So during the sum a left swing sees the left weapon's stat 0x44 (`B`) and only its IAS, and the asymmetric form in the issue is what 1.09d computes.
   - **D2R** computes each hand's full rate, IAS included: it activates the first hand (`0x34f0b0`), `v1 = stat44 + 0x3516c0(unit, 0)` (call at `0x35137b`), then the second hand, `v2` (call at `0x3513c3`), restores the current weapon (`0x34bf60`) and uses `trunc((v1 + v2)/2)`, i.e. `trunc((r_1 + r_2 + s)/2)`. This does not depend on which hand swings.
   - **Differences.** (a) *Weapon IAS:* D2R averages the two hands' IAS, 1.09d counts only the swing weapon's. (b) *Rounding:* 1.09d gives `r + trunc(s/2)`, D2R gives `trunc((2r + s)/2)`. These differ by 1 when `s` is odd and negative and `2r + s > 0`. (c) *Left swing:* 1.09d adds `B - A` on top.
   - **Worked cases** (other terms zero, floor and cap ignored, `dim(x) = x*120/(x+120)`). Rounding: `r = 100`, `s = -15` (for example Legend Sword -15 with a speed-0 weapon): 1.09d `100 + trunc(-7.5) = 93`; D2R `trunc(185/2) = 92`. Odd speed values on weapons a Barbarian can hold in one hand, from the reviewer's reading of D2R 3.3 base `weapons.txt` (1.09d values not checked): Legend Sword -15, Highland Blade -5, Colossus Blade 5. IAS: `A = B = 0`, right weapon IAS 0, left weapon IAS 40 (`dim(40) = 30`): right swing 1.09d `0`, D2R `trunc((0 + 30)/2) = 15`; left swing 1.09d `30`, D2R `15`. Left asymmetry: `A = -20`, `B = 30`, equal IAS: 1.09d right `r + 5`, left `r + 30 + 20 + 5 = r + 55`; D2R both `r + 5`.
   - The hook is therefore **needed for any dual-wield pair** with unequal weapon IAS or an odd-negative `s`, and for every left-hand swing. It is not conditional on the runtime test.
   - Caveat for 1.09d: "the other hand is already disabled" relies on the call before. After a call, the active weapon is enabled and a different swing weapon is disabled. The flag state right after equipping (before any call) was not read, so the very first swing after an equip or weapon swap may differ. Not settled.
2. **Stat 213.** D2R adds `GetStat(unit, 0xd5)` (213) to the attack rate after the dual-wield step (`0x351429`). Row 213 of D2R's base `itemstatcost.txt` is `passive_mastery_attack_speed`. 1.09d has no such stat. No skill or item row in the 3.3.0 base data names it, so it is probably 0 on a unit unless code or another table sets it. Not settled whether any D2R code writes it.
3. **Cap (belongs to #31).** Both builds clamp the attack rate to a floor of 15 and a top of 175 (`0xaf`). D2R raises the top to **250 (`0xfa`)** when the unit is a player (type 0), has a state in the `meleeonly` state mask (mask index 0x27 = 39; `0x336280(unit, 0x27)`) and `0x336090(unit)` is non-zero (`unit[0x128] & 8`). The `states.txt` field table at `0x307570` (name, type 0x1d, mask index) maps mask 39 to `meleeonly`: wolf (139) and bear (140) in the 3.3 base. 1.09d has **no mask test and no cap exception** in this function: the clamp is 15..175 always, and it tests states 139/140 by ID, only for the base swap after the clamp.
   - The cap is not moot under the ratio override. At `0x351535`, `imul r15d, [rax+0xc]` multiplies the **clamped** rate into the form frame ratio, and the pre-override result at `0x351490` is replaced. So for a shapeshifted player the 250 reaches the output only through that line. Patching 250 to 175 alone does not give 1.09d werewolf speed, because 1.09d has no such ratio (it swaps the base via `0x6fda65c0`).
   - **Ownership.** #31's D2R rule is "2.4 formula, cap +150%", and 250 is that +150%. The 250 cap, at both sites, is therefore **#31's**. #30 does not patch it, and #30's hook is written to leave shapeshifted units alone. #31 builds the cap and the ratio handling as one change.

So the patch for #30 is: hook the dual-wield step so it is 1.09d's form (needed, not conditional), do nothing about 213 unless the runtime test finds it non-zero, and leave the cap and the shapeshift base to #31.

**Reached directly.** `0x350b40` is called directly (`E8`/`E9`) from 38 sites in the game image and is not routed through a D2RCore record. An inline hook in the game image covers every caller. It does not cover the second dual-wield site below.

**Second dual-wield site: the frame estimator `0x56ac00`.** See the section further down. A hook on `0x350b40` does not reach it. It averages the two hands' frame counts, and its 1.09d counterpart was not found, so it is **not settled**.

## 1.09d: the function

D2Common Ordinal 10376, `0x6f390` (VA `0x6fdaf390`), `ret 4`, argument `(unit)`. It stores the result in `[unit+0x58]` and `[unit+0x48]` and then calls `0x6fdb1c00(unit, 1)`.

Per-kind helper (inlined): a table at `0x6fdc2038`, stride 20, `{flag, const, stat, stat, stat}`; kinds 0 attack (stats 92, 93, 94), 1 hit recovery (98, 99, 100), 2 cast (104, 105, 106), 3 block (101, 102, 103), 4 walk/run (95, 96, 97); const 120 for 0..3 and 150 for 4. The value is `v * c / (v + c)` when the flag is 1 and `v` is not 0. D2R sums a single stat per kind (93, 99, 105, 102, 96). D2R names stats 92 and 94 `item_levelreq` and `item_levelreqpct`. Whether 1.09d stats 92 and 94 are those stats, and whether they are ever non-zero on a unit, is **not proven**: `merge/placeholders-109d.tsv` lists both as D2R rows with no 1.09d row, and `merge/ids-itemstatcost.tsv` has no 92 or 94 entry, which points to 0 but is not a reading of the 1.09d code. The kind-0 sum is therefore **not settled**, not "same".

The per-mode table (stride 20) is identical for players in both builds (`0x6fdc1c28` and D2R `0x1d003b0`). Attack-type modes are 7, 8, 11, 12.

Attack path from `0x6fdaf8ec`:

1. `ebx` = diminished sum of kind 0. `edi` = stat 0x44 of the unit + `ebx`. A preceding block compares the swing weapon (`0x6fdb0d10(unit, 1)`, chosen by the current skill) with the inventory's default weapon (`0x6fd802e0(inv)`); if they differ it swaps item stat lists (`0x6fda99e0` / `0x6fda9190`) so the unit's stat reflects the swing weapon. The swap is undone by `0x6fdb1c00(unit, 1)` after the store (step 6).
2. If `0x6fdb2640(unit)` (dual-wield class: player class 4 Barbarian or 6 Assassin; monster classes 0x1a1-0x1a2): A = item in inventory slot 4 and B = item in slot 5 (`0x6fd80280(inv, n)`), each valid (`0x6fd92720`) and of type 0x2d (`0x6fd90090(item, 0x2d)`). If both pass: `edi += (statA44 + statB44 - sign)/2 - statA44` (halving toward zero). `ebx` and `edi` here hold only the swing weapon's IAS and stat 0x44, because the other hand's list is disabled.
3. Sequence mode (type 0, mode 0x12): `edi -= 0x1e`.
4. Clamp 15..175, always.
5. If state 0x8b (139, wolf) or 0x8c (140, bear) is set, the base `[ebp+0xc]` is replaced by `0x6fda65c0(unit)` when non-zero: `((unit[0x54] >> 8) << 8) / divisor`, divisor `0x13` or `0x6fd92c20(unit, swing weapon)`. This is #31's frame-table path; not repeated here.
6. Scale `rate * animrecord_base / 100` (magic divide 0x51eb851f, then `shr 5`). Store, then `0x6fdb1c00(unit, 1)`, which re-enables the active weapon and disables the swing weapon when they differ.

There is no stat 213, no state-mask test and no separate cap.

## D2R 3.3 (93847): the function

`0x350b40` (entry bytes below), "set unit anim rate". It stores a dword to `[unit+0x54]` (sign-extended from `bx`) and a word to `[unit+0x68]`, clamped 0..0x7fff, then calls `0x362360` and `0x980e0`, which only notify. Per-kind helper `0x3516c0(unit, kind)`: rows at `0x3516d4 + 0x19af48c`, stride 12 `{flag, const, stat}`, same constants.

Attack path:

1. `r15d = stat 0x44 (0x2f5020) + 0x3516c0(unit, 0)`.
2. Dual-wield test `0x3484e0`: `0x348510` (class 4 or 6 for players) AND NOT `0x336250` (mask index 18, the `restrict` state mask: wolf, bear and delerium in the 3.3 base). The current weapon is `0x33cbc0(0x33e090([unit+0x100]))` and must have `[rbx+0x208] > 1` (meaning unknown). The hands come from `0x3885e0(inv, 5)` and `0x3885e0(inv, 6)` (shifted by one from 1.09d's 4 and 5; read as right then left, not proven). A hand counts when `0x36ad20(item)` and `0x373890(item, 0x2d)` are non-zero.
3. Activate the right weapon (`0x34f0b0(unit, item)`), compute `v1 = stat44 + 0x3516c0(unit, 0)`, store at `[rbp-0x2c]`. Switch to the left weapon, compute `v2`, store at `[rbp-0x30]`. Restore with `0x34bf60` (re-applies the current weapon via `0x34b000`, which calls `0x34f0b0`).
4. If both hands hold a melee weapon (for a player this needs both hands valid; the empty-hand case is for monsters only, `cmp [rsi],1` at `0x3513cb`): `r15d = (v1 + v2 - sign)/2` (`0x3513ff`..`0x35140a`: `mov eax,[rbp-0x30]; add eax,[rbp-0x2c]; cdq; sub eax,edx; sar eax,1; mov r15d,eax`). Otherwise `r15d` keeps the base.
5. `r15d += GetStat(0x347fe0, unit, 0xd5)` (stat 213; `add r15d, eax` is `44 03 f8` at `0x351429`).
6. Sequence mode (type 0, mode 0x12): `r15d -= 0x1e`.
7. Cap: `eax = 0xaf`; `edx = 0xfa`; the 250 is taken when type is 0 and `0x336280(unit, 0x27)` (`meleeonly`) and `0x336090(unit)` are non-zero (`b8 af 00 00 00 / ba fa 00 00 00` at `0x351460`). Floor 15.
8. Scale `r15d * r12d / 100`, with `r12d` the anim record base `[[rsi+0x70]+0xc]` (for type 0, mode 0x12 and `r12d == 0x100` it is `0x3cb6a0(unit)`).
9. Shapeshift block at `0x3514c3`..`0x351597` (same condition as the 250 cap): calls `0x3e39b0(unit, class, 4, type)` and `(unit, [rsi+4], 7, [rsi])`, then **overwrites** `edi` using `imul r15d, [rax+0xc]` (`0x351535`, the clamped rate) and a frame-count ratio of two anim records, and asserts (int3) on a mismatch. This is the #31 area (form frame tables) and is not analysed here, except that it consumes the clamped rate.

A standalone helper at `0x34a5c0` returns the same 175/250 cap (`b8 af 00 00 00 ba fa 00 00 00` at `0x34a5e5`: the `mov eax, 0xaf` immediate is `0x34a5e6`..`0x34a5e9`, `0x34a5ea` is the `ba` opcode, and the **250 immediate byte is `0x34a5eb`**). It has one direct caller, at `0x56ad32`, inside the frame estimator below.

Other modes in the same function (not part of this issue): cast (type 0 mode 0xa, or mode 0x12 with a skill anim byte 0xa) `100 + kind 2`, cap 175; hit recovery `0x32 + kind 1 + stat 0xd4 (212)`; block `0x32` or `0x64` (Holy Shield) plus kind 3; walk/run kind 4 + stat 0x43, min 0x19; other `stat 0x45` clamped 15..175.

## The frame estimator `0x56ac00` (second dual-wield site)

**D2R.** `0x56ac00(unit, weapon)` returns a frame count for one swing. After looking up the animation length through `0x3b6700` and `0x3e3720` (it falls back to 10 if that lookup fails, `0x56ad66`), it computes `rate = stat 0x44 + 0x349660(unit)` (`0x349660` is the diminished stat 93 with constant 120, the same as kind 0 in `0x3516c0`), clamps it between `0x34ab50` (returns 15) and the helper `0x34a5c0` (175, or 250 under `meleeonly`), and returns `(len << 8) / (rate * base / 100)`. It has no stat 213, no sequence adjustment and no dual-wield step of its own. Each call sees whatever weapon list is active.

It is called three times from `0x568f40` (`0x56916d`, `0x569186` and `0x5691e2`), a server-side routine that sets a timer on the unit's skill record: `[skill+0x2c] = [game+0x170] + frames`. For a dual-wielder (entered at `0x56912d` when `0x3487c0` is true; the single-weapon path starts at `0x5691d7`) it takes the hands from `0x3885e0(inv, 5)` and `(inv, 6)`, activates the first hand (`0x34f0b0`), calls the estimator for `f1`, activates the second, calls it for `f2`, restores the current weapon (`0x34bf60`) and uses `(f1 + 1 + f2)/2`, toward zero. The single-weapon path calls the estimator once with the current weapon (`0x5691e2`) and adds no `+1`. The role (a ready-time for the skill, which also reads `[skill+0x30]`) is inferred from the stores; the consumer of `[skill+0x2c]` was not read.

**1.09d counterpart: not found, so not settled.** I read the four sites in `D2Game.dll` that call D2Common's dual-wield class test (Ordinal 10462, thunk `0x6fcf4c74`; callers `0x6fc41868`, `0x6fc42b2a`, `0x6fc763f0`, `0x6fc7678d`). They are the equip/weapon-swap helpers and the hand-picking code for an attack (`0x6fc764d0`, which reads inventory slots 4 and 5 and alternates the hand). None of them computes or averages two frame counts. A scan of `D2Game.dll` for the `(len << 8) / (rate * base / 100)` shape (magic `0x51eb851f` next to a `shl 8` and a division, near a stat 0x44 read) found no match. I did not find a function in 1.09d D2Game or D2Common that is the analogue of `0x56ac00`/`0x568f40`. It may be absent (1.09d takes timing from the unit's stored rate), or present in a form I did not recognise; I cannot say which.

**Consequence.** The hook on `0x350b40` changes the stored unit rate only. The estimator keeps D2R's hand averaging and its own rounding (`(f1 + 1 + f2)/2`), and it reads the cap helper. Whether it needs a change, and whether 1.09d has anything to restore there, is not settled. The helper `0x34a5c0` is only reached from this estimator, so patching it belongs with the cap in #31, and should wait until this site is understood.

## Do they differ

| Rule | 1.09d | D2R 3.3 | Same? |
|---|---|---|---|
| Function | Ordinal 10376, `0x6fdaf390` | `0x350b40` | same role (different unit fields: `+0x58`/`+0x48` against `+0x54`/`+0x68`) |
| Base | stat 0x44 + kind 0 (stats 92+93+94) | stat 0x44 + kind 0 (stat 93) | **not settled** (stats 92 and 94 unproven; see above) |
| Dual-wield gate | class 4 Barbarian, 6 Assassin; monster 0x1a1-0x1a2; no state-mask test | `0x348510` class 4/6, and not the `restrict` state mask (18: wolf, bear, delerium) | differs, but only with D2R-only content (for example the Delirium runeword) |
| Hand slots | inventory 4, 5 | inventory 5, 6 | not settled (index shift; which is right and which is left is read, not proven) |
| Dual-wield, right swing | `r_R + trunc(s/2)`, only the swing weapon's IAS | `trunc((r_1 + r_2 + s)/2)`, both weapons' IAS | **differs** (IAS and rounding) |
| Dual-wield, left swing | `r_L + B - A + trunc(s/2)` | same value as the right swing | **differs** |
| Stat 213 | none | `+GetStat(213)` after the step | differs (probably adds 0) |
| Cap | 175 always, no mask test | 175, or 250 with `meleeonly` and `unit[0x128] & 8` | differs; **belongs to #31** |
| Shapeshift base | state 139/140 by ID replaces the base after the clamp (#31) | frame-ratio override after the scale, built from the clamped rate (#31) | differs, belongs to #31 |
| Floor | 15 (`jge`, signed) | 15 (`jge`, signed) | same |
| Sequence | `-0x1e` for type 0 mode 0x12, before the clamp | `-0x1e` for type 0 mode 0x12, before the clamp | same |
| Final scale | `rate * base / 100`, unsigned magic `0x51eb851f`, `shr 5` | same arithmetic; the base `r12d` is `[[unit+0x70]+0xc]`, or `0x3cb6a0(unit)` for type 0 mode 0x12 when it equals 0x100 | same arithmetic; the base source is **not settled** (`0x3cb6a0` unread; 1.09d base not compared) |
| Frame estimator | not found | `0x56ac00` via `0x568f40`, averages the hands | **not settled** |

## Hook, entry and calls

Entry bytes at RVA `0x350b40` (first 18 bytes): `48 85 c9 | 0f 84 6a 01 00 00 | 55 | 56 | 48 8b ec | 48 83 ec 68`, then `8b 01 48 8b f1 89 45 30`. The first instruction group has a relative branch: `je rel32` to `0x350cb3` (a `ret`) at offset 3, so a trampoline over the first 9 bytes must re-encode it. There is **no RIP-relative instruction in the first 18 bytes**; the first is `lea r13, [rip+0x19afc37]` at `0x350b82`.

Signature: callers pass `rcx = unit` and, in `rdx` and `r8d`, a source file name pointer and a line number (a debug argument pair); the function overwrites both. For a hook it is `void SetAnimRate(Unit* unit)`, and the other two should be passed through untouched.

Mid-function patch sites (all RVAs in the image):

- Dual-wield average: `8b 45 d0 03 45 d4 99 2b c2 d1 f8 44 8b f8` at `0x3513ff`.
- Stat 213: `44 03 f8` at `0x351429` (after `e8 b7 6b ff ff` for the GetStat call).
- Cap (listed for #31, not patched by #30): `b8 af 00 00 00 ba fa 00 00 00` at `0x351460`; the 250 immediate byte is at `0x351466`. The helper has the same pair at `0x34a5e5`; its 250 immediate byte is at **`0x34a5eb`** (`0x34a5ea` is the `ba` opcode; writing there would corrupt the instruction).

Direct call sites of `0x350b40` (36 `E8`, 2 `E9`): `0x9f063, 0xfb667, 0x1a43aa, 0x1a4434, 0x1a586e, 0x1c6aa5, 0x1c8734, 0x214ec2, 0x21ac28, 0x21ae0a, 0x21b9c9, 0x34cb53, 0x34cb66, 0x34cc05, 0x34cc19, 0x42994a, 0x434374, 0x4362a3, 0x4478be, 0x450651, 0x450b70, 0x452221, 0x47549b, 0x491a56, 0x521db0, 0x542669, 0x555253, 0x55ab26, 0x55ae66, 0x55b7b7, 0x561cf2, 0x566151, 0x5695b3, 0x5745d2, 0x574752, 0x584b2f` and the jumps `0x439121`, `0x491a2a`. There are no 8-byte pointers to it in the image's data sections.

D2RCore (stamp 0x6ab37824): it has an import-style record for RVA `0x350b40` at `.data` RVA `0x7003b0` (24 byte records, `{rva, 0, resolved pointer}`, pointer slot at `0x7003c0`). A rip-relative scan of `.text` and `.d2rlapi` found no code that reads that slot. D2RCore holds no copy of the body (no `0xd5`, `0xfa/0xaf` or `0x51eb851f` immediates). So the dump entry is unpatched and the function is reached directly. This is the opposite of the open-wounds case, where D2RCore holds a live copy. A neighbouring record (`0x102060`) is called through its slot at `0x7003a8`; the record at `0x700368` (for `0x34a580`) has a `jmp qword ptr [rip+...]` at D2RCore `0x3cd1fd` which I did not interpret.

## Patch plan (`plugin/09-rules`, one new part, `attack_rate.cpp`; owner: synpoox)

Use the pd2-resurrected pattern (`InstallInlineHook`, bytes checked first; refuse to install if the module stamp is not 0x6ab3782c or the bytes differ). Steps, in order:

1. **Dual-wield step (needed; not conditional on the runtime test).** In 1.09d the result is `v_swing - A + trunc(s/2)` for either hand, where `v_swing` is the single-hand full rate of the swinging hand, `A` the right-hand weapon's stat 0x44 and `s = A + B`. D2R already computes both single-hand rates (`v1` at `[rbp-0x2c]`, `v2` at `[rbp-0x30]`), so the cleanest change is a mid-function patch at `0x3513ff` (`8b 45 d0 03 45 d4 99 2b c2 d1 f8 44 8b f8`, 14 bytes, check them first), which replaces `trunc((v1 + v2)/2)` with `v_swing - A + trunc((A + B)/2)` and falls through to stat 213, the sequence step, the clamp and the scale unchanged (the same order as 1.09d). It needs `A` and `B` as stat 0x44 of the two hand items (the code appears to hold them in `rdi` for the first hand and `rbx` for the second at that point; read, not proven), which hand is swinging (the weapon `0x33cbc0` returns at `0x35127a`, which the code overwrites; the patch must keep it; D2R's analogue of `0x6fdb0d10(unit, 1)` is unread), and a code cave for the 14 bytes. An entry hook on `0x350b40` that recomputes from outside is the fallback; it must reapply the sequence step, the clamp and the scale. Either way, skip units under `0x336280(unit, 0x27)` (shapeshifted; #31's).
2. **Stat 213 (decide after the runtime test).** If the test shows 213 is always 0, do nothing. If it is not, nop the three bytes `44 03 f8` at `0x351429` after checking them.
3. **Cap and shapeshift base: #31.** #30 does not patch `0x351466` or the helper's `0x34a5eb`. #31 owns the 250 cap (it is that issue's +150%) together with the ratio override that consumes the clamped rate. Runtime test 3 below measures both changes together and is shared.
4. **Frame estimator `0x56ac00` / `0x568f40`.** Leave alone until its role and a 1.09d counterpart are settled (see the estimator section). Do not patch the helper `0x34a5c0` before then.
5. Remove or reword the matching line in `docs/differences.md` once the runtime test has passed.

## Runtime test (written, not run)

Needed before 2 and 3. All with logging only, no changes.

1. Use a log-only inline hook on `0x350b40` that calls the original and prints `unit+0x54` and `GetStat(unit, 213)`. Test in town with a Barbarian and an Assassin, with and without a Druid shapeshift. If 213 is never non-zero, step 2 is done.
2. Dual-wield Barbarian, in pairs chosen to expose each difference: (a) an odd-negative sum, for example Legend Sword (-15) with a speed-0 weapon, or Highland Blade (-5) with a speed-0 weapon (D2R 3.3 base values as read in review; check them in game); (b) the same speed in both hands with different weapon IAS (say 0 and 40); (c) different speeds (say A = -20, B = +30). Log stat 0x44 on the unit, on item A and on item B, and `[unit+0x54]` for a right-hand swing and then a left-hand swing (alternating swings). Expected from the static reading: D2R gives the same value for both hands (`trunc((r_1 + r_2 + s)/2)`); 1.09d's formula gives `r_R + trunc(s/2)` for the right hand and `r_L + B - A + trunc(s/2)` for the left. The test confirms the D2R side and the hook's output; the 1.09d side is static only.
3. (Shared with #31.) Same on a Druid in Werewolf form with a fast weapon and speed gear: confirm the unit rate reaches above 175 (D2R) versus stops at 175, and note how `[unit+0x54]` changes with the ratio override. The cap patch and the override change together, so measure both.
4. Confirm `0x336280(unit, 0x27)` is true for wolf (139) and bear (140) and false otherwise, and note what `unit[0x128] & 8` means.
5. Check that inventory slots 5 and 6 are the right and left hand in D2R with a `0x3885e0` call.

## Not settled

- Whether D2R inventory slots 5 and 6 are right and left hand; the meaning of `[weapon+0x208] > 1`; which hand D2R treats as the swing hand at `0x3513ff`.
- Whether the item's stat 0x44 is the weapon speed modifier in both builds (taken from the issue text; item creation code not read).
- What bit 8 of `unit[0x128]` (`0x336090`) means. By usage it is a shapeshift test.
- Whether any D2R code writes stat 213 (not in the 3.3.0 base data; `merge/placeholders-109d.tsv` lists it as a placeholder with no 1.09d row).
- The names and use of 1.09d stats 92 and 94, so whether the kind-0 sum equals D2R's single stat 93.
- 1.09d's flag state right after equipping, before the first call of Ordinal 10376 (whether the first swing counts both weapons).
- The frame estimator: the consumer of `[skill+0x2c]`, whether 1.09d D2Game or D2Common has any counterpart, and whether `0x56ac00` needs a change.
- The base source `r12d` for the final scale: `0x3cb6a0` (type 0, mode 0x12, base 0x100) and the 1.09d base were not compared.
- #31's side: the form frame tables, the ratio override at `0x3514c3`..`0x351597`, and 1.09d's `0x6fda65c0`.
- Whether D2RCore ever calls its `0x350b40` record (no reference found; the `jmp` at D2RCore `0x3cd1fd` was not read).
- Which of modes 13-16 and 18 are routed to the attack path (it depends on the skill).
