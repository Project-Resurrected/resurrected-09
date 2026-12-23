# Unique monster mods triggering each other

Answers the research half of [#40](https://github.com/Project-Resurrected/resurrected-09/issues/40). Static read only; nothing was run in game. The binaries were read in private copies (1.09d `D2Game.dll`, the D2R memory dump with stamp `0x6ab3782c`, `D2RCore.dll` with stamp `0x6ab37824`) with pefile and capstone, and the handler tables and every function named below were disassembled and compared by hand. Where a link was not read to the bottom it says **not settled**.

## Result

**1.09d lets one unique mod trigger another; D2R 3.3 does not. The cause is one thing: what the "unique mod timer" event carries.**

- Both builds drive the on-hit and on-death mods from a per-mod table of six handler slots (below). Most death and hit effects do not act directly. Their *slot 1* handler (called when the monster changes mode) only schedules a timed event, type 7, a few frames ahead (+4 for death, +2 for hit recovery and for Scarab). The effect is the *slot 2* handler, run when that timer fires.
- **1.09d** schedules the timer with `(game, unit, 7, frame)` (`0x6fc34830`) and the type-7 callback (`0x6fc63d70`) runs **slot 2 of every mod the monster has**. A timer started by Lightning Enchanted therefore also runs Fire Enchanted's explosion, and a timer started by Fire's death runs Lightning's bolts. That is the behaviour the 2.5 patch note describes ("monsters that were both lightning and fire enchanted created an explosion every time they were put into hit recovery").
- **D2R 3.3** schedules the same timer with the **mod id** as an extra argument (`0x48b720`, arg 5) and the type-7 callback (`0x498eb0` -> `0x49d240`) runs **slot 2 of that one mod only**. That is the 2.5 fix.
- The shared handlers are the same shape in both builds: the "mode 0 / mode 3" tests, the +4 / +2 delays, the 10-frame bolt throttle. The effects are not all identical: see "Effect differences outside #40". Only the timer's dispatch matters for #40.

### Which mods this touches

The mods with a slot 2 handler (the timer handler) are, in `monumod.txt` ids. `version 100` in that file means **expansion**, not D2R: 1.09d is Lord of Destruction and its table covers these ids too.

| id | name | slot 2 D2R / 1.09d | what it does when its slot 2 runs | present in 1.09d |
|---|---|---|---|---|
| 9 | fire | `0x49f650` / `0x6fc623a0` | explosion, missile `0x75` | yes |
| 10 | poisondead | `0x4a0320` / `0x6fc62b30` | poison nova | yes |
| 17 | lightning | `0x4a0020` / `0x6fc62930` | 4x2 bolts, missile `0xc3`, 10-frame throttle | yes |
| 18 | cold | `0x49f5b0` / `0x6fc62ad0` | cold nova | yes |
| 20 | scarab | `0x4a0430` / `0x6fc62e20` | missile `0xe1`, 4 directions x 2 | yes |
| 21 | killself | `0x4a1d20` / `0x6fc63760` | re-arms itself at +3 while the monster has state `0x36`, otherwise kills the monster | yes |
| 31 | goboom | `0x49fba0` / `0x6fc62490` | corpse explosion | yes |
| 32 | firespike_explode | `0x49d4c0` / `0x6fc639a0` | area damage from monster stats | yes |
| 33 | suicideminion_explode | `0x49d790` / `0x6fc63ab0` | explosion missile `0x1aa`/`0x1ab`/`0x1ac` by a monster field | yes |
| 34 | ai_after_death | `0x4a1950` / `0x6fc635c0` | runs an AI event (type 2) and further death handling (not read to the end) | yes |
| 41 | always_run_ai | `0x49d450` / `0x6fc63c10` | while alive: run AI, then **re-arm type 7 at +0x4b (75 frames)** | yes (code) |
| 42 | lightningdeath | `0x49ff30` / `0x6fc62510` | casts skill `0x5a` on the monster, level from clvl/2+1 clamped 1..15; **does nothing unless the unique flag is set**, in both builds (D2R `test r9d,r9d; je`; 1.09d reads the flag from `[esp+8]`) | yes (code) |
| 43 | thinkonce_on_death | `0x4a0620` / none | schedules an AI event (type 2, +1) | **D2R only** |

Corrections against the first version of this document:

- 1.09d's handler table (`0x6fd0a844`, stride `0x18`) has real entries up to id **42**, and the dispatcher `0x6fc63c60` has no bound on the mod byte. Ids 32 to 34 are not D2R-only. Ids 40 to 42 have handler code in 1.09d as well: `0x6fc63c10` is the same code as D2R's `0x49d450` (AI, then `+0x4b` frames, type 7), and `0x6fc62510` is the same skill-`0x5a` cast. Only **43** has no 1.09d entry; id 44 (hidedead) has no handler in either build. Whether 1.09d's own `monumod.txt` rows exist for 40 to 42, and whether any 1.09d monster carries them, I could not check: no 1.09d `monumod.txt` was at hand. So "no 1.09d counterpart" is true for 43 only.
- 20 (scarab) and 21 (killself) have slot 2 handlers in both builds and chain with the rest. Scarab's slot 1 (D2R `0x4a1750`, 1.09d `0x6fc62e00`) schedules a type-7 timer at +2 in mode 3 or 0 with no unique check.
- Which slot 1 handlers start a type-7 timer (checked by finding the call to the schedule function in each): 9, 10, 17, 18, 20, 31, 32, 33, 34, 42 in both builds (10, 18, 31, 32 and 42 all use the one shared handler, D2R `0x4a1c40` / 1.09d `0x6fc634f0`), and 43 in D2R. Self re-arming slot 2 handlers: 21 (+3) and 41 (+0x4b), in both builds.
- Where mods 20, 21, 32 to 34 and 40 to 43 come from on a real monster is **not settled**. None of them is in `superuniques.txt` Mod1 to Mod3, none has `fPick`, and `monstats2.txt` `SpawnUniqueMod` only names `hidedead` (44) on 15 summons. So they are given in code, or by quest and level scripts.

**Fix: code, a filtered loop in the exe (not D2RCore.dll).** A bare "make event 2 take the loop" patch is not safe, because of 41 (below). The fix is a 5-byte jump at the dispatcher into a small code cave that runs the loop only for slot 2 and only over ids below 40.

### Why a bare patch is wrong

At D2R `0x49d29c` the dispatcher `0x49d240` has `cmp edi,2 ; jnz 0x49d3a4`, which sends event 2 (the timer) down the explicit-mod-id branch and every other event down the "loop over the 9 mod bytes" branch. Making the jump unconditional would send event 2 down the loop. Then:

- A timer from any mod would run 41's slot 2, which re-arms itself with its own timer every 75 frames for as long as the monster lives. Each such timer would run **every other mod's slot 2** again. A monster with 41 plus Fire would set off Fire's explosion every 75 frames (Fire's slot 2 has no throttle). With 41 as the timer id, the explicit branch runs only 41, which is the D2R behaviour today.
- Any timer on a Killself monster without state `0x36` would kill it; any timer on a Scarab monster would fire the scarab missiles. That is 1.09d behaviour for 20 and 21 and is intended.
- 42 would cast its skill and 43 would schedule an AI event on any timer.

I did not find a way to show that 41, 42 and 43 never sit on one monster with another slot-2 mod, so the filter is the plan.

### The filter

| Timer's own id (event 2) | Branch |
|---|---|
| 40 or more | the existing explicit branch at `0x49d2a2` (only that mod's slot 2, as D2R does today) |
| below 40 | a loop over the 9 mod bytes calling slot 2, **skipping mod bytes of 40 or more** |
| any event other than 2 | unchanged: the existing loop at `0x49d3a4` (slots 0, 1, 3, 4, 5 of every mod, including ids 40 to 43) |

So ids 20, 21 and 32 to 34 chain like 1.09d, and 41 to 43 keep their own timers and are never run by someone else's. That is a deliberate difference from 1.09d only for combinations that cannot occur there: no 1.09d monster carries 41, and 42 only ever alone (see item 7 of "What stays not settled"). The threshold is one named constant (`FirstSelfScheduledMod = 40`); 40 is a no-op in slot 2 either way.

### Code cave (D2R exe)

`plugin/09-rules/umod_timer.cpp` (built by #40), with the off-switch word `umodtimer` (listed in `09-rules-off.txt` like the other words; the row in `g_parts` is `{"umodtimer", true, InstallUmodTimer, ""}`, `engine = true` so it installs only on the expected image, stamp `0x6ab3782c`).

**Bytes checked before any write** (all must match, else write nothing and report `FAILED: bytes differ at exe+0x49d299 (the compare and the jnz being replaced), left unpatched`):

| Where | Bytes | Why |
|---|---|---|
| `0x49d294` | `48 89 5C 24 60 83 FF 02 0F` | `rbx` saved before the branch, `cmp edi,2` |
| `0x49d299` | `83 FF 02 0F 85 02 01 00 00` | the compare and the jnz being replaced |
| `0x49d2a2` | `8B BC 24 80 00 00 00` | explicit branch starts by loading the mod id from `[rsp+0x80]` |
| `0x49d3a4` | `33 DB 83 FF 05 74 44 4C` | loop branch entry (cave jumps here for events other than 2) |
| `0x49d3c0` | `44 0F B6 04 33 4B 8D 0C 40 49 8D 04 4E 4C 8B 14 C7 4D 85 D2 74 0E 48 8B 54 24 68 45 8B CF 48 8B CD 41 FF D2 48 FF C3 48 83 FB 09 7C D3 EB` | the original loop body (the cave's loop is a variant of it with the id test and slot 2 fixed), so the register use is as read |
| `0x49d42a` | `48 8B 5C 24 60` | common exit that restores `rbx` |
| table `0x2396210` | 6 qwords per id: slot 2 of id 9 is `0x14049f650`, of 41 `0x14049d450` | the layout the cave indexes |

**Patch site**: the 6 bytes at `0x49d29c` (`0F 85 02 01 00 00`, `jnz 0x49d3a4`) become `E9 <rel32 to the cave> 90` (`jmp cave ; nop`). The flags set by the `cmp edi,2` at `0x49d299` are still live when the cave starts. Make the page writable, write, restore protection, `FlushInstructionCache`, log.

**Where the cave goes**: the cave is 89 bytes. The padding after the function (`0x49d443`..`0x49d44f`, 13 `int3`) is too small, and the `jmp` has to reach the cave with a rel32. So allocate 89 bytes executable memory (`VirtualAlloc`, RW then `PAGE_EXECUTE_READ` after writing) at an address within +-2 GB of the exe: probe upward from the image end in 64 KB steps. If none is found, or the rel32 would not fit, write nothing and report. The cave holds no pointer into the plugin, so 09-rules need not be pinned.

**The cave** (all offsets inside the cave; `rsi` = mod bytes, `rbp` = game, `r15b` = unique flag, `[rsp+0x68]` = unit, `[rsp+0x80]` = timer's mod id; these are the registers the original loop uses, and `rbx`, `rdi`, `r15` are saved by the function's own prologue and `0x49d294`). Disassembled and checked with capstone; the two `jae`/`je` to `+0x4a` and the `jmp` back to `+0x20` are 8-bit, the other jumps are rel32 fixed up at install time:

```
+00  jne  0x14049d3a4                 ; event != 2: the existing loop, unchanged
+06  cmp  dword ptr [rsp+0x80], 40    ; timer's own mod id
+0e  jae  0x14049d2a2                 ; >= 40: the existing explicit branch
+14  xor  ebx, ebx
+16  mov  rdi, 0x142396210            ; handler table (imm64)
+20  movzx r8d, byte ptr [rbx+rsi]    ; L: next mod byte
+25  cmp  r8d, 40
+29  jae  +4a                         ; skip ids >= 40
+2b  lea  rcx, [r8+r8*2]
+2f  add  rcx, rcx                    ; id * 6
+32  mov  r10, [rdi+rcx*8+0x10]       ; slot 2
+37  test r10, r10
+3a  je   +4a
+3c  mov  rdx, [rsp+0x68]             ; unit
+41  mov  r9d, r15d                   ; unique flag
+44  mov  rcx, rbp                    ; game
+47  call r10                         ; r8 = mod id, as the original loop passes it
+4a  inc  rbx                         ; N:
+4d  cmp  rbx, 9
+51  jge  0x14049d42a                 ; common exit (rel32)
+57  jmp  +20                         ; short, back to the loop
```

Raw bytes with the target addresses of the three rel32 jumps left to fill in: `0F 85 <rel32>` `83 BC 24 80 00 00 00 28` `0F 83 <rel32>` `31 DB` `48 BF 10 62 39 42 01 00 00 00` `44 0F B6 04 33` `41 83 F8 28` `73 1F` `4B 8D 0C 40` `48 01 C9` `4C 8B 54 CF 10` `4D 85 D2` `74 0E` `48 8B 54 24 68` `45 89 F9` `48 89 E9` `41 FF D2` `48 FF C3` `48 83 FB 09` `0F 8D <rel32>` `EB C7`. The loop ends with a conditional jump out and a short jump back, not a final `jmp` out of the function: the version 1 unwinder reads a `jmp` to an address outside the function's range as a tail-call epilogue, so a stack walk sampled at the last instruction would be misread.

Timer mod id 0 now takes the cave (it is below 40) and runs every mod below 40; in D2R as shipped it failed the explicit branch's `id-1 <= 0x2b` range check and did nothing. That is 1.09d's behaviour (its timer carries no id), and no id-0 scheduler is known (item 6 below is still open).

The call sites are as the original loop makes them (rcx game, rdx unit, r8 mod id, r9 unique flag, with the stack the function already set up), so no new alignment or shadow-space concerns. The explicit branch and the old loop stay live; the explicit branch is no longer dead.

## What stays not settled

1. **Cross-monster triggering** (the issue's example: a Fire Enchanted death explosion counting as a hit on a nearby Lightning Enchanted monster). I found no path for it in either build. The handlers only run for the unit's own mod bytes (`unit+0x70 -> +8 -> +0x2c` in 1.09d, `monster data +0x20` in D2R) and, for slots 3/4, only through the damage code of that unit. A monster's own missiles do not damage enemy-side monsters by the normal team rules, which I did not re-read. **Not settled**; the runtime test below checks the visible case.
2. **Cursed (id 7), slot 3, as a trigger.** Whether a death explosion's hit counts as the monster's hit for slot 3 in either build is not settled. (The 1.09d slot 3 call is in the attacker side of the damage code, `0x6fcaeb00`, only when the attacker is a monster unit and the hit flag bit 0 is set; a missile attacker has unit type 3 and so is not the monster. D2R's slot 3 call is `0x44ce80`; I did not compare its condition line by line.) Cursed's effect itself is different between the builds: see below.
3. **The 1.09d-only table entries.** D2R's table has no entry where 1.09d's has one, for: slot 0 and slot 5 of 5 (strong), 9 (fire), 16 (champion), 17 (lightning), 18 (cold), 25 (manahit), 36 (ghostly) and 39 (berserk); slot 0 of 19 (hireable); slot 5 of 23 (poisonhit); slot 1 of 6 (fast), 16, 36 and 37 (fanatic); slot 3 of 24 (thief). They are stat set-up and spawn-time handlers (for example Mana Burn `0x6fc62f10` / `0x6fc62f30`, a stat add through `0x6fc62000`), not triggers, so they do not enter #40. Where D2R applies the same stats (data, another site, or D2RCore.dll) is **not settled** for any of them.
4. **Spectral Hit (27), Multiple Shots (29), Poison Hit (23).** Same shape in both builds: slot 0 and slot 5 stat set-up (Spectral picks one of five elements by a seeded roll; D2R `0x4a11e0` / `0x4a0f80`, 1.09d `0x6fc62f50` / `0x6fc62fa0`), and Multiple Shots (D2R `0x4a0c40`, 1.09d `0x6fc63330`) clones the missile under a re-entry guard (D2R unit flag `0x80`, set and cleared around the two clone calls). They run when the monster **creates a missile** (slot 5), not on a hit or death, so no mod's effect is their trigger, except that a missile made by another mod's effect (bolts, explosion) goes through the same creator in both builds and so also gets slot 5. I did not read which missiles skip the creator, and I did not read Poison Hit's D2R body line by line (it has no slot 5 in D2R, see item 3). **Not settled** in detail.
5. **Aura Enchanted (30) and Teleport (26).** No handler in either build's table. Aura is consumed when the mod list is built (`0x1e` is special-cased in the spawn code, 1.09d `0x6fc644a0`); I did not find Teleport's consumer. Neither acts on a hit or death, so neither can be set off by another mod. **Not settled** where they act.
6. **D2RCore.dll and the type-7 events.** `D2RCore.dll` has no reference to `0x49d240`, `0x498eb0`, `0x48be80`, `0x447420`, the handler table `0x2396210` or the event table `0x1d1a7a0` (searched for the absolute 8-byte address and for the dispatcher's compare bytes). It lists `0x48b720` (the schedule function) in its data, in the same 24-byte-entry list as `0x4523e0`; the dump's prologue at `0x48b720` is the original, so D2RCore most likely calls it rather than detouring it. **Not settled**: whether D2RCore itself schedules type-7 events (which would carry whatever mod id it passes), and who gives mods 20, 21, 32 to 34 and 40 to 43 to a monster.
7. **What gives a monster each of the mods 20, 21, 32 to 34 and 40 to 43.** Settled by the review of #171 (code read in both builds; 1.09d has no `monumod.txt` in Patch_D2, d2exp or d2data, so the mod list is code):
   - 1.09d add-mod function `0x6fc64e60(game, unit, id, flag)`: every direct caller passes a constant or a copied value (0xa to 0xf, 0x13 to 0x17, 0x21 to 0x23, 0x2a). 20 (scarab) by class at `0x6fc5ff90`; 21 (killself) by Dopplezon at `0x6fcd6d70`; 32 from the trap struct (`0x6fcd75fe`, `[esi+8]`) and by one loop that copies another monster's mods (`0x6fcb2009`); 33, 34 and 35 by class at `0x6fc60074`, `0x6fc6007d`, `0x6fc60086`. Superunique Mod1 to Mod3 are written directly (`0x6fc646cb`); the data never names an id above 30. No path writes 41.
   - 1.09d gives 42 only to Shadow Warrior and Shadow Master (`0x6fcdb5c9`, `0x6fcdb831`), as their only mod, so there is nothing else for it to chain with.
   - D2R add-mod function `0x4995e0`: no caller passes 41. 43 is given by monster class at `0x49492f`; 21 by the summon path at `0x5713b0` (with its own timer); 42 and the sentries' 32 and the Overseer Whip's 33 come from `skills.txt` `sumumod` (Shadow Warrior and Master 42, the three fire and death sentries 32, Overseer Whip 33).
   - So no 1.09d monster runs 41 or 42 together with another slot-2 mod, and a threshold of 40 or 43 is invisible in 1.09d. 40 is kept because it is safer for combinations that exist only in D2R: a summon with killself (21) and `sumumod` 42 would otherwise cast skill `0x5a` on every +3 killself re-arm.

## Effect differences outside #40

Not part of the trigger question; recorded because they came up. A ticket for the first is suggested: "Cursed unique mod does not match 1.09d".

- **Cursed (7), slot 3.** The D2R table entry is the thunk `0x143e2b682`, which jumps through `0x143e2ad28` to D2RCore RVA `0x8208a0` (`.d2rlapi`). D2R: the chance is `rand(100) <` a value from a game table (row `0x22` or `0x23`, picked by a global byte and monster flag `0x800`; monsters with flags `0x410` are skipped), and it applies Amplify Damage (`0x42`) at level **clvl/5 + 1** (minimum 1; stat `0xc` is the character level). 1.09d `0x6fc62270`: `rand(100) >= 0x32` (50%), Amplify Damage at level **clvl/4** (minimum 1). The earlier text "duration of life/4" was wrong: stat `0xc` is the level.
- **Fire explosion damage.** The explosion missile and its mode checks are the same shape, but the damage differs: 1.09d reads a monster record field (`+0x34 -> +0x180`) and scales it; D2R computes it from level tables (`0x3a26c0` / `0x300830`). Fire's slot 2 also checks no unique flag in either build; the unique-and-mode-0 test is in Fire's slot 1 (D2R `0x4a12b0`, 1.09d `0x6fc62370`), and the mod bytes themselves are what gate slot 2.
- **The 1.09d-only table entries** in item 3 above, including Mana Burn.

## Effects to know before shipping

All from the 1.09d code, not seen in game:

- Fire + Lightning, any hit recovery: the Lightning timer (+2) also runs Fire's slot 2, so the fire explosion (missile `0x75`) goes off at every hit recovery, as in 1.09d.
- Any death mod + Lightning: the death timer (+4) also runs Lightning's bolts (8 bolts of missile `0xc3`); the bolts are throttled to one volley per 10 frames, so a hit and a death inside 10 frames give one volley.
- Two death mods (for example Fire + Cold): both slot 1 handlers schedule a timer at the same death, and **each** timer runs **both** slot 2 handlers. The explosion and the nova each fire twice (the bolts are throttled). I found no duplicate check on the timer (`0x6fc34980` only allocates and links the event). **Not settled** whether this double fire is seen in 1.09d; it follows from the code only.
- Scarab (20) and Killself (21): any type-7 timer on such a monster runs their slot 2. Killself kills the monster unless it has state `0x36`; Scarab fires its missile ring. These match 1.09d. If a quest monster carries 21 and also another timer mod, it dies at that timer; check the ones that matter before shipping.
- 32 to 34 run on any timer too (explosions and an AI event), as in 1.09d.
- A killself monster with state `0x36` re-arms its timer every 3 frames, and with the loop each re-arm also runs every other slot-2 mod it has. This is 1.09d's behaviour too; on a Fire monster it gives an explosion every 3 frames.
- 40 to 43 do **not** follow 1.09d: with the filter they run only on their own timers and are never run by another mod's. This differs from 1.09d in no case 1.09d can produce (item 7).

## Builds and addresses

D2R 3.3 build 93847, memory dump `D2RLoader_6ab3782c_dump.exe`, image base `0x140000000`; D2R addresses are RVAs. 1.09d is `D2Game.dll` (base `0x6fc30000`), full addresses. All D2R sites below are in the exe, none in D2RCore.dll except Cursed.

| Link | D2R 3.3 | 1.09d |
|---|---|---|
| Handler table (6 slots per mod id) | `0x2396210`, stride `0x30`, 8-byte pointers, ids to 43 | `0x6fd0a844`, stride `0x18`, 4-byte pointers, ids to 42 |
| Dispatcher over the 9 mod bytes | `0x49d240` (event 2 is the explicit-id branch) | `0x6fc63c60` (every event loops all 9) |
| Slot 0 / 1 (mode change, not mode 3 / after) | `0x499020` / `0x498f80`, called from `0x4475c0` | `0x6fc63c50` / `0x6fc63d60`, called from `0x6fc5d0a0` |
| Slot 2 (timer) wrapper | `0x498eb0` (passes the mod id) | `0x6fc63d70` (passes nothing) |
| Event type 7 in the monster event table | `0x1d1a7a0 + 7*8` -> `0x498eb0`, run by `0x447420` | `0x6fd02f98 + 7*4` -> `0x6fc63d70`, run by `0x6fc5d670` |
| Schedule a timed event | `0x48b720` -> `0x48be80` (arg 5 stored at event `+0x18`) | `0x6fc34830` -> `0x6fc34980` (no mod argument) |
| Slot 3 / 4 / 5 wrappers | `0x4990c0` (from `0x44ce80`) / `0x498ee0` (from `0x44a9b0`) / `0x499160` (from `0x5371a0`) | `0x6fc63d80` (from `0x6fcaeb00`) / `0x6fc63d90` (from `0x6fcafa40`) / `0x6fc63da0` (from `0x6fc52a00`) |
| Fire (9): slot 1, slot 2 | `0x4a12b0` (unique and mode 0 -> +4), `0x49f650` (missile `0x75`) | `0x6fc62370`, `0x6fc623a0` |
| Cold (18): slot 1, slot 2 | `0x4a1c40` (unique or id != 18, mode 0 -> +4), `0x49f5b0` | `0x6fc634f0`, `0x6fc62ad0` |
| Poison nova (10), goboom (31): slot 2 | `0x4a0320`, `0x49fba0` | `0x6fc62b30`, `0x6fc62490` |
| Lightning (17): slot 1 / 2 / 4 | `0x4a1cb0` (mode 3 -> +2) / `0x4a0020` / `0x4a0650` (mode not 3) | `0x6fc634c0` / `0x6fc62930` / `0x6fc62a70` |
| Scarab (20): slot 1 / 2 | `0x4a1750` / `0x4a0430` | `0x6fc62e00` / `0x6fc62e20` |
| Killself (21): slot 2 | `0x4a1d20` | `0x6fc63760` |
| 32 / 33 / 34: slot 2 | `0x49d4c0` / `0x49d790` / `0x4a1950` | `0x6fc639a0` / `0x6fc63ab0` / `0x6fc635c0` |
| 41 / 42 / 43: slot 2 | `0x49d450` / `0x49ff30` / `0x4a0620` | `0x6fc63c10` / `0x6fc62510` / none |
| Cursed (7): slot 3 | thunk `0x143e2b682` -> D2RCore RVA `0x8208a0` | `0x6fc62270` |

Mod ids are the `id` column of `monumod.txt`: 7 curse, 9 fire, 10 poisondead, 17 lightning, 18 cold, 20 scarab, 21 killself, 23 poisonhit, 25 manahit, 26 teleport, 27 spectralhit, 29 multishot, 30 aura, 31 goboom, 32 firespike_explode, 33 suicideminion_explode, 34 ai_after_death, 40 worms_on_death, 41 always_run_ai, 42 lightningdeath, 43 thinkonce_on_death, 44 hidedead; `version 100` marks expansion rows, not D2R.

### What each side does

Both: the monster's mod bytes are walked in order; each handler gets (game, unit, mod id, unique flag), where the unique flag is monster type flag 8 (D2R `0x38e870(unit, 8)`). Fire, Cold, poison nova and goboom run their slot 1 only in mode 0 (death) and schedule a timer at +4 frames; Lightning runs its slot 1 only when the new mode is 3 (hit recovery) and schedules at +2, and its slot 4 (damage taken, mode not 3) fires the bolts at once. The bolts handler returns early if the last volley (a frame stored in the unit's mod data) is less than 10 frames old; otherwise it fires missile `0xc3` in 4 directions x 2. Slot 2 handlers themselves mostly check nothing about the unique flag.

1.09d type-7 callback `0x6fc63d70` is `push 2 ; push 0 ; call 0x6fc63c60`: slot 2 of every mod. D2R `0x498eb0` is `0x49d240(game, unit, 0, 2, modId)`, and the explicit branch checks that the monster really has `modId` among its 9 bytes and calls only that table entry.

## Test (one game)

Needs the mod (unpatched, to see the current behaviour; then again with the patch), a character that can survive a unique, and the console (see [test-spawns.md](test-spawns.md)). The console cannot choose the mods, so spawn many uniques and read the name line.

1. `cheat nominions 1`, then `cheat champions` (toggle: the second flip gives a unique), then `cheat monster player unique:<row>` repeatedly, with `<row>` a plain melee monster row (see test-spawns.md). Kill each one that is not what is wanted from range. Read the mod names under the health bar. The wanted spawns are, in order of how much they settle: **Fire + Lightning Enchanted**, then **Fire + Cold Enchanted**, then **Lightning + Cold**. `cheat resetnominions` afterwards.
2. Fire + Lightning: stand at range and hit it so it goes into hit recovery (a fast weak attack). Count fire explosions per hit recovery. Unpatched D2R should give **bolts only**. With the patch it should give **bolts and an explosion** at each hit recovery, as in the patch note's description of 1.09d.
3. Fire + Cold, then kill it. Count the explosions and the cold novas. Unpatched: **one each**. With the patch: **expected two each** (the unsettled item above). If it is one each with the patch, the timer is deduplicated somewhere I did not read.
4. A single-mod unique (just Fire, just Lightning) must be identical with and without the patch.
5. The filter: have the part log, under a trace word, how often the cave took each path (timer id >= 40, filtered loop, events other than 2). In normal play the filtered loop count should equal the number of type-7 timers from ids below 40. Mods 41 to 43 are not reachable from the console; if one is met in play (a monster with `always_run_ai`), its explosions per 75 frames must stay zero with Fire on the same monster.
6. For the Cursed question: a Cursed unique, let it hit in melee and then die next to the character; note whether Amplify Damage or similar appears from the explosion (Fire + Cursed) or only from the melee hit. Note the Amplify Damage level against the character level (clvl/5+1 in D2R, clvl/4 in 1.09d).
7. The 09-rules `mltrace` word logs the type flags of what spawns (`monlevel` lines); it does not log the mod ids, so the name line is the evidence.

Record which numbered item of "What stays not settled" each step answered in the PR that applies the fix.
