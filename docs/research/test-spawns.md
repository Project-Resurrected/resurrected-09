# Test spawns: champion and unique on demand in D2R 3.3

Answers the research half of [#123](https://github.com/Project-Resurrected/resurrected-09/issues/123) (blocks [#117](https://github.com/Project-Resurrected/resurrected-09/issues/117) and draft PR #118). Found in Ghidra, then **tried in game** (see "Tried in game" below). Phase 2 (a plugin spawn command) is not needed: the console sequence works.

## Tried in game

The console forms work. The exact sequence:

```
cheat nominions 1
cheat champions
cheat monster player unique:<row>     # champion (bit 4 set)
cheat champions
cheat monster player unique:<row>     # unique (bit 4 clear)
cheat resetnominions
```

`cheat champions` is a toggle that cannot be read back. If a spawn does not show the expected type, flip it once more and spawn again. `<row>` is a monstats row; `fetish1` is row 141. `cheat mspawn fetish1,N` spawns N normal monsters by name.

Evidence:

- PR #135 (#27): `cheat nominions 1` then `cheat monster player unique:5` spawned a unique that was seen in game.
- PR #118 (#117): a champion read as 0xc and a unique as 0x8. That check logs only bits 2, 4, 8 and 0x10, so the real flags were 0xd and 0x9.
- PR #138 (#59): a champion at 0x2d and a unique at 0x09 (the champion carries an extra 0x20).

So phase 2 (the `09-rules spawn` fallback below) is **not needed**. The fallback sketch is kept as a record only.

## A plain monster by class (no type flags)

Answers the plain-spawn half of the test-spawn problem found on PR #146: a Putrid Defiler (class 547) and a Maggot Queen (class 284) in front of the character. Read in a private copy of the Ghidra project (`0x409ad0` mspawn, `0x40d2c0` monster, `0x492cf0`/`0x493cc0` create, `0x494a60` class finish), then run twice in game on Slot10 (run `spawnroute`, game 93847, 09-rules with the `mltrace` word, Hell, Blood Moor via `cheat goto 2`).

### Commands that work

```
cheat monster player 547        # plain Putrid Defiler (putriddefiler2), next to the character
cheat mspawn 547,1              # same class, by number
cheat mspawn putriddefiler2,1   # same class, by Id
cheat monster player !284       # Maggot Queen (see the catch below)
cheat mspawn 284,1              # Maggot Queen
cheat mspawn maggotqueen1,1     # Maggot Queen, by Id
```

`cheat monster player 284` (no `!`) spawns **nothing**, see "Why 284 needs `!`".

### What the argument means

The number is the index into D2R's in-memory monstats array, which is the monster **class id** (the `*hcIdx` column). It is **not** the data row of `monstats.txt`. D2R's table leaves out the `Expansion` separator row (data row 410), so for every class after it the class is the data row minus one. The class is what the create call stores in `unit+4`. `monster unique:<n>` passes its `atoi` result to the same create call (code reading), so `<n>` there is a class too; `fetish1` is 141 in both numberings because 141 is before the separator.

| Form | Meaning | Proof |
|---|---|---|
| `cheat mspawn <number>[,count[,ai]]` | class id | `mspawn 547,1` created class 547 (trace line `monlevel: class 547`) |
| `cheat mspawn <Id>[,count[,ai]]` | the `Id` column of `monstats.txt`, found through a hash table by name (`0x409ad0` calls `0xa121f0`; a first character that is a digit selects the number form) | `mspawn putriddefiler2,1` created class 547; `maggotqueen1` created class 284 |
| `cheat monster [player] <number>` | class id, checked against the monstats count | `monster player 547` created class 547; `monster player 548` created class 548 (putriddefiler3, data row 549) |
| `cheat monster [player] !<number>` | same, with the `isSpawn` check skipped | `monster player !284` created class 284 |

Names: 547 is `putriddefiler2` (data row 548; the Defilers are 546-550), 284 is `maggotqueen1` (data row 284), 285-288 are `maggotqueen2` to `5`. `mspawn` has no `unique:`, `super:` or `!` form and no type argument.

PR #146 reported that `cheat monster player 548` made class 551 (a Painworm). That was **not reproduced**: here 548 gave class 548. What produced 551 there is not known.

### Why 284 needs `!`

`monster <n>` (not `unique:`, `super:` or `form:`) only spawns a record whose flag byte at `+0x3c` has bit 1 (`DAT_141d996d0` is 1; the table at `0x1d996d0` reads 1, 2, 4, 8), or any record when the argument starts with `!`. That flag is the monstats `isSpawn` column (inferred from the data, not read from code): in the 93847 `monstats.txt` it is 1 for zombie1, fetish1, the Putrid Defilers and the Painworms, and blank for all five Maggot Queens. In game, `monster player 284` printed `handled` and made no unit; `monster player !284` made one. `mspawn` has no such check, so `mspawn 284,1` works too.

### The catch: no plain Maggot Queen exists

Every spawn through `0x493cc0` ends with the class finisher `0x494a60`. It switches on the head of the class's BaseId run (the `0x6fc5f9b0` finding on PR #146; the lookup function itself was not read) and, for 284's run (`case 0x11c`), calls `0x4995e0(game, unit, 0x16, 1)`. A non-zero last argument makes `0x4995e0` call `0x49eed0`, which sets **type bit 8** (unique). So the queen is born with bit 8 whichever command made her, as the other `(0x16,1)` classes are. In game (flags read at the next monster init, the `late` trace line): `mspawn 284,1` gave `late class 284 type flags 0x8` (twice) and `monster player !284` the same. A class 68 (`sandmaggot1`, her `spawn` column) is created at the next init. No command line gives a queen with flags 0.

The Defiler is the plain case: `0x494a60` has no case for its run head 546, and `late class 547 type flags 0x0` was read for three spawns.

For a check: the Defiler proves the flag-0 class path; the Queen can only be the class rule plus bit 8. The `Boss`-by-class direction cannot be seen with flags 0 from the console. Classes 285-288 share the 284 run and should behave the same (not run).

### Where it lands

- `cheat monster player ...`: next to the character. The handler puts the spot at the character's x + 5 and looks for a free spot around it (`0x418d00(room, pos, 5, 0x100)`). In the screenshot after `monster player 547` the Defiler stands to the east of the character, inside the view. No room found: it returns with no message and no unit. Without `player` it uses the last cheat location; avoid that.
- `cheat mspawn ...`: at the cheat location `DAT_142aa6054/58`, searched with radius 3 (`0x418d00(room, pos, 3, 0x581)`). By code the location is the first player's position plus (5, 5) when a cheat runs game-side (`0x687760`), and the `@ <x>,<y>` suffix from the toolkit's command list overwrites it through the console packet's tail (`0x4ad650`). Observed: after `cheat goto 2` the monsters appeared near the character, and six `mspawn` calls in a row each made a unit. The `@` form was **not run**. A failure prints `Error: Not enough room for spawn` in the game chat; the harness console file says only `handled` either way.
- One failure seen and not isolated: right after `monster player !284` (queen at the spot), a second `monster player 547` made no unit. Spawn one at a time, find the class in the trace, and if nothing came, repeat `cheat goto 2` and spawn again.

### What a check reads

The 09-rules trace (`mltrace` word) logs `monlevel: class <n> ... type flags 0x<f>` at each monster init (the flags are still 0 then) and `monlevel: late class <n> type flags 0x<f>` at the **next** init, for the previous monster. Natural area monsters (classes 19, 68, 180, 190 in the Blood Moor) are logged too, so find a class by number, not by position in the log, and test flags by single bits as above.

### Evidence

Slot10, run `spawnroute`, game 93847, 09-rules sha256 `b8486c458154...`, two runs. Run 1, seven commands: `monster player 547` class 547; `monster player 548` class 548; `monster player 284` no unit; `mspawn 547,1` and `mspawn putriddefiler2,1` class 547 each; `mspawn 284,1` and `mspawn maggotqueen1,1` class 284 each, flags 0x8. Run 2, two commands: `monster player !284` class 284, flags 0x8; the following `monster player 547` made no unit. The class-547 spawns read back flags 0x0 and level 81 (Hell).

Independent result from the PR #146 cycle 2 review run (Slot9, run `rev146b`, `C:\D2RTestSlots\runs\rev146b\results.json`, reported by the coordinator, not re-read here): `cheat mspawn putriddefilerN,2` spawned a plain Putrid Defiler (class 547, type flags 0), and `maggotqueen1` spawned class 284 but always with type flag 8. This agrees with the Slot10 runs above.

**No route that spawns a Maggot Queen without type flag 8 was found.** Code explains why (the class finisher sets bit 8 on every creation of her run), and every console form tried (`mspawn` by number and by Id, `monster player !284`) gave bit 8.

## Result

**A console form exists (and works in game).** The `monster` cheat has a `unique:<monstats row>` argument, and the `champions` cheat is a toggle that forces the champion roll. Together they give both types from the console; no plugin code is needed to *try* it. Three things in the code explain why the three earlier attempts got `types 0`, and the third makes a clean unique a roll from the console unless `champions` is off:

1. `cheat champions` only changes monsters that go through the champion roll function (`0x49e160`). The plain spawns (`mspawn`, `monster <id>`, `mspawnwithstats <name>`) never reach it. `cheat champions` then `cheat mspawn` can never give a champion.
2. The `monster` command without the `player` word spawns at the last cheat location (`DAT_142aa6054/58`), not at the character. If no room is found there it returns silently and spawns nothing ("spawned nothing typed" in #117 run 1 fits this; not proven).
3. `monster unique:N` calls the spawn function with the "roll" argument set to 1, so even with `champions` off a fraction of the spawns become champions. A unique with no champion bit is therefore a roll, not a guarantee, from the console. The natural spawner calls the same function with the argument 0, which never rolls a champion (`0x50a050` case 2). That call is the fallback below.

The game runs above confirm the sequence; which of these caused the earlier failures was not isolated.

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

All are found in code; the sequence under "Tried in game" was confirmed in game.

### `cheat champions`

`0x411b70` flips `DAT_142aaf4a8` (RVA `0x2aaf4a8`) between 0 and 1 and prints nothing, so a second call turns it off again and the state cannot be read from the console. The flag is read in exactly one place, the champion roll `0x49e160`: with the flag on, a monster that reaches that function always gets the champion bit (4) and a champion mod, whatever the roll says.

### `cheat monster [player] [dead] unique:<row>`

`<row>` is the decimal `monstats` row (parsed with `atoi` after the colon; a name is not accepted here). There is **no bounds check** on `unique:<row>` before `0x499880` (the plain `<id>` path checks against the monstats count), so pass a valid row only. Use `player`: it spawns next to the character (x + 5). Without it the position is the last cheat location. Flow in `0x40d2c0`:

1. Find a room and free spot with `0x418d00`. No room: return, nothing spawned, no message. Exception: when `*(0x76010()+0x12fd) == 1` and `DAT_142aa61f0` (the last out-room) is nonzero, the handler skips the room search and reuses the last room and position. If spawns ever stack at an old spot, this is the likely reason.
2. `0x499880(game, room, 0, row, 1, x, y, 0, 0)`: create the monster as a unique (details below).
3. If the result has the champion bit (`0x38e870(unit, 4)`) and `nominions` is 0 (`DAT_142aaf4ac`): spawn 1 to 3 more of the same row with `0x492b00` and make each a pack member with `0x49ab40(game, unit, 0x49a650(leader))`.

`mspawnwithstats <name>;...` has the same `unique:` and `super:` branches (`0x40d820`, same calls), plus custom stats. It is not needed.

### `cheat monster [player] super:<id>`

`0x499ba0(game, room, x, y, superUniqueId, 0)`. Creates the super unique (bit 2) through the same unique path. It is refused if that super unique was already spawned in this game (bitmap at `game+0x1d8`) unless `DAT_142aa6a74` (RVA `0x2aa6a74`) is nonzero. **`cheat multiunique 1` sets that variable** (`0x4130d0` stores `atoi(arg)` there). In build 93847 it only allows a super unique to re-spawn; it is not an item test (the toolkit's `knowledge/cheat-commands.md` is wrong about that). Difficulty must be 0 to 2 (`game+0x104 < 3`). Super uniques are not needed for #117 but the same recipe applies.

### Other forms (no typed monster)

- `cheat monster [player] [dead] <id>` and `!<id>`: `0x492cf0` plain spawn, no type bit from this path (the class finisher can still add one, see "A plain monster by class").
- `cheat monster form:<n>`: `0x493760`, only acts for class `0x154`.
- `cheat mspawn <row|name>[,count[,ai]]`: `0x492cf0` plain spawn at the last cheat location. The optional third word is looked up in a 13-entry list at `0x141d14e20` starting with `regular`; only the `7` and `0xc` entries do anything extra (set mode 2 and link to the player). Not a type argument. **There is no champion or unique argument on `mspawn`.**
- `cheat nominions <n>` (nonzero) sets `DAT_142aaf4ac`: no minions around uniques, no champion pack mates. Useful to keep a check clean. `cheat resetnominions` restores only an on/off value (`old != 0`, a bool), not the exact earlier value.

## What sets the type flags

The flags are the u16 at `*(unit+0x10)+0x1a`, set by `0x38e710(unit, mask, 1)` and tested by `0x38e870(unit, mask)`. Confirmed in code:

| Mask | Meaning | Set by |
|---|---|---|
| 1 | set together with unique | `0x49edb0` |
| 0x20 | extra bit seen on a champion in game (#59, flags 0x2d); writer not identified | not read |
| 2 | super unique | `0x499ba0` |
| 4 | champion | `0x49e160` (roll or `champions` on); `0x49ab40` sets `1 | 4` on pack mates |
| 8 | unique | `0x49edb0` and `0x49eed0` (the latter also counts it in the level's unique counter) |
| 0x10 | minion | `0x49ead0` |
| 0x200 | herald | `0x498810` (not read further) |

The create function `0x49e980(game, room, 0, x, y, class, mode?, flags)` calls `0x492cf0` with `flags | 0x140` (retrying once with arg 5 if the create fails) and, when the create succeeds, then calls `0x49edb0`. **Bits 1 and 8 apply only to monsters made through `0x49e980`**, the unique and champion spawn path (callers `0x499880`, `0x499ba0`, and the Herald spawner `0x498810`). A champion made through `0x499880` has `1 | 4 | 8`. Pack mates get `1 | 4 | 8` as well (`0x49ab40` calls `0x49eed0`), and so do natural champions (`0x50a050` case 3). Super uniques get `1 | 2 | 8`.

**Ordinary monsters** (`0x493cc0`, reached from `0x492cf0`/`0x492d60`, i.e. `mspawn` and plain spawns) **carry no type bits**. **Minions** (`0x492b00`/`0x492bf0`, from `0x49ead0`) carry only `0x10`. Champions can carry an extra `0x20` (seen in game, #59).

A check therefore must test single bits: **champion: bit 4 set; unique: bit 8 set with bits 2 and 4 clear** (bit 2 excludes super uniques). Never test `type == 4` or `type == 8`.

The type flags are written **after monster init returns**, so a trace taken inside init shows 0.

### `0x499880`: the unique and champion creator

Signature as called by the cheat and by the debug spawner `0x401dd0`: `(game, room, 0, row, roll, x, y, 0, 0)`; the last five are stack arguments (`roll` u32, `x` u16, `y` u16, then two zeros). Steps:

1. `0x49e980` creates the monster at `(x, y)` (this sets 1 and 8).
2. If the level's unique data applies (`0x3af200`), mods from that data are added.
3. `0x49e160(game, unit, roll, n, n, mods)` with `n = difficulty + 1` (from `0x48ff40`): the champion roll. If `roll` is nonzero, it rolls `rand % 100` against a percentage read by `0x498e10(sel, 0)`. The first argument `sel` is the table-set selector byte at `game+0x106` (difficulty is `game+0x104`). The lookup is `0x4983c0(sel, 0)`, the same lookup used for unique-mod ids, so the chance is field `+0x1c` of **MonUMod row 0** (probably the `constants` column) and **does not depend on difficulty**. A roll under it a roll under it sets bit 4 with a champion mod (`0x38e710(unit, 4, 1)`). If it fails, or if `roll` is 0, it adds `n` random mods instead and the unit stays a plain unique. With `DAT_142aaf4a8` set, bit 4 is set in all those cases.
4. `0x499880` always calls `0x49ead0`; the bit-4 and `nominions` checks are inside it. With bit 4 clear and `nominions` 0 it spawns 3 to 6 minions with bit `0x10`.

The natural spawner `0x50a050` calls it with `roll` 0 (case 2) and spawns champion pack mates itself for its champion cases (`0x492cf0` then `0x49ab40`).

## Recipes

Tried in game (see the top of this document). Run in a town or open area with room east of the character, `debug_mode` on.

**Champion**, deterministic if the toggle state is known (add `cheat nominions 1` first for a clean single monster):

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

## Fallback: test-only `09-rules spawn` (not needed)

Phase 2 is not needed because the console recipes work in game. Kept as a record; nothing implemented:

- Command `09-rules spawn champion|unique <row>`, registered only when a test marker file exists (so players never get it). Runs on the game thread (console handler context, like the cheat handlers).
- It reproduces the `monster player unique:N` prelude and then calls D2R's own functions:

| Step | Function (RVA) | Call |
|---|---|---|
| player room | `0x34b440(unit)` returns the unit's room | `room = 0x34b440(player)` |
| free spot | `0x418d00` (the toolkit address list shows the same shape as `0x402f50`) | `(room, &pos{x+5, y}, 5, 0x100, &outRoom)`; fail: no room, return |
| unique, no roll | `0x499880` | `(game, outRoom, 0, row, 0, x, y, 0, 0)`: roll 0 gives bits `1 | 8` and 3 to 6 minions, never a champion |
| champion | `0x499880` with the champion toggle on, or `0x499880` with roll 1 while `*(u32*)(base + 0x2aaf4a8) = 1`, restoring the old value after the call | gives `1 | 4 | 8`; then spawn pack mates as the cheat does: `n = rand % 3 + 1` times `0x492b00(game, leader, row, mode, 4, flags | 0x100)` (mode 1, or 0xc with `dead`; the cheat adds 0x80 to the flags in the `+0x12fd == 1` case with `player`) then `0x49ab40(game, mate, 0x49a650(leader))` |
| read back | `0x38e870(unit, mask)` | bool per mask |

- Game pointer: handler argument 1. Both champion paths need `DAT_142aaf4ac` (`nominions`) to be 0 for the pack mates and for minions; the command can set `*(u32*)(base + 0x2aaf4ac) = 1` around the call to suppress them and restore it.
- Position arguments are 16-bit subtile coordinates; the cheat passes `(short)x` and `(short)y`.

Open items if phase 2 were ever wanted: confirm in game that `roll` 0 yields no champion with the toggle off (read from code only), and decide whether to write `0x2aaf4a8` directly or call the `champions` handler `0x411b70`. No 1.09d comparison was made.

## What was not done

- The cause of the three earlier failures is a reading of the code, not an isolated observation (the working sequence was confirmed in game afterwards).
- The meaning of bit 1 beyond "set with unique", and the writer of the extra champion bit `0x20`, are not identified. The `0x498e10` table is MonUMod row 0, field `+0x1c` (column name not confirmed).
- `0x3af200`, `0x49ac30` (the other caller of the champion roll) and the Herald path were not read.
- 1.09d `0x6fc63dc0` / `0x6fc64f10` were not opened; the D2R functions above are named by what the code does.
