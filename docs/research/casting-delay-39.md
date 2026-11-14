# Casting delay sharing (issue #39)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game, D2Client) and the D2R build 93847 dump (stamp 0x6ab3782c, D2RLoader dump). Every "same" below was read by hand in both builds, not taken from a helper's verdict.

## Verdict

**Data.** D2R has the 1.09d behaviour built in. It is the `globaldelay` column, not the `localdelay` column the import pipeline currently fills from classic `Delay`. Moving the 1.09d `Delay` values into `globaldelay` reproduces 1.09d sharing. No code patch is needed for the main behaviour.

Settled by the PR review (see "Settled" below): the per-class floor, the shapeshift revert, and base vs top-level `skills.txt`.

Not settled: the Dragon Flight timing in D2R (it is the only sequence-anim skill with a delay), and the internals of the D2RCore-hooked local-delay stub. Neither changes the verdict for the other skills.

## 1.09d: how the delay is stored and shared

- Storage: skills.txt column `Delay`, a dword at SkillsTxt record +0xd0 (loaded by D2Common, loader `FUN_6fd49130`).
- One timer per player: unit state 0x79 ("skilldelay"). It is not keyed by skill.
- Set site: the skill-use dispatcher tail in D2Game (0x6fced51f to 0x6fced5c7). It reads `[rec+0xd0]`; if non-zero and the unit type is player (0), it calls `FUN_6fced110(game, unit, delay)`. A skill whose anim is the sequence type (`[rec+0x58] == 0x12`) still gets the delay, once: the code walks the sequence frames to the first one with an event, and only when that frame is the unit's current frame (`[unit+0x44] >> 8`) does it call `FUN_6fced110` with `[rec+0xd0]` (0x6fced543 to 0x6fced5af). On any other frame it returns without a delay. Every other anim takes the direct call at 0x6fced5c7.
- `FUN_6fced110` (0x6fced110): end frame = `game+0x90` (current frame) + delay. If the unit has no state-0x79 timer, it creates one (state 0x79, callback `FUN_6fcebf00`); then it moves the expiry to the new end frame and notifies the client (`FUN_6fc34830`, 0xc). A zero delay asserts (`nDelay`).
- Shapeshift revert: `FUN_6fced0e0` (0x6fced0e0) looks up the skill record and calls `FUN_6fced110` with `[rec+0xd0]`, so reverting a shapeshift also starts the shared timer.
- Gate: the D2Common can-use check returns code 8 while the timer is active. D2Game packet handlers reject the use on that code.

Answers:

- Which skills share one delay: every skill with `Delay > 0`, all through the single state-0x79 timer. Casting Blizzard starts a 45-frame lock that also blocks Meteor, Fire Wall, Frozen Orb and so on.
- Weapon swap and skill switch: the timer is on the unit, not the skill or the weapon, so it survives both. Only expiry or death clears it.
- Players only. Monsters never take this path.

## D2R build 93847: how it is stored and shared

skills.txt has two calc columns where 1.09d has one number:

| Column | Record offset | Timer |
| --- | --- | --- |
| `globaldelay` | +0x234 | unit state 0x79, the same shared timer as 1.09d (`FUN_140439470` calls `FUN_140339d70`, which creates or refreshes state 0x79) |
| `localdelay` | +0x238 | unit state 0xb9 plus a stat (0x167) keyed by skill id, via `FUN_140439500` and the stub `FUN_140339e60`, which jumps through `_DAT_143e2a380` into the D2RCore hook (`.maho` section) |
| `perdelay` | +0x180 | periodic effect interval for auras, not a cast delay |

Call site `FUN_14043acb0` (the skill-use wrapper): after the skill runs, for a player (`FUN_14034b9d0 == 0`) it evaluates the `globaldelay` calc (`FUN_1403b5160`) and, if positive, calls `FUN_140439470`; it then evaluates the `localdelay` calc and, if positive, calls `FUN_140439500` with the skill id. Both add the current frame (`game+0x170`).

Answers:

- `globaldelay` is the 1.09d model: one shared timer, survives weapon swap and skill switch.
- `localdelay` is a new D2R model: one timer per skill id. Casting Blizzard no longer blocks Meteor.
- The client mirrors this (`FUN_140217b30` for global, `FUN_140217b90` for local, which also touches state 0xb9).
- Vanilla D2R already uses `globaldelay` for Werewolf and Werebear (25, same as 1.09d), which confirms the shared model is the global one.

## Do they differ

Mechanism: no. Data: yes. D2R carries both models, and the import pipeline maps the classic `Delay` column to `localdelay` (column map line 2397 and the toolkit rename). So the merged mod gets per-skill delays where 1.09d had one shared delay. That is the deviation in the issue.

## Fix (data)

What the merged table holds today (one `merge_109d.py` run, `skills.txt`, 429 rows): rows 0-318 carry 1.09d's `Delay` in `localdelay` (0 where 1.09d has 0, so the five vanilla-D2R local delays on rows 15, 32, 256, 268 and 279 are already gone, per the README's rule that a 1.13c cell overwrites D2R's) and `globaldelay` blank, except Werewolf (223) and Werebear (228), which hold local 25 **and** global 25 (`globaldelay` is D2R-only, so it keeps D2R's value). Rows 319+ are D2R-only placeholders and keep D2R's cells (some have a local delay, for example Apocalypse 45, Cold Fissure 50).

For skills rows 0-318:

- Set `globaldelay` to the 1.09d `Delay` value.
- Clear `localdelay`.
- Where 1.09d `Delay` is 0 or blank, both stay clear. `perdelay` stays as D2R has it (aura skills, 50).

The placeholder rows 319+ are unreachable in a 1.09d game, so leaving their `localdelay` is harmless; no need to clear them.

Skills with 1.09d `Delay > 0` (from the 1.09d MPQ tables); the merged table today holds `localdelay` = Delay on all 18, and `globaldelay` only on 223 and 228:

| Id | Skill | 1.09d Delay | Merged localdelay today | Merged globaldelay today |
| --- | --- | --- | --- | --- |
| 25 | Plague Javelin | 100 | 100 | |
| 27 | Immolation Arrow | 25 | 25 | |
| 51 | Fire Wall | 35 | 35 | |
| 56 | Meteor | 30 | 30 | |
| 59 | Blizzard | 45 | 45 | |
| 62 | Hydra | 50 | 50 | |
| 64 | Frozen Orb | 25 | 25 | |
| 121 | Fist of the Heavens | 25 | 25 | |
| 223 | Wearwolf | 25 | 25 | 25 |
| 225 | Firestorm | 15 | 15 | |
| 228 | Wearbear | 25 | 25 | 25 |
| 229 | Molten Boulder | 50 | 50 | |
| 234 | Eruption | 50 | 50 | |
| 244 | Volcano | 100 | 100 | |
| 249 | Armageddon | 150 | 150 | |
| 250 | Hurricane | 150 | 150 | |
| 257 | Blade Sentinel | 50 | 50 | |
| 275 | Dragon Flight | 50 | 50 | |

Where to change it: a skills fix in `merge/merge_109d.py`, which writes the 1.13c `delay` value into `globaldelay` and blanks `localdelay` on rows 0-318. Not the column map: `merge/109d-to-113c-column-map.tsv` maps 1.09d to the 1.13c schema, which has no `globaldelay`, and the README says never to hand-edit it. The `delay` to `localdelay` rename comes from the toolkit's `RENAME_MAP` (`shared/classic_import/ids.py`); changing that would be a toolkit change and needs its own ticket. Alongside the fix: a matching statement in `merge/table_gate.py` (the merge's deliberate writes, stated independently of `merge_109d.py`: `globaldelay` = 1.09d `Delay`, `localdelay` blank, rows 0-318), and a row in `docs/differences.md`. Units are game frames on both sides (25 per second).

Client: D2R's client mirrors both columns (`FUN_140215fc0` and `FUN_140216d20` call `FUN_140217b30` and `FUN_140217b90`). Clearing `localdelay` only removes D2R's per-skill client timer; nothing in 1.09d depends on it.

## Settled

Closed by the PR review's reading of both builds:

- **Per-class floor.** `FUN_1400fcfc0` returns the charstats record (`dataTables+0x1240`, size 0xd0); the loader `FUN_14030c560` puts `MinimumCastingDelay` at +0x50 as a dword. It is 12 for every class in both `charstats.txt` files. The smallest 1.09d Delay is 15, so the floor never changes a row and `globaldelay` = `Delay` holds.
- **Shapeshift revert.** D2R's `FUN_1405775b0` (SkillDruid.cpp) has an unmorph branch that calls `FUN_140436c70` with the skill's own id, which applies that skill's `globaldelay` through `FUN_140439470`. 1.09d's `FUN_6fcdeac0` always passes Werewolf (0xdf) to `FUN_6fced0e0`, so Werebear's revert uses Werewolf's Delay. Both are 25, so the result is the same.
- **Base vs top-level `skills.txt`.** For rows 0-318 they hold the same `localdelay` and `globaldelay`, and `merge_109d.py` writes the same file to both folders anyway.

## Not settled

1. Dragon Flight (275), the only Delay > 0 skill with the sequence anim. 1.09d applies its delay once, on the first sequence-event frame (set-site bullet above), not at the start of the cast. The D2R wrapper `FUN_14043acb0` applies `globaldelay` after the skill runs and has no sequence special case that was found, so D2R may start the lock at the start of the cast instead. This is a small timing difference to check at runtime (test step 8).
2. Local-delay internals. `FUN_140339e60` is a jump stub into D2RCore, whose code is protected (`SetWideSkillCooldown` is a thin wrapper into it). Whether a local cast also touches state 0x79, and its exact expiry rules, cannot be read statically. This only matters if localdelay is kept; the fix clears it.

## Runtime test (no slots used; steps for later)

1. Apply the fix to a test build. Make a Sorceress with Blizzard and Meteor (or Frozen Orb).
2. Cast Blizzard, then at once select Meteor and cast. Expected 1.09d: Meteor is refused until 45 frames after the Blizzard cast (about 1.8 s).
3. Cast Blizzard, swap weapons (W), then cast Meteor inside the 45 frames. Expected: still refused.
4. Cast Blizzard, switch to a zero-delay skill (Fire Bolt) and cast. Expected: allowed.
5. Druid: cast Hurricane (150 frames), then Armageddon. Expected: refused for 150 frames. Shapeshift to Werewolf and back; expect the revert to start a 25-frame lock (settled above).
6. Paladin: cast Fist of the Heavens then a Delay-0 skill; expected allowed.
7. Repeat step 2 on an unfixed build to confirm Meteor is allowed there (per-skill localdelay), proving the deviation.
8. Dragon Flight (Assassin): cast it, then at once try another Delay > 0 skill. Expected 1.09d: the lock starts on the first event frame of the sequence, 50 frames long. Note whether D2R starts it earlier, at the start of the cast.
