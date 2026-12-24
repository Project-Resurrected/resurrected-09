# Player-skill column and parameter audit

## Owner summary

**No new column-placement defect was found in the current conversion code. This is a source and synthetic-data audit, not a clean bill of health for every skill value in a built mod.** The 1.09d-to-1.13c conversion and the subsequent D2R merge match columns by name, so inserting or reordering columns does not shift their values. New checks exercise all 81 retained source columns over 319 synthetic skill records in both header orders. All 319 committed skill IDs are in order and their target names agree with the function-research catalogue.

**The remaining risk is that a correctly placed 1.09d number feeds a different D2R formula or function.** The conversion preserves `Param1`–`Param6`, but 1.09d hard-coded much of their interpretation in its DLLs. D2R's functions, formulas, stat destinations and extra parameters generally survive the merge. A successful column conversion does not prove those consumers still interpret the imported values correctly.

| Result | What it means |
|---|---|
| Structural conversion: no defect found | All 98 source-column mapping entries reviewed; 81 retained columns exercised, 17 intentional omissions enumerated. Reordered headers, moved UI fields, damage splits, units and form-code conversion pass synthetic checks. |
| Existing corrections: covered by source review and passing synthetic tests | Energy Shield, Cold Mastery, Valkyrie, sentry passives, form switching, shared casting delay, Sword Mastery, Conviction and Lower Resist already have targeted corrections. Their runtime outcomes are not newly certified here. |
| Highest-priority value check | Resolve the **actual merged Assassin charge-up formulas** against the shared 1.09d 225-frame / 50-AR contract. Inspect Strafe's count formulas next. Neither is a newly confirmed bad cell in the current build. |
| Full value sign-off: pending | The frozen archives, stock D2R extract and generated/patched tables are absent from this cloud workspace. All 210 class-skill entries therefore remain explicitly **not value-verified** in the coverage CSV. |
| Changes made by this audit | Six regression tests and one corrected converter docstring. No gameplay values or function bindings were changed. |

Recommendation: **finish a build-table/consumer audit before commissioning skill-function rewrites**. Correct a demonstrated parameter/formula mismatch in data where feasible; consider a function rewrite only when the desired result cannot be expressed through the existing consumer. Retained D2R behavior already documented as a deviation is a separate owner decision.

## Scope and provenance

- Mod source audited: [`26a0dca2d4b3ca81d8291c0d3e45e21d717202ce`](https://github.com/Project-Resurrected/resurrected-09/tree/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce).
- Toolkit source read: the project's pin, [`8419adcb2bb04343dd672f5328097bec5d18593c`](https://github.com/Project-Resurrected/d2rAI-toolkit/tree/8419adcb2bb04343dd672f5328097bec5d18593c), including `shared/classic_import/{column_map,ids,tables,diff}.py` and `modkit/tsv.py`.
- Evidence: committed column map, converter, merge, table gate, patches, existing tests, `docs/deviations.md`, and `docs/research/skill-functions.{md,tsv}`. Prior decompilation findings are attributed to those documents; **no fresh binary/decompiler or game examination was performed**.
- Player scope: the seven original classes, 30 skills each (IDs 6–155 and 221–280). The conversion tests cover all 319 source skill records, including shared actions and monster/item skills. The coverage CSV isolates the 210 class skills; it does not call 319 records “319 player skills.”
- The project produces identical merged `excel/` and `excel/base/` table sets. This audit did not inspect either actual generated set or run any game mode.

Column coverage (all 98 entries) and player coverage (all 210 class skills) were kept as spreadsheets, which are not in this repo. The latter's prior function verdict is historical evidence about code bodies, **not** a verdict on parameter correctness; even a function classified `same` can receive incorrect data.

## Placement audit

| Source area | Route and checks | Conclusion / limit |
|---|---|---|
| 45 unchanged columns | Same-name targets; unique source-cell markers are checked after conversion and after header reordering. Includes the ordinary mana, to-hit, base damage and elemental fields. | No placement defect in exercised code. Numeric gameplay correctness still needs real inputs and consumer checks. |
| 18 renamed columns | Independent expected names for `isaura → aura`, `leftskl → leftskill`, `SearchMonsterNear → SearchEnemyNear`, `Delay → delay`, case renames and six parameter-description comments. | No misplaced target found. `SelectDead → TargetCorpse` remains the map's acknowledged unverified semantic guess; the map records that all source cells are zero. No new proof of that claim without source data. |
| 6 damage splits | `LevDam1–3` and `ELev1–3` feed the correct min/max columns; bracket 3 also feeds brackets 4/5. Distinct markers expose swaps between physical/elemental and between brackets. | Synthetic routing passes. This does not test runtime damage rounding or every damage helper. |
| `SrcDam` | Source eighths become 128ths (×16); the existing lookup test also covers `-1`. | Covered; copying the raw number without conversion would be wrong, but the current converter performs the conversion. |
| 4 moved UI fields | `SkillPage`, `SkillRow`, `SkillColumn`, `IconCel` go to the corresponding skill's `skilldesc` row, not a neighboring field or row. | All 319 synthetic destinations pass, including an inserted `Expansion` separator. |
| Animation codes | `anim`/`monanim` words become engine codes; original words stay in `*` comment columns. | `attack → A1` and both comment destinations pass. The entire real animation value map was not re-extracted. |
| Form restrictions | `State1–3` are form codes, not `states.txt` row IDs: 0 → blank, 1 → `wolf`, 2 → `bear`. | All three codes exercised in all three slots. The former freeze/poison mistake is already corrected; existing game evidence is recorded under #188/#216. |
| Source rows / IDs | `Hooks` checks 1.09d and 1.13c IDs before conversion. Every committed `ids-skills.tsv` entry maps to its matching position, 0–318. Target names match every research TSV skill name, ignoring case. | No displacement found. Intentional `Sword Mastery → Blade Mastery` is the one source/target rename in the ID list. |
| 1.13c → D2R headers | Toolkit `ids.source_columns` uses case-insensitive names plus the rename map. The second-stage test deliberately changes destination header order and retains D2R-only function/formula/parameter cells. | No positional-copy dependency found. This deliberately demonstrates why retained consumers must also be audited. |
| Blank versus absent | A present-but-blank source cell overwrites D2R; an absent source column retains D2R. New regression uses reversed parameter order to distinguish both cases. | Behavior is correct; `to_113c.py`'s old opening docstring incorrectly said blanks retain D2R. Corrected the docstring to match code and `merge/README.md`. |
| 17 omissions | Six `itemclass` restrictions, `Shiver`, `caster state`, and nine editor/comment fields have no direct target. Exact list in CSV and test. | Intentional omissions, not shifted cells. Weapon restrictions and Shiver behavior remain semantic review items; omissions are not a proof that the behavior matches. |

## Values whose consumers need attention

These are a compact review queue, not a list of newly proven build defects. The same family can overlap existing code-rewrite research.

| Priority | Skill / fields | 1.09d contract from existing evidence | Current port path | Required check / disposition |
|---|---|---|---|---|
| P1 | Six charge-ups: Tiger Strike 254, Fists of Fire 259, Cobra Strike 265, Claws of Thunder 269, Blades of Ice 274, Royal Strike 280; `auralencalc`, AR stat/calculation pair, referenced parameters | All six use Tiger Strike's record: Param3 = 225 frames (9 s), Param4 = 50 AR per charge. | D2R helper `0x56dae0` reads each skill's own formulas. Research describes stock duration as 375 and Royal Strike's AR consumer as `par7 = 25`. The merge imports each row's Param1–6, keeps additional parameters and has no charge-up-specific override. | **Evaluate the merged formulas first.** A stock `par3` expression can become 225 automatically when its imported parameter changes; stock 375 does not prove current 375. For every row verify duration, AR stat identity and amount at 1/2/3 charges. Normalize the consumers only if a mismatch is demonstrated. Double-hit/finisher behavior is a separate function issue. |
| P1 | Strafe 26; source Param3/4 versus `calc1`/`calc3` (record +0x190/+0x198) | Start function applies the source shot-count caps and zero-to-one handling. | D2R retains a calc-based clamp and lacks the same start gate. No Strafe-specific data correction exists in `skill_formulas`. | Evaluate empty target, 1 target and crowds at skill levels 1/10/20; separate a wrong formula/parameter from a function gate difference. Do not label the formula wrong solely because the bodies differ. |
| P2 | Fire Wall 51; `calc1` and missile timing fields | 1.09d use function has no D2R wall-creation limiter. | Limiter is in D2R `0x553950`, conditioned on the calc value; that column is retained except for generic synergy removal. | Inspect the merged expression and evaluate it before claiming the limiter is active or planning a hook. No column-mapping fix is established. |
| P2 | Generic buffs, auras and warcries; `auralencalc`, `aurarangecalc`, `aurastat*`, `passivestat*`, formulas and events | 1.09d functions often hard-code stat IDs and skill-specific curves. | D2R uses record-driven consumers that the source schema does not supply. | Trace each applied stat, its units, curve, cap, target filter and duration. Bookkeeping tags or different function shapes do not alone prove a visible difference. Prioritize combat amounts and durations. |
| P2 | Necromancer/Druid summons, Hydra, Valkyrie and sentries; `petmax`, summon/level/stat calculations and linked `monstats`/`pettype` | Per-skill 1.09d initialization and pet rules. | D2R retains substantial summon scaling. Existing Valkyrie/sentry and pet-group changes fix specific pieces. | Check final stat destinations and scaling independently of whether each value reached its named column. Preserve deliberate D2R summon scaling until the owner changes that decision. Valkyrie's Penetrate contribution remains explicitly unresolved. |
| P2 | Extra parameters and retained flags/calcs, including D2R Param7+ and `ToHitCalc` | No corresponding source cell to copy; behavior was often code. | They generally remain D2R's. The 1.13c map alone lists 165 additional columns; that count includes comments and UI fields and is **not** the D2R-only gameplay-column count. | Inventory actual nonblank values and their readers. Especially check flags that bypass a gate, trigger a second effect, or override the imported numeric columns. |
| P3 | Dropped weapon restrictions and Shiver behavior | Source `itemclass1–6` are weapon-class codes; `Shiver` has no direct successor. | D2R item-type restrictions and behavior remain. | Compare allowed weapons and event behavior in the built rows; these are known translation limits, not evidence of tab-separated columns shifting. |

## Existing corrections checked

| Area | Correction present in current code | Evidence in this audit |
|---|---|---|
| Energy Shield | `calc1` uses the 1.09d diminishing-return absorption curve; `calc2 = par5`; Param5 is multiplied by 4 for the new mana unit; tooltip uses `clc1`. | Source review and existing passing synthetic tests. |
| Cold Mastery | Curve replaces D2R's incompatible `ln12`; both gameplay calculation columns and tooltip are corrected. | Source review and existing passing synthetic tests. |
| Valkyrie | Param2/4 feed damage/to-hit **percent stats**, not strength/dexterity; defense uses stat 171; flat attack rating and extra resists are removed. | Source review and existing passing synthetic tests. Retained base scaling and Penetrate question remain; no new runtime certification. |
| Sentries and Blade Sentinel | Named stat/calculation pairs are cleared; `passivestate` is preserved. | Existing tests distinguish the exact pairs and leave player-missile rows alone. |
| Werewolf/Werebear | Param12 = 0 selects remove-then-recast switching. | Existing synthetic tests; prior game evidence is separate. |
| Casting delay | Source Delay is initially renamed through `localdelay`, then moved to `globaldelay`; `localdelay` = 0 for IDs 0–318. | Existing test includes an `Expansion` separator and verifies later records are untouched. This deliberate second step prevents the rename from changing timer meaning. |
| Sword Mastery | ID 127 binds to D2R's Blade Mastery name, but `passiveitype = swor`. | ID/name cross-check plus existing tests. |
| Conviction / Lower Resist | Three resist formulas lose D2R's cap; Lower Resist gains magic-resist stat/calculation pair. | Existing tests check the destination pairs. |
| Dodge / Avoid and pet groups | Post-merge patches set Dodge/Avoid Param8 and Druid pet groups. | Patch source reviewed. The final patch pass must be included in a real-data sign-off. |

## Verification and limits

The full merge test discovery finished with **114 tests: 81 passed, 33 skipped, 0 failed**. The six new tests in `merge/test_skill_column_alignment.py` (never merged) are synthetic. The skipped tests require the real installs, archives or D2R extract; this result must not be described as a successful real merge, round-trip extraction, final table gate or game check.

Tests used toolkit Python files fetched at the pinned commit into an isolated cloud support directory. The directory has no Git checkout metadata, so the finder emits a “HEAD could not be read” warning; the source revision was selected explicitly through GitHub. Nothing was installed on the owner's PC.

Two safeguards have practical limits:

- The table-diff gate reuses `ids.source_columns`, and its unmapped-column policy often expects D2R's existing value. Passing that gate proves conformance to the merge policy, not that every retained formula implements the 1.09d contract. The new tests use separately stated expected routes for critical renames/splits and reordered headers, but still cannot prove all semantic mappings.
- Toolkit `ids.Table` pads short rows and truncates extra cells; `modkit.tsv.Table` also pads short rows. Before parsing real inputs, check raw header uniqueness and row widths, and examine any nonblank overflow or missing interior cell. A malformed row with an omitted tab can shift later cells despite correct header mapping. No malformed **actual** row was found or ruled out here because those tables are unavailable.

The comment in `docs/deviations.md` saying damage-bracket boundaries were unread is also stale relative to the curated column-map rule, which cites a 1.09d code read. That documentation disagreement does not establish a damage bug and was not silently converted into a gameplay change.

## Coordinator plan and acceptance criteria

1. **Obtain the existing reference inputs in an authorized environment.** Use the `09-baseline.json` reference archives, hash-pinned 1.13c patch, the project's pinned toolkit and the current stock 3.3 data. Keep extracted and generated game tables outside version control. Confirm raw header names/counts, duplicate columns, record IDs and row widths before the permissive readers normalize them.
2. **Run the real conversion, merge and final-table checks.** Run `python -m unittest discover -s merge -v`, then `python merge/table_gate.py --tables skills,skilldesc,missiles,states,pettype,monstats,monstats2,itemstatcost`. This command checks the merge and simulated table patches; for release sign-off also pass `--built <actual-built-excel-folder>` to inspect the real modkit output. Keep both table sets in scope. Treat skips and missing inputs as incomplete, not passes.
3. **Build a cell-to-consumer ledger for the 210 class skills.** For every nonblank imported gameplay field and retained D2R calculation, record source value/unit, converted value, final patched value, consuming function/stat, expected 1.09d result, and a checked result or explicit retained deviation. Cover minimum mana, radius/duration, caps, shot/pet count, damage/to-hit curves, extra parameters and linked missiles/pets. Test levels 1/10/20 and relevant formula boundaries; parameter placement alone cannot close this step.
4. **Resolve the P1 rows first.** Evaluate all six charge-ups and Strafe from the final tables. Record actual expressions and outputs before selecting a data fix or a function rewrite. The supplied CSVs are a coverage ledger, not permission to mark unresolved rows correct or create 210 implementation tickets.
5. **Validate any demonstrated correction.** Add an independent semantic expectation to the gate and a focused regression; apply only the smallest justified change. Check the affected gameplay in the intended supported modes, especially where Classic versus Expansion behavior differs. Preserve the already corrected curves, units, stat destinations and owner-approved retained behavior.

Full sign-off requires: no unexplained placement differences, no malformed gameplay rows, both final table sets checked, every class-skill value/consumer accounted for, and unresolved behavior explicitly reported rather than folded into a blanket “ported” verdict. This report leaves that sign-off open.

Related: [skill rewrite review](skill-rewrite-value.md). #71's research-only scope continues to apply; this audit makes no skill-behavior changes and publishes no implementation tickets.
