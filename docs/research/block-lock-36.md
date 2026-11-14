# Block lock (issue #36)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Game, D2Common) and the D2R build 93847 dump (`D2RLoader_6ab3782c_dump.exe`). Helper scripts only dumped code and tables; every "same" and every "differs" below was read by hand from the decompile or the disassembly. The request gate (`0x42d700` in D2R, `FUN_6fc74c90` in 1.09d) is #38's (`docs/research/hit-recovery-38.md`) and is not redone here.

## Verdict

**Both differences exist. Both are code.**

- **(a) When can a block happen again.** 1.09d has no block lock. A block is started by the hit reaction whenever the hit roll gave "blocked"; the only thing that can stop a second block is the mode gate (a unit already in block or get-hit refuses a new request), so a unit blocks again as soon as the block animation has ended. D2R 3.3 adds three tests in front of the block start, two of which hold a block lock: a cooldown of `15 + trunc(FBR / 8)` frames counted from the start of the last block (so more block speed gives a longer cooldown, not a shorter one), and a lockout of (default) 10 frames after the unit left any get-hit or block. Fix: code, one conditional jump NOPed in D2R `0x44a9b0` for (a) (patch plan below).
- **(b) Does a block interrupt the defender's attack or cast.** 1.09d: yes in the attack and cast modes (7, 8, 10, 11), unless the current skill's `interrupt` column is 0 or the Concentration state saves it; but its gate refuses a requested block outright in kick (0xc), in sequence (0x12, except Inferno, Arctic Blast and Blade Fury), in skill-1 (0xd) for an Amazon and in skill-3 (0xf) for a Druid. D2R 3.3: no while an action keyframe of the current action is still pending (a code test in the same block branch). Fix: code only. The keyframe test is replaced by a mode-aware hook that refuses in exactly the modes 1.09d's gate refuses, not by a plain NOP. The eight `interrupt` cells are already 1 in the merged table (no data fix).

**Not settled** (full list at the end): whether `0x44a9b0` is live in this install (D2RLoader's D2RCore ran its own copy of another function, see `plugin/09-rules/open_wounds.cpp`), what the delay table behind the 10-frame default is, the monster block path, the flagged-skill path in `0x42d840`, and the D2R counterpart of 1.09d's item-on-cursor refusal.

## 1.09d

### The block start (D2Game, `SUnitDmg.cpp`)

The hit-reaction function is `FUN_6fcafa40` (RVA `0x7fa40`). The hit resolver `FUN_6fcb0780` (`0x80780`) calls `FUN_6fcb1600` (`0x81600`) for the block roll, which calls D2Common ordinal 10433 (RVA `0x70c70`, the block chance). The result becomes flag `0x10` in the damage struct word at `+4`.

- **The roll has no condition on the defender's current mode.** The chance is the character's block stat plus class byte `+0x49` with the dexterity term `(dex - 15) * chance / (clvl * 2)`, capped at 75. If the defender is moving (D2Common ordinal 10318 true for modes 2, 3, 6) and not in mode 2, the chance is divided by 3. Then `Ordinal_10918` (0..99) is compared with it. Nothing tests mode 4 or 9.
- **The reaction.** For a player (unit type 0): if the flags have `0x8000` or `0x10` and `0x4000` (no reaction) is clear, call `FUN_6fc74be0(game, unit, 0, 9, 0, 0, 0)`, the "start mode with position" wrapper. Get-hit (mode 4) follows the same pattern. There is no cooldown, no last-block frame, no pending-event test. The function was read in full for the block branch; none of stat `0x5f` or `0x66` is read there.
- **Stats.** 1.09d's `itemstatcost.txt` has no stat `95` named after a last-block frame (95 is a movement stat and 183 an add-skill stat in 1.09d), so no 1.09d code can keep a "last block frame" in that slot. A scalar scan of D2Game for `0x5f` and `0x66` found seven hits; the ones in or near the hit path are the 5..95 clamp of the hit roll (`0x806d1`, `0x7e59e`); the `push 0x66` hits (`0x3d14b`, `0x3d153`, `0xb951e`) and `0xb950c` were not classified, none sits in `0x7fa40`. That is a scan for immediates, not a proof for the whole DLL; see "Not settled".

### The mode

Mode 4 (get-hit) and mode 9 (block) use the same start function (`FUN_6fc73f10` / `FUN_6fc73e90`, identical bodies): set the mode (`FUN_6fcace70`), set the animation rate (`FUN_6fcac970`, which calls D2Common ordinal 10376, RVA `0x6f390`), `Ordinal_10324(unit, 0)`, clear events 0 and 1 (`FUN_6fcad2e0`), then schedule the type-0 keyframe events and the type-1 mode-end event from the animation frame count and rate (`FUN_6fcad300`). So the block lasts as long as the block animation at the block rate (the code-changes doc: 50 + EFBR, 100 + EFBR with Holy Shield state; item stats 101..103). **There is no separate cooldown: the animation length is the lock.**

### Chaining

While the unit is in mode 4 or 9, the gate (see #38) refuses every requested mode but death, neutral, town neutral and dead, so a second block cannot restart the first, and a blocked hit does nothing to the mode. The mode-end event moves the unit to neutral directly (bypassing the gate), after which the next hit may block again at once. Blocks chain, one after the other, with no frame between them except the frame in which the unit is neutral.

### Does a block interrupt the defender's action

Three steps:

1. **The gate, `FUN_6fc74c90`, read on `0x6fc74c90`..`0x6fc74d44` (disassembly, re-read for this fix).** For a requested block (9) or get-hit (4) the current-mode switch (#38's table: byte table `0x6fc74d7c`, jump table `0x6fc74d64`) gives:

   | Current mode | Result for requested 9 (and 4) | Code |
   |---|---|---|
   | 0 death, 4 get-hit, 9 block, 0x11 dead | refuse | `0x6fc74d17` |
   | **0xc kick** | **refuse** | `0x6fc74d17` |
   | **0x12 sequence** | **refuse**, unless the current skill id (`0x6fcf5394` gives the skill, `0x6fcf4b60` its id) is 41 Inferno, 230 Arctic Blast or 266 Blade Fury (`sub 0x29`, `sub 0xbd`, `sub 0x24` at `0x6fc74d2c`..`0x6fc74d3b`); no current skill: refuse | `0x6fc74d1c` |
   | **0xd skill 1** | **refuse** for class 0 (Amazon); allow otherwise | `0x6fc74d05` |
   | **0xf skill 3** | **refuse** for class 5 (Druid); allow otherwise | `0x6fc74d11` |
   | 7, 8, 10, 11 | allow when `(frame >> 8) + 3 >= (count >> 8)`; otherwise allow only requested 4 or 9, so block and get-hit may start at any time | `0x6fc74ce3`..`0x6fc74d00` |
   | 1, 2, 3, 5, 6, 14, 16, and over 0x12 | allow | `0x6fc74d3d` |

   Before this switch, an item on the cursor refuses a requested block too (next point).
2. **Item on the cursor.** The test at `0x6fc74c96`..`0x6fc74cb7` (`[unit+0x84]` inventory, call `0x6fcf4cbc`, Ordinal 10262) refuses every request except 0 and 0x11 when it is non-zero. That call is most likely "an item is on the cursor" (not settled), so 1.09d refuses a block while the player holds an item on the cursor. The D2R side of this was **not traced** (see "Not settled").
3. The takeover test `FUN_6fc72bb0(game, unit, mode, 1)` (called by the wrapper when its last parameter is 0; disassembly `0x6fc72bb0`..`0x6fc72c99`):
   - refuse if state 0x36 (54, uninterruptable) is set, or the current mode is 0 (death) or 0x11 (dead);
   - allow if the unit has no current skill (`Ordinal_10323` is 0);
   - skill record byte `+0xe8` (`skills.txt` `Interrupt`): if 0, allow only when the unit's mode is 1 (neutral);
   - if nonzero: state 0x2a (Concentration) with a chance from skill column `+0xa4` and a random roll, then state 0xf; if either blocks the interruption, take over only when in neutral, else allow.

So in 1.09d a block (and a get-hit) interrupts an attack or cast unless the gate refused first (the modes in the table above), the skill has `Interrupt` = 0, state 0x36 is set, or Concentration (or state 0xf) holds. The `Interrupt` column does nothing for a skill whose mode the gate refuses: Jab, Impale and Dragon Flight (sequence, 0x12), Dragon Talon and Dragon Tail (kick, 0xc), and Double Swing, Dragon Claw, Fists of Fire, Claws of Thunder and Blades of Ice (all sequence) have `Interrupt` = 1 and are still never cut short by a block.

## D2R 3.3 (93847)

### The block start

Hit-reaction function `FUN_14044a9b0` (RVA `0x44a9b0`, `SUnitDmg.cpp`), player branch. Before the flag branches it makes a local "ready" value (the compiler kept it in `SIL`):

```
last   = stat(unit, 0xb7)                      ; lasthitreactframe (itemstatcost 183)
delay  = 10                                    ; default
row    = FUN_140300830(game+0x106, game+0x104) ; a 0x84-byte row table, global DAT_142a9a580[...] + 0x14f8
if row: delay = (attacker is not a player) ? row[+0x38] : row[+0x3c]
ready  = !FUN_14034ce40(unit) && last + delay <= game->frame   (game+0x170)
```

`FUN_14034ce40` is true when the unit's mode is 4, 9 or 0x13 (knockback), or 0xd carrying the flagged skill. `stat 0xb7` is written by the start wrappers `0x42d020` and `0x42d2c0` (`0x42d020` line `FUN_1402f7d10(unit, 0xb7, frame, 0)`) when the unit is *leaving* such a mode (the same `FUN_14034ce40` is true at the time of the new start). So `ready` means: not now in a hit recovery, and at least `delay` frames since the last one ended.

The block branch, for `(flags & 0x8010) != 0` (disassembly `0x44ae25`..`0x44aede`):

```
pending = FUN_14048b230(game, unit, 0, 0)       ; smallest frame > 0 of an event of type 0
if (!ready)      return;                        ; 0x44ae4c  JZ  -> 0x44b27d
if (pending > 0) return;                        ; 0x44ae54  JNZ -> 0x44b27d
if (flags & 0x4000) return;                     ; 0x44ae5f..0x44ae63 (kept)
last  = stat(unit, 0x5f)                        ; lastblockframe (itemstatcost 95)
fbr   = stat(unit, 0x66)                        ; item_fasterblockrate (itemstatcost 102), raw
if ((fbr + (fbr >> 31 & 7)) >> 3) + 15 < game->frame - last   ; 0x44ae9d CMP, 0x44ae9f JLE -> 0x44b27d
    FUN_14042d2c0(game, unit, 0, 9, 0,0,0,0)    ; start mode 9
    stat(unit, 0x5f) = game->frame              ; 0x44aed9
return
```

`FUN_14048b230(game, unit, type, 0)` walks the unit's timer list (`FUN_14048fe50`) and returns the smallest frame greater than 0 among events whose type byte equals `type`. #38 documents type 1 as the mode-end event. Type 0 is the keyframe type: the 1.09d start function schedules "type-0 keyframe events" and the type-1 mode-end event, and D2R's keyframe test counts the same list. A fired event leaves the list (not read; see "Not settled"), so `pending > 0` means an action keyframe of the current action has not happened yet.

So D2R lets a block start only when, all at once:

1. the unit is not in get-hit, block or knockback and the last such mode ended at least `delay` frames ago (default 10; a table row can change it);
2. no action keyframe is pending;
3. `frame - lastblockframe > 15 + trunc(rawFBR / 8)`. `stat 0x66` is the raw item stat, not the diminished rate (the diminishing-returns step is inside ordinal 10376's own call, not here). The test is `<`, so at FBR 0 the block repeats after 16 frames, at FBR 40 after 21, at FBR 200 after 41. **More block speed, longer cooldown**, which is what "scales with block speed" in the issue turns out to mean in code.

The avoid/dodge/evade branch (flags `0x380`) uses the same `ready` and the same keyframe test (`FUN_14048b230(...,0,0)` at the head of the branch), but no cooldown stat. The get-hit branch (flag 4) uses `ready` and `FUN_14044fba0`, an adjacent hit-recovery rule not analysed here.

### Does a block interrupt the action

Two gates, as in 1.09d:

1. **Hit reaction (above).** `pending > 0` means "do not block": a block never starts between the start of an attack or cast and its last keyframe. This is patch 2.4's "block no longer interrupts attacks", and it is **code**, not data.
2. **Takeover, `0x42d840(game, unit, requested, skill, flag)`**, the D2R analog of `FUN_6fc72bb0` (called from `0x42bfb0` for current modes 7, 8, 10..0x10, 0x12). Read from the decompile:
   - A skill record flag `DAT_141d996e0 & rec[0x24]` sends hit and block to `0x42d700` (#38's gate; with flag 0 the 1-frame mode-end window applies).
   - Otherwise, for a requested mode other than 1, 2, 3, 5, 6 (that is 4 and 9, treated alike): refuse (return 1) if `(DAT_141d996ec & rec[0x27]) == 0` or state 0x36 is set; else roll against state 0x8c (bear) and then 0x2a (Concentration) with the chance in column `0xa4` (refuse when `rand(100) < chance`); else allow (return 0).
   - `rec[0x27] & DAT_141d996ec` is the D2R test that corresponds to 1.09d's `+0xe8`: it is the `interrupt` column by behaviour (clear: hit and block refused; set: allowed unless a state saves it). The mapping of record offset to column was **not read from the loader of the table**; it is inferred from this behaviour and from the eight cells below.

So in D2R the takeover step is the same as 1.09d's, with state 0x8c (Werebear) added to the roll and no mention of state 0xf. The big difference is gate 1.

**D2R has no counterpart of 1.09d's mode refusals.** `0x42bfb0` sends current modes 0xc, 0xd, 0xf and 0x12 to `0x42d840` (as it does 7, 8, 10 and 11), and `0x42d840` allows a block whenever the skill's `interrupt` bit is set and no state roll saves the action. Only the pending-keyframe test at `0x44ae54` stands in front of it. So once that test is gone, a block can interrupt kick and sequence skills (and Amazon skill-1 and Druid skill-3 actions) that 1.09d never lets a block interrupt. That is why `0x44ae54` cannot be a plain NOP.

## Do they differ

Yes. The comparison, per question:

| | 1.09d | D2R 3.3 |
|---|---|---|
| New block after a block | gate only: possible as soon as the animation ended | needs `frame - lastblock > 15 + trunc(rawFBR/8)` and 10 frames since the last recovery ended |
| Effect of block speed | shorter animation, shorter lock | shorter animation, but a longer cooldown |
| Block during an attack or cast | in modes 7, 8, 10, 11: allowed any time if the skill's `Interrupt` is 1 (gate + takeover test); in modes 0xc, 0x12 (except skills 41, 230, 266), 0xd (Amazon) and 0xf (Druid): refused by the gate | refused until the action's last keyframe has fired, in every mode; takeover test as 1.09d plus state 0x8c, with no mode refusals |
| Skills that are never interrupted | `Interrupt` = 0, plus every skill running in a gate-refused mode (above) | `interrupt` = 0 in the shipped data; the merged table carries the eight cells below as 1 (see below) |

### The `interrupt` column

1.09d `skills.txt` (read from `Patch_D2.mpq`, `d2exp.mpq`, `d2data.mpq` in that order) `Interrupt` against D2R 93847 `data/global/excel/skills.txt` `interrupt` (column 204, one-based), matched by skill name, with the 1.09d blank and 0 equal. Of 1.09d's 305 skills with `Interrupt` = 1, 302 have a same-named D2R row and 294 of those are 1 in D2R; the other three (Sword Mastery, inferno sentry, death sentry) have no same-named row (renamed in D2R, e.g. Blade Mastery, mon inferno sentry; not compared). No same-named skill is 1 in D2R and 0 in 1.09d. The eight that are 1 in 1.09d and blank in D2R:

| Skill | D2R id | 1.09d | D2R |
|---|---|---|---|
| Jab | 10 | 1 | blank |
| Impale | 19 | 1 | blank |
| Strafe | 26 | 1 | blank |
| Zeal | 106 | 1 | blank |
| Wearbear | 228 | 1 | blank |
| Dragon Talon | 255 | 1 | blank |
| Dragon Tail | 270 | 1 | blank |
| Dragon Flight | 275 | 1 | blank |

(The listing also showed 1.09d 0 against D2R blank for Kick, Fend, Smite, Concentrate, Frenzy, Whirlwind, QueenDeath, the scroll and book skills, Wearwolf and Cry Help; those are equal.) The code-changes doc says Werebear attacks and Impale were made uninterruptible in 2.4; the table shows the same for the other six.

**These eight cells are already fixed in the merged table.** The merge maps `skills.Interrupt` to `interrupt` (a rename, case only) and writes 1 into all eight rows (and 0 into fourteen more that were blank). The review checked this with a run of `merge_109d.py` into a scratch folder. So there is **no data fix** in this issue. The table above describes the shipped D2R data only.

**Separate deviation, outside #36 (hit recovery; for `docs/differences.md` or a follow-up issue).** `0x42d840` allows a requested get-hit (4) whenever `interrupt` is set. With the merged 1s, a get-hit can now interrupt Jab, Impale, Dragon Flight, Dragon Talon and Dragon Tail in D2R, and 1.09d's gate refuses that (modes 0x12 and 0xc, see above). Strafe, Zeal and Wearbear (modes 7 and 10) are the same in both builds.

## Fixes

### Data

None. The eight `interrupt` cells are already 1 in the merged table (see "The `interrupt` column"). Nothing in this issue changes `skills.txt`.

### Code (`plugin/09-rules`, one new part, "block_lock")

Goal: block starts whenever the roll says so and the hit is not flagged `0x4000`, as in 1.09d, **including 1.09d's mode refusals**. Two of the three conditional jumps in `0x44a9b0` are NOPed; the third (`0x44ae54`) is replaced by a mode-aware hook. All three are 6-byte near jumps to `0x44b27d`. The bytes below were read from the dump (`D2RLoader_6ab3782c_dump.exe`, stamp 0x6ab3782c) by the review of 1f8442d, and the part must still **check them before writing** (refuse to install if they differ):

| Site (RVA) | Jump | Bytes expected | Removes |
|---|---|---|---|
| `0x44ae4c` | `JZ 0x44b27d` | `0F 84 2B 04 00 00` | the `ready` test (10-frame lockout after a recovery, and being in recovery) |
| `0x44ae54` | `JNZ 0x44b27d` | `0F 85 23 04 00 00` | the pending-keyframe test, i.e. "block does not interrupt". **Replaced by a hook, not NOPed** (below) |
| `0x44ae9f` | `JLE 0x44b27d` | `0F 8E D8 03 00 00` | the FBR cooldown |

Write the 6-byte NOP `66 0F 1F 44 00 00` over `0x44ae4c` and `0x44ae9f`. The review checked that these two open nothing 1.09d refuses: without the `ready` test a request in mode 4, 9 or 0x13 (or 0xd with the flagged skill) still reaches `0x42d700`, which refuses a requested 9.

**The `0x44ae54` hook (mode-aware refusal).** Replace the 6-byte `JNZ` with a detour that goes to `0x44b27d` (no block) when the unit's *current* mode is one that 1.09d's gate refuses, and otherwise falls through, ignoring the pending-keyframe result. Refuse when the current mode is:

- 0xc (kick);
- 0x12 (sequence), unless the current skill id is 41 (Inferno), 230 (Arctic Blast) or 266 (Blade Fury); with no current skill, refuse;
- 0xd (skill 1) and the unit's class is 0 (Amazon);
- 0xf (skill 3) and the unit's class is 5 (Druid).

For 4, 9 and 0x13 the block request already reaches `0x42d700`, which refuses it, so the hook need not repeat that. The current mode can be read with the accessor `0x34ab60` (the one `0x42d700` uses for its knockback test). The current-skill and class reads must be located in `0x42bfb0` / `0x42d840` and in the unit struct at hook time; they were not traced in this research. The simplest shape is a detour: compare the mode, jump to `0x44b27d` on refuse, otherwise resume at `0x44ae5f` (the `0x4000` test).

If the hook cannot be built, the fallback is to leave `0x44ae54` as D2R has it. A block then still never interrupts an attack (the keyframe test holds), which is the safe side for (b); (a) is unaffected.

Notes:

- The three are independent: NOP only `0x44ae9f` for (a); for (b), only the `0x44ae54` hook, if the cooldown is to be kept for any reason.
- **`0x44a9b0` has about 35 D2R callers** (missile and skill hit functions among them), so it is the general damage and hit-reaction entry, not only the melee path. The runtime hook of step 1 and the patched jumps therefore catch more than melee blocks; step 1 logs the caller.
- Leave the `0x4000` test (`0x44ae5f`) and the store of `0x5f` (`0x44aed9`; harmless without the test, and the stat is not used elsewhere that was read) alone.
- `ready` is shared with the get-hit branch (flag 4); NOPing the jump in the block branch leaves that branch as D2R's. Whether the 10-frame lockout should also go for get-hit is a hit-recovery question outside this issue.
- Apply the byte checks at install time; the page must be made writable for the three sites (`VirtualProtect` as the other 09-rules parts do).
- **Overlap with #38.** No byte overlap: #38 patches `0x42d700` (entry and the immediates at `0x42d7d2`, `0x42d808`); this part patches `0x44a9b0`. No ordering dependency either. `0x42d700` refuses a requested block (9) unconditionally: case 4 falls through to `case 9: case 0x13: return 1`, with only a knockback exception for requested 4. So #38's 1-frame mode-end window does not apply to a block, and there is **no block on the last frame of the previous block or get-hit**, with or without #38's fix. This matches #38's own doc ("Requested 9 and 0x13: refused"). The two parts can ship in either order. `0x42d840` sends flagged skills (`DAT_141d996e0 & rec[0x24]`) to `0x42d700` too, so for those skills block is always refused; nothing here changes it.

## Runtime test

No game slot is used; run on a local character with the throwaway plugin copy (not committed).

1. Add a log hook on the entry of `0x44a9b0` that counts calls and logs `flags (word +4)`, `ready`, `pending`, `lastblockframe`, `stat 0x66`, `frame`. Start a Hell game with a character that blocks (a Paladin with a shield and 75% block; a player without a shield has block chance 0 in D2R, so no block roll ever happens, `cheat nominions 1`, then `cheat mspawn zombie1,6`). Log the caller too (the function has about 35). **First confirm the hook fires at all.** If it never fires while the character blocks, the block is made elsewhere (D2RCore's own copy, as with open wounds in `open_wounds.cpp`) and this plan does not apply as written: locate the copy before building. The D2RCore evidence so far is in "Not settled"; it points to D2R being the right target.
2. Baseline (no patch): record the frame difference between consecutive mode-9 starts for the same unit, over at least 30 blocks, at FBR 0 and with a block-speed item (stat 102 of at least 40). Expect gaps of at least 16 frames, and at least 21 at FBR 40.
3. Patch only `0x44ae9f`. Repeat step 2: gaps should be the block animation length only (no cooldown), and equal to the gap between the end of one block and the next hit.
4. Patch `0x44ae4c` and `0x44ae9f`, and install the `0x44ae54` hook. With the character attacking (Zeal, then Frenzy, then a normal swing) in the zombies: count the attacks cut short by a block (mode 9 starting between an attack's start and its keyframe). Expect some for skills in modes 7, 8, 10, 11 with `interrupt` = 1, and none for skills with `interrupt` = 0.
5. The shipped table already has the eight cells at 1; there is no data step. Repeat step 4 with Zeal, Strafe (Amazon, mode 7) and Wearbear (mode 10): they should be cut short, as in 1.09d. Then Jab and Impale (sequence, 0x12), Dragon Flight (sequence), Dragon Talon and Dragon Tail (kick, 0xc), Double Swing, Dragon Claw, Fists of Fire, Claws of Thunder and Blades of Ice: with the hook they must **not** be cut short, as in 1.09d (the gate refuses). Also check Inferno, Arctic Blast and Blade Fury (sequence skills 41, 230, 266): a block may cut these short, as in 1.09d. An Amazon in a mode-0xd skill and a Druid in a mode-0xf skill: not cut short. Control: with the `0x44ae54` jump replaced by a plain NOP, the sequence and kick skills do get cut short, which shows what the hook prevents.
6. Concentration (state 0x2a) and Werebear (0x8c) with the `0xa4` chance: 20 hits each, confirm the interruption chance matches the column value.
7. Compare the lastblockframe write: the log shows `0x5f` set on each start; it plays no role after the patch.

Game-check results so far (#204, #224). Run `pr204c` (Slot10, commit `22a98fd`, plugin sha256 `47099dfc...3b5f4b`) was a build from before #37: the Assassin's Dragon Talon kick (mode 0xc) was not cut short (5 blocked rolls, all `started 0`), Blade Fury 15 of 15 and Arctic Blast 5 of 5 were cut short. Run `blk224r1` (Slot9, commit `010208d`, plugin sha256 `f63995253e3228cf600b23de4215624589656fa6fbbe78df876554b58267192f`, post-#37, pre-#233 (`wereform` installed, which rewrote the wolf form's attack speed, so the Rabies timing is from that build); the run failed as a whole on the Dodge arm): in step 5, the kick had 3 blocked rolls, 0 cut short, all `started 0`; Blade Fury 7 of 7, Inferno 3 of 3 and Arctic Blast 4 of 4 were cut short; Jab (an Amazon with a javelin and a tower shield) 3 blocked and Lightning 10 blocked in mode 0x12 were not cut short (all `started 0`); the Druid's Rabies (0xf) with the wolf form confirmed from state `0x8b` had 5 blocked, 0 cut short (all `started 0`). Step 5 is NOT done: Zeal, Strafe and Wearbear, Impale, Chain Lightning, Dragon Flight, Fists of Fire and Claws of Thunder (same refusal path as Jab and Lightning; `blk224r1` ran only Jab and Lightning), Amazon mode 0xd (Dodge: 0 blocked rolls in `blk224r1`; a stand-still fix, commit `aa00515`, is untested) and the plain-NOP control have no passing run. The full `block-modes` run on one head has to be post-#233. On main #37's `intgate` refuses the same blocks, so the control needs `blplain intgate`; and #37's buffer of 0 (`PlayerHitReactBufferVSPlayer`/`VSMonster`, read at `0x44ade9`, `0x44adef`) removes the ready lockout, so step 3's "ready test kept" build cannot be told from the part on main.

## Not settled

- **Whether `0x44a9b0` is the live block path in this install.** Step 1 above decides. `open_wounds.cpp` documents that D2RLoader's D2RCore runs its own copy of at least one D2R function while the original stays dead; no hook was run here. **D2RCore evidence (review of 1f8442d):** D2RCore (stamp 0x6ab37824) lists D2R `0x44a9b0` in its D2R symbol table (`.data` 0x710530, the same 0x18-stride table that holds 0x51d7b0 and 0x584170), but a capstone sweep of all of D2RCore `.text` (1.43M instructions) finds no read of stat 0x5f or 0xb7 and no `0x8010` flag test. The same sweep on D2R's `0x44a9b0` (the control) finds the 0x5f/0x66 pair and the 0xb7 read, and D2R's entry bytes in the dump are the original prologue, with no detour. So patching D2R is very likely right, and step 1 stays as the proof, because this is a pattern search, not a proof.
- **Item on the cursor (D2R).** 1.09d's gate refuses every request but 0 and 0x11 while the cursor test (Ordinal 10262, `0x6fc74c96`..`0x6fc74cb7`) is true, so a block is refused with an item on the cursor. The D2R counterpart was not traced. If D2R lets a player block with an item on the cursor, that is a further deviation.
- **The delay row.** `FUN_140300830(game+0x106, game+0x104)` picks a 0x84-byte row of a global table (`DAT_142a9a580`, stride and base read); `+0x38` and `+0x3c` are the delay to a monster's hit and to a player's hit. Which excel table, column and value they hold (the default is 10 in code) was not found. If the row exists, the effective lockout is its value, not 10.
- **Fired events leaving the list.** `FUN_14048b230` returns the smallest positive frame of an event of the given type; that fired events are removed from the list (so `pending` is 0 after the last keyframe) was assumed from the 1.09d event runner (`FUN_6fc35020`, #38), not read in D2R.
- **The column behind `rec[0x27] & DAT_141d996ec`.** Inferred as `interrupt`; the loader for the skill record was not read.
- **The flag `DAT_141d996e0 & rec[0x24]`** (which skills): as in #38, not identified. For those skills block is decided by `0x42d700`, not by the `interrupt` column.
- **State 0xf.** 1.09d's takeover test mentions state 0xf (15) after Concentration; D2R's `0x42d840` has state 0x8c and 0x2a and no 0xf. The effect of the difference was not traced; the D2R skills that apply 0xf were not listed.
- **Monster block.** Monsters block through a different mode in 1.09d (`FUN_6fc5d5b0(unit, 6)` for monster mode 6) and the D2R monster branch of `0x44a9b0` was not read. Everything above is the player.
- **A whole-DLL proof that 1.09d reads no block stat.** Only the hit path and a scan for the immediates `0x5f` and `0x66` (see above).
- **Get-hit's `FUN_14044fba0`** and the get-hit branch's own cooldown, if any.
- **`docs/differences.md`.** This PR does not touch it; the line for block lock stays until the part ships.
