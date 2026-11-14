# Interrupt rules (issue #37)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game) and the D2R build 93847 dump (stamp 0x6ab3782c, D2RLoader dump). The 1.09d and D2R tables were compared cell by cell, and the merge output was generated and read. The threshold function, the reaction function, the flag builders and the takeover gate were read by hand in both builds; the "same" verdicts below are not a helper's. After review (cycle 1) the reaction function, the request gate `FUN_6fc74c90`, the takeover `FUN_6fc72bb0` and the D2R Evade branch were read again in fresh private copies of both projects.

1.09d addresses are D2Game.dll at base 0x6fc30000 unless stated. D2R addresses are rvas into the D2R dump (add 0x140000000).

## Verdict

**The damage threshold is the same code in both builds.** Whether a hit interrupts, as a function of damage and max life, needs no fix. Unit-type differences (monster vs player) are also the same.

**D2R differs from 1.09d in six places that a player can see (four data, two code):**

1. D2R adds a hit-react cooldown for players (`difficultylevels.txt` `PlayerHitReactBufferVSPlayer` and `PlayerHitReactBufferVSMonster`, both 10 frames). 1.09d has none. **Data fix: set both columns to 0 on all three difficulty rows.**
2. D2R Dodge and Avoid animations can be interrupted by a player command at any frame. In 1.09d an Amazon in the animation (mode 0xd) refuses every walk, attack or cast for the whole animation: `FUN_6fc74c90` returns 0 for classId 0. **Data fix for Dodge and Avoid: `Param8` 2 to 0.** That leaves a one-frame window in D2R against none in 1.09d; closing it is a code part that **#37 owns** (see "Overlap"). Evade is not a data matter, see 5.
3. The eight skills the issue lists as interruptible in D2R (Jab, Impale, Strafe, Zeal, Wearbear, Dragon Talon, Dragon Tail, Dragon Flight) have `Interrupt` 1 in 1.09d and 0 in D2R. **The merge already carries 1.09d's value (1). No further data fix.**
4. Werebear protection: D2R's Wearbear gives 100% uninterruptible attacks (`Param6` 100, `aurastat4 skill_concentration`). **The merge already writes `Param6` 0 from 1.09d. No further data fix.** The code that makes use of it is the same as 1.09d's concentration check, so the result is 1.09d behaviour. (Read the merge output to confirm; see "Test".)
5. **D2R never plays the Evade animation; 1.09d does. This is code.** In `FUN_14044a9b0` the `XOR SIL,SIL` at `0x44b142` clears the start flag on the Evade path, so the mode-0xd start at `0x44b22a` is skipped whatever the skill's `Param8` is. 1.09d's `FUN_6fcafa40` starts mode 0xd for Evade exactly as for Dodge and Avoid. **Code fix, owner #37 (plugin part): skip the `XOR SIL,SIL`** (see D9).
6. **A player in knockback (mode 0x13) takes no new get-hit, block, dodge or knockback in D2R; in 1.09d the request gate lets a request through.** `FUN_14034ce40` returns true for mode 0x13, which makes the `bVar3` gate false even with the buffer at 0. **Code, owner #37** (see D10). A patch site is named, not built.

Small code differences that I could not show to matter in play, and left as "not settled": the missile defence-absorb test (M2), the missing state 0xf test in D2R's takeover gate, D2R-only `SoftHit` values on three missiles, and the monster block's monstats2 `BL` bit (D11, which belongs to #36).

**#37 needs data fixes and two code patches in `plugin/09-rules`.** Most of it is data (1 to 4 and the Dodge/Avoid `Param8`). The code is: (a) skip `XOR SIL,SIL` at `0x44b142` so Evade plays its animation (5, D9); (b) the Amazon mode-0xd window and the mode-0x13 gate (2 and 6, D2, D10). None of these sits on #38's `0x42d700` entry; see "Overlap". Patch bytes are given for (a); for (b) only the site is named, and its bytes are to be taken when it is built.

Acceptance in the issue (a `tests/game` check and a line in `docs/differences.md`) is not done here; "Test" says what the check should assert.

## Flags used below

The damage record has a flags word (1.09d at `D+4`, D2R at `param_4[1]`).

| Flag | Meaning |
| --- | --- |
| 0x1 | hit |
| 0x2 | lethal |
| 0x4 | get-hit (the interrupt request) |
| 0x8 | knockback |
| 0x10 | block |
| 0x80 / 0x100 / 0x200 | dodge / avoid / evade |
| 0x4000 | hit with no animation: tag as hit, no interrupt |
| 0x8000 | block variant |
| 0x40 | D2R only, a second knockback-type flag. Origin not traced. |

Player modes: 0 death, 1 neutral, 2 walk, 3 run, 4 get-hit, 7 and 8 attack, 9 block, 10 cast, 11 throw, 12 kick, 13 to 16 skill animations (13 is the Dodge, Avoid and Evade animation), 0x11 dead, 0x13 knockback. Monster modes: 0 death, 1 neutral, 2 walk, 3 get-hit, 4 and 5 attack, 6 block, 12 dead, 13 knockback.

States: 1 freeze, 15 (0xf) concentrate, 21 (0x15) stunned, 42 (0x2a) concentration aura, 54 (0x36) uninterruptable, 65/66/68 dodge/avoid/evade, 140 (0x8c) bear.

## 1.09d: how an interrupt is decided

Four stages. A hit does not skip a stage.

### 1. The flag is set by the hit builder

- Melee and skill hits, `FUN_6fcb0780`: at the end, `if ((flags & 1) && !hasState(victim, 0x36)) flags |= 4`. So every landed hit asks for get-hit unless the victim is uninterruptable.
- Missiles, `FUN_6fc53310` (rva 0x23310): flag 4 only if missiles.txt `GetHit` (byte at +0x73) is non-zero and the victim lacks state 0x36. Flag 8 if `KnockBack` (byte at +0x74) is non-zero and `random(100) < KnockBack`.
- Missile defence case: if `D[2] != 0 && (def & 0x1f) != 0 && GetHit == 0 && KnockBack == 0`, the defence bits are cleared and the hit becomes `flags = (flags & ~1) | 0x4000`. That is the "hit with no animation" path.

### 2. The reaction, `FUN_6fcafa40` (rva 0x7fa40)

- Returns in town.
- Victim state 0x36: only the lethal case sets state 0x5c; there is no animation.
- Player branch, in order:
  - Dodge 0x80, avoid 0x100 and evade 0x200 each take the skill (`Ordinal_10950`), set the skill flag `|= 4`, and start mode 0xd through `FUN_6fc74d90`.
  - If `flags & 0x8000` is clear: lethal starts mode 0 (not if already in 0 or 0x11); knockback 8 starts mode 0x13; block 0x10 starts mode 9 (only if 0x4000 is clear).
  - Get-hit 4: if state 0x15 is present, or the threshold returns 0, start mode 4 with the stun length `D[0x13]`. Otherwise `Ordinal_10385` and `[unit+0xe8] |= 0x8000` (tag as hit, no animation).
  - 0x4000 alone takes the tag path.
- Monster branch:
  - Returns if the mode is 0 or 0xc.
  - If flag 8 is set and monstats `ModeKB` (+0x1f6) is 0, flag 8 becomes 4.
  - Lethal calls `FUN_6fcaf7d0`. Knockback is AI command 0xd. Block 0x10 is AI command 0x13 if flag 0x4000 is set or the class is 0xf3 (Diablo), otherwise command 6.
  - Get-hit 4: if state 0x15 is absent and the threshold returns non-zero, tag as hit and AI command 0x13 (no animation). Otherwise AI command 3 (get-hit).

### 3. The damage threshold, `FUN_6fcaff30` (rva 0x7ff30)

ECX is the victim, EDX the damage record, EBX the hit class. It returns 1 to **suppress** the interrupt. In order, it suppresses when:

- the victim is frozen (state 1);
- `D[+0x28] != 0 && D[+0x28] == D[+0x4c]` (the hit's two life-related fields are equal and non-zero);
- `D[+0x4c] < 0x100` (the damage is under one whole life point);
- `dmg < maxhp / d`;
- `dmg < maxhp / (d / 2)` and `rand & 1 == 0`;
- `dmg < maxhp / (d / 4)` and `rand & 3 == 0`;
- the victim is a monster and monstats `ModeGH` (+0x1ec) is 0.

The divisor `d` is chosen by hit class: classes 2, 6, 10 and 0xb give 8; 4 and 8 give 0x20; 5 gives 0x40; anything else 0x10. The switch is on the full hit-class dword, which usually carries a high nibble (the element, or the 0x10 fallback when 0x2000 is set), so the special divisors apply only to purely physical hits. Almost every hit uses 0x10.

With d = 16, the real effect on a hit that landed:

| Damage as a share of max life | Chance it interrupts |
| --- | --- |
| under 1/16 | 0% |
| 1/16 to 1/8 | 37.5% (0.5 x 0.75) |
| 1/8 to 1/4 | 75% |
| 1/4 or more | 100% |

(`dmg` here is the damage dword scaled to 1/256 life points, and `maxhp` is max life in the same scale. I did not trace the scale beyond the two being compared in the same units.)

### 4. The takeover, `FUN_6fc72bb0`

Called by the start wrappers `FUN_6fc74be0` and `FUN_6fc74d90` when a player is already doing something and a new mode is requested:

- State 0x36 refuses.
- Current mode 0 or 0x11 refuses.
- Requested mode 0 (death) allows.
- skills.txt `Interrupt` (+0xe8) equal to 0 refuses. This is the per-skill "cannot be interrupted" flag for the **current** skill.
- `Interrupt` non-zero: the concentration aura (state 0x2a) protects with chance stat 0xa4 (`random(100) < stat`); state 0xf (concentrate) protects; otherwise allow.

The request gate `FUN_6fc74c90` is the #38 research (see below). It first lets through, for any current mode, the requested modes whose entry in the byte table at `0x6fc74d50` is 0: modes 0, 1, 5 and 0x11 (the table reads `00 00 01 01 01 00 01 ...`). For every other requested mode it decides by the current mode:

- 0, 4, 9, 0xc, 0x11: refuse.
- 7, 8, 10, 0xb: allow in the last 3 frames; before that only requested modes 4 and 9.
- 0xd: refuse if the unit's classId (`unit+4`) is 0 (an Amazon), else allow.
- 0xf: refuse if classId is 5 (a Druid), else allow.
- 0x12: decided by the current skill (ids 0x29, 0xe6, 0x10a allow).
- Any other mode, **0x13 included**: allow.

So the "last 3 frames" window belongs to current modes 7, 8, 10 and 0xb only. An Amazon in mode 0xd has no window at all.

### Per-mode answers (1.09d, player)

- Attacking (modes 7 and 8), casting (10), throwing (11): a hit that gets past the threshold requests mode 4, which the request gate allows (requested 4 is always allowed in those modes). The takeover then checks the current skill's `Interrupt`: if 0 the hit does not interrupt (the skill's own flag, for example Concentrate), else a concentration aura or state 0xf can still stop it. Concentration with stat 0xa4 gives a chance.
- Blocking: a block is itself a mode (9). Current mode 9 refuses new requests (#38).
- Kick (12): the request gate refuses every request except the four table modes.
- Knockback (0x13): the request gate allows any request. D2R differs, see D10.
- Dodge/avoid/evade animation (mode 13): an Amazon refuses every request for the whole animation, with no last-frame window (`FUN_6fc74c90`, classId 0). The 3-frame window is for current modes 7, 8, 10 and 0xb only.

## D2R build 93847: the same decision

### Same

- The threshold `FUN_14044fba0` (rva 0x44fba0) was read in full against the 1.09d version. The logic is the same. Only the field offsets differ (D+0x28 / D+0x4c become +0x38 / +0x134; hit class +0x60 becomes +0x144), and the RNG (the same LCG `lo * 0x6ac690c5 + hi` on the unit seed, using `& 1` and `& 3`). The monster check is `FUN_1401a2d30(difficulty, class, 3) == 0` (monstats2 `mGH` bit) and suppresses, as `ModeGH` does in 1.09d. The max-life getter is `FUN_1402f4d20`.
- The hit class and element assignment `FUN_140451e50` (rva 0x451e50): same rotation and the same 0x2000 to 0x10 fallback. D2R sets a zero hit class to 0xd; that value also hits the divisor default, so the divisor is unchanged.
- The melee builder `FUN_14044b720` (rva 0x44b720): the same shape as 1.09d. `flags & 1` and not state 0x36 sets flag 4. D2R adds a debug override (`DAT_142aaeaa4` makes a player attacker's hit land); it is a debug flag.
- The reaction function `FUN_14044a9b0` (rva 0x44a9b0) has the same structure: state 0x36 only handles death; the monster branch forces flags 8/0x40 to get-hit when the monster has no knockback mode (monstats2 `mKB`, bit 13); the get-hit case is "state 0x15 present, or threshold returns 0, then animate; otherwise tag as hit".
- Player vs monster has the same structure in both builds: only the player branch has the stun length, the dodge/avoid/evade starts and the knockback mode. The monster branch is **not** gated the same way: D2R tests the monstats2 `GH`, `BL` and `KB` bits, 1.09d tests `ModeGH` and `ModeKB` only (D11).

### Different

| # | What | 1.09d | D2R | Fix |
| --- | --- | --- | --- | --- |
| D1 | Hit-react cooldown | none | players only. A player is not interrupted, blocked or knocked back if the current mode is 4, 9, 0x13 or a passive Dodge animation, or if `buffer + stat 0xb7 > tick` | data, below |
| D2 | Dodge, Avoid interruptible by a command (Amazon, mode 0xd) | never; the whole animation refuses | yes, at any frame (`Param8` 2); the last frame once `Param8` is 0 | data (`Param8` 0), then a #37 code part for the last frame |
| D3 | Werebear attacks and Impale etc. `Interrupt` | 1 on eight skills | 0 | merge carries 1.09d |
| D4 | Werebear protection | `Param6` 0 | `Param6` 100 | merge carries 1.09d |
| D5 | Missile `SoftHit` | no such column | D2R-only column, on three missiles | not settled, negligible |
| D6 | Missile defence-absorb test | also needs `D[2] != 0` | no `D[2]` test | not settled |
| D7 | Takeover: concentrate state 0xf | protects | not tested | not settled |
| D8 | Flag 0x40 knockback | none | second knockback flag | not settled |
| D9 | Evade animation | plays (mode 0xd start) | never starts (`XOR SIL,SIL` at `0x44b142`) | **code**, #37 |
| D10 | Player in knockback (mode 0x13) takes a new reaction | the request gate allows it | `FUN_14034ce40` is true, so `bVar3` is false: no get-hit, block, dodge or knockback | **code**, #37 |
| D11 | Monster block gating | no `BL` test; only flag 0x4000 and class 0xf3 skip the block animation | monstats2 `BL` bit; flag 0x4000 and classes 0xf3, 0x14d, 0x2c1 skip it | #36 |

#### D1. Hit-react cooldown (a real difference)

In `FUN_14044a9b0` the player branch computes `bVar3 = !FUN_14034ce40(victim) && (buffer + stat 0xb7 <= game->tick)`.

- `FUN_14034ce40` is true when the mode is 4, 9, 0x13, or mode 0xd with a passive current skill. These are its only cases (read in full).
- `buffer` is read from the difficulty record with `FUN_140300830(*(game + 0x106), *(game + 0x104))`: `difficultylevels` +0x38 (`PlayerHitReactBufferVSPlayer`) when the attacker is a player, +0x3c (`PlayerHitReactBufferVSMonster`) when it is a monster. Default 10 if there is no record.
- Stat 0xb7 (`lasthitreactframe`) is written with the tick by the start wrappers (`FUN_14042d2c0`, `FUN_14042d020`, `FUN_14042ced0`) when `FUN_14034ce40(unit)` is true at the moment a new mode starts.
- `bVar3` gates the dodge/avoid/evade start, the block start, the non-lethal knockback start and the get-hit start. If it is false, a get-hit still falls to "tag as hit" and the player is not interrupted.

The effect is that a second hit within 10 frames of the end of a hit-recovery, block or knockback does not start a new reaction. 1.09d has no such period, but its request gate already holds the player in his own reaction: while the current mode is 4 or 9 it refuses every requested mode except 0, 1, 5 and 0x11. So a new get-hit, block or dodge can start only once the mode has ended. D2R's modes 4, 9 and (for an Amazon) 0xd match that, and the buffer is on top. Mode 0x13 is a difference of its own (D10).

**Data fix (exact).** `difficultylevels.txt`, rows Normal, Nightmare, Hell, columns `PlayerHitReactBufferVSPlayer` and `PlayerHitReactBufferVSMonster`: set to 0. With 0 the test `0 + stat0xb7 <= tick` is true as soon as stat 0xb7 is written with the current tick or earlier, which is always the case when the mode check passes. The `FUN_14034ce40` mode test stays. For modes 4, 9 and an Amazon's 0xd it is the condition the request gate enforces in 1.09d. **It does not hold for mode 0x13** (D10). So the data zero removes the D2R-only buffer and leaves the knockback difference, which needs code.

**Where the fix goes.** A `patches/` set op on `difficultylevels` (rows Normal, Nightmare, Hell; the two columns), as #47 did for `levels`, with a Gate pattern under `## Tables` in `docs/differences.md` (`difficultylevels.<row>.playerhitreactbuffervsplayer`, and the same for `...vsmonster`). Recommended over a merge rule: both columns are D2R-only, so the merge keeps D2R's 10 and `check_d2r_kept` flags any other value; a merge rule would have to change `check_d2r_kept` to state the exception. A `patches/` op leaves the merge alone, and the gate's second pass (built tables against the merge output) accepts it through the Gate pattern. Test item 1 therefore reads the **built** tables, not the merge output. The Dodge/Avoid `Param8` change goes the same way (skills `Param8` is D2R-only).

Not a full proof: I read the code path for "zero" but have not run it. The "Test" section covers that.

#### D2. Dodge and Avoid (Evade is D9)

In D2R the start wrapper reaches the skill takeover gate `FUN_14042d840(game, unit, requestedMode, skillUnit, forced)` when the current mode is one of 7, 8, 10, 0xb to 0x10 or 0x12. For a current skill with the **passive** bit (skills.txt `passive`, record dword +0x24 bit 4), which is the case for Dodge, Avoid and Evade:

- If `forced == 0` and the skill's `Param8` (record +0x1d4) is not 2, it calls the hit-recovery gate `FUN_14042d700(..., 0)` (windowed).
- Otherwise (`Param8` is 2, or forced) it calls `FUN_14042d700(..., 1)` (no window, interruptible at any time).

`Param8` is described in the table's own header as "Anim Mode (0 = enable uninterruptable Anim | 1 = disable Anim | 2 = enable interruptable anim)". Dodge and Avoid have `Param8` 2 in D2R; Evade is blank. The merged table keeps those D2R-only values. In 1.09d the passive skills have no such parameter. The 1.09d request gate `FUN_6fc74c90`, for current mode 0xd, does `if (unit->classId == 0) return 0`: **an Amazon refuses every request for the whole animation**, except requested modes 0, 1, 5 and 0x11 (the table at `0x6fc74d50`). There is no last-frames window in mode 0xd; the 3-frame window is for current modes 7, 8, 10 and 0xb only.

**`Param8` has two readers.** The gate `FUN_14042d840` (above) and the reaction function: at `0x44b1bf`, `CMP dword ptr [RAX+0x1d4],1` on the skill record. A value of 1 skips the Dodge or Avoid animation start. A value of 0 (or 2) does not, so 0 is safe at both readers.

**Data fix (exact).** `skills.txt`, rows `Dodge` and `Avoid`, column `Param8`: 2 to 0. This puts them on the windowed branch. `Param1` to `Param6` are used by the skill's own calcs and are not touched.

**What the data fix leaves.** The windowed branch of `FUN_14042d700` refuses a request (walk, run and the default modes) while more than one frame remains, and allows the last frame; requested modes 4, 9 and 0x13 it always refuses. 1.09d allows none for an Amazon. So after the data fix the difference is **1 frame in D2R against 0 in 1.09d**, not 1 against 3.

**Who closes it.** The #38 hook (`hit-recovery-38.md`, patch step 3) acts only on current modes 4 and 9 and leaves every other case as D2R's, so it does not cover mode 0xd. **#37 owns this case**: a plugin part on the passive branch of `FUN_14042d840` (the `Param8 != 2` test), so that a passive current skill in mode 0xd refuses every requested mode except 0, 1, 5 and 0x11. It must not take the `FUN_14042d700` entry, which is #38's. Bytes to be taken when it is built. If it does not ship, the one-frame window goes in `docs/differences.md`.

D2R also holds requested modes 1 and 5 (neutral, town neutral) inside the same window, where 1.09d lets them through at once. Who requests them during the animation was not traced. Not settled.

The issue says "no one-frame window" for D2R 3.3: 2.4. I could not tie that sentence to a specific line of code. What the code shows is that D2R's windowed branch allows the last frame (`remaining > 1` refuses); I read that as the one-frame window the issue mentions.

#### D9. Evade never plays its animation (code)

`FUN_14044a9b0`, the flags 0x380 branch. The state to look up is chosen from the flag:

```
0x44b128  MOV EDX,0x41   ; flag 0x80, dodge
0x44b136  MOV EDX,0x42   ; flag 0x100, avoid
0x44b13d  MOV EDX,0x44   ; flag 0x200, evade
0x44b142  XOR SIL,SIL    ; evade only: clears the start flag
```

Later `0x44b1a2 TEST SIL,SIL / JZ 0x44b24f` jumps over the whole start, which includes the `FUN_14042d020(..., 0xd, ...)` call at `0x44b22a`. The decompile shows the same: the evade branch sets `bVar3 = false`. So the mode-0xd start is skipped for Evade whatever the skill's `Param8` is, and the "Evade is already blank" idea in earlier drafts was wrong: a blank `Param8` does not start the animation. In 1.09d `FUN_6fcafa40` handles flags 0x80, 0x100 and 0x200 the same way (take the skill, `|= 4`, start mode 0xd through `FUN_6fc74d90`).

**Code fix, owner #37 (a `plugin/09-rules` part): skip the `XOR SIL,SIL` at `0x44b142`.** The bytes there are `40 32 f6`, preceded by `ba 44 00 00 00` (`MOV EDX,0x44`); replace the three bytes with a 3-byte NOP. SIL then keeps the value built at `0x44b10c` to `0x44b11d` (the same value Dodge and Avoid use) and Evade takes the same path as them. Not run. Two things the patch relies on and I did not check: that Evade's `skills.txt` row has a valid animation in D2R, and that the mode-0xd start for a walking player (Evade works when moving) is accepted by `FUN_14042d020`'s takeover gate. Both need the runtime test.

#### D10. Mode 0x13 (code)

`FUN_14034ce40` returns 1 for mode 4, 9 and 0x13 (and 0xd with a passive skill); `FUN_14044a9b0` builds `bVar3 = !FUN_14034ce40(victim) && buffer + stat0xb7 <= tick`, which gates the dodge/avoid/evade start, the block, the non-lethal knockback and the get-hit. A player in knockback therefore takes none of these from a new hit in D2R, even with the buffer at 0. In 1.09d the request gate `FUN_6fc74c90` allows any request when the current mode is above 0x12 (the `default: return 1` case), so the first part of the sentence "the same condition the request gate enforces" in the earlier draft did not hold for 0x13. The takeover `FUN_6fc72bb0` can still refuse from the current skill's `Interrupt`; the decompile of its register parameters is incomplete, so whether it masks the difference in play is not settled.

**Code fix, owner #37:** make `FUN_14034ce40` (`0x34ce40`) return 0 for mode 0x13, or drop the call's effect for 0x13 at the `FUN_14044a9b0` call site. `FUN_14034ce40` also feeds stat 0xb7 in the start wrappers, and I did not trace its other callers, so the call-site route is the safer one. Site only; bytes when it is built.

#### D11. Monster block (belongs to #36)

D2R's monster block (flag 0x10) requires the monstats2 `BL` bit (`FUN_1401a2d30(..., 6)`) and skips it for flag 0x4000 and classes 0xf3, 0x14d and 0x2c1 (those get the tag-as-hit path). 1.09d's `FUN_6fcafa40` makes no `BL` test and skips only for 0x4000 or class 0xf3. So a monster with the `BL` bit clear never blocks in D2R and always does in 1.09d. This is the block branch #36 owns; left to it.

#### D3. The eight `Interrupt` differences

By skill name, 1.09d to D2R, `skills.txt` `Interrupt`: Jab 1 to 0, Impale 1 to 0, Strafe 1 to 0, Zeal 1 to 0, Wearbear 1 to 0, Dragon Talon 1 to 0, Dragon Tail 1 to 0, Dragon Flight 1 to 0. The other 294 paired rows match, including Concentrate (0 in both), Maul, Feral Rage, Fury and Rabies. The merge writes 1.09d's value over D2R's on paired rows. I generated the merge output and read it: `Interrupt` is 1 for Jab, Dodge, Avoid, Impale, Strafe, Evade, Zeal, Concentration, Wearbear, Feral Rage, Maul, Fury and the three Dragon skills, and 0 for Concentrate and Wearwolf. **No further data fix.** The column header is a rename with a case change only (`Interrupt` in 1.09d, `interrupt` in D2R); the merge column map covers it.

What 1 means: the skill **can be** interrupted by a hit (see stage 4). So 1.09d lets a hit interrupt Zeal, Impale, Jab, Strafe and the Dragon skills; D2R does not.

How D2R reads it: the bit is skills record bit 31 (byte +0x27, mask 0x80), tested in `FUN_14042d840`: "the interrupt bit is 0, or state 0x36, means refuse".

#### D4. Werebear

D2R Wearbear: `aurastate bear`, `aurastat4 skill_concentration`, `aurastatcalc4 par6`, `Param5` 75, `Param6` 100. In the gate, state 0x8c (bear) with stat 0xa4 gives a `rand % 100 < stat` protection. 1.09d: `Param5` 50, `Param6` 0, and no stat. The merge writes `Param5`/`Param6` from 1.09d (75 is D2R's old value; the generated table has `Param6` 0, so the stat is 0 and there is no protection). I checked the generated row.

The "Werebear attacks uninterruptible" in the issue text is therefore the D2R rule that `Param6` 100 gives. With `Param6` 0 plus `Interrupt` 1 the bear's attacks are interruptible as in 1.09d. The decision on Wearbear (#53, in `docs/differences.md` line 249) keeps the D2R skill function; this row of the table is only the protection value.

#### D5 to D8, not settled

- **D5 SoftHit.** D2R's missile builder adds: if `GetHit` is clear and `SoftHit` is set, flags `|= 0x4000` (tag as hit, no interrupt). 1.09d has no column. Three D2R-only missiles have it: `shock field on ground` (GetHit 0), `firestorm` (GetHit 0), `miasmachains` (GetHit 1). After the merge it stays set because `SoftHit` is a D2R-only column. `GetHit` and `KnockBack` are identical to 1.09d after the merge (a "chainlightning" difference seen in the comparison was a name-pairing artifact: the rows `chainlightning` and `chainlightning2`). Setting `SoftHit` to 0 on those three rows would match 1.09d, but the only effect is whether a hit by those missiles is tagged. Data fix if wanted: `missiles.txt`, rows above, column `SoftHit`, value 0. Impact: negligible.
- **D6 M2.** The `D[2] != 0` test (1.09d only) guards the defence-absorb case in the missile builder. I did not find what `D[2]` is, so I cannot say if the dropped test changes a hit. Not settled.
- **D7 state 0xf.** 1.09d's takeover also lets state 0xf (concentrate) protect. D2R's `FUN_14042d840` has the Werebear state 0x8c test and the concentration aura 0x2a test, but not 0xf. The Concentrate skill has `Interrupt` 0 in both builds, so Concentrate itself is not interrupted either way; the missing test only matters if a player is in state 0xf while using a different skill. Not settled.
- **D8 flag 0x40.** D2R's player branch starts mode 0x13 for flag 0x40 with the attacker's coordinates; the monster branch tests `flags & 0x48`. Where flag 0x40 is set was not traced. Not settled.

## Overlap with #38 and #36

- **#38 (`docs/research/hit-recovery-38.md`, PR #153)** owns `0x42d700` (`FUN_14042d700`, entry bytes `48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20`). Its replacement must honour the fourth argument `skipWindow`, because the Dodge and Avoid `Param8` == 2 branch of `FUN_14042d840` relies on it: with 1 the call must not apply the window. #37 does not hook `0x42d700`. The `Param8` data fix above is an input to #38: if it ships, Dodge and Avoid use the windowed call with `skipWindow` 0. #38's planned hook acts only on current modes 4 and 9; the mode-0xd Amazon case is **#37's** (D2), at `FUN_14042d840`, not at `0x42d700`.
- **#36 (`docs/research/block-lock-36.md`, in progress, not on main)** owns the block branch in `FUN_14044a9b0`: the stat 0x5f lock `(fbr / 8) + 0xf < tick - stat0x5f`. It shares the `bVar3` gate with #37. The data zero in D1 removes the buffer part of `bVar3`; #36 should not rely on the buffer being 10. If #36 patches the block branch it should leave the `bVar3` expression alone.
  The monster block's `BL` gating (D11) is also #36's.
- **No collision with `plugin/09-rules/crushing_blow.cpp` or PR #146 expected.** #37's code parts sit at `0x44b142` (inside `FUN_14044a9b0`, away from #36's block branch and the `bVar3` expression), the passive branch of `FUN_14042d840`, and a `FUN_14034ce40` call site. If #36 patches `FUN_14044a9b0`, the two parts must be checked against each other when both are built.

## Test

The issue asks for a `tests/game` check. The data fixes can be asserted on the merged tables alone, with no game:

1. `difficultylevels.txt` in the **built** tables (the `patches/` set op, not the merge output, which keeps D2R's 10): both hit-react buffer columns are 0 on Normal, Nightmare and Hell.
2. `skills.txt`: `Interrupt` is 1 on Jab, Impale, Strafe, Zeal, Wearbear, Dragon Talon, Dragon Tail, Dragon Flight, Dodge, Avoid, Evade; 0 on Concentrate.
3. `skills.txt`: Wearbear `Param6` is 0; Dodge and Avoid `Param8` is 0.

The runtime parts that the data fixes depend on have not been run:

**Cooldown (D1).**
1. Start a Normal game with a melee character (a Barbarian is fine) at level 1 and put on no armor. Set faster hit recovery to 0.
2. Stand next to two Fallen (or any two fast weak monsters). Start a timer or count frames.
3. With the buffer at 10 (unmodified D2R data), count get-hit animations over 5 seconds. Then with the buffer 0, repeat. Expect more hit-recoveries with 0. 1.09d should match the 0 case.
4. Success: each hit that passes the threshold shows a get-hit animation; none are dropped.

**Dodge and Avoid (D2).**
1. Amazon with Dodge and Avoid at level 1 (cheat the points).
2. Make the character play the Dodge animation (fight a monster until it fires, with the skill levels high), and immediately click to walk.
3. Expected 1.09d: the walk is refused for the whole animation. Expected unfixed D2R: the walk starts at once. With `Param8` 0: refused until the last frame. With the #37 mode-0xd part: refused for the whole animation, as 1.09d.

**Evade (D9).** Amazon with Evade, running, attacked by a melee monster. Expected 1.09d: the Evade animation plays (mode 0xd). Unfixed D2R: it never plays. With the `0x44b142` patch: it plays.

**Knockback (D10).** Hit a player so that knockback starts, then hit again during the knockback. Expected 1.09d: the request gate lets the second request through. Unfixed D2R: nothing starts.

**Interrupt (D3).** Use Zeal, hit by a monster with a high damage share (1/4 of max life or more). It should be interrupted in 1.09d and not in D2R unfixed.

**Werebear (D4).** Shift to bear, attack, and take 1/4 of max life in one hit. Expect an interruption.

## Not settled

- The origin of D2R flag 0x40 (D8).
- What `FUN_14048b230(game, unit, 0, id)` pending events of type 0 are (it is used by the block gate), and the skill byte +0x36 sequence logic in `FUN_14042d840`.
- What `D[2]` is, and the effect of D2R dropping that test (D6).
- The exact effect of the D2R opening gates in `FUN_14044a9b0` (`FUN_14048e060`, hostility and town; `FUN_14034c2c0`, dead). The 1.09d town return is carried by one of these.
- D7 and D5, as above.
- The client side (animation start on the client from the server's packet).
- Whether the 1.09d takeover `FUN_6fc72bb0` masks the mode-0x13 difference in play (its register parameters did not decompile).
- Requested modes 1 and 5 during the Dodge animation (D2), and 1.09d's refusal in kick (12) and a Druid's mode 0xf against D2R's gate for those modes. Not compared.
- Patch bytes: given for the Evade fix only (D9). The mode-0xd window and the mode-0x13 gate name their sites; bytes when built.
- The runtime tests above have not been run.
