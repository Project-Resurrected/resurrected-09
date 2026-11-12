# Dual-wield attack rate and the shapeshift rate cap (issue #30)

Research only. Nothing was built. Static reading only; the game was not run. One caveat on method: the binaries were read with pefile and capstone (disassembly dumped to text and read by hand) on private copies kept in the agent's scratchpad, not in Ghidra projects. The binaries are 1.09d `D2Common.dll` (stamp 0x3c06fdcc, base 0x6fd40000), the D2R dump `D2RLoader_6ab3782c_dump.exe` (stamp 0x6ab3782c, base 0x140000000; raw = virtual, so RVA = file offset; all D2R addresses below are RVAs) and `D2RCore.dll` (stamp 0x6ab37824). Every "same" below was read by hand in both builds. Anything not read is under "Not settled".

## Verdict

**Code.** The rule in the issue is right in outline, with three corrections from the reading.

1. **Dual-wield formula.** Both builds have one function that sets a unit's animation rate: 1.09d D2Common Ordinal 10376 (`0x6f390`, VA `0x6fdaf390`) and D2R `0x350b40`. Both start from the base `stat 0x44 (attackrate) + diminished sum of the attack-speed stats`, and both then apply a dual-wield step to Barbarians and Assassins holding two melee weapons.
   - 1.09d: `rate = base + (A + B - sign)/2 - A`, where A and B are the item's own stat 0x44 (the weapon speed modifier) for the right and left hand; `base` already holds the swing weapon's stat 0x44.
   - D2R: it equips the right weapon, computes a full rate v1, equips the left weapon, computes a full rate v2, puts the current weapon back, and uses `(v1 + v2 - sign)/2`. This is the average of two full rates.
   - These two are arithmetically **the same when the swing weapon is the right hand** (`base` holds A, so 1.09d gives `rest + avg(A,B)`, and D2R gives `rest + avg(A,B)` as well). They **differ when the swing weapon is the left hand** if 1.09d's swap of the stat list is not undone before the sum (1.09d then gives `rest + B + avg - A`, the asymmetric form the issue describes). Whether the swap is undone was not read, so the left-hand case is **not settled** and is treated as differs until the runtime test says otherwise.
2. **Stat 213.** D2R adds `GetStat(unit, 0xd5)` (213) to the attack rate after the dual-wield step (`0x351429`). Row 213 of D2R's base `itemstatcost.txt` is `passive_mastery_attack_speed`. 1.09d has no such stat. No skill or item row in the 3.3.0 base data names it, so it is probably 0 on a unit unless code or another table sets it. Not settled whether any D2R code writes it.
3. **Cap.** Both builds clamp the attack rate to 15..175 (`0xaf`). D2R raises the top to **250 (`0xfa`)** when the unit is a player (type 0), has a state in state group 0x27 (`0x336280(unit, 0x27)`) and `0x336090(unit)` is non-zero (`unit[0x128] & 8`). By usage this is the shapeshift test, but which states group 0x27 holds was not resolved. 1.09d has **no** shapeshift exception in this function: the clamp is 15..175 always. The wolf/bear states (139, 140) in 1.09d change only the *base* (see #31), after the clamp.

So the patch is: remove the 250 cap (byte patch), do nothing about 213 unless the runtime test finds it non-zero, and make the dual-wield step 1.09d's form (hook, only if the runtime test shows the left-hand case differs).

**Reached directly.** `0x350b40` is called directly (`E8`/`E9`) from 38 sites in the game image and is not routed through a D2RCore record. An inline hook in the game image covers every caller.

## 1.09d: the function

D2Common Ordinal 10376, `0x6f390` (VA `0x6fdaf390`), `ret 4`, argument `(unit)`. It stores the result in `[unit+0x58]` and `[unit+0x48]` and then calls `0x6fdb1c00(unit, 1)`.

Per-kind helper (inlined): a table at `0x6fdc2038`, stride 20, `{flag, const, stat, stat, stat}`; kinds 0 attack (stats 92, 93, 94), 1 hit recovery (98, 99, 100), 2 cast (104, 105, 106), 3 block (101, 102, 103), 4 walk/run (95, 96, 97); const 120 for 0..3 and 150 for 4. The value is `v * c / (v + c)` when the flag is 1 and `v` is not 0. D2R sums a single stat per kind (93, 99, 105, 102, 96); stats 92 and 94 appear to be D2R's item level requirement stats and are almost certainly 0 on a unit, so I treat the kind sum as the same in practice (the names of 92/94 in 1.09d are not independently proven).

The per-mode table (stride 20) is identical for players in both builds (`0x6fdc1c28` and D2R `0x1d003b0`). Attack-type modes are 7, 8, 11, 12.

Attack path from `0x6fdaf8ec`:

1. `ebx` = diminished sum of kind 0. `edi` = stat 0x44 of the unit + `ebx`. A preceding block compares the swing weapon (`0x6fdb0d10(unit, 1)`, chosen by the current skill) with the inventory's default weapon (`0x6fd802e0(inv)`); if they differ it swaps item stat lists (`0x6fda99e0` / `0x6fda9190`) so the unit's stat reflects the swing weapon. I did not see where the swap is undone.
2. If `0x6fdb2640(unit)` (dual-wield class: player class 4 Barbarian or 6 Assassin; monster classes 0x1a1-0x1a2): A = item in inventory slot 4 and B = item in slot 5 (`0x6fd80280(inv, n)`), each valid (`0x6fd92720`) and of type 0x2d (`0x6fd90090(item, 0x2d)`). If both pass: `edi += (statA44 + statB44 - sign)/2 - statA44` (halving toward zero).
3. Sequence mode (type 0, mode 0x12): `edi -= 0x1e`.
4. Clamp 15..175, always.
5. If state 0x8b (139, wolf) or 0x8c (140, bear) is set, the base `[ebp+0xc]` is replaced by `0x6fda65c0(unit)` when non-zero: `((unit[0x54] >> 8) << 8) / divisor`, divisor `0x13` or `0x6fd92c20(unit, swing weapon)`. This is #31's frame-table path; not repeated here.
6. Scale `rate * animrecord_base / 100` (magic divide 0x51eb851f, then `shr 5`). Store, then `0x6fdb1c00(unit, 1)`.

There is no stat 213 and no separate cap.

## D2R 3.3 (93847): the function

`0x350b40` (entry bytes below), "set unit anim rate". It stores a dword to `[unit+0x54]` (sign-extended from `bx`) and a word to `[unit+0x68]`, clamped 0..0x7fff, then calls `0x362360` and `0x980e0`, which only notify. Per-kind helper `0x3516c0(unit, kind)`: rows at `0x3516d4 + 0x19af48c`, stride 12 `{flag, const, stat}`, same constants.

Attack path:

1. `r15d = stat 0x44 (0x2f5020) + 0x3516c0(unit, 0)`.
2. Dual-wield test `0x3484e0`: `0x348510` (class 4 or 6 for players) AND NOT `0x336250` (state group 18; content unread, not settled). The current weapon is `0x33cbc0(0x33e090([unit+0x100]))` and must have `[rbx+0x208] > 1` (meaning unknown). The hands come from `0x3885e0(inv, 5)` and `0x3885e0(inv, 6)` (shifted by one from 1.09d's 4 and 5; read as right then left, not proven). A hand counts when `0x36ad20(item)` and `0x373890(item, 0x2d)` are non-zero.
3. Activate the right weapon (`0x34f0b0(unit, item)`), compute `v1 = stat44 + 0x3516c0(unit, 0)`, store at `[rbp-0x2c]`. Switch to the left weapon, compute `v2`, store at `[rbp-0x30]`. Restore with `0x34bf60` (re-applies the current weapon via `0x34b000`, which calls `0x34f0b0`).
4. If both hands hold a melee weapon: `r15d = (v1 + v2 - sign)/2` (`0x3513ff`..`0x35140a`: `mov eax,[rbp-0x30]; add eax,[rbp-0x2c]; cdq; sub eax,edx; sar eax,1; mov r15d,eax`). Otherwise `r15d` keeps the base.
5. `r15d += GetStat(0x347fe0, unit, 0xd5)` (stat 213; `add r15d, eax` is `44 03 f8` at `0x351429`).
6. Sequence mode (type 0, mode 0x12): `r15d -= 0x1e`.
7. Cap: `eax = 0xaf`; `edx = 0xfa`; the 250 is taken when type is 0 and `0x336280(unit, 0x27)` and `0x336090(unit)` are non-zero (`b8 af 00 00 00 / ba fa 00 00 00` at `0x351460`). Floor 15.
8. Scale `r15d * r12d / 100`, with `r12d` the anim record base `[[rsi+0x70]+0xc]` (for type 0, mode 0x12 and `r12d == 0x100` it is `0x3cb6a0(unit)`).
9. Shapeshift block at `0x3514c3`..`0x351597` (same condition as the 250 cap): calls `0x3e39b0(unit, class, 4, type)` and `(unit, [rsi+4], 7, [rsi])`, then **overwrites** `edi` with `r10d * r9d / r8d` (a frame-count ratio of two anim records) and asserts (int3) on a mismatch. This is the #31 area (form frame tables) and is not analysed here.

A standalone helper at `0x34a5c0` returns the same 175/250 cap (same immediates at `0x34a5e5`); it has one direct caller, at `0x56ad32`. Not settled what that caller is, and whether it needs the same change.

Other modes in the same function (not part of this issue): cast (type 0 mode 0xa, or mode 0x12 with a skill anim byte 0xa) `100 + kind 2`, cap 175; hit recovery `0x32 + kind 1 + stat 0xd4 (212)`; block `0x32` or `0x64` (Holy Shield) plus kind 3; walk/run kind 4 + stat 0x43, min 0x19; other `stat 0x45` clamped 15..175.

## Do they differ

| Rule | 1.09d | D2R 3.3 | Same? |
|---|---|---|---|
| Function | Ordinal 10376, `0x6fdaf390` | `0x350b40` | same role |
| Base | stat 0x44 + kind 0 (stats 92+93+94) | stat 0x44 + kind 0 (stat 93) | same in practice (92/94 not proven 0) |
| Dual-wield class | 4 Barbarian, 6 Assassin; monster 0x1a1-0x1a2 | `0x348510` class 4/6, and not state group 18 | differs by the state test (group 18 unread) |
| Hand slots | inventory 4, 5 | inventory 5, 6 | not settled (index shift) |
| Dual-wield step | `+ avg(A, B) - A` on stat 0x44 | average of two full rates | same for a right-hand swing; left-hand not settled |
| Stat 213 | none | `+GetStat(213)` after the step | differs (probably adds 0) |
| Cap | 175 always | 175, or 250 with group 0x27 and `unit[0x128] & 8` | differs |
| Shapeshift base | state 139/140 replaces the base after the clamp (#31) | frame-ratio override after the scale (#31) | differs, belongs to #31 |
| Floor | 15 | 15 | same |
| Sequence | -0x1e in mode 0x12 | -0x1e in mode 0x12 | same |
| Final scale | `rate * base / 100` | `rate * base / 100` | same |

## Hook, entry and calls

Entry bytes at RVA `0x350b40` (first 18 bytes): `48 85 c9 | 0f 84 6a 01 00 00 | 55 | 56 | 48 8b ec | 48 83 ec 68`, then `8b 01 48 8b f1 89 45 30`. The first instruction group has a relative branch: `je rel32` to `0x350cb3` (a `ret`) at offset 3, so a trampoline over the first 9 bytes must re-encode it. There is **no RIP-relative instruction in the first 18 bytes**; the first is `lea r13, [rip+0x19afc37]` at `0x350b82`.

Signature: callers pass `rcx = unit` and, in `rdx` and `r8d`, a source file name pointer and a line number (a debug argument pair); the function overwrites both. For a hook it is `void SetAnimRate(Unit* unit)`, and the other two should be passed through untouched.

Mid-function patch sites (all RVAs in the image):

- Dual-wield average: `8b 45 d0 03 45 d4 99 2b c2 d1 f8 44 8b f8` at `0x3513ff`.
- Stat 213: `44 03 f8` at `0x351429` (after `e8 b7 6b ff ff` for the GetStat call).
- Cap: `b8 af 00 00 00 ba fa 00 00 00` at `0x351460`; the 250 immediate byte is at `0x351466`. The helper has the same pair at `0x34a5e5`, immediate at `0x34a5ea`.

Direct call sites of `0x350b40` (36 `E8`, 2 `E9`): `0x9f063, 0xfb667, 0x1a43aa, 0x1a4434, 0x1a586e, 0x1c6aa5, 0x1c8734, 0x214ec2, 0x21ac28, 0x21ae0a, 0x21b9c9, 0x34cb53, 0x34cb66, 0x34cc05, 0x34cc19, 0x42994a, 0x434374, 0x4362a3, 0x4478be, 0x450651, 0x450b70, 0x452221, 0x47549b, 0x491a56, 0x521db0, 0x542669, 0x555253, 0x55ab26, 0x55ae66, 0x55b7b7, 0x561cf2, 0x566151, 0x5695b3, 0x5745d2, 0x574752, 0x584b2f` and the jumps `0x439121`, `0x491a2a`. There are no 8-byte pointers to it in the image's data sections.

D2RCore (stamp 0x6ab37824): it has an import-style record for RVA `0x350b40` at `.data` RVA `0x7003b0` (24 byte records, `{rva, 0, resolved pointer}`, pointer slot at `0x7003c0`). A rip-relative scan of `.text` and `.d2rlapi` found no code that reads that slot. D2RCore holds no copy of the body (no `0xd5`, `0xfa/0xaf` or `0x51eb851f` immediates). So the dump entry is unpatched and the function is reached directly. This is the opposite of the open-wounds case, where D2RCore holds a live copy. A neighbouring record (`0x102060`) is called through its slot at `0x7003a8`; the record at `0x700368` (for `0x34a580`) has a `jmp qword ptr [rip+...]` at D2RCore `0x3cd1fd` which I did not interpret.

## Patch plan (`plugin/09-rules`, one new part, `attack_rate.cpp`; owner: synpoox)

Use the pd2-resurrected pattern (`InstallInlineHook`, entry bytes checked first; refuse to install if the module stamp is not 0x6ab3782c or the bytes differ). Steps, in order of confidence:

1. **Cap (byte patch, confident).** Check `b8 af 00 00 00 ba fa 00 00 00` at `0x351460` and write `0xaf` over the byte at `0x351466`; do the same at `0x34a5ea` after checking `0x34a5e5`. The `0x34a5c0` caller at `0x56ad32` must be read first (not settled), otherwise leave that helper unpatched.
2. **Stat 213 (decide after the runtime test).** If the test shows 213 is always 0, do nothing. If it is not, nop the three bytes `44 03 f8` at `0x351429` after checking them.
3. **Dual-wield left-hand case (hook, only if the runtime test shows a difference).** Hook the entry (18 bytes, branch re-encoded). Call the original. For a player in an attack-path mode (7, 8, 11, 12 and the attack-routed skill modes) that is dual-wielding by the same tests as `0x3484e0`, recompute `rest + W + (A + B - sign)/2 - A` (W the swing weapon's stat 0x44, A the right hand's, B the left hand's), apply the sequence adjustment and the 15..175 clamp, scale by the anim record base as the original does, and overwrite `[unit+0x54]` (dword, sign-extended) and `[unit+0x68]` (word), keeping the 0..0x7fff clamp. The notification calls inside the original only enqueue the unit, so overwriting afterwards is safe as far as read. The shapeshift ratio override (#31) must be left alone: the hook must skip units for which `0x336280(unit, 0x27)` is non-zero.
4. **Shapeshift base.** Left to #31; this part does not touch the frame tables.
5. Remove or reword the matching line in `docs/deviations.md` once the runtime test has passed.

## Runtime test (written, not run)

Needed before 2 and 3. All with logging only, no changes.

1. Use a log-only inline hook on `0x350b40` that calls the original and prints `unit+0x54` and `GetStat(unit, 213)`. Test in town with a Barbarian and an Assassin, with and without a Druid shapeshift. If 213 is never non-zero, step 2 is done.
2. Dual-wield Barbarian with two weapons of different speeds (say A = -20, B = +30). Log stat 0x44 on the unit, on item A and on item B, and `[unit+0x54]` for a right-hand swing and then a left-hand swing (alternating swings). 1.09d's expected value is `base + avg(A, B) - A`; D2R's is `rest + avg(A, B)`. If the two swings give the same `[unit+0x54]` in D2R, there is no left/right asymmetry to restore, and the 1.09d reading of the issue text needs confirming in 1.09d.
3. Same on a Druid in Werewolf form with a fast weapon and speed gear: confirm the unit rate reaches above 175 (D2R) versus stops at 175 (the patch), and note whether `[unit+0x54]` is also changed by the ratio override.
4. Log the state group 0x27 members (call `0x336280(unit, 0x27)` after applying each shapeshift state in turn) to name what the 250 cap depends on.
5. Check that inventory slots 5 and 6 are the right and left hand in D2R with a `0x3885e0` call.

## Not settled

- Whether 1.09d undoes the stat list swap (`0x6fda99e0` / `0x6fda9190`) before the dual-wield sum, so whether a left-hand swing is asymmetric in 1.09d.
- Whether D2R inventory slots 5 and 6 are right and left hand; the meaning of `[weapon+0x208] > 1`; what state group 18 (`0x336250`) holds.
- Whether the item's stat 0x44 is the weapon speed modifier in both builds (taken from the issue text; item creation code not read).
- Which states state group 0x27 holds and what bit 8 of `unit[0x128]` means. By usage it is a shapeshift test.
- Whether any D2R code writes stat 213 (not in the 3.3.0 base data; `merge/placeholders-109d.tsv` lists it as a placeholder with no 1.09d row).
- #31's overlap: the form frame tables, the D2R ratio override at `0x3514c3`..`0x351597`, and 1.09d's `0x6fda65c0`. Whether the 250 cap has any effect when the ratio override replaces `edi` afterwards.
- The role of the cap helper `0x34a5c0` (one caller, `0x56ad32`).
- Whether D2RCore ever calls its `0x350b40` record (no reference found; the `jmp` at D2RCore `0x3cd1fd` was not read).
- Which of modes 13-16 and 18 are routed to the attack path (it depends on the skill).
- The names of 1.09d stats 92 and 94 (assumed to be 0 on a unit).
