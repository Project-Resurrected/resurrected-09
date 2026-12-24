**Resurrected 09 — refactor audit**

Repository: [Project-Resurrected/resurrected-09](https://github.com/Project-Resurrected/resurrected-09)  
Reviewed revision: [26a0dca2d4b3ca81d8291c0d3e45e21d717202ce](https://github.com/Project-Resurrected/resurrected-09/commit/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce) (`main` at retrieval)  
Scope: repository-wide refactoring, simplification, duplication, module boundaries, and maintainability. This is a reporting document only. During the audit, no implementation, tests, or configuration were changed and no tracker updates were made. These reports are published separately as documentation.

**Assessment**

The largest opportunity is to consolidate repeated infrastructure around the rules and game checks. The individual rule files, explicit byte checks, independent reference models, and generated column map generally serve useful purposes. A wholesale rewrite would add risk without a demonstrated benefit.

Start with game-check support, existing native utility reuse, and shared C++ declarations. Follow with explicit merge configuration and clearer separation of diagnostics. These changes would reduce the number of places that must change together. Some would delete code; others would make existing code easier to review without reducing its total size.

**Measured scope**

All 224 tracked files were retrieved through GitHub at the reviewed revision and their local copies verified against Git blob hashes. The review covered the source structure, production tools, plugin installation patterns, patches, test support, build configuration, and documentation. Detailed inspection concentrated on repeated infrastructure and the largest modules; this does not establish runtime correctness of every engine hook.

| Area | Files | Physical lines, including comments and blanks |
|---|---:|---:|
| Plugin rule directory, including headers and resource | 36 | 6,300 |
| C++ tests | 23 | 2,774 |
| Merge programs | 4 | 2,373 |
| Merge tests | 4 | 1,437 |
| Game-check modules | 35 | 6,526 |
| Game helpers and models | 25 | 2,053 |
| Python game tests | 25 | 2,101 |

The repository contains 23,602 lines across Python, C++ and header files. Generated maps, reference data and research documents account for substantial additional volume; that volume should not be interpreted as implementation complexity.

**Priorities**

Priority here means refactoring benefit, not defect severity. Effort and risk are qualitative estimates.

| Order | Recommendation | Benefit | Effort | Risk |
|---|---|---|---|---|
| 1 | Extract shared game-check support | High; deletes duplication and removes peer-test coupling | Medium | Low–medium |
| 2 | Consolidate native allocation and patch mechanics | High; fewer implementations of sensitive infrastructure | Medium | Medium–high |
| 3 | Establish C++ headers and separate pure rules from Windows adapters | High; clearer contracts and more accessible verification | Medium | Medium |
| 4 | Give the merge pipeline explicit configuration and callable orchestration | High; removes hidden state and inconsistent path handling | Medium | Medium |
| 5 | Separate substantial diagnostic probes from rule implementation | Medium; smaller review surface | Medium | Medium |
| 6 | Resolve table schemas once and make transformation phases clearer | Medium; simpler data access and earlier failures | Low–medium | Medium |
| 7 | Separate current documentation from experiment history | Medium; easier navigation and less repeated explanation | Low | Low |

**1. Extract shared game-check support**

There are 58 import statements from check modules into other scenario-check modules, spread across 34 of the 35 game-check modules. There are 93 when the 35 imports from the toolkit's `game_checks` framework are included. Examples of peer imports include [block_lock_checks.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/block_lock_checks.py#L41), [hit_hold_checks.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/hit_hold_checks.py#L30), and [curse_immune_checks.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/curse_immune_checks.py#L36). Helpers and constants live inside modules that also register runnable checks, so importing a helper also imports and registers unrelated checks.

The duplication is concrete:

- Sixteen modules independently snapshot, edit and restore the plugin off-file.
- Four contain the same process-image reader; four contain the same Hell-unlock helper.
- Five contain the same attack-round helper.
- Eight calls to the toolkit bootstrap and 40 `sys.path.insert` calls are distributed across the game directory.
- An AST comparison found 11 groups of equivalent top-level functions, representing 170 repeated physical lines before accounting for a replacement helper's own code. This is a redundancy measurement, not a promised deletion count; some tiny wrappers are not worth extracting.

Create a small support package for plugin paths and logs, temporary off-file changes, save preparation, process inspection, and shared input operations. Move helpers when a second concrete caller exists. Keep scenario-specific setup and assertions close to their checks.

Standardize off-file lifetime semantics during that extraction: [block_lock_checks.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/block_lock_checks.py#L55) restores the file directly, while [dual_wield_checks.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/dual_wield_checks.py#L286) also stops the game first. A shared helper needs an explicit lifecycle policy, not a mechanical copy of one variant.

Seven modules import `lod_checks`, which is absent from both this repository and the pinned toolkit tree. A machine-specific extra check path may supply it, but that dependency is not reproducible from the tracked sources reviewed here. Bring the required support into a declared dependency or tracked support module. An import/discovery check on a configured Windows runner should verify that all game-check modules load without launching the game.

Acceptance criterion: checks import shared support directly; their names, tags, evidence requirements, and gameplay assertions remain equivalent. Existing helper callers no longer need another scenario module merely to obtain infrastructure.

**2. Consolidate native allocation and patch mechanics**

Near allocation already has a shared implementation in [near_alloc.h](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/near_alloc.h#L16), used by `hire_gear`. Separate implementations remain in [dual_wield.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/dual_wield.cpp#L226) and [umod_timer.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/umod_timer.cpp#L197). Those two files also duplicate relative-jump range checks and much of the cave allocation, protection, unwind registration, and failure cleanup.

Five rule files repeat D2RCore image identification and related installation plumbing: `crushing_blow`, `open_wounds`, `cursed_amplify`, `item_req_cap`, and `item_req_trace`. The versions have already diverged: some validate the DOS header offset before locating the NT header, while others calculate the NT-header address first. Multi-site byte patch rollback is also repeated in `evade`, `knockback_gate`, `monster_level`, and `hire_level`.

First reuse the existing allocator. Then extract narrow helpers for module validation, checked relative displacement, executable-memory ownership, and byte-patch rollback. Keep each rule's addresses, expected bytes, generated cave bytes, and required installation order explicit in that rule.

Treat loader-managed executable patches and manually installed D2RCore patches as distinct lifetimes. A shared utility must account for callback ownership, module pinning, unwind tables, and persistent allocations; replacing the code with a generic patch framework would be a larger project than the evidence justifies.

Acceptance criterion: the same byte checks and patch order remain observable; allocation failures and later-site failures leave the same intended state, with rollback failure reported accurately. This work needs Windows installation tests and affected game checks before implementation could be accepted.

**3. Establish C++ contracts and a portable rule boundary**

Tests manually redeclare production functions, constants and structures. For example, [dual_wield_test.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/tests/dual_wield_test.cpp#L15) repeats the `Site` structure, enum and function declarations, while [monster_level_test.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/tests/monster_level_test.cpp#L8) repeats `ElementalStore`. The compiler cannot reliably keep separately maintained declarations in agreement across translation units.

Meanwhile, [CMakeLists.txt](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/CMakeLists.txt#L51) builds every test against the complete corresponding rule source and `plugin_common`. Even tests of integer arithmetic or mode decisions therefore inherit Windows and PluginSDK dependencies.

Introduce focused headers for declarations used by both production and tests. Extract pure calculations and classifications from the Windows hook adapters where the separation is substantial. Keep byte fixtures and expected results independently stated in tests; including production declarations should not turn expected answers into aliases of production data.

The existing [boss_set.h](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/boss_set.h#L1) is a useful example: a small, specific shared domain abstraction with real callers. Follow that scale. A lightweight common C++ test assertion helper could also remove the repeated `Check`/failure-count plumbing, but is secondary to the contract boundary.

Acceptance criterion: production and tests consume the same declarations; selected pure-rule tests build without Windows headers or the plugin SDK. Hook and installation tests retain a Windows tier. Splitting files alone is not a line-count reduction, but it makes later refactoring much easier to verify.

**4. Make merge configuration explicit and orchestration callable**

The merge tools depend on module-level paths and toolkit discovery in [column_map.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/column_map.py#L14). Other modules import these globals, mutate import paths and sometimes exit during import. The gate then mutates `column_map`'s install globals before starting a separate merge process.

This boundary has a demonstrated inconsistency: [table_gate.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/table_gate.py#L741) accepts `--install` and `--d2r`, but its fresh-merge subprocess receives neither selected path. An orchestration probe confirmed both options were absent from the child argument list. The child consequently uses its own defaults. This was verified without modifying source or accessing game data.

Use one explicit configuration value for source installs, D2R data, toolkit location and output paths. Let a callable merge operation accept it; command-line parsing should construct configuration and invoke that operation. The gate can reuse the operation directly, or pass every required option explicitly if process isolation is intentional.

Preserve the pipeline's useful conceptual stages: extraction, conversion, row pairing, intentional gameplay transformations, schema recoding, output and validation. Separate command-line orchestration from these stages before splitting modules merely to reduce their lengths.

Acceptance criterion: explicit paths are used consistently by extraction, merging and gating; imports do not terminate the process; two runs with different configurations do not depend on restoring shared module globals.

**5. Move substantial probes out of the largest rule bodies**

The biggest native modules mix game behavior, patch construction, installation, trace formatting and diagnostic commands. [hire_gear.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/hire_gear.cpp#L117) has extensive probe code between its patch definition and installer. [dual_wield.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/dual_wield.cpp#L260) and [umod_timer.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/umod_timer.cpp#L223) similarly contain substantial trace machinery.

The repository already separates some diagnostics into `item_req_trace.cpp`, `hit_click_trace.cpp` and `tc_drop.cpp`. Extend that approach selectively to large probe implementations. Small trace statements belong beside the behavior they describe; moving every log line would fragment the code.

Keep diagnostics available in the same tested DLL by default. Automatically compiling them out into another build variant would make it harder to establish that a game check exercised the shipped artifact. Review the CMake one-source-per-part test convention when separating a rule across translation units.

Acceptance criterion: a reviewer can follow a rule and its installation without reading unrelated probe commands, and existing trace formats and game-check controls remain compatible. The expected benefit is reduced cognitive load, not fewer total lines.

**6. Resolve schemas once and clarify table access**

[merge_109d.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/merge_109d.py#L89) repeatedly scans headers through `col`. Transformations such as [skill_formulas](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/merge_109d.py#L374) perform column resolution inside row-processing code. Required columns and optional columns use the same helper even though it returns `None` for a missing column.

Resolve required column positions once per transformation and fail with a table-and-column message when a required field is absent. Retain a distinct optional lookup for intentionally optional fields. Group related edits into named transformation phases so adding a rule does not enlarge an unrelated row loop.

There are also two toolkit table abstractions in the pipeline: `modkit.tsv.Table` and `classic_import.ids.Table`. Their record interfaces differ—one returns rows and the other row indices. Make those boundaries explicit in names and annotations. A universal replacement table framework is not warranted by this audit.

The gate's table inventory comparison deserves a narrow follow-up: [check_sets](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/table_gate.py#L105) iterates only the `base/` inventory. A synthetic input with an `excel/skills.txt` and no corresponding `base/skills.txt` returns no differences from that helper. Check the expected file inventory before comparing common files, accounting explicitly for any intentional one-set tables. Preserve separate validation of merge output and built output.

Acceptance criterion: schema failures identify the missing requirement, transforms do not repeatedly search unchanged headers, and inventory checks distinguish missing files from differing file contents. No performance bottleneck was measured; the primary benefit is clarity.

**7. Separate current documentation from experiment history**

[docs/deviations.md](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/deviations.md#L1) is 735 physical lines and about 266 KB. It combines current behavior, owner decisions, gate patterns and detailed experimental run history. Long table cells make it difficult to distinguish the operative rule from the sequence of investigations that established it. The [README](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/README.md#L5) also still labels the project a skeleton despite the substantial implementation now present.

Keep concise current behavior, status, decision links and canonical gate patterns in the deviation list. Move detailed run narratives into the existing topic research documents and link the evidence from the current summary. Retain addresses and explanations that make binary patches reviewable; historical evidence is valuable even when relocated.

The gate parses the deviation document, so moving gate rows requires deliberate parser compatibility and verification. Documentation cleanup is not entirely independent of executable behavior here.

Acceptance criterion: the current supported behavior and known deviations are easy to locate, historical evidence remains reachable, and the gate recognizes the same intended allowances.

**Boundaries worth preserving**

- Keep the merge and its validation expectations independent. Similar constants and formulas in `merge_109d.py` and `table_gate.py` are partly intentional: the gate must detect an incorrect transformation. Sharing their expected answers would weaken that check.
- Keep Python gameplay reference models independent of C++ implementations. Reusing the production calculation as the expected result would reduce code at the expense of useful verification.
- Keep the generated column map generated. Its size and JSON/TSV representations alone do not justify replacing the current conversion approach or hand-editing generated output.
- Keep the straightforward part registry and small rule-specific installers. Extract repeated mechanics first; a self-registering plugin hierarchy is not needed to achieve the identified benefits.
- Keep precise byte expectations and rule-specific assembly visible. Common allocation and ownership helpers should not conceal the patch being installed.

**Suggested implementation order for a future, separately authorized task**

1. Extract game-check support and make the `lod_checks` dependency explicit. Start with file restoration and process reads, then move scenario helpers with clear shared semantics.
2. Reuse `near_alloc.h` and introduce shared declarations. These are bounded changes with directly comparable behavior.
3. Give merge orchestration explicit configuration and cover option propagation and table inventories.
4. Consolidate native ownership and rollback mechanics one caller at a time, then separate substantial diagnostics where it improves reviewability.
5. Reorganize documentation while preserving gate patterns and evidence links.

A credible initial goal is to eliminate repeated helper implementations and peer-check infrastructure imports. This audit does not claim a percentage reduction in total code: the net saving needs to be measured against actual changes, and several valuable recommendations improve boundaries without deleting lines.

**Verification and limits**

The following audit checks were performed before the final scope clarification; no implementation changes were made:

| Check | Result |
|---|---|
| GitHub snapshot integrity | All 224 tracked files matched their blob hashes |
| Python game/helper unit suite with toolkit sources available | 252 tests reported; successful, 3 skipped |
| Python merge unit suite with toolkit sources available | 108 tests reported; successful, 33 skipped |
| Python syntax compilation | Successful |
| Import structure and duplicate-function inspection | Confirmed peer-check imports, repeated helpers and undeclared `lod_checks` source dependency |
| Gate orchestration and inventory probes | Confirmed the path-propagation and missing-base-file examples described above |

The toolkit sources were retrieved at the pinned commit `8419adcb2bb04343dd672f5328097bec5d18593c` as a source snapshot. Its finder warned that local Git HEAD could not be read because this was not a Git checkout.

C++ builds and Windows plugin tests were not executed. The Linux environment did not provide the required Windows build toolchain. Actual game checks, reference-install round trips, a real-data table gate and mod builds were not executed because the required game/reference data and Windows runtime were unavailable. Passing Python unit tests therefore supports the refactor baseline; it does not establish engine compatibility or full gameplay correctness.
