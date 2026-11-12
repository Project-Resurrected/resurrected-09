# Unique monster mods triggering each other

Answers the research half of [#40](https://github.com/synpoox/resurrected-09/issues/40). Static read in Ghidra only (private copies of both projects); nothing was run in game. Where a link was not read to the bottom it says **not settled**.

## Result

**1.09d lets one unique mod trigger another; D2R 3.3 does not. The cause is one thing: what the "unique mod timer" event carries.**

- Both builds drive the on-hit and on-death mods from a per-mod table of six handler slots (below). The death effects (Fire, Cold, poison nova, Corpse Explosion/"goboom") and the Lightning bolts after a hit recovery do not act directly. Their *slot 1* handler (called when the monster changes mode) only schedules a timed event, type 7, a few frames ahead (+4 for death, +2 for hit recovery). The effect is the *slot 2* handler, run when that timer fires.
- **1.09d** schedules the timer with `(game, unit, 7, frame)` (`0x6fc34830`) and the type-7 callback (`0x6fc63d70`) runs **slot 2 of every mod the monster has**. A timer started by Lightning Enchanted therefore also runs Fire Enchanted's explosion, and a timer started by Fire's death runs Lightning's bolts. That is the behaviour the 2.5 patch note describes ("monsters that were both lightning and fire enchanted created an explosion every time they were put into hit recovery").
- **D2R 3.3** schedules the same timer with the **mod id** as an extra argument (`0x48b720`, arg 5) and the type-7 callback (`0x498eb0` -> `0x49d240`) runs **slot 2 of that one mod only**. That is the 2.5 fix.
- The handlers themselves (the explosion, the nova, the bolts, the 10-frame bolt throttle, the "unique only" tests, the +4 / +2 delays) are the same code shape in both builds. Only the timer's dispatch differs.

**Fix: code, one 6-byte patch in the exe (not D2RCore.dll).** At D2R `0x49d29c` the dispatcher `0x49d240` has `cmp edi,2 ; jnz 0x49d3a4`, which sends event 2 (the timer) down the explicit-mod-id branch and every other event down the "loop over the 9 mod bytes" branch. Make the jump unconditional, so event 2 takes the loop branch as well:

| Where | Now | Patch |
|---|---|---|
| D2R exe RVA `0x49d29c` (`0x14049d29c`), 6 bytes | `0F 85 02 01 00 00` (`jnz 0x14049d3a4`) | `E9 03 01 00 00 90` (`jmp 0x14049d3a4`, then a `nop`) |

The bytes read in the memory dump are `83 FF 02 0F 85 02 01 00 00` at `0x49d299`. The loop branch (`0x49d3a4`..`0x49d42a`) calls `table[event*8 + id*0x30]` for each of the 9 mod bytes with the same arguments the explicit branch passes (game, unit, mod id, unique flag), so slot 2 of every mod runs with its own id, as in 1.09d. The explicit branch (`0x49d2a2`..`0x49d3a2`) becomes dead code. `0x49d240` has one direct caller, `0x498eb0`, so nothing else is affected.

Patch plan for a `plugin/09-rules` part (for example `umod_timer.cpp`, a new part, not written here): at load, check the 6 bytes at exe+`0x49d29c` equal `0F 85 02 01 00 00`, make the page writable, write `E9 03 01 00 00 90`, flush the instruction cache, log, and honour the off switch like the other parts. If the bytes differ, do nothing and log.

Effects of the patch to know about before shipping it (all from the 1.09d code, not seen in game):

- Fire + Lightning, any hit recovery: the Lightning timer (+2) also runs Fire's slot 2, so the fire explosion (missile `0x75`) goes off at every hit recovery, as in 1.09d.
- Any death mod + Lightning: the death timer (+4) also runs Lightning's bolts (8 bolts of missile `0xc3`); the bolts are throttled to one volley per 10 frames, so a hit and a death inside 10 frames give one volley.
- Two death mods (for example Fire + Cold): both slot 1 handlers schedule a timer at the same death, and **each** timer runs **both** slot 2 handlers. The explosion and the nova each fire twice (the bolts are throttled). I found no duplicate check on the timer (`0x6fc34980` only allocates and links the event). **Not settled** whether this double fire is seen in 1.09d; it follows from the code only.
- D2R-only mods (monumod ids 32 and up, version 100) have slot 2 handlers too (ids 32, 33, 34, 41, 42, 43). With the patch any timer runs them as well. 1.09d has no such mods, so there is no reference. If that is unwanted the loop branch would need a skip for ids >= 32, which is a larger patch. **Not settled** which is right for this mod; the shipped `monumod.txt` does enable them.

## What stays not settled

1. **Cross-monster triggering** (the issue's example: a Fire Enchanted death explosion counting as a hit on a nearby Lightning Enchanted monster). I found no path for it in either build. The handlers only run for the unit's own mod bytes (`unit+0x70 -> +8 -> +0x2c` in 1.09d, `monster data +0x20` in D2R) and, for slots 3/4, only through the damage code of that unit. A monster's own missiles do not damage enemy-side monsters by the normal team rules, which I did not re-read. **Not settled**; the runtime test below checks the visible case.
2. **Cursed (id 7), slot 3.** 1.09d: `0x6fc62270`, a hit by the unit has a 50% chance (`rand(100) > 0x31`) of a curse effect with a duration of life/4. D2R: the table entry is `0x143e2b682`, a `jmp [0x143e2ad28]` import thunk in the dump; the body is not in the exe and I did not open `D2RCore.dll` (D2RLoader's DLL, stamp 0x6ab37824). **Not settled** where D2R's Cursed lives, whether it is the same, and whether a death explosion's hit counts as the monster's hit for slot 3 in either build. (The 1.09d slot 3 call is in the attacker side of the damage code, `0x6fcaeb00`, only when the attacker is a monster unit and the hit flag bit 0 is set; a missile attacker has unit type 3 and so is not the monster. D2R's slot 3 call is `0x44ce80`; I did not compare its condition line by line.)
3. **Mana Burn (id 25).** 1.09d has slot 0 `0x32f10` and slot 5 `0x32f30` (a stat add through `0x6fc62000`). D2R's table has **no entry** for id 25. Where D2R applies Mana Burn (data, another site, or D2RCore.dll) is **not settled**. This is a possible difference in the effect itself, not in triggering.
4. **Spectral Hit (27), Multiple Shots (29), Poison Hit (23).** Same shape in both builds: slot 0 and slot 5 stat set-up (Spectral picks one of five elements by a seeded roll; D2R `0x4a11e0` / `0x4a0f80`, 1.09d `0x6fc62f50` / `0x6fc62fa0`), and Multiple Shots (D2R `0x4a0c40`, 1.09d `0x6fc63330`) clones the missile under a re-entry guard (D2R unit flag `0x80`, set and cleared around the two clone calls). They run when the monster **creates a missile** (slot 5), not on a hit or death, so no mod's effect is their trigger, except that a missile made by another mod's effect (bolts, explosion) goes through the same creator in both builds and so also gets slot 5. I did not read which missiles skip the creator, and I did not read Poison Hit's D2R body line by line. **Not settled** in detail.
5. **Aura Enchanted (30) and Teleport (26).** No handler in either build's table. Aura is consumed when the mod list is built (`0x1e` is special-cased in the spawn code, 1.09d `0x6fc644a0`); I did not find Teleport's consumer. Neither acts on a hit or death, so neither can be set off by another mod. **Not settled** where they act.
6. **D2RCore.dll.** None of the sites above that I settled are in D2RCore.dll. Not opened; any behaviour it adds around these events is not covered.
7. **Rows 32 to 39 of the 1.09d table.** The 1.09d table has entries for those ids; I did not check 1.09d's own `monumod.txt` for them. They do not enter the result (1.09d's real mods are 1 to 31).

## Builds and addresses

D2R 3.3 build 93847, memory dump `D2RLoader_6ab3782c_dump.exe`, image base `0x140000000`; D2R addresses are RVAs. 1.09d is `D2Game.dll` (base `0x6fc30000`), full addresses (RVA in brackets). All D2R sites below are in the exe, none in D2RCore.dll.

| Link | D2R 3.3 | 1.09d |
|---|---|---|
| Handler table (6 slots per mod id) | `0x2396210`, stride `0x30`, 8-byte pointers | `0x6fd0a844`, stride `0x18`, 4-byte pointers |
| Dispatcher over the 9 mod bytes | `0x49d240` (event 2 is the explicit-id branch) | `0x6fc63c60` (every event loops all 9) |
| Slot 0 / 1 (mode change, not mode 3 / after) | `0x499020` / `0x498f80`, called from `0x4475c0` | `0x6fc63c50` / `0x6fc63d60`, called from `0x6fc5d0a0` |
| Slot 2 (timer) wrapper | `0x498eb0` (passes the mod id) | `0x6fc63d70` (passes nothing) |
| Event type 7 in the monster event table | `0x1d1a7a0 + 7*8` -> `0x498eb0`, run by `0x447420` | `0x6fd02f98 + 7*4` -> `0x6fc63d70`, run by `0x6fc5d670` |
| Schedule a timed event | `0x48b720` -> `0x48be80` (arg 5 stored at event `+0x18`) | `0x6fc34830` -> `0x6fc34980` (no mod argument) |
| Slot 3 / 4 / 5 wrappers | `0x4990c0` (from `0x44ce80`) / `0x498ee0` (from `0x44a9b0`) / `0x499160` (from `0x5371a0`) | `0x6fc63d80` (from `0x6fcaeb00`) / `0x6fc63d90` (from `0x6fcafa40`) / `0x6fc63da0` (from `0x6fc52a00`) |
| Fire (9): slot 1, slot 2 | `0x4a12b0` (unique and mode 0 -> +4), `0x49f650` (missile `0x75`) | `0x6fc62370`, `0x6fc623a0` |
| Cold (18): slot 1, slot 2 | `0x4a1c40` (skip if not unique), `0x49f5b0` | `0x6fc634f0`, `0x6fc62ad0` |
| Poison nova (10), goboom (31): slot 2 | `0x4a0320`, `0x49fba0` | `0x6fc62b30`, `0x6fc62490` |
| Lightning (17): slot 1 / 2 / 4 | `0x4a1cb0` (mode 3 -> +2) / `0x4a0020` / `0x4a0650` (mode not 3) | `0x6fc634c0` / `0x6fc62930` / `0x6fc62a70` |
| Cursed (7): slot 3 | thunk `0x143e2b682` (body not read) | `0x6fc62270` |

Mod ids are the `id` column of `monumod.txt`: 7 curse, 9 fire, 10 poisondead, 17 lightning, 18 cold, 23 poisonhit, 25 manahit, 26 teleport, 27 spectralhit, 29 multishot, 30 aura, 31 goboom; ids 32 to 44 have version 100 (D2R only).

### What each side does

Both: the monster's mod bytes are walked in order; each handler gets (game, unit, mod id, unique flag), where the unique flag is monster type flag 8 (D2R `0x38e870(unit, 8)`), and the handlers do nothing unless it is set. Fire, Cold, poison nova and goboom run their slot 1 only in mode 0 (death) and schedule a timer at +4 frames; Lightning runs its slot 1 only when the new mode is 3 (hit recovery) and schedules at +2, and its slot 4 (damage taken, mode not 3) fires the bolts at once. The bolts handler returns early if the last volley (a frame stored in the unit's mod data) is less than 10 frames old; otherwise it fires missile `0xc3` in 4 directions x 2.

1.09d type-7 callback `0x6fc63d70` is `push 2 ; push 0 ; call 0x6fc63c60`: slot 2 of every mod. D2R `0x498eb0` is `0x49d240(game, unit, 0, 2, modId)`, and the explicit branch checks that the monster really has `modId` among its 9 bytes and calls only that table entry.

## Test (one game)

Needs the mod (unpatched, to see the current behaviour; then again with the patch), a character that can survive a unique, and the console (see [test-spawns.md](test-spawns.md)). The console cannot choose the mods, so spawn many uniques and read the name line.

1. `cheat nominions 1`, then `cheat champions` (toggle: the second flip gives a unique), then `cheat monster player unique:<row>` repeatedly, with `<row>` a plain melee monster row (see test-spawns.md). Kill each one that is not what is wanted from range. Read the mod names under the health bar. The wanted spawns are, in order of how much they settle: **Fire + Lightning Enchanted**, then **Fire + Cold Enchanted**, then **Lightning + Cold**. `cheat resetnominions` afterwards.
2. Fire + Lightning: stand at range and hit it so it goes into hit recovery (a fast weak attack). Count fire explosions per hit recovery. Unpatched D2R should give **bolts only**. With the patch it should give **bolts and an explosion** at each hit recovery, as in the patch note's description of 1.09d.
3. Fire + Cold, then kill it. Count the explosions and the cold novas. Unpatched: **one each**. With the patch: **expected two each** (the unsettled item above). If it is one each with the patch, the timer is deduplicated somewhere I did not read.
4. A single-mod unique (just Fire, just Lightning) must be identical with and without the patch.
5. For the Cursed question: a Cursed unique, let it hit in melee and then die next to the character; note whether Amplify Damage or similar appears from the explosion (Fire + Cursed) or only from the melee hit.
6. The 09-rules `mltrace` word logs the type flags of what spawns (`monlevel` lines); it does not log the mod ids, so the name line is the evidence.

Record which numbered item of "What stays not settled" each step answered in the PR that applies the fix.
