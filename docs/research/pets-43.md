# Pets and summons (issue #43)

Answers the research half of [#43](https://github.com/synpoox/resurrected-09/issues/43). Static read in Ghidra only; nothing was run in game. Where a link was not read to the bottom it says **not settled**. The Valkyrie's level, attack rating and defense are [#151](https://github.com/synpoox/resurrected-09/issues/151) and the per-skill summon rows in [deviations.md](../deviations.md) (Druid 226-246, Necromancer 70-94, Assassin sentries); they are not repeated here.

## Verdict

| Sub-rule from `classic-109d-vs-d2r.md` | Verdict |
|---|---|
| (a) Hidden random HP on Druid summons | **1.09d has it; the D2R code does not remove it.** Both builds roll a monster's life between HP min and max when the pet is spawned, and no Druid summon path in either build overwrites life with a fixed value. D2R 2.4's "no random HP" can therefore only be data (min equal to max in D2R's `monstats.txt` rows for the pets). I could not read that data. **Not settled**, and it needs one data read, not a code patch. |
| (b) Several summon types at once | **Mechanism differs, the 1.09d rule is hardcoded and is narrow.** 1.09d keeps up to 0x13 pet types per player and only the three wolf-family handlers cull each other (Spirit Wolf, Fenris, Grizzly: one of them at a time). Raven, the spirits, the vines and the Necromancer types coexist already. D2R replaces the hardcoded cull with a per-type `group` read from the pettype record: adding a pet kills the pets of every other type with the same group. Whether D2R's shipped groups let wolf, Fenris and Grizzly coexist is a data value I did not read. **Not settled**. |
| (c) Pets teleport to the player | **1.09d does it too. Not a D2R-only rule.** Both builds teleport a golem, skeleton or wolf-family pet to a spot next to its owner when it is further than 50 units away. The step is the same in the two builds (find a free spot near the owner, place the unit, go to mode 5). The only open point is which AI types and which wolf skill take the path in D2R. |

So of the three, the only one that needs a fix is possibly (a), and (b) possibly. (c) needs no change, and I recommend recording it as "same" in the table.

## Why each verdict

### (a) Random HP

1.09d. A spawned monster gets life in `0x6fc59710` as `min*256 + rand(0 .. (max-min)*256)` (the random call is `Ordinal_10918`), then the player-count percent from `0x6fc59e30` is added. Every pet is a normal monster spawn through `0x6fcee690` (which calls `0x6fc60c80`, then the pet-list add `0x6fc716d0`), so it gets this roll. The shipped `monstats.txt` (`Patch_D2.mpq`) has min below max on the Druid pets:

| Pet row | HP min | HP max |
|---|---|---|
| Druid Spirit Wolf | 30 | 41 |
| Druid Fenris | 49 | 65 |
| Druid Bear | 114 | 171 |
| Oak Sage / Heart of Wolverine / Spirit of Barbs | 28 / 64 / 100 | 32 / 72 / 113 |
| Druid Plague Poppy / Cycle of Life | 13 / 40 | 18 / 55 |

(The columns are the first of the three HP column groups; the Nightmare and Hell groups behave the same way.) The wolf and bear handlers (`0x6fcdf0d0`) then scale the already-rolled life by a percent, and the spirit and vine scalers (`0x6fcdf6d0`, `0x6fcdfd70`) build on it too. The Raven handler only sets stat `0x4a` to 0. So the hidden random part is the monster roll.

D2R. Monster init is `0x543120` -> `0x543e90`. It rolls whole points between the HP min and max (the range comes from `0x3a26c0`, a monstats lookup at the monster level) with the unit RNG `0x34a1e0`, applies the `+0x24` life percent, and multiplies by 0x100 into stats 6 and 7. The Druid summon functions (`0x575990` generic, `0x576f70` Raven, `0x575bc0` poppy / cycle / vine) and the post-create step `0x55fb50` (level, defense stat `0x1f`, attack rating stat `0x13`, see #151) and `0x55ef80` (skill-record stat lists) contain no write to the life stats. So the roll is not removed in code.

The D2R monstats rows are in CASC and I did not extract them. If D2R's rows have min equal to max the pets are fixed-life without any code difference; that would be how 2.4 "removed" it.

### (b) Several summon types

1.09d keeps the pets of a player in sets of `{list head, count, max}` (12 bytes each, 0x13 types) at player data `+0x93c`. Add is `0x6fc717b0`; when a type is full the oldest (head) goes through `0x6fc71280`. `0x6fc72240` finds a pet of a type, `0x6fc71130` removes one, `0x6fc70e50` sets the max of a type from the skill-level formulas (called per type in `0x6fc407c0`). The culls are in the handlers, and only when the owner is a player:

| Handler | Pet type made | Kills types |
|---|---|---|
| Spirit Wolf `0x6fcdefa0` | `0xb` | `0xf`, `0xc` |
| Fenris `0x6fcdf260` | `0xc` | `0xf`, `0xb` |
| Grizzly `0x6fcdf390` | `0xf` | `0xb`, `0xc` |
| Raven `0x6fcdeee0` | `0xa` | none |
| Oak Sage, Heart of Wolverine, Spirit of Barbs (`0x6fcdfd20`, `0x6fcdf830`, `0x6fcdf6a0` via `0x6fcdf6d0`) | `0xd` (one shared type) | the type's own max only |
| Plague Poppy, Cycle of Life, Vines (`0x6fcdfd50`, `0x6fcdfe80`, `0x6fcdfea0` via `0x6fcdfd70`) | `0xe` (one shared type) | the type's own max only |

So in 1.09d a Druid can hold a Raven set, one wolf-family animal, one spirit and one vine kind at once, and a Necromancer's types are separate (`0x6fc71ca0` table `0x6fd0bc74`: skills 70, 80, 95 -> types 4, 5, 6).

D2R. The add is `0x4feb00`, a thunk to `0x501550`. It reads the pettype record of the new type (`FUN_14013a4f0`) and its group (`short` at `+0xc`); for every other type whose group equals it, it removes all existing pets of that type (`FUN_1404ff1a0` / `FUN_1404ffd30`), then adds through `0x501830`. The Druid summons go through the generic `0x575990` with the pet type from `0x433800` (-> `0x3b02d0`), so there are no per-skill cull lists any more: the group in `pettype.txt` replaces them.

That is the whole difference in code. What the 2.4 behaviour actually is (wolf with bear with Fenris at once) is whether D2R's `pettype.txt` gives those three different groups. I did not extract the file. **Not settled.**

### (c) Teleport to the owner

1.09d. Two paths:
- The shared follow routine `0x6fcc0050` (called by the golem / skeleton AI `0x6fcbf6c0`, and by the wolf AI) picks a follow mode from the distance: `3` if the distance is more than `0x32` (50), else `1`, `2` or `4`. It then calls `0x6fcbf910`, whose case 3 looks up a spot near the owner (`0x6fc5de70`, with `0x16b`), places the pet there (`0x6fcadeb0`), sets the unit flag `0x10000` and goes to mode 5.
- The spirit wolf AI (`0x6fccfd00`, only for monster class `0x1a4`) also casts skill `0x124` (292, "Teleport 2" in `skills.txt`) at the owner's position when the distance is more than 50. Other wolf classes go to `0x6fcd00a0`, which I did not read.

D2R. Pet AI `0x5c1080` (the NecroPet AI `0x5c1400` dispatches to `0x5c1080` or `0x5c1b20`) calls `0x5bc940(game, owner, pet, 3, ...)` when the distance (`0x596720`) is more than `0x32`. Case 3 of that function calls `0x596d40`, which finds a spot next to the owner (`0x509cc0` / `0x38dfb0`), places the unit (`0x491ca0`), and goes to mode 5 (`0x4a6d10(.., 5)`). The wolf AI `0x5ca070` casts the monstats skill slot (`+0x1c4`) at the owner when the distance (`0x324fc0`) is more than `0x32`, for every wolf, where 1.09d does it for class `0x1a4` only.

Same threshold, same placement step, same end mode. I read both case-3 bodies. Which unit the two distance functions count in was not compared (both use 50); it reads as a tile or subtile value in both.

## 1.09d vs D2R

| Link | D2R 3.3 build 93847 | 1.09d |
|---|---|---|
| Pet spawn | `0x492cf0`, creator `0x4350e0`, add `0x4feb00` -> `0x501550` | `0x6fc60c80`, creator `0x6fcee690`, add `0x6fc716d0` / `0x6fc717b0` |
| Life roll | `0x543e90` (whole points, unit RNG `0x34a1e0`) | `0x6fc59710` (1/256 points, `Ordinal_10918`) |
| Druid summon code | generic `0x575990`, Raven `0x576f70`, vines `0x575bc0` | per-skill handlers, table above |
| Pet type of a skill | `0x433800` -> `0x3b02d0` | `Ordinal_10950` (skill record) |
| Level, defense, attack rating after create | `0x55fb50` (MonLvl, see #151) | scalers `0x6fcdf0d0`, `0x6fcdf6d0`, `0x6fcdfd70` |
| One-of-a-family rule | pettype `group` (`+0xc`), loop in `0x501550` | hardcoded culls in the three wolf handlers |
| Per-type max | `0x501830` and the pettype record | `0x6fc70e50`, skill-level formulas via `0x6fc407c0` |
| Follow / teleport | `0x5c1080` -> `0x5bc940` case 3 -> `0x596d40` | `0x6fcc0050` -> `0x6fcbf910` case 3 -> `0x6fcadeb0` |
| Teleport threshold | distance more than `0x32` | distance more than `0x32` |
| Wolf teleport | monstats skill slot `+0x1c4`, in `0x5ca070` | skill `0x124`, class `0x1a4` only, in `0x6fccfd00` |

D2RCore.dll (`6ab37824`): I searched the file for the RVAs `0x575990`, `0x576f70`, `0x575bc0`, `0x5bc940`, `0x596d40`, `0x5c1080`, `0x5ca070`, `0x543e90`, `0x55fb50` and `0x501550` as 32-bit values. Only two hits turned up, and neither is a record in the 24-byte-stride table: `0x543e90` appears once as a lone pointer in `.data` (file offset `0x706d10`, zero-filled around it), and `0x501550` appears at `0x73afd8` in a run of consecutive function-range starts. None of the pet functions has a record there, so D2RCore adds nothing for this issue.

## Build plan

| Part | Owner | What |
|---|---|---|
| (c) | none | Record as "same". No change. |
| (a) | data op (`patches/`, `set` on D2R's `monstats.txt`) | After the data read below: if D2R's pet rows have min equal to max, set the Druid pet rows (Spirit Wolf, Fenris, Bear, the three spirits, poppy, cycle, vine) to the 1.09d min and max, per difficulty, as in the table above. No plugin code, since the roll is the same function. |
| (b) | data op (`patches/`, `set` on D2R's `pettype.txt`) | After the data read: if D2R gives wolf, Fenris and Grizzly different groups, give them one shared group to match the 1.09d cull; keep the Raven, spirit and vine groups as they are. The plugin only needs to run if D2R's pettype table has no group value for a pet type that 1.09d culls. |
| Per-type caps | out of scope | 1.09d derives caps from skill-level formulas, D2R from the pettype record; this overlaps the summon rows in deviations.md (owner decision #53). |

## Not settled

1. **D2R `monstats.txt` HP columns for the Druid pets.** Needed for (a). It is a data read, not code.
2. **D2R `pettype.txt` group and max columns.** Needed for (b). I did not extract CASC. I also did not read `0x501830` (what it does when a type's own max is reached).
3. **Dire wolf and Grizzly AI in 1.09d.** `0x6fccfd00` only handles class `0x1a4`; the rest go to `0x6fcd00a0`, which I did not read. They get the shared mode-3 path through `0x6fcc0050` if they use it, but I did not confirm it.
4. **D2R wolf skill slot content.** Which skill sits in monstats skill slot 1 (`+0x1c4`) of the wolf rows is data. If it is not a teleport, D2R wolves only reach the owner through the `0x5bc940` path.
5. **Necromancer absolute-HP setters** (`0x6fce9c50`, `0x6fce9240`) were not read, so I do not say whether the Necromancer pets are deterministic in 1.09d. The claim in (a) is for the Druid pets only.
6. **Distance units** of `0x596720` / `0x324fc0` against 1.09d's `Ordinal_10397` (inferred).

## Runtime test (written, not run)

Needs one D2R install with the mod and one Druid at level 30 or higher with Summon Spirit Wolf, Summon Fenris, Summon Grizzly, Raven, Oak Sage and Vines.

1. (a) Summon five Spirit Wolves in a row (unsummon each time, or use five games) and read each one's life from the unit info or the debug overlay. If the five values differ, the roll is live; if they are identical the data has min equal to max. Repeat with Grizzly. Compare with 1.09d's range in the table.
2. (b) Summon Spirit Wolf, then Fenris, then Grizzly, and after each one count the pets. In 1.09d only the newest of the three remains. Then add a Raven, an Oak Sage and a Vine and confirm those stay. Note which of the three D2R keeps.
3. (c) Summon a Spirit Wolf and a Grizzly in turn, walk away across a screen (more than 50 units) with the pet held behind a wall or on the other side of a river, and note whether it appears next to you. Do the same with a Clay Golem. Record where it appears and whether a cast effect plays.

Record which of items 1 to 6 each step answered in the PR that applies the fix.
