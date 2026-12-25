# merge/

1.09d's tables first become 1.13c-shaped ones, then merge onto D2R's. The first step is d2rAI-toolkit's
[`shared/classic_import`](https://github.com/Project-Resurrected/d2rAI-toolkit/blob/main/shared/classic_import): `gen_109d_map.py` reads the installs and builds the column map (GLOSSARY.md),
`from_109d.py` converts with it, and `data/109d-ai-slot-map.tsv` says where D2R reads each AI parameter. A wrong map, converter
rule or slot is fixed there; `toolkit.version` then moves to that commit. `installs.py` finds the toolkit and the installs.

## 1.13c-shaped tables

- A blank cell in the 1.13c-shaped table is a value: on a row the merge pairs with a D2R row it overwrites D2R's cell (`setitems.invtransform` goes blank on 113 rows; the 79 uniques and 63 runewords 1.09d lists by name only end fully blank, listed as `blank` in `placeholders-109d.tsv`). Only columns 1.09d has no cell for (D2R-only columns) keep D2R's value, and rows with no 1.09d row stay as disabled placeholders.
- References by row number become the referenced row's name: monsters by 1.13c `Id` and missiles by 1.13c name, both paired by record position.
- Where several 1.09d values share one 1.13c value (`skills.anim`/`monanim`, `monstats.Skill1Seq-5Seq`), or 1.09d holds a value 1.13c has no cell for (an `M` slot past `Mtot`, a missile number past the last missile), the 1.09d value also goes to a `*... 1.09d` comment column. The game skips `*` columns.
- A name 1.09d repeats in one header (`armor` `mindam`/`maxdam`, `automap` `Type2`, `chartemplate` `SkillName` x9) is one map entry, and the stage reads only its first copy. 1.13c repeats the same names in the same places, so every later copy is written as another copy of its target, after the column it follows in 1.09d.
- 1.09d `montype` moves wholly into `monstats2`, so no `montype.txt` is written (1.13c's `montype` is an unrelated table).
- `monstats.BaseId` is an index into 1.09d's AI table, not a monstats row (#93). The toolkit's `data/109d-monster-ai.tsv` pairs each value with D2R's AI. The converted row gets that `AI`; `BaseId` is not written, so D2R's stays, and the 1.09d value goes to `*BaseId 1.09d`.
- AI parameters follow the AI slot map: an AI it names takes each listed `aip` slot from a 1.09d `AIParam`, a constant or a difficulty formula, or keeps 1.13c's cell. Any other slot, and every AI it does not name, is the plain copy `AIParamN` -> `aipN`, `aipN(N)`, `aipN(H)`; slots past `aip5` keep 1.13c's cell. A line whose source says "needs engine code in the mod" relies on 09-rules (`plugin/09-rules/ai_*.cpp`).
- `monstats` hit points, defense, experience, damage and to-hit stay 1.09d's absolute values. D2R reads them as percents until 09-rules' monster-init hook ([#59](https://github.com/Project-Resurrected/resurrected-09/issues/59)) applies them.

The toolkit's tests (`tests/test_classic_import_109d.py`) turn the 1.13c-shaped tables back into 1.09d's layout and check that every column the map keeps comes back.

## Sources

Both installs are read from the `d2-patches` folder: `D2_PATCHES`, else the one beside the toolkit.

- **1.09d:** `d2-patches/LoD/1.09d`, the reference install, read as the game does: `Patch_D2.mpq`, then `d2exp.mpq`, then `d2data.mpq`. Every archive is checked against its SHA-256 in d2rAI-toolkit's `shared/classic_import/baselines/109d.json`. `09-baseline.json` holds only the two files that differ from that stock list (`Game.exe`, `Game.exe.stock`).
- **1.13c:** `d2-patches/LoD/1.13c/Patch_D2.mpq` (SHA-256 pinned in the toolkit's `gen_109d_map.py`) over 1.09d's `d2exp.mpq` and `d2data.mpq`. 1.13c ships only the patch. Its base MPQs are byte-identical to 1.09d's.
- **Reader:** d2rAI-toolkit's `shared/classic_import/gen_109d_map.py` (`extract`), found by the toolkit finder (`D2R_TOOLKIT`, else the `d2rAI-toolkit` beside the project or a parent folder, worktrees included) and checked against `toolkit.version`.

## 1.13c's automagic, rareprefix and raresuffix

No Blizzard patch from 1.10 to 1.14d ships these three `.txt` files. Every patch ships the same `.bin` (`automagic` record 132 to 144 bytes, the rare affixes 60 to 72). The 1.13c game reads the `.bin`, so the `.bin` is 1.13c's data. Each 1.13c record is the 1.09d record with the item-type slots (`itype1-7` plus the etypes) widened from bytes to words, an empty slot (0xFF) becoming 0xFFFF and `automagic` gaining one alignment byte. Every other byte is the same, in every row. So 1.13c's `.bin` was compiled from the data in 1.09d's `d2exp.mpq` `.txt`, and the map uses that file as 1.13c's `.txt` for these tables. The toolkit's `extract` checks this on every run and stops if it ever stops holding. Limit: a `.bin` has no header, so this proves the data of every column the game reads, not the header names or columns the compiler skips (comments, `*eol`). 1.13c's `automagic` had no `etype4`/`etype5` column: a blank etype cell compiles to 0, as `etype1-3` show, and those two slots hold 0xFFFF.

PD2's and D2R's copies are not 1.13c's. PD2's `automagic` has 58 rows to 1.13c's 36. Both add `etype4`/`etype5`, which 1.13c's `automagic.bin` leaves unset (0xFFFF) in every row, and D2R drops `add`/`multiply`/`divide`.

## The 1.09d merge onto D2R (#56)

`merge_109d.py` merges the 1.13c-shaped 1.09d tables onto D2R's through the rename map and writes the same files to `excel/base/` and `excel/` under `generated/data/global/` (gitignored; modkit's build layers it onto D2R). `ids-*.tsv` are the id lists of the tables D2R numbers by position (seeded once with `--seed-ids`). `placeholders-109d.tsv` is generated: every D2R row with no 1.09d counterpart (`placeholder`), every convenience row kept enabled (`kept`) and every treasure class slot blanked because it named a placeholder item (`cut`). `docs/differences.md` links it.

```
python merge/merge_109d.py            # merge, write generated/data and the placeholders list
python -m unittest discover -s merge  # the real-merge tests merge into a temp folder unless MERGE_109D_OUT is set
modkit build .                        # then slot_install.py and tests/game/merge_checks.py (game_checks.py --config <testing config> run merge --slot N)
```

The merge reads D2R build 95032 (3.4) from `95032` in `MODKIT_CACHE` (else the toolkit's `d2r-data`) and stops when it is missing (`modkit fetch` on a 3.4 slot). A column D2R has and 1.09d lacks keeps D2R's value on a merged row, except the gameplay ones: on every row paired with a 1.09d row in `uniqueitems`, `setitems` and `runes`, the D2R-only property slots (`prop11`-`prop12` with their `par`, `min`, `max`) and `firstLadderSeason`/`lastLadderSeason` are blank, so 1.09d's items play and drop as in 1.09d (`D2R_GAMEPLAY_COLS` in `merge_109d.py`, `GAMEPLAY_COLS` in the gate). D2R-only rows keep D2R's cells.

## The table-diff gate (#57)

```
python merge/table_gate.py                          # merges once into a temp folder, then gates it
python merge/table_gate.py --out <merge output>     # or MERGE_109D_OUT: gate a merge you already have
python merge/table_gate.py --built <excel folder>   # also gate a modkit build you already have (below)
```

`table_gate.py` lives here, not in a new folder, because it reads the merge's own pieces (`source_tables`, the id lists, `ROWS`, `placeholders-109d.tsv`) and `python -m unittest discover -s merge` already runs its tests (`test_table_gate.py`). It compares every table of the 1.13c-shaped 1.09d set with the merged one, row by row and column by column, with d2rAI-toolkit's gate (`shared/classic_import/diff.py`, at the commit in `toolkit.version`). It passes (exit 0) only when every difference is a placeholder row or a Gate pattern on a line of `docs/differences.md` (its Gate column; the `### Table-diff gate` rows under `## Tables`). A failure (exit 1) lists each open difference as `table.row.column` with the 1.09d value and the merged one, and also reports:

- a merged row the placeholders list does not name, or a listed placeholder that is not there (`table.*.+rows`);
- `excel/` and `excel/base/` holding different bytes for a table (`table.*.*`);
- a committed `placeholders-109d.tsv` that differs from the one a fresh merge writes (only when the command merges itself).

Exit 2 means the 1.09d install is not the baseline above (a file missing, or a SHA-256 that differs, over every archive and binary it lists); nothing is merged or compared. `--install` names another folder to check, `--tables a,b` narrows the tables, `--report <file>` also writes the markdown report.

A new difference is either a bug in the merge or a difference to list: add a row with its Gate pattern under `## Tables` in `docs/differences.md`. The merge's recodes (monster element modes and types, skill `range` and `passive`, missile `EType`, `A2mv`, `Encode`, property codes in unique and set items, `itemratio` `*Min`) carry no pattern: the gate states each expected value in `expected_values` and a wrong value fails. `[*]` in a pattern matches only a literal `*`, so `table.[*].column` names a dropped column and `table.row.[*]` a missing row without hiding changed cells; the gate refuses `table.*.*` on any gameplay table. Keep every pattern as narrow as the cause.

**The patches (#144).** The build applies `patches/` after the merge, so the gate has a second pass over the tables the patches leave: every cell that differs from the merge output must match a Gate pattern on `docs/differences.md` (the same `table.row.column` patterns, rows named by their first column), else the gate fails with it. `--built` names the modkit build output's excel folder (the one holding `base/`, e.g. `<slot mod folder>/Resurrected09.mpq/data/global/excel`) and compares it as it stands, so a build you already ran is not repeated. Without it the pass runs the patches' table ops (`set`, `add_row`, `clone_row`, `delete_row`) on a copy of the merge output with modkit's own `op_*` functions (`modkit.project`, imported read-only from the toolkit through a stub holding `banks()` and `table()`), so `where` case, `Expansion` rows, formula, bool and None values, bare-list patches and errors are modkit's. Only an allow-list of ops known to touch no table is skipped (`string`, `layout`, `sprite`, `panel`, `copy`, `json`, `missile_hd`, `item_hd`, `hd_sequence`), except a `copy` or `layout` op that writes `data/global/excel/*.txt` (the build writes it after the tables, so it replaces that table); every other op, the `skill` op (it edits `skills`, `skilldesc`, `missiles` and `states`) among them, stops the gate unless you pass `--built`. The pass takes modkit's op semantics from the toolkit it finds, so it is exact only at `toolkit.version`; at another commit the finder only warns on stderr. A table in the merge output but missing from `--built` is an open difference (`table.*.+table`).

**Weapon damage.** Srvstfunc 7, 29 and 35 multiply weapon damage by the raw `SrcDam` cell, so on the same tables a skill that uses one with a blank or 0 `SrcDam` fails the gate, whatever the differences list says (`RAW_SRCDAM_STARTS`).

**The excel JSON files (#160).** The second pass also compares every `data/hd/global/excel/*.json` file a patch touches (patch 24's `desecratedzones.json`), value by value, against the merge output's file, else D2R's (a `modkit build` puts it in the cache, or `modkit fetch --prefix` with the file's name, `MODKIT_GAME` naming the 3.4 install). A changed value is named `file.key.key...` (list items by index) and needs a Gate pattern like any cell; a removed or added key (`….-key`, `….+key`) and another list length (`….+len`) need their own. Without `--built` the patches' `json` ops run through modkit's `op_json` on a copy, and a `copy` or `layout` op that writes such a file stops the gate; with `--built` the file is read from the `hd/global/excel` folder beside the build's `global/excel`. `item_hd` and `missile_hd` change only HD art files, no gameplay, so they are not compared.

The toolkit's gate walks only the columns the column map takes from 1.09d, so `check_d2r_kept` covers the rest (#119):

- **Columns 1.09d has no column for** (953 non-`*` columns in 30 merged tables: `skills` `srvdofunc`/`passivestat*`/`calc*`, `missiles` `pSrvHitFunc`/`SubMissile*`, `monstats` `AI`/`minion*`/`Drain`, `itemstatcost` `Save Bits`/`op base`, `levels` `NumMon`/`mon11-25`, `hireling`, ...): on a row D2R also has, the cell is D2R's; on a row only 1.09d has, it is blank, except `namestr` on an appended `weapons`/`armor`/`misc` row, which is the row's code as on every D2R item row (the gate states that value itself). `armor.nec` takes seven more from D2R's `neg` row (`APPENDED_CELLS`), listed in `docs/differences.md` ([#124](https://github.com/Project-Resurrected/resurrected-09/issues/124)). `*` columns are comments the game skips.
- **The merge's deliberate writes** in those columns are stated in the gate, written independently of `merge_109d.py` (so the gate checks the merge, not a copy of it): the synergy columns blank, a term that reads another skill's `.blvl` replaced by 0, `ExpRatio` by 1.09d's penalty (1024 up to level 75, then 512, 341, 256, 205), 1 and 2 more unique packs in Nightmare and Hell, hireling `resurrectcostdivisor` 1, `Drain` from 1.09d's `CanStealFrom`, the gamble odds 8000/10/1, item events blank on the D2R-only stats, and each placeholder row's disable flag. The gate also states the monsters of 1.09d's Act 5 areas and superuniques by name (`EXPANSION_AREAS`, `EXPANSION_SUPERUNIQUES`), because 1.09d numbers those from an expansion base (436, added by its loader) that `expansion_ids` in `merge_109d.py` resolves ([#376](https://github.com/Project-Resurrected/resurrected-09/issues/376)).
- **The owner-in-town missile cells** (#49): `SrcTown` / `CltSrcTown` are blank on the missiles `ABSENTEE_CELLS` names.
- **Placeholder rows:** the flag that disables each listed placeholder row (`complete`, `spawnable`, `disabled`, `enabled`) holds the stated value, and the kept Token recipe is on.
- **Tables the merge writes as D2R's own** (the presentation tables, `properties` with its `set`/`val` columns, every table 1.09d lacks): every cell is D2R's.
- **The collapsed `itemstatcost` item-event stats** hold D2R's cells throughout.
- **The skill cells the merge writes on purpose** (`SKILL_CELLS`: Energy Shield's `calc1`/`calc2`, the Valkyrie's per-level formulas, with `DESC_CELLS` for the Energy Shield tooltip) and the `skilldesc` synergy rule are stated in `check_unmapped`; the `Param5` factor is in `expected_values`. `COLLAPSED` and `CHARM_CODES` are stated in the gate too (`check_collapsed`, `check_charms`).

`test_table_gate.py` changes one cell in each of these groups, one unmapped column per merged table among them, and the gate must name it.

`ids-itemstatcost.tsv` is hand-curated, no longer purely seeded: 1.09d's split stats `item_skillonattack1-3`, `item_skillonhit1-3`, `item_skillongethit1-3` and `item_charged_skill0-9`, and the placeholder skill stats (`item_addclassskills` 83, `item_singleskill` 107, `item_elemskill` 126, `item_addskill_tab` 188) are collapsed onto D2R's `item_skillonattack` (195), `item_skillonhit` (198), `item_skillongethit` (201), `item_charged_skill` (204) and those four, the other lines of each group being `-`. The gate states the groups itself (`COLLAPSED`) and the tests in `tests/game/test_merge_data.py` check the merged tables for reachable placeholders, live dead rows and the Token recipe. Re-seeding the list (`--seed-ids` on an empty folder) would give them new rows again and strip D2R's item events from those stats; the tests fail if that happens.
