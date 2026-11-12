# Casting delay sharing (issue #39)

Research only. Nothing was built. Both builds were read in Ghidra on private copies of the projects: 1.09d (D2Common, D2Game, D2Client) and the D2R build 93847 dump (stamp 0x6ab3782c, D2RLoader dump). Every "same" below was read by hand in both builds, not taken from a helper's verdict.

## Verdict

**Data.** D2R has the 1.09d behaviour built in. It is the `globaldelay` column, not the `localdelay` column the import pipeline currently fills from classic `Delay`. Moving the 1.09d `Delay` values into `globaldelay` reproduces 1.09d sharing. No code patch is needed for the main behaviour.

Not settled (see the last sections): the Dragon Flight use path, the shapeshift-revert path in D2R, the per-class floor D2R applies to both delays, and the internals of the D2RCore-hooked local-delay stub. None of these changes the verdict for the other skills.

## 1.09d: how the delay is stored and shared

- Storage: skills.txt column `Delay`, a dword at SkillsTxt record +0xd0 (loaded by D2Common, loader `FUN_6fd49130`).
- One timer per player: unit state 0x79 ("skilldelay"). It is not keyed by skill.
- Set site: the skill-use dispatcher tail in D2Game (0x6fced51f to 0x6fced5c7). It reads `[rec+0xd0]`; if non-zero, and the unit type is player (0), and the record is not the sequence-anim special case (`[rec+0x58] == 0x12`), it calls `FUN_6fced110(game, unit, delay)`.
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

For every skill row:

- Set `globaldelay` to the 1.09d `Delay` value.
- Clear `localdelay`.
- For rows where 1.09d `Delay` is 0 or blank, clear both `globaldelay` and `localdelay`. Vanilla D2R has a local delay on several skills 1.09d does not: Poison Javelin 15, Valkyrie 15, Shock Field 15, Shadow Warrior 15, Shadow Master 15. `perdelay` stays as D2R has it (aura skills, 50).

Skills with 1.09d `Delay > 0` (from the 1.09d MPQ tables) and what vanilla D2R has:

| Id | Skill | 1.09d Delay | D2R localdelay | D2R globaldelay |
| --- | --- | --- | --- | --- |
| 25 | Plague Javelin | 100 | 25 | |
| 27 | Immolation Arrow | 25 | 15 | |
| 51 | Fire Wall | 35 | 35 | |
| 56 | Meteor | 30 | 30 | |
| 59 | Blizzard | 45 | 45 | |
| 62 | Hydra | 50 | | |
| 64 | Frozen Orb | 25 | 25 | |
| 121 | Fist of the Heavens | 25 | 10 | |
| 223 | Wearwolf | 25 | | 25 |
| 225 | Firestorm | 15 | 15 | |
| 228 | Wearbear | 25 | | 25 |
| 229 | Molten Boulder | 50 | 25 | |
| 234 | Eruption | 50 | 50 | |
| 244 | Volcano | 100 | 100 | |
| 249 | Armageddon | 150 | | |
| 250 | Hurricane | 150 | | |
| 257 | Blade Sentinel | 50 | 25 | |
| 275 | Dragon Flight | 50 | | |

Where to change it: the merge output for the skills table, as a column move (`localdelay` to `globaldelay`). This repo has no localdelay/globaldelay reference today; the column map line 2397 (`Delay` to `delay`, "case only") is the row to retarget. Units are game frames on both sides (25 per second).

## Not settled

1. Dragon Flight (275). 1.09d dispatches it with `Delay` 50 like the others, but the D2R use path was not read, so whether it honours `globaldelay` is open.
2. Shapeshift revert in D2R. 1.09d applies the skill delay on revert (`FUN_6fced0e0`). The D2R equivalent was not located; Werewolf and Werebear carry `globaldelay` 25 so likely the same, unverified.
3. Per-class floor. D2R `FUN_140439470` and `FUN_140439500` raise the computed delay to a minimum read from a per-class record at +0x50 (looked up by the unit's class, `FUN_1400fcfc0`). The table and its values were not identified. If non-zero for the player classes, it would lengthen short delays beyond 1.09d.
4. Local-delay internals. `FUN_140339e60` is a jump stub into D2RCore, whose code is protected (`SetWideSkillCooldown` is a thin wrapper into it). Whether a local cast also touches state 0x79, and its exact expiry rules, cannot be read statically. This only matters if localdelay is kept; the fix clears it.
5. Whether `base/skills.txt` and the top-level `skills.txt` differ in the delay columns was not compared.

## Runtime test (no slots used; steps for later)

1. Apply the fix to a test build. Make a Sorceress with Blizzard and Meteor (or Frozen Orb).
2. Cast Blizzard, then at once select Meteor and cast. Expected 1.09d: Meteor is refused until 45 frames after the Blizzard cast (about 1.8 s).
3. Cast Blizzard, swap weapons (W), then cast Meteor inside the 45 frames. Expected: still refused.
4. Cast Blizzard, switch to a zero-delay skill (Fire Bolt) and cast. Expected: allowed.
5. Druid: cast Hurricane (150 frames), then Armageddon. Expected: refused for 150 frames. Shapeshift to Werewolf and back; note whether the revert starts a 25-frame lock (item 2 above).
6. Paladin: cast Fist of the Heavens then a Delay-0 skill; expected allowed.
7. Repeat step 2 on an unfixed build to confirm Meteor is allowed there (per-skill localdelay), proving the deviation.
