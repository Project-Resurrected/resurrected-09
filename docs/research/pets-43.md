# Pets and summons (issue #43)

Answers the research half of [#43](https://github.com/Project-Resurrected/resurrected-09/issues/43). Static read in Ghidra only; nothing was run in game. Where a link was not read to the bottom it says **not settled**. The Valkyrie's level, attack rating and defense are [#151](https://github.com/Project-Resurrected/resurrected-09/issues/151) and the per-skill summon rows in [differences.md](../differences.md) (Druid 226-246, Necromancer 70-94, Assassin sentries); they are not repeated here.

## Verdict

| Sub-rule from `classic-109d-vs-d2r.md` | Verdict |
|---|---|
| (a) Hidden random HP on Druid summons | **Settled: the merged build already has it, no change needed.** Both builds roll a pet's life between HP min and max at spawn, and no Druid summon path overwrites life. D2R's shipped `monstats.txt` has min equal to max on every Druid pet row (that is the 2.4 "removal": data, not code), but the merge writes 1.09d's absolute values into `monstats`, so in the merged build the pet rows have min below max again, the same numbers as 1.09d (table below). The Necromancer golems and skeleton are fixed life in both D2R and 1.09d, so nothing to restore there. |
| (b) Several summon types at once | **Settled: it differs, and the merged build is more permissive than 1.09d.** 1.09d has no `pettype.txt`; its only exclusion is hardcoded in the three wolf-family handlers (Spirit Wolf, Fenris, Grizzly: one of them at a time). D2R replaces it with the `group` column of `pettype.txt`, and D2R's `group` is blank on every row, so nothing is culled: all three can be out together. The merge leaves `pettype.txt` as D2R's, so the merged build lets them coexist. Fix: a data patch giving the three rows one group (below). Every other combination already matches 1.09d. |
| (c) Pets teleport to the player | **Settled: same in both builds, not a D2R-only rule.** Both teleport a golem, skeleton or wolf-family pet to a spot next to its owner when it is further than 50 units away: same threshold, same placement step, same end mode. No change. |

So only (b) needs a change, and it is data only. (a) and (c) need none; record both as "same" in the comparison table.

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

D2R's shipped rows (`monstats.txt`, build 93847, `excel/`; columns `minHP`, `maxHP`, `MinHP(N)`, `MaxHP(N)`, `MinHP(H)`, `MaxHP(H)`) against the merged build (`merge/merge_109d.py` run against that data; `merge/README.md` says `monstats` hit points stay 1.09d's absolute values):

| Pet row | D2R shipped (min-max; Normal, Nightmare and Hell all equal unless shown) | Merged build and 1.09d (Normal / Nightmare / Hell) |
|---|---|---|
| spiritwolf | 130-130 | 30-41 / 45-62 / 60-82 |
| fenris | 216-216 | 49-65 / 74-98 / 98-130 |
| druidbear | 750-750 / 650-650 / 650-650 | 114-171 / 171-257 / 228-342 |
| druidhawk (Raven) | 26-26 | 10-16 / 15-24 / 20-32 |
| oaksage | 60-60 | 28-32 / 42-48 / 56-64 |
| heartofwolverine | 136-136 | 64-72 / 96-108 / 128-144 |
| spiritofbarbs | 213-213 | 100-113 / 150-170 / 200-226 |
| plaguepoppy | 50-50 | 13-18 / 20-27 / 26-36 |
| cycleoflife | 95-95 | 40-55 / 60-83 / 80-110 |
| vinecreature | 165-165 | 69-96 / 104-144 / 138-192 |
| valkyrie (contrast; stats are #151) | 400-480 | 275-330 / 538-645 / 888-1065 |
| claygolem, bloodgolem, irongolem, firegolem | 100, 201, 306, 313 (Nightmare 175, 388, 595, 613; Hell 275, 637, 980, 1013), min equal to max | identical to D2R's, and to 1.09d's |
| necroskeleton | 21-21 / 30-30 / 42-42 | identical |

The Druid pet rows in the merged build equal the 1.09d rows quoted above, difficulty by difficulty. D2R's shipped rows have min equal to max, so the random part exists only in the merged build, and only because the merge keeps 1.09d's columns. The 09-rules `monlevel` part sets the monstats noRatio flag on summon classes too (differences.md, "Monster level in Nightmare and Hell"), so D2R reads these as 1.09d absolute values and the unchanged roll in `0x543e90` produces the spread. D2R rolls whole points against 1/256 in 1.09d; the mean is the same (differences.md, "whole-point life rolls", already `not yet`). The Raven's 1.09d values are those of the `Druid Hawk` row. The golem and skeleton rows are fixed in both, so the Necromancer needs nothing. Skeleton mage was not looked up.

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

That is the whole difference in code. The data: 1.09d has no `pettype.txt` (none in `Patch_D2.mpq`, `d2exp.mpq` or `d2data.mpq`), so the merge leaves D2R's table alone (the merged `pettype.txt` is byte-identical to D2R's `excel/` copy). D2R's `pettype.txt` has 22 rows and the `group` column is blank on every one of them. `pettype.bin` (200 bytes a row; group is the short at `+0xc` that `0x501550` reads) is zero there on every row. `0x501550` only culls when the new type's group is above 0, so nothing is culled, and `spiritwolf`, `fenris` and `grizzly` (three separate rows) can all be out together. Caps: `basemax` is 0 on every pet row except `single` and `hireable` (1), so the cap comes from the skill, as in 1.09d. `0x501830` stores the cap in the player's set entry (`+0xc`) and, when it is lowered, calls the trim `0x501ac0` for a type other than 7; I did not read the trim body.

The culls of 1.09d against D2R, exactly:

| Combination | 1.09d | D2R as shipped and merged |
|---|---|---|
| Spirit Wolf with Fenris | each kills the other | both stay |
| Spirit Wolf with Grizzly | each kills the other | both stay |
| Fenris with Grizzly | each kills the other | both stay |
| Raven with any of them | stays | stays |
| Oak Sage / Heart / Barbs with any other | stays; the three share one type (13) | same (one `totem` row) |
| Poppy / Cycle / Vines with any other | stays; the three share one type (14) | same (one `vine` row) |
| Necromancer types with the Druid's | stay | stay |

Those three rows are the whole difference. A shared group makes adding one of the three remove the pets of the other two types, which is what the 1.09d handlers do right after creating the new pet.

### (c) Teleport to the owner

1.09d. Two paths:
- The shared follow routine `0x6fcc0050` (called by the golem / skeleton AI `0x6fcbf6c0`, and by the wolf AI) picks a follow mode from the distance: `3` if the distance is more than `0x32` (50), else `1`, `2` or `4`. It then calls `0x6fcbf910`, whose case 3 looks up a spot near the owner (`0x6fc5de70`, with `0x16b`), places the pet there (`0x6fcadeb0`), sets the unit flag `0x10000` and goes to mode 5.
- The spirit wolf AI (`0x6fccfd00`, only for monster class `0x1a4`) also casts skill `0x124` (292, "Teleport 2" in `skills.txt`) at the owner's position when the distance is more than 50. Other wolf classes go to `0x6fcd00a0`, which I did not read.

D2R. Pet AI `0x5c1080` (the NecroPet AI `0x5c1400` dispatches to `0x5c1080` or `0x5c1b20`) calls `0x5bc940(game, owner, pet, 3, ...)` when the distance (`0x596720`) is more than `0x32`. Case 3 of that function calls `0x596d40`, which finds a spot next to the owner (`0x509cc0` / `0x38dfb0`), places the unit (`0x491ca0`), and goes to mode 5 (`0x4a6d10(.., 5)`). The DruidWolf AI `0x5ca610` sends only class `0x1a4` to `0x5ca070`, which casts monstats Skill1 (`+0x1c4`) at the owner when the distance (`0x324fc0`) is more than `0x32`; every other wolf goes to `0x5c99b0`, which casts Skill2 (`+0x1c6`) at the owner past the same distance and goes to mode 10. That is the same split as 1.09d (`0x6fccfd00` for class `0x1a4`, `0x6fcd00a0` for the rest). Spiritwolf has Skill1 = `Teleport 2` and fenris has Skill2 = `Teleport 2`, in D2R and the merged build.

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
| Wolf teleport | class `0x1a4` only to `0x5ca070`, which casts monstats Skill1 (`+0x1c4`); other wolves to `0x5c99b0`, Skill2 (`+0x1c6`) | class `0x1a4` only to `0x6fccfd00`, skill `0x124`; other wolves to `0x6fcd00a0`, same cast-at-owner past 50 |

D2RCore.dll (`6ab37824`): I searched the file for the RVAs `0x575990`, `0x576f70`, `0x575bc0`, `0x5bc940`, `0x596d40`, `0x5c1080`, `0x5ca070`, `0x543e90`, `0x55fb50` and `0x501550` as 32-bit values. Only two hits turned up, and neither is a record in the 24-byte-stride table: `0x543e90` appears once as a lone pointer in `.data` (file offset `0x706d10`, zero-filled around it), and `0x501550` appears at `0x73afd8` in a run of consecutive function-range starts. None of the pet functions has a record there, so D2RCore adds nothing for this issue.

## Build plan

| Part | Owner | What |
|---|---|---|
| (c) | none | Record as "same". No change. |
| (a) | none | The merged build already has min below max on every Druid pet row (table in (a)). No patch, no plugin. |
| (b) | `patches/` data op (a new file, e.g. `patches/43-pet-groups.json`) | Three `set` ops on `pettype`, key = the `pet type` column (the first column), one group value on the three wolf-family rows. See the JSON below. Applies to both banks like the other patches. No plugin code. |
| Per-type caps | out of scope | 1.09d derives caps from skill-level formulas, D2R from the pettype record; this overlaps the summon rows in differences.md (owner decision #53). |

The patch, in the repo's patch shape (see `patches/47-town-portal-quest-gates.json`):

```json
{
 "about": "#43: 1.09d keeps one of Spirit Wolf, Fenris and Grizzly. D2R pettype.txt has no group on any row, so all three coexist; a shared group makes adding one remove the other two (D2R 0x501550).",
 "ops": [
  {"op": "set", "table": "pettype", "key": "spiritwolf", "set": {"group": 1}},
  {"op": "set", "table": "pettype", "key": "fenris", "set": {"group": 1}},
  {"op": "set", "table": "pettype", "key": "grizzly", "set": {"group": 1}}
 ]
}
```

Add gate rows under `## Tables` in `docs/differences.md` (`pettype.spiritwolf.group`, `pettype.fenris.group`, `pettype.grizzly.group`: 1.09d has no table, the merged value is 1) so the table-diff gate's patch pass accepts them. I did not run the gate or the build. The compile of the txt `group` column into the bin short at `+0xc` was not checked, so the first game check below is the proof.

## Not settled

1. **The trim at a cap** (`0x501ac0`, from `0x501830`) is unread, so whether D2R removes the oldest pet on a full set, as 1.09d's `0x6fc71280` does, is unconfirmed. It does not change the verdicts.
2. **The `warp` column of `pettype.txt`** is 1 on every Druid and Necromancer summon type (and on `single`, `valkyrie`, `invis`, `demon`), blank on `dopplezon`, the traps and `hydra`; in `pettype.bin` it is bit 0 of the flags word at `+4`. I did not trace its reader. The follow path I read (`0x5c1080` -> `0x5bc940` -> `0x596d40`) does not test the pet type, so the teleport verdict does not depend on it.
3. **Closed by the review of #174:** the other wolves go to `0x6fcd00a0`, which casts at the owner past `0x32` and goes to mode 10, the same split as D2R's `0x5c99b0`.
4. **Closed by the review of #174:** spiritwolf has Skill1 = `Teleport 2` and fenris has Skill2 = `Teleport 2`, in D2R and the merged `monstats.txt`.
5. **Skeleton mage and the Necromancer HP setters** (`0x6fce9c50`, `0x6fce9240`) not read; (a) is for the golem and skeleton rows and the Druid pets.
6. **Distance units** of D2R's `0x596720` and `0x324fc0` against 1.09d's distance ordinal (inferred): both compare with 50.

## Runtime test (written, not run)

Needs one D2R install with the mod and one Druid at level 30 or higher with Summon Spirit Wolf, Summon Fenris, Summon Grizzly, Raven, Oak Sage and Vines.

1. (a) Summon a Spirit Wolf in five fresh games and read its life each time. In the merged build the values should differ. The life also scales with the skill level, so compare at skill level 1 against the Normal row (30-41) or compare the ratios. Same for Grizzly.
2. (b) Before the patch: summon Spirit Wolf, then Fenris, then Grizzly; expect all three. After the patch: expect only the last one summoned. Then add a Raven, an Oak Sage and a Vine; those must stay. This also proves the txt `group` reaches the bin.
3. (c) Summon a Spirit Wolf and a Grizzly in turn, run across a screen (more than 50 units) with the pet held behind a wall, and note whether it appears next to you. Same with a Clay Golem.
