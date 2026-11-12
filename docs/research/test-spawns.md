# Test spawns: champion and unique on demand in D2R 3.3

Answers the research half of [#123](https://github.com/synpoox/resurrected-09/issues/123) (blocks [#117](https://github.com/synpoox/resurrected-09/issues/117) and draft PR #118). Ghidra only; **nothing was run in game**, so every console form below is "found in code, not yet tried in game".

## Result

**A console form exists.** The `monster` cheat has a `unique:<monstats row>` argument, and the `champions` cheat is a toggle that forces the champion roll. Together they give both types from the console; no plugin code is needed to *try* it. Two things in the code explain why the three earlier attempts got `types 0`, and one of them makes a clean unique unreliable from the console alone:

1. `cheat champions` only changes monsters that go through the champion roll function (`0x49e160`). The plain spawns (`mspawn`, `monster <id>`, `mspawnwithstats <name>`) never reach it. `cheat champions` then `cheat mspawn` can never give a champion.
2. The `monster` command without the `player` word spawns at the last cheat location (`DAT_142aa6054/58`), not at the character. If no room is found there it returns silently and spawns nothing ("spawned nothing typed" in #117 run 1 fits this; not proven).
3. `monster unique:N` calls the spawn function with the "roll" argument set to 1, so even with `champions` off a fraction of the spawns become champions. A unique with no champion bit is therefore a roll, not a guarantee, from the console. The natural spawner calls the same function with the argument 0, which never rolls a champion (`0x50a050` case 2). That call is the fallback below.

Which of these is the cause of the earlier failures needs a game run; this document only says what the code does.

## Builds and addresses

D2R 3.3 build 93847, `D2RLoader_6ab3782c_dump.exe`, image base `0x140000000`. Addresses are RVAs (what plugins use). Read in a private copy of the Ghidra project with the toolkit's `StringXrefs`, `Refs` and `Decompile` scripts plus a small dump of the command table. 1.09d was not opened: the issue's `0x6fc63dc0` / `0x6fc64f10` counterparts are **not** compared here.

## The command table

Cheat commands are fixed 0x30-byte entries starting at `0x238b1e0` (`itemspawnlevel` is the first one with a name seen; entries before it are not names):

| Offset | Size | Field |
|---|---|---|
| +0x00 | 32 | name, zero padded |
| +0x20 | 8 | handler pointer |
| +0x28 | 4 | unused (0) |
| +0x2c | 4 | 1 if the command takes an argument string, else 0 |

A handler is called `(game, player unit, argument string)` and returns 1. The relevant entries:

| Command | Entry | Handler | Takes args |
|---|---|---|---|
| `mspawn` | `0x238b390` | `0x409ad0` | yes |
| `monster` | `0x238bcf0` | `0x40d2c0` | yes |
| `mspawnwithstats` | `0x238bd20` | `0x40d820` | yes |
| `champions` | `0x238b660` | `0x411b70` | no (toggle) |
| `nominions` | `0x238c6b0` | `0x4130f0` | yes |
| `resetnominions` | `0x238c6e0` | `0x413120` | no |
| `multiunique` | `0x238bc30` | `0x4130d0` | yes |
| `heraldspawn` | `0x238ce90` | `0x4150a0` | yes (not read; Herald types 0x200/0x400 are out of scope) |

(`cheat` is the console prefix; the toolkit's `knowledge/cheat-commands.md` lists the same names. Its description of `multiunique` as an item test is wrong for this build, see below.)

## Console forms

All are **found in code, not yet tried in game**.

### `cheat champions`

`0x411b70` flips `DAT_142aaf4a8` (RVA `0x2aaf4a8`) between 0 and 1 and prints nothing, so a second call turns it off again and the state cannot be read from the console. The flag is read in exactly one place, the champion roll `0x49e160`: with the flag on, a monster that reaches that function always gets the champion bit (4) and a champion mod, whatever the roll says.

### `cheat monster [player] [dead] unique:<row>`

`<row>` is the decimal `monstats` row (parsed with `atoi` after the colon; a name is not accepted here). Use `player`: it spawns next to the character (x + 5). Without it the position is the last cheat location. Flow in `0x40d2c0`:

1. Find a room and free spot with `0x418d00`. No room: return, nothing spawned, no message.
2. `0x499880(game, room, 0, row, 1, x, y, 0, 0)`: create the monster as a unique (details below).
3. If the result has the champion bit (`0x38e870(unit, 4)`) and `nominions` is 0 (`DAT_142aaf4ac`): spawn 1 to 3 more of the same row with `0x492b00` and make each a pack member with `0x49ab40(game, unit, 0x49a650(leader))`.

`mspawnwithstats <name>;...` has the same `unique:` and `super:` branches (`0x40d820`, same calls), plus custom stats. It is not needed.

### `cheat monster [player] super:<id>`

`0x499ba0(game, room, x, y, superUniqueId, 0)`. Creates the super unique (bit 2) through the same unique path. It is refused if that super unique was already spawned in this game (bitmap at `game+0x1d8`) unless `DAT_142aa6a74` (RVA `0x2aa6a74`) is nonzero. **`cheat multiunique 1` sets that variable** (`0x4130d0` stores `atoi(arg)` there), so it is the way to repeat a super unique. Difficulty must be 0 to 2 (`game+0x104 < 3`). Super uniques are not needed for #117 but the same recipe applies.

### Other forms (no typed monster)

- `cheat monster [player] [dead] <id>` and `!<id>`: `0x492cf0` plain spawn, no type bit.
- `cheat monster form:<n>`: `0x493760`, only acts for class `0x154`.
- `cheat mspawn <row|name>[,count[,ai]]`: `0x492cf0` plain spawn at the last cheat location. The optional third word is looked up in a 13-entry list at `0x141d14e20` starting with `regular`; only the `7` and `0xc` entries do anything extra (set mode 2 and link to the player). Not a type argument. **There is no champion or unique argument on `mspawn`.**
- `cheat nominions <n>` (nonzero) sets `DAT_142aaf4ac`: no minions around uniques, no champion pack mates. Useful to keep a check clean. `cheat resetnominions` restores the earlier value.

## What sets the type flags

The flags are the u16 at `*(unit+0x10)+0x1a`, set by `0x38e710(unit, mask, 1)` and tested by `0x38e870(unit, mask)`. Confirmed in code:

| Mask | Meaning | Set by |
|---|---|---|
| 1 | set together with unique | `0x49edb0` |
| 2 | super unique | `0x499ba0` |
| 4 | champion | `0x49e160` (roll or `champions` on); `0x49ab40` sets `1 | 4` on pack mates |
| 8 | unique | `0x49edb0` and `0x49eed0` (the latter also counts it in the level's unique counter) |
| 0x10 | minion | `0x49ead0` |
| 0x200 | herald | `0x498810` (not read further) |

The create function `0x49e980(game, room, 0, x, y, class, mode?, flags)` calls `0x492cf0` with `flags | 0x140` and then **always** `0x49edb0`. So every monster made through `0x49e980` has bits 1 and 8, and a champion made through `0x499880` has `1 | 4 | 8`. Pack mates made by the cheat get `1 | 4 | 8` as well (`0x49ab40` calls `0x49eed0`). A check therefore has to assert **champion: bit 4 set; unique: bit 8 set and bit 4 clear**, not "type == 4" or "type == 8".

### `0x499880`: the unique and champion creator

Signature as called by the cheat and by the debug spawner `0x401dd0`: `(game, room, 0, row, roll, x, y, 0, 0)`; the last five are stack arguments (`roll` u32, `x` u16, `y` u16, then two zeros). Steps:

1. `0x49e980` creates the monster at `(x, y)` (this sets 1 and 8).
2. If the level's unique data applies (`0x3af200`), mods from that data are added.
3. `0x49e160(game, unit, roll, n, n, mods)` with `n` taken from the unit's data: the champion roll. If `roll` is nonzero, it rolls `rand % 100` against a percentage read by `0x498e10(difficulty, 0)` (field `+0x1c` of record 0 of a 34-row table; **which table is not identified**), and a roll under it sets bit 4 with a champion mod (`0x38e710(unit, 4, 1)`). If it fails, or if `roll` is 0, it adds `n` random mods instead and the unit stays a plain unique. With `DAT_142aaf4a8` set, bit 4 is set in all those cases.
4. If bit 4 is clear and `nominions` is 0: `0x49ead0` spawns 3 to 6 minions with bit `0x10`.

The natural spawner `0x50a050` calls it with `roll` 0 (case 2) and spawns champion pack mates itself for its champion cases (`0x492cf0` then `0x49ab40`).

## Recipes to try in game

Not run. Slot9 character in a town or open area with room around it, `debug_mode` on.

**Champion**, deterministic if the toggle is understood:

```
cheat champions
cheat monster player unique:<row>
cheat champions
```

Expect the leader with bits `1 | 4 | 8` and 1 to 3 pack mates with the same bits. The second `cheat champions` turns the toggle back off. The toggle state cannot be read from the console, so if a previous run left it on, the first call turns it off and the spawn is a roll. A check should read the flags and, if bit 4 is missing, flip the toggle once more and spawn again.

**Unique**, a roll:

```
cheat nominions 1
cheat monster player unique:<row>
cheat resetnominions
```

With `champions` off the spawn is a plain unique with bits `1 | 8` unless the roll made it a champion (`1 | 4 | 8`). Read the flags; if bit 4 is set, spawn again. The chance is unknown, so the retry bound is not known either. If this is too flaky for #117, use the fallback.

Monster rows for checks: a normal land monster of the area. The cheat path does not check the row's flags, but this was not tried with any row.

## Fallback: test-only `09-rules spawn`

Only needed if the recipes above are not reliable enough in game. Sketch for phase 2, nothing implemented:

- Command `09-rules spawn champion|unique <row>`, registered only when a test marker file exists (so players never get it). Runs on the game thread (console handler context, like the cheat handlers).
- It reproduces the `monster player unique:N` prelude and then calls D2R's own functions:

| Step | Function (RVA) | Call |
|---|---|---|
| player room | `0x34b440(unit)` returns the unit's room | `room = 0x34b440(player)` |
| free spot | `0x418d00` (the toolkit address list shows the same shape as `0x402f50`) | `(room, &pos{x+5, y}, 5, 0x100, &outRoom)`; fail: no room, return |
| unique, no roll | `0x499880` | `(game, outRoom, 0, row, 0, x, y, 0, 0)`: roll 0 gives bits `1 | 8` and 3 to 6 minions, never a champion |
| champion | `0x499880` with the champion toggle on, or `0x499880` with roll 1 while `*(u32*)(base + 0x2aaf4a8) = 1`, restoring the old value after the call | gives `1 | 4 | 8`; then spawn pack mates as the cheat does: `n = rand % 3 + 1` times `0x492b00(game, leader, row, 1)` then `0x49ab40(game, mate, 0x49a650(leader))` |
| read back | `0x38e870(unit, mask)` | bool per mask |

- Game pointer: handler argument 1. Both champion paths need `DAT_142aaf4ac` (`nominions`) to be 0 for the pack mates and for minions; the command can set `*(u32*)(base + 0x2aaf4ac) = 1` around the call to suppress them and restore it.
- Position arguments are 16-bit subtile coordinates; the cheat passes `(short)x` and `(short)y`.

Open items for phase 2: confirm in game that `roll` 0 yields no champion with the toggle off (read from code only), and decide whether to write `0x2aaf4a8` directly or call the `champions` handler `0x411b70`. No 1.09d comparison was made.

## What was not done

- No game run, so no form is verified, and the cause of the three earlier failures is a reading of the code, not an observation.
- The table behind `0x498e10` (champion chance) and the meaning of bit 1 beyond "set with unique" are not identified.
- `0x3af200`, `0x49ac30` (the other caller of the champion roll) and the Herald path were not read.
- 1.09d `0x6fc63dc0` / `0x6fc64f10` were not opened; the D2R functions above are named by what the code does.
