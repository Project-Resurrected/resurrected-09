# Record offsets found at table load (#323)

A record offset (where `Drain` sits in a monstats record) is a fact about one D2R build. Instead of a fixed number per
build, the `offsets` part of 09-rules finds it after every table load and gives it to the parts. On a new build where
Blizzard moved a column, the part reads the new place. If the offset can't be told apart, the part stays off. It never
reads the wrong field.

Code: `plugin/09-rules/offset_calibration.{h,cpp}`, test `plugin/tests/offset_calibration_test.cpp`. The generic rule (`calib`: txt reader, sampling, build-cache decision) is the toolkit's `shared/plugin-common/src/calib.{h,cpp}`; 09 keeps only its own fields.

## How a field is found

After D2RLoader's `DataTablesLoaded` event, the part takes the loaded monstats rows from the loader's data table service
(bank Lod, else Rotw, else Classic). It reads the mod's own `monstats.txt` and `skills.txt` from the same table set
(`<mod>.mpq/data/global/excel/base/` for Lod and Classic, `excel/` for Rotw).

- **Rows.** Row *i* of the txt is record *i*. `Expansion` marker rows are skipped, as D2R skips them. A txt with
  another row count than the loaded table is not the loaded table, so nothing is sampled.
- **Samples.** Every row of the table is sampled. A cell is a sample when it holds a value. An empty cell, a name the
  lookup table lacks, or text in a number column is no sample, so the rule never depends on how D2R fills a default.
- **A field is a group of cells,** for example `Drain`, `Drain(N)` and `Drain(H)` at +0, +1 and +2. A candidate offset
  must hold every sample of every cell at once, so a match needs the whole group in place.
- **Width.** Each value must fit the field's width and kind (int16, uint8, a bit of a uint32 word), or the field is off
  (`does not fit`). Candidate offsets are multiples of the width, since the compiled records keep their fields aligned.
- **Exactly one.** Exactly one offset may match. With none or several, the field is off. This holds even on a build
  whose cache row has a value: if the table doesn't single out the offset, the data is not what we think.
- **No coincidence.** A field needs at least 16 informative rows: rows where a cell differs from that column's most
  common value. An all-zero or nearly constant column matches any run of zero bytes, so it is never sampled. With 16 or
  more rows that differ, another offset can only match by holding the same column, and then the exactly-one rule
  turns the field off.
- **The build cache.** Each field lists its verified offset per build (PE stamp). A found offset that differs from the
  build's cache row is off. A field that could not be sampled (no txt, a missing column, too few informative rows, rows
  differ) uses the build's cache row when there is one, and is off otherwise.

Fields with no txt to sample come from the loader instead: the record sizes are the table view's `rowSize`. The
DataTables slot holding the monstats pointer is the one slot in the data table blocks that holds the view's `rows`
pointer and, right after it, its `rowCount`.

Each field logs one line at every table load, for example:

```
offsets: MonDrain found at 0xf2 (714 rows, 159 informative), equals the build cache; 93847: 0xf2, same
offsets: 11 of 11 known
```

Until the first table load, and between a reload's start and its calibration, `offsets::Get(field)` is -1.

## Using a calibrated offset in a part

```cpp
#include "offset_calibration.h"
const int drain = offsets::Get(offsets::MonDrain);  // -1: not known
if (drain < 0) { /* do what D2R does: call the original, skip the 09 rule */ }
```

`leech.cpp` is the worked example. It falls back to D2R's own leech while `MonDrain` is unknown.

## Adding a calibrated offset

1. Add the name to `offsets::Field` in `offset_calibration.h`. A sampled field goes before `MonStatsSize`, and a
   loader field goes after it.
2. In `offset_calibration.cpp`, list its cells (`{"column", byte offset from the field start, bit}`). Take every column
   the field covers, all difficulties included: more cells make the match harder to fake. Give a name column its lookup
   key (the column of the other txt whose row number the record stores, as `MonSkills` uses `skills.txt`'s `skill`).
3. Add its cache row for every build already checked (`{stamp, offset}`).
4. Pick columns that are distinctive in the mod's data. The test prints the informative-row count of each field; under
   16, the field is never sampled (`too few informative rows`). Don't sample a column a part writes at run time (the
   `noRatio` bit, which `monster_level` sets on every record).
5. Run the test (below). Then run the game once and check the field's log line.

## A new D2R build

Run the game on it. Each field logs `found at 0x.. ... no cache row for this build; 93847: 0x.., same` (or `MOVED`).
Once the values are checked, add the build's cache rows. To test offline, put the word `offsetdump` in
`09-rules-off.txt`. The part then writes the loaded monstats rows to `offsets-monstats-<stamp>.bin` next to the plugin.
Point the test at it with `R09_MONSTATS_DUMP=<file>` (it is game data: never commit it).

## Tests

```
python merge/merge_109d.py
python -m modkit build <this repo>          (run in the toolkit; the test prefers out/ over generated/)
cmake --build plugin/build --config Release
R09_MONSTATS_DUMP=<file> plugin/build/Release/offset_calibration_tests.exe
```

The test covers four things. The rules: shift, ambiguity, alignment, width, too few samples, lookup, bits, and the
cache decision. 93847's layout built from the mod's txt, where every field equals today's fixed value. A shifted
`MonDrain`, which is found at its new offset and is off against 93847's cache. And, with a dump, a real compiled table.

## Inventory (what 09 reads, #323 step 1)

**Calibrated (11).** These are sampled from monstats.txt: `MonFlags` (uint32 at 0x3c, sampled on bits 7 primeevil, 11
lUndead, 12 hUndead, 13 demon), `MonLevel` 0xfc, `MonAiParams` 0x90, `MonSkills` 0x1c4, `MonDrain` 0xf2, `MonElMinD`
0x160 and `MonElMaxD` 0x172. These come from the loader: `MonStatsSize` 0x1fc, `TcSize` 0x150, `AffixSize` 0x8c and
`TablesMonStats` 0xf58 (its count at +8 is checked with it).

Only `leech.cpp` reads them through `offsets::Get` so far. The other readers still have their own constants:

| Field | Read by |
| --- | --- |
| `MonAiParams` | `ai_100_med1`, `ai_100_med2`, `ai_101_med`, `ai_101_small`, `ai_105`, `ai_107_small` |
| `MonSkills` | the same, plus `ai_106_med` and `ai_107_med` (in patch bytes, held by the expected-bytes check) |
| `MonFlags` | `monster_level` (noRatio), `tc_drop` (trace only) |
| `MonLevel`, `MonElMinD`, `MonElMaxD`, `MonStatsSize`, `TablesMonStats` | `monster_level` |
| `TcSize` | `tc_drop` |
| `AffixSize` | `item_req_trace` |

These files belong to the 3.4 slices (#310-#317). Each slice moves its file to `offsets::Get` when it converts it.

**Fixed, with a check.** These keep a fixed value and are valid on checked builds only (the image check today, the
toolkit's `RecordOffsets` row after the slices):

- `MonSkillModes` (Sk1mode-Sk8mode, uint8 at 0x1d4). The column holds monmode codes and monseq names
  (`seq_skeletonraise`), and the compiled number is not known for the names, so it can't be sampled.
- The `noRatio` bit (bit 2 of `MonFlags`). `monster_level` writes it, so it is not sampled. Its word is calibrated.
- The structure offsets: unit (`UnitType`, `UnitMode`, `UnitClassId`, `UnitIdField`, `UnitData`, the monster data's
  type flags +0x1a), game (`GameFrame`, `GameDifficulty`, `GameDataFlag`), player (`PlayerQuests`, `PlayerOwnPortal`), AI
  tick and AI control (`AiTick*`, state +0x44/+0x48/+0x4c), damage block (`DmgFlags`, the element fields, leech fields),
  curse parameters, the monster init block (`monster_hp`), the cow portal context, the stat-list row (`cold_mastery`),
  and the warlock class tree nodes. No table holds these, so they have no load-time sample.
- `DiffLifeDivisor` / `DiffManaDivisor` (difficultylevels record, `leech`) could be sampled from difficultylevels.txt,
  but that table has only 3 rows, far below the 16-row rule. They stay fixed.

The toolkit's shared offsets (`rvas_93847/offsets.h`) get the same split in the toolkit change.
