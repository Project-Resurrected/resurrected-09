# Hit recovery request window (issue #38)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Game and D2Client) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`). Every "same" and every "differs" below was read by hand from the decompile and the disassembly in both builds. Helper scripts only dumped code. The jump tables of the 1.09d gate were read byte by byte, not taken from the decompiler.

## Verdict

**Code.** 1.09d has no request window in get-hit or block. D2R has a one-frame one.

- 1.09d: while a player is in get-hit (4) or block (9), the server refuses every requested mode except death (0), neutral (1), town neutral (5) and dead (0x11). A request is accepted only once the mode-end event has already moved the unit out of get-hit. There is no "frames left" test.
- D2R 3.3: the same request is accepted when the mode-end timer is 1 frame or less away (`0x42d700`, two `cmp eax,1` tests). So D2R accepts one frame earlier than 1.09d.

The fix is code, not data: nothing in the tables holds this. A patch plan is at the end. It is a hook, not the two-byte patch, because the byte patch also moves a second, unrelated window (see "What else shares the gate").

**Not settled** (listed in full at the end): the client side of 1.09d for a held button (a released click is dropped by the client, read in #225; whether the 1.09d client leaves get-hit before its server does is not pursued, owner decision 2026-11-12; see the "Held button" section), the order of client packets against the event step inside one 1.09d server frame, what D2R's queue (return code 4) does with a buffered walk or run, and the attack and cast gate, which is a different function in both builds and is not compared here.

## 1.09d: the gate

D2Game, source file `D2Game\PLAYER\PlrModes.cpp` (assert strings at `0x6fd0c008`). The gate is `FUN_6fc74c90(unit in ECX, requested mode in EDX)`, 1 allow, 0 refuse. It is called from exactly two places, both the "start mode" wrappers:

- `FUN_6fc74be0` (start mode with a position, assert line 0x6b4), call at `0x6fc74c11`;
- `FUN_6fc74d90` (start mode with a target id, assert line 0x6e6), call at `0x6fc74dfe`.

Both call `FUN_6fc74c90`, then `FUN_6fc72bb0` (the "can the current action be taken over" test: state 0x36 uninterruptable, dead or dying, Concentration), then the mode's start function from a table (`0x6fd034e0` and `0x6fd034e4`). The wrappers have many callers (skill, move, attack and event code), so every player mode change goes through the gate.

Read from the disassembly (`0x6fc74c90`..`0x6fc74d44`) and the table bytes:

1. If the unit has an inventory (`[unit+0x84]`), a call on it (`0x6fcf4cbc`, Ordinal 10262; the item code uses the same call for the cursor slot, so most likely "an item is on the cursor") is non-zero and the request is neither 0 nor 0x11: refuse. Not settled what the call tests; it has nothing to do with hit recovery.
2. Otherwise, for a requested mode up to 0x11, a byte table at `0x6fc74d50` (indexed by the requested mode) picks one of two targets of the jump table at `0x6fc74d48`:
   - bytes `00 00 01 01 01 00 01 01 01 01 01 01 01 01 01 01 01 00`: requested 0 (death), 1 (neutral), 5 (town neutral) and 0x11 (dead) take target 0, which is `0x6fc74d3d`: **allow**;
   - every other requested mode takes target 1, `0x6fc74ccc`: the current-mode switch below. A requested mode over 0x11 also goes there.
3. The current-mode switch (`[unit+0xc]`): a byte table at `0x6fc74d7c` (indexed by the current mode 0..0x12) picks a target of the jump table at `0x6fc74d64`. A current mode over 0x12 is allowed.

   | Index byte | Target | Meaning | Current modes |
   |---|---|---|---|
   | 00 | `0x6fc74d17` | **refuse** | 0 death, 4 get-hit, 9 block, 12 kick, 17 dead |
   | 01 | `0x6fc74ce3` | animation test | 7 attack 1, 8 attack 2, 10 cast, 11 throw |
   | 02 | `0x6fc74d05` | refuse if `[unit+4]` (class) is 0 | 13 skill 1 |
   | 03 | `0x6fc74d11` | refuse if `[unit+4]` is 5 | 15 skill 3 |
   | 04 | `0x6fc74d1c` | sequence test | 18 sequence |
   | 05 | `0x6fc74d3d` | **allow** | 1, 2, 3, 5, 6, 14, 16 |

So for current mode 4 or 9 the answer to every request that is not death, neutral, town neutral or dead is refuse. No timer, no frame count, no buffer. Block is the same row as get-hit.

### When the unit leaves get-hit

The mode-end handler is event type 1. The event table is at `0x6fd03580` (dispatcher `FUN_6fc74f00`); entry 1 is `FUN_6fc74790`. For a player not in mode 0 it sets neutral (1) or town neutral (5) **directly** with `FUN_6fcace70`, bypassing the gate. The event runner `FUN_6fc35020` fires an event when `event frame == [game+0x90]` (`0x6fc3507x`, test of `param_3[2]` against `*(param_1 + 0x90)`); `[game+0x90]` is the game frame. It is run from the frame function `FUN_6fc385b0` through `FUN_6fc34e20` right after the frame counter is incremented (`param_1[0x24] + 1` at the top of `FUN_6fc385b0`; word index 0x24 is byte offset 0x90).

Consequence: at frame F, events due at F have fired before the frame function returns. A unit whose mode-end is at F+1 is still in get-hit during F, with 1 frame left, and 1.09d refuses. At F+1 the event moves it to neutral and the gate no longer sees mode 4. So the number of frames left at which 1.09d accepts a request from get-hit is: **never 1 or more; the request is accepted only after the unit is out of get-hit.**

This depends on a client packet not being handled in the middle of `FUN_6fc385b0` (the frame runs under the game's critical section, `[game+0x18]`, taken by both callers `FUN_6fc38be0` and `FUN_6fc40720`; the packet handlers were not traced to the same lock). That is an assumption, listed as not settled.

## D2R 3.3 (93847): the gate

Entry `0x42bfb0 (game, unit, requested mode, unit skill, flag)` hands current modes 4, 9 and 0x13 (knockback, which 1.09d has no player mode for) to `0x42d700 (game, unit, requested mode, flag byte)`. Read from the decompile and the disassembly:

- A first test on the unit's state 0x36 (`0x1403351b0(unit, 0x36)`), then an assert-style stub; not part of the window.
- Requested 0 or 0x11: allowed.
- Requested 2, 3 or 6 (walk, run, town walk), flag 0: refused (1) if the unit is in knockback (`0x34ab60 == 0x13`); else **buffered (return 4)** while `end - frame > 1`, allowed otherwise.
- Requested 4: refused (return 1), except the knockback case where `0x34ae80 / 0x343240` returns 0 (allowed).
- Requested 9 and 0x13: refused.
- Anything else (including 1 and 5), flag 0: refused if in knockback, else **refused (1) while `end - frame > 1`**, allowed otherwise.
- Flag not 0: not tested; allowed (for the modes that reach the default and walk branches).

`end` is `0x48b230(game, unit, 1, 0)`: it walks the unit's timer list and returns the smallest frame (greater than 0) of an event whose type byte equals 1 (the mode-end event), or 0 if there is none. `frame` is `[game+0x170]`. The two tests are:

```
14042d7c5  call 0x14048b230
14042d7ca  sub eax,[rsi+0x170]
14042d7d0  83 f8 01        cmp eax,1      ; walk / run: buffer window
14042d7d3  7e ba           jle allow
14042d7d5  mov eax,4                       ; buffered

14042d7fb  call 0x14048b230
14042d800  sub eax,[rsi+0x170]
14042d806  83 f8 01        cmp eax,1      ; everything else: refuse window
14042d809  7e 84           jle allow
14042d80b  mov eax,1                       ; refused
```

So D2R accepts when the mode-end is 1 frame or less away; with `end` 0 (no timer) the difference is negative and it accepts too. The immediates are at `0x42d7d2` and `0x42d808`.

pd2-resurrected found the same gate and patches those two immediates from 1 to 2 (PD2 accepts at 2 frames left), with a logging hook at the entry (`HitRecoveryGate`, entry bytes `48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20`; `docs/research/w34-gate-b.md` there). Its Slot8 run read `1 frames left: 0` for attack, skill and sequence requests made while the unit was in get-hit, which fits this reading: the D2R client sends a held request exactly 1 frame before the server's mode end. That research is a reference only; every address above was read here. Its `HitRecoveryGate` is the byte patch to 2 with a logging hook; its entry bytes, `UnitEventFrame(game, unit, 1, 0)` timer call and `GameFrame` read match this plan. It kept the walk/run buffering and the neutral refusals as D2R's and listed them as approximations, as this plan does.

## Do they differ

Yes, by one frame, on the server:

| | Get-hit / block, request of a new action |
|---|---|
| 1.09d | refused until the mode-end event has run (never accepted with 1 or more frames left) |
| D2R 3.3 | accepted at 1 frame left or less |

Other differences found in the same two functions (all in the same state, current mode 4 or 9):

- Walk, run and town walk requests: 1.09d refuses (and the request is lost). D2R buffers them (return 4) until the window, then runs them. What the caller does with 4 is not settled (D2R's own queue; pd2-resurrected also left it as D2R's).
- Neutral (1) and town neutral (5) requests: 1.09d always allows. D2R (flag 0) refuses them while more than 1 frame is left. Who sends a neutral request with flag 0 during get-hit was not traced; 1.09d's own mode-end handler does not use the gate, and D2R's mode-end path was not read. Not settled; do not port without a log.
- Knockback (0x13): a D2R-only mode, no 1.09d counterpart.

## What else shares the gate

In D2R, `0x42d700` has four call sites (the `0x143c40d0c` hit is the `.pdata` unwind entry, not a call):

| Caller | Call sites | When |
|---|---|---|
| `0x42bfb0` | `0x42c094` | current mode 4, 9, 0x13; flag from the caller |
| `0x42ced0` | `0x42cf53` | current mode 4, 9, 0x13; flag 0 (the request path without a skill) |
| `0x42d840` | `0x42d93a`, `0x42d950` | current mode 7, 8, 10, 11, 12, 13, 14, 15, 16, 18 (attack, cast, throw, kick, skill modes, sequence), only when the requested skill's record has the flag `DAT_141d996e0 & [rec+0x24]`; flag 0 or 1 |

So the byte patch of the two immediates changes more than get-hit and block. For a flagged skill requested while attacking or casting, D2R decides with the same type-1 timer window. 1.09d decides those modes by animation frames: for current 7, 8, 10, 11 it allows when `(frame >> 8) + 3 >= (frame count >> 8)` (`[unit+0x50]` and `[unit+0x54]`, tests at `0x6fc74ce3`..`0x6fc74cf4`, then allows a requested get-hit or block (4, 9) at any time and refuses the rest). That is a different rule in a different function in D2R (`0x42d840`, with 2- and 6-frame windows, `bear` and Concentration rolls). The two are **not the same gate**, and the attack and cast comparison is not settled and not covered here. It needs its own issue.

1.09d's gate, for its part, is shared by every mode change of a player (see above), with kick (12) refusing like get-hit.

## Patch plan (`plugin/09-rules`, one new part)

Hook, not two bytes. Use the pd2-resurrected pattern (`InstallInlineHook` on `0x42d700`, byte-checked against the entry bytes above), so that the 1.09d rule applies only where it was read:

1. Check the 15 entry bytes `48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20` at RVA `0x42d700`; refuse to install if they differ.
2. Call the original. If its result is not 0 (already refused or buffered), return it.
3. If the unit's current mode (`[unit+0xc]`) is 4 or 9, the requested mode is not 0, 1, 5 or 0x11 (leave neutral and town neutral as D2R, see "not settled"), and a mode-end timer is pending (`0x48b230(game, unit, 1, 0)` is not 0), return what the original returns for the same request outside its window: 4 for requested 2, 3 or 6, else 1. This is the 1.09d rule: 1.09d tests only the current mode, never a frame count. A D2R call that sees mode 4 or 9 has not yet run its mode-end event, so the mode test alone is exact, and it drops the dependence on the frame order inside one frame (the old `end - frame > 0` test needed step 7 to catch a request handled at 0 frames left; the mode test refuses it as 1.09d does). The timer test is only a guard for a unit with no timer. No flag test is needed (see below).
   - Keeping D2R's walk/run buffering (return 4) and its refusal of flag-0 neutral requests is deliberate for now. Both differ from 1.09d, but what D2R's queue does with a buffered request and who sends a flag-0 neutral during get-hit were not traced, and a walk or run refusal in 1.09d may be harmless only because its client resends a held button. Changing either depends on the 1.09d client question and on the decision rule in step 5, so it is out of scope for the first fix.
   - The flag: `0x42bfb0` skips its whole switch and returns 1 when `param_5 != 0` unless the request is 1 or 5 (`(mode - 1) & ~4 == 0`), so `0x42d700` sees a non-zero flag from it only for neutral and town-neutral requests; `0x42ced0` passes 0. A "flag 0" test is therefore redundant for modes 4 and 9 once 1 and 5 are excluded. Flag 1 is probably the forced neutral path (the mode end), which is why D2R refuses only flag-0 neutral requests in get-hit: those look like client stop requests. Leaving 1 and 5 as D2R is right.
4. Otherwise return the original's result.

This is the window "1" turned into "0" for current modes 4 and 9 only, and leaves the attack and cast path (`0x42d840`) and knockback (0x13) as D2R's.

Alternative if the extra reach is acceptable: write 0 over the two immediates, `0x42d7d2` and `0x42d808` (`83 f8 01` becomes `83 f8 00`, so `01` to `00`), checking the old byte first, as pd2-resurrected does for 2. Smaller, but it also takes the flagged-skill window in attack and cast modes from 1 frame to 0, away from 1.09d's 3-animation-frame rule, so it is not recommended.

Effect on the client's hold: **NOT SETTLED.** pd2-resurrected's W34 work found that the D2R client sends a click made in get-hit at exactly 1 frame left, and the D2R server holds nothing. With the hook the server refuses that request, so the click is dropped instead of acting 1 frame early. Whether that matches 1.09d depends on the 1.09d client: if it sends the click while the server is still in get-hit, 1.09d drops it too; if it holds the click until its own neutral, which comes on or after the server's mode end, 1.09d runs the click late. In that second case the hook would turn D2R's "1 frame early" into "dropped", which is further from 1.09d than D2R is now. The hook must not ship as written until step 5 of the runtime test decides this. Whether a held mouse button is resent every frame in D2R was not read.

## Runtime test (needed before anything is built)

Goal: confirm that D2R refuses at 1 frame left after the patch, that nothing is accepted in get-hit with frames left, and what the client does after the refusal. No game slot is used; run on a local character.

1. Build a throwaway copy of the 09-rules plugin with the hook from the plan plus a log line per call: current mode, requested mode, flag, frames left (`end - frame`), original result, final result. Do not commit it.
2. Start a Hell game with a character that gets hit often (a low-level character with god mode off is fine: use `cheat nominions 1`, then `cheat mspawn zombie1,6` next to the player). Attack and cast with skill 1 held and with single clicks while the zombies hit.
3. Before the hook (hook installed but result forced to the original): every request made in get-hit should log `1 frames left` and result 0, as in pd2-resurrected's run. Record how many.
4. With the hook active: the same requests should log `1 frames left` with result 1 (or 4 for run), and no request other than 0, 1, 5 or 0x11 should log result 0 while the mode is 4 or 9 and a timer is pending. If any is accepted, the hook is wrong.
5. Single click made during get-hit (one press and release, nothing held), repeated at least 20 times, with and without the hook. Measure, per click, whether any action starts (a mode 7, 8, 10 or 13 request accepted by the server) before the next click, and if so the game frame at which it starts relative to the end of get-hit. Decision rule:
   - Without the hook the click acts at the end of get-hit minus 1 frame (expected); with the hook it either still acts, late, or is lost.
   - **Click lost under the hook (no action started):** the hook must not ship as written. Settle the 1.09d client first (read when `FUN_6fb4c540` is called and the mode test around it). If 1.09d also loses the click, keep the refusal. If 1.09d runs the click late, the part must buffer it: return 4 instead of 1 for the refused attack and skill requests in mode 4 and 9, then repeat this step and confirm the click runs once, at or after the end of get-hit, and is not queued twice.
   - **Click runs under the hook (once, late):** the client resends or holds, the refusal is safe; record the delay in game frames (25 per second); the expected difference from the no-hook run is 1 frame.
   - While the 1.09d client question is open, a lost click is a fail whatever 1.09d does, because the plan cannot show it matches.
   - Also record, for a held button, the delay between the end of get-hit and the first attack frame, with and without the hook. The expected difference is 1 frame.
6. Mode 0x13 (knockback) and attack/cast requests: confirm they are unchanged by comparing their log lines with and without the hook.
7. If the log ever shows `0 frames left` in mode 4 or 9, a request was handled before the event step of the same frame. With the mode-only hook condition it is refused as in 1.09d, so this is no longer a failure; record it for information.

## Held button (#225 items 1 and 2)

**Static read, D2Game 1.09d (private Ghidra 12.2 project copy of the binary, own output directory, plus capstone).** The server schedules a mode's end when the mode starts. The start functions for block (`FUN_6fc73e90`, mode 9) and get-hit (`FUN_6fc73f10`, mode 4) end with `FUN_6fcad2e0` and `FUN_6fcad300`. `FUN_6fcad300` takes the game frame (`[game+0x90]`), the unit's animation frame count (`[unit+0x54]`, or `[unit+0x48]` and `[unit+0x40]` when `[unit+0x3c]` is set) and rate (`[unit+0x58]`), adds the rate per step and, when the running total reaches the count, queues an event of type 1 at that frame with `FUN_6fc34830`; steps whose animation keyframe byte is 1 to 4 queue type 0 events (sounds and the like) the same way. Events run in `FUN_6fc35020` when their frame equals `[game+0x90]`. The type 1 event is the mode end (`FUN_6fc74790`, from L in the run logs). This matches the D2R traces (not a 1.09d observation): block entered at frame 1225 with end 1232, left at 1232.

**Not found, not pursued (owner decision 2026-11-12):** the client's own routine that leaves 4 or 9. The client's commands go through the interpreter `FUN_6fb41540` and set the mode with `FUN_6fb4cc00`; `FUN_6fb48ab0` and `FUN_6fb4ad10` are client skill callbacks (tables `0x6fb70548`, `0x6fb70908`, `0x6fb70c48`), not mode-end routines, and the can-act test `FUN_6fb2db50` (table `0x6fb2dc08`) refuses modes 4 and 9, so the client cannot send a held repeat while it is in either mode. Whether the client leaves on a server message (after `FUN_6fc74790` ran) or on its own animation end (possibly before) was not decided from the code. So, statically: 1.09d's client cannot send inside 4 or 9; if it leaves on the server message its first held send arrives after the mode end and the gate `0x6fc74c90` accepts it, with no refusal and no phantom. This is a reading, not shown.

**D2R, held button, in the running game (Slot10, DLL sha256 `9e9452adefd82127ccf9646d8ef8649811b52aa605af0e64e3e976dfce530df1`, toolkit `c775e4e` while `toolkit.version` pins `8419adcb`).** Checks `hit-hold` and `hit-hold-default`, classifier `tests/game/hit_hold.py`: Hell zombies, a tower shield with 50% block, `hitclicktrace hitalive` (plus `hitrectrace hitrecon` for the rule), shift held (an attack in place), the left button pressed as soon as the client's own player reads 4 or 9 and released 0.3 s or more after the client left. First accepted start is measured against L, the frame the server left the mode.

| Lane | Setting | Presses counted | Result |
|---|---|---|---|
| `hc225f` | rule on | 18 (4 get-hit, 14 block) | 0 accepted starts while held; each press had a refused send at L-1 (17 once, 1 twice); one phantom swing per press (18 of 18, about 0.43 s); 34 client attack starts, because in 16 presses the mode flickered `7->1->7` within 3 to 15 ms of the refused request (under one frame, no second request) and in 2 presses a new hit or block cut the swing; the refused send was retried in 0 presses (the one second refusal, at L+8, ended a second block that began inside the hold) |
| `hc225g` | default | 12 attack presses (2 get-hit, 10 block), 11 presses sent walk; alone it is below the check's counts under the final classifier (12 < 14, 2 < 4 in get-hit), it passed only under the first one; `hold-summary.txt` there shows the old classes | 12 accepted at L-1, 0 refused, 0 phantoms; lag from the client's leave to the logged start median 16 ms (1 to 48) |
| `hc225h` | default (meets the counts alone; carries the default result) | 18 (4 get-hit, 14 block) | 17 accepted at L-1, 1 at L, 0 refused, 0 phantoms; lag median 22 ms (11 to 46) |

The `hc225g` run was classified with a first version that counted a held press that sent a walk as "stuck"; the final classifier gives that press the class `walk` and leaves it out of the counts (it says nothing about attack starts). In `hc225g` and `hc225h` together 30 presses sent a walk instead of the attack, accepted by D2R at L-1 too; the cause was not found (the driver sets shift again before each press from `hc225h` on and the share did not fall). Note, not open work: the suspect is `_press`, which posts `WM_LBUTTONDOWN` with wParam 1 (MK_LBUTTON) and no MK_SHIFT (4); a later run could post 5 and log the harness modifier state. With the rule on, 0 of 18 sent a walk. The run folders in `C:/D2RTestSlots/runs/<lane>/` hold `holds-*.json`, `hold-summary.txt`, `09-rules.log` and screenshots.

**Reading.** Under the rule, D2R's client sends its held repeat at L-1 (the frame it is allowed to), the rule refuses it, and the client still plays the attack animation (it sets the mode before it sends). The refused send is not retried (0 of 18) and the client does not send while its animation runs, so the character swings once at the air (about 0.43 s) and nothing is accepted for the rest of the hold. D2R's own answer accepts the first send. So the rule is a worse result in D2R than its default. Owner decision 2026-11-12: where D2R works much like 3.3, 3.3 behaviour is kept and not recreated. The 1.09d client-leave order is not pursued. The rule stays opt-in (`hitrecon`), D2R's default is the kept behaviour, and the #38 row is `kept`.

## Not settled

- **1.09d client (read in #225, reviewer's read of D2Client on a private Ghidra copy).** The click handler `FUN_6fb46d50` calls the local can-act test `FUN_6fb2db50` first; its table at `0x6fb2dc08` refuses modes 0, 4, 7 to 12, 0x11 and 0x13, so a click released while the client's own player is in 4 or 9 is dropped by the client (not sent, not animated, not held). `FUN_6fb4c540` sets the local mode (`FUN_6fb46590`) before it sends, so 1.09d animates locally for every send. The held slot (`FUN_6fb4cb50`, `unit+0x1c..0x28`) is filled only after a send, with 6, 0xd or 0x13, and a held button is tested again on each repeat. The runs (lanes `hc225b`, `hc225c`) agree: every one of the 28 sends was a held-button repeat, none of 98 clicks released earlier was sent. Not pursued (owner decision 2026-11-12): whether the 1.09d client leaves 4 or 9 before the server's mode-end event `FUN_6fc74790`. The held-button run is done (section "Held button" below).
- **Packet against event order in one 1.09d frame** (see above): assumed that a packet is never handled inside `FUN_6fc385b0`; the packet entry was not found. What runs in `FUN_6fc385b0` after the event step (`FUN_6fc33390`) is unit update and send, not packet parsing, so the assumption stays an assumption. The mode-only hook condition makes it irrelevant to the plan.
- **Buffering of walk and run** (return 4): what D2R's callers do with it, and whether 1.09d fidelity wants it removed (a refusal instead, `mov eax,4` at `0x42d7d5` to `mov eax,1`). The 1.09d walk and run handlers (`FUN_6fc75e70`, `FUN_6fc760a0`) drop a refused request. Kept as D2R's on purpose for the first fix; it depends on the same 1.09d client question as the click.
- **Neutral and town neutral requests** with flag 0 during get-hit (1.09d allows, D2R refuses outside its window). `0x42bfb0` passes a non-zero flag only for neutral and town-neutral requests, so flag 1 is probably the forced-neutral path (the mode end) and flag 0 the client stop request. Kept as D2R on purpose.
- **Attack and cast** (current modes 7, 8, 10, 11 and the skill modes): 1.09d's 3-animation-frame rule against D2R's `0x42d840`; not compared.
- **The skill flag** `DAT_141d996e0 & [rec+0x24]` that sends the attack and cast modes into `0x42d700` was not identified (which skills carry it).
- **What `Ordinal_10262` tests** in 1.09d's first check (probably the cursor item).
- **D2R's own order** of the event step against client messages inside one frame; step 7 of the test checks it.
