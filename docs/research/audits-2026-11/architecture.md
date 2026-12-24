**Resurrected 09 — whole-codebase architecture audit**

Repository: [Project-Resurrected/resurrected-09](https://github.com/Project-Resurrected/resurrected-09)  
Reviewed revision: [26a0dca2d4b3ca81d8291c0d3e45e21d717202ce](https://github.com/Project-Resurrected/resurrected-09/commit/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce)  
Companion: [detailed refactor audit](refactoring.md)

This document reviews the architecture of the complete mod: data generation, native rules, external toolkit, build and installation, compatibility, verification, and research evidence. It uses the same 224-file snapshot as the preceding audit. The audit did not modify implementation source, tests, or configuration and made no tracker updates. The reports are published as documentation only.

The requested `/improve-codebase-architecture` skill was not available in the session's skill catalogs or searched skill locations. This is a direct source-based architectural review, not a claim that that skill was executed.

**Overall assessment**

The existing single-context mod structure is appropriate. Its strongest architectural features are explicit reference inputs, stable row identities, reversible conversion checks, independent gameplay models, and narrowly checked native patches.

The main weakness is the absence of one enforceable contract tying generated tables, required native capabilities, runtime compatibility, and verification evidence together. Those components cooperate closely, but their integration depends heavily on command ordering, comments, filenames, process globals, and operator knowledge.

The highest-value architectural improvement would be to make a specific assembled build the unit of identity and validation. That build should identify its inputs and outputs, required capabilities, supported profiles, and completed evidence. The next improvement is to make runtime ownership and readiness explicit. Shared helpers and file reorganization support those goals, but do not establish them on their own.

**Current system and its boundaries**

| Boundary | Current responsibility | Principal connection to the rest of the system |
|---|---|---|
| Reference install and column map | Establish 1.09d inputs and describe conversion to 1.13c-shaped tables | `09-baseline.json`, `column_map.py`, generated column-map files |
| Classic import and merge | Convert source values, pair rows, preserve identities, disable placeholder rows, write both table sets | `to_113c.py`, `merge_109d.py`, `ids-*.tsv`, `generated/data` |
| Modkit patch/build stage | Layer generated data and apply table, layout and JSON changes | `patches/`, toolkit `modkit`, build output |
| Native rules | Supply engine behavior the tables cannot express | CMake-built DLL, D2RLoader, executable and D2RCore addresses |
| Runtime coordinator | Bind the image, install parts, apply off-file controls, report status | `plugin.cpp`, per-part globals, text reports |
| Verification | Compare converted/merged/built data, test pure models, inspect patches and observe game behavior | Table gate, C++ tests, Python tests, game-check scripts |
| Decisions and evidence | Explain fidelity policy, accepted deviations and research results | Glossary, deviation list, research documents, linked issues |
| External platform | Provide parsing, conversion mechanics, patch SDK integration, build and game automation | Pinned `d2rAI-toolkit` source tree and its PluginSDK dependency |

The artifact flow is: reference inputs → conversion → merged table sets → modkit patches → installed mod. The native build joins that flow at installation. Verification reads several different points along it. There is no single tracked orchestration entry point in this snapshot that establishes that all these points belong to the same completed build.

**Architectural constraints to preserve**

- Fidelity is measured against the hash-recorded reference install. Accepted conveniences are explicit deviations.
- Table row numbers are externally meaningful. Placeholder rows and append-only ID lists protect references, engine behavior and save compatibility.
- `excel/` and `excel/base/` implement the table-set contract across supported game modes.
- Native integration is tied to a particular Windows game, loader and SDK combination. Unsafe or unexpected patch sites must remain unmodified.
- Verification needs independent expected behavior. Construction and validation should not share the calculation that determines whether construction was correct.
- Game checks alter controlled test slots and saves. Their fixture ownership and restoration are part of the test architecture.

**Prioritized architectural findings**

These priorities describe system-wide impact. They are not a list of proven runtime defects.

| ID | Priority | Finding | Architectural consequence |
|---|---|---|---|
| A1 | High | The product is assembled from independently mutable outputs | Source revision, generated data, DLL and test evidence can describe different builds |
| A2 | High | Runtime parts lack an aggregate capability/readiness contract | Individual patch refusal can leave a logically incompatible table-and-hook combination |
| A3 | High | Patch ownership and asynchronous initialization have several lifetime models | Correct shutdown, readiness and failure behavior depend on individual implementations |
| A4 | High | Compatibility rules are distributed across data, code and documentation | Game updates and ID changes have a large, hard-to-enumerate impact |
| A5 | Medium | Toolkit selection and process configuration reach into library code | Imports and shared globals complicate repeatable orchestration and isolated verification |
| A6 | High | Validation results describe different scopes without one completion model | A passing partial check is easy to confuse with a validated assembled product |
| A7 | Medium | Game-check fixtures and trace interfaces are implicit shared infrastructure | Scenario dependencies and logging changes cause unrelated verification changes |
| A8 | Medium | Pure rules and engine adapters share build and declaration boundaries | Lightweight verification inherits platform dependencies and duplicated contracts |

**A1. Make the assembled product the unit of identity**

The root [build instructions](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/README.md#L27) build the DLL and invoke modkit separately. The merge has its own [generation workflow](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/README.md#L40). Generated data and build outputs are ignored by Git, while [mod.json](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/mod.json#L1) names a mutable DLL path.

The pinned modkit implementation treats the generated layer as optional: [project.py](https://github.com/Project-Resurrected/d2rAI-toolkit/blob/8419adcb2bb04343dd672f5328097bec5d18593c/modkit/project.py#L100) copies it when present and then applies patches. The installer checks that a DLL exists and copies it from the project path; it does not establish its relationship to the data being installed. This supports a concrete architectural risk: stale generated data or a stale DLL can be combined with newer source. This pass did not build or run such a combination.

[build_stamp.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/build_stamp.py#L23) records current repository HEAD and compares installed/build DLL hashes. Equal hashes establish that the two DLL files match. Current HEAD does not establish the commit from which an older DLL was compiled; the file's own description acknowledges that assumption.

**Recommended boundary:** one assembly operation should own input resolution, generation, native build selection, modkit build and artifact identification. Its output should include a build record binding source state, toolkit revision, reference hashes, target game identity, ID-map/policy fingerprints, DLL identity, final file inventory and verification scope. Later installation and checks should consume that identified output.

This can be a small project-owned orchestration layer over the existing tools. It need not replace the converter, modkit or CMake.

**Acceptance:** a build can be traced to the inputs that actually produced it; missing required generated data is explicit; changing a DLL or table after validation invalidates the build's evidence association.

**A2. Express required capabilities and aggregate readiness**

The parts registry contains a name, image requirement, installer and text buffer. [InstallParts](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/plugin.cpp#L141) continues through each part, and plugin load ultimately returns the result of console-command registration. It does not return an aggregate assessment of gameplay readiness.

Some integration contracts span the tables and hooks. [monster_level.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/monster_level.cpp#L19) states that merged monster statistics are absolute values and need the noRatio behavior; otherwise D2R reads them as percentages. [cold_mastery_pct.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/cold_mastery_pct.cpp#L13) similarly depends on the data side supplying a percentage for its hook. The safety of refusing an unexpected patch is valuable, but the resulting product state also needs interpretation.

Partial and pending states already exist. [curse_immune.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/curse_immune.cpp#L202) can report `PARTLY`; Warlock hiding completes asynchronously; hit recovery is intentionally opt-in. These are materially different states, currently represented largely through prose.

**Recommended boundary:** keep the static registry, but give it explicit capability results and requirements for the selected profile. Distinguish ready, pending, intentionally disabled, unsupported, partial and failed states. Define which failures invalidate the table-and-hook combination, and expose one aggregate result to automation and diagnostics.

Production, baseline-control and research profiles need different requirements. An intentionally retained D2R behavior or disabled experimental rule should not be mistaken for a missing critical hook. The existing byte guards must retain their authority to refuse writes.

**Acceptance:** automation can distinguish a loaded DLL from a ready mod, and identify the exact unmet capability without parsing arbitrary status sentences. The supported policy for an incompatible combination is documented and verified.

**A3. Give native effects explicit owners and lifetimes**

Native integration currently uses several models: loader-managed hooks/patches, direct D2RCore writes, dynamically allocated code caves, unwind tables, pinned modules, and detached polling threads. Examples are [open_wounds.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/open_wounds.cpp#L226), [dual_wield.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/dual_wield.cpp#L455), [monster_level.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/monster_level.cpp#L243) and [warlock.cpp](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/warlock.cpp#L184).

The public [unload entry point](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/plugin.cpp#L221) removes the crash guard and clears one context pointer. It does not describe ownership of all the other effects. Some persistence is deliberate: the open-wounds patch pins the DLL because engine code calls back into it. Consequently, treating every remaining allocation as a leak and freeing it would be unsafe.

**Recommended boundary:** define, for each effect, whether its owner is the loader, the plugin session or the game process. Make successful installation transfer ownership explicitly. Define what happens after an unsuccessful later step, and whether rollback itself can fail. Represent pending initialization and timeout as capability state rather than only thread-local implementation detail.

Polling may remain necessary where the runtime offers no suitable lifecycle callback. Encapsulate and observe it before attempting to replace it with an assumed engine event. For process-lifetime patches, make process lifetime an explicit supported contract; for unloadable effects, establish cancellation and teardown requirements.

**Acceptance:** each patched address, executable allocation, registered unwind table, callback and background task has one documented owner. Failure and teardown behavior can be reviewed without reconstructing all installers.

**A4. Treat compatibility as a product contract**

Compatibility information is spread across `09-baseline.json`, `toolkit.version`, CMake comments, per-rule image constants and byte expectations, ID lists, extended-save configuration and game-version-specific code.

The append-only [skill IDs](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/ids-skills.tsv#L1) and [item-stat IDs](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/ids-itemstatcost.tsv#L1) are important existing safeguards. [merge/README.md](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/README.md#L84) also explains why a curated item-stat mapping cannot simply be reseeded: collapsed stats carry deliberate compatibility behavior. These files are compatibility inputs, even when other nearby files are generated outputs.

The table-set contract covers Classic, Expansion and Reign of the Warlock, but equal table bytes alone cannot establish equal engine behavior. The repository includes LoD/RotW start checks and convenience checks; the architecture should describe their coverage explicitly rather than infer coverage from a general statement of support.

**Recommended boundary:** define a compatibility profile that binds the target executable/Core identities, loader/SDK/toolkit versions, table schema and ID-map identity, save-format assumptions, supported game modes, and applicable controls/graphics surfaces. Use the same profile in assembly records, runtime requirements and verification selection.

A target-game update should produce an explicit affected-contract review: addresses, table schema, data-flag behavior, row identities, save assumptions and game checks. Preserve the distinction between an implementation change and a save-incompatible change.

**Acceptance:** reviewers can enumerate what must be reverified after a toolkit or game update, and whether an ID-map change preserves existing saves. Full support claims identify the evidence for each relevant profile.

**A5. Keep process configuration at the outer boundary**

[column_map.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/column_map.py#L11) resolves source paths and discovers the toolkit during import. [to_113c.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/to_113c.py#L16) imports that module, requires the toolkit and reads the committed map at import time. The gate mutates source-path globals and can launch another process with independently resolved defaults.

The earlier refactor audit confirmed a consequence: selected `--install` and `--d2r` paths are not forwarded to the fresh-merge subprocess. Architecturally, this is configuration being distributed across command-line parsing, imported state and process startup.

[toolkit_boot.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/toolkit_boot.py#L21) is already a useful central finder. Its worktree-aware selection and explicit preferred toolkit should be preserved. The missing boundary is consistent ownership of the resolved selection and its environment-dependent services.

**Recommended boundary:** resolve paths, toolkit identity and strictness once per operation. Pass that configuration to callable conversion/merge/validation functions. Keep filesystem discovery, command-line exits and process launching in the outer layer. Make library errors values or exceptions that the caller interprets.

Where the gate needs modkit patch semantics, retain a narrow adapter to the selected toolkit. Formalizing that small capability seam is preferable to making every consumer depend on additional toolkit internals. Generic platform mechanics can remain upstream; Resurrected 09's fidelity policy stays in this project.

**Acceptance:** the same inputs select the same toolkit and sources; imports do not unexpectedly exit; repeated operations with different configurations do not require restoring module globals. Release verification can enforce the existing pin strictly while exploratory work retains an explicit warning policy.

**A6. Give validation one explicit scope and completion model**

The validation architecture has substantial strengths: exact round trips, mutation tests, explicit expected recodes, placeholder reachability checks, native byte checks, gameplay models and positive controls. These should be preserved.

Their results currently cover different things. The table gate can construct fresh merge output or consume existing output, simulate supported patch operations or compare a real build, and filter tables. Its documented [JSON/HD blind spot](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/table_gate.py#L580) includes changes that affect gameplay, such as Terror Zone configuration. This is acknowledged in the repository and tracked there as follow-up work; it is not a newly discovered hidden defect.

The gate also accepts patterns for the status `not yet` alongside other [deviation statuses](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/table_gate.py#L62). Therefore, no unlisted differences is a different claim from all fidelity work being complete. Some tests broadly translate import failures into [missing-toolkit skips](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/test_classic_stash.py#L12), which can obscure whether an environment is unavailable or a dependency integration broke.

**Recommended boundary:** separate artifact construction from read-only verification internally, even if one convenience command invokes both. A verification result should name the exact artifact, input/reference identities, scope, allowed deviations, unresolved work, skipped evidence and required tiers. Full-build acceptance should consume actual final files, with table, JSON/layout and native evidence reported separately.

Treat the deviation list's machine-read patterns as executable policy. Preserve their narrow matching rules and tests. If policy is later extracted into structured data, give it one canonical representation and generate or link prose rather than maintaining two independent allowance lists.

Share schemas and identifiers between construction and validation where useful. Keep expected recodes and gameplay calculations independently derived. A validator that merely repeats the producer cannot establish fidelity.

**Acceptance:** a partial or data-only result cannot be presented as complete build validation. Known omissions and accepted deviations remain visible, and required evidence cannot disappear into an environment skip.

**A7. Make game fixtures and trace interfaces explicit**

The earlier structural review measured 58 imports between scenario-check modules across 34 of 35 modules. A helper import also imports the scenario's check registrations. Seven modules depend on `lod_checks`, whose source is absent from this repository and the pinned toolkit snapshot; an additional local path may currently provide it.

Scenario prerequisites are also external state. For example, [monster_hp_checks.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/monster_hp_checks.py#L58) requires the character made by skeleton checks. Checks share save manipulation, menu coordinates, off-file setup and memory readers. These are fixture responsibilities, although much of their implementation lives inside peer scenarios.

Trace text is another interface: [dual_wield.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/tests/game/dual_wield.py#L12) parses the plugin's text and timestamps into gameplay evidence. Formatting, units, unit identity and event ordering are consequently part of a cross-language contract. Baseline and probe controls also change behavior, not just logging; [hit recovery's controls](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/09-rules/hit_recovery.cpp#L21) make that distinction clear.

**Recommended boundary:** checks should depend on tracked support, declared fixtures and independent models. A fixture owns preparation, save/config restoration and the initial game state. Scenario prerequisites should be explicit. Keep existing slot locking as the shared infrastructure for exclusive game access.

Define stable diagnostic event names and field meanings, including schema/build identity where required. This can remain in the current log channel. Parse raw events separately from judging gameplay. Distinguish disabled rules, tracing, baseline behavior and active probes in the resolved configuration so recorded evidence identifies which profile actually ran.

**Acceptance:** loading one scenario does not require unrelated scenario registration, all support dependencies are reproducible, cleanup semantics are consistent, and human-facing message edits do not silently invalidate evidence parsing.

**A8. Separate pure policy from engine integration**

Most native rule files contain both a small, useful calculation or decision and its Windows installation machinery. [CMakeLists.txt](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/plugin/CMakeLists.txt#L51) compiles each test with the entire corresponding source and `plugin_common`. Tests also manually redeclare production structures and functions.

The architectural cost is broader than duplicated declarations: verification of a small rule inherits the SDK, platform headers and integration dependencies of the hook. The Python models partly compensate, but they do not execute the production C++ calculation.

**Recommended boundary:** give pure rule decisions focused declarations and a build boundary that does not require a running game or engine integration. Keep raw offsets, Windows APIs, hook registration and memory ownership in adapters. Installation tests remain Windows-specific. Pure tests should use the actual C++ rule implementation while retaining independently stated expected results.

The existing `boss_set.h` and the injected polling environment in `warlock.h` show that small testable boundaries already fit the project. Apply that style where the separation has a concrete caller or verification benefit. Avoid introducing dynamic indirection into hot paths merely to satisfy a uniform layering pattern.

**Acceptance:** selected production rule tests can run in a lightweight tier; Windows tests still verify patch bytes and installation failure behavior; declarations shared with tests are compiler-checked.

**Recommended logical ownership**

These are responsibility boundaries, not a requirement to create seven new directories or deployables.

| Owner | Owns | Exposes to callers |
|---|---|---|
| Product assembly | Resolved inputs, stage execution, artifact identity and evidence association | Identified assembled build and stage results |
| Classic import pipeline | Reference conversion, row pairing, transformations and output serialization | Explicit conversion/merge operations and table artifacts |
| Native rule policy | Game-independent calculations, classifications and mode decisions | Small typed functions and contracts |
| Engine integration | Target-specific bindings, patches, ownership, readiness and diagnostics | Capability results and engine adapters |
| Artifact verification | Independent expectations and comparisons of identified outputs | Scoped reports with allowances, omissions and failures |
| Game-check support | Slot fixtures, save/config lifetime, game input and event collection | Reusable fixture and observation operations |
| Scenario checks | A specific behavior, evidence thresholds and independent judgement | Named checks and explicit prerequisites |

The toolkit remains a selected external platform behind the operations that need it. Direction should remain clear: scenarios use support and models; adapters use pure rule policy; orchestration composes stages; verification consumes artifacts and reference contracts. Pure rules should not need a check runner or an installed game to be imported or tested.

**Change-impact review**

| Change | What should be possible to identify before editing |
|---|---|
| Add a gameplay rule | Required table edits, native capabilities, deviation decision, independent oracle and applicable checks |
| Update D2R | Affected bindings, byte expectations, schemas, data flags, save assumptions and supported profiles |
| Update toolkit | API/capability consumers, changed builder semantics, pin validation and required regeneration |
| Change an ID list | Existing identities preserved, reference rewrites required, save compatibility and migration implications |
| Change a log message | Whether it is presentation or a diagnostic event consumed by automation |
| Rebuild/install | Which exact data and DLL artifacts are paired, and which evidence remains applicable |

Today, much of this impact can be recovered by reading source and research. The goal is to make the relevant contracts explicit enough that reviewers can enumerate it consistently.

**Suggested sequence for separately authorized future work**

1. Agree on build identity, compatibility profiles, required capability states and the meaning of complete validation. Document the contract before moving files.
2. Establish callable pipeline operations with explicit configuration and an assembly record. Bind evidence to final artifact hashes. Preserve existing low-level converters and checks.
3. Strengthen native ownership and readiness one integration pattern at a time. Preserve byte checks, deliberate process-lifetime effects and baseline controls.
4. Extract tracked game fixtures and stable observation interfaces; make prerequisites and support dependencies explicit.
5. Separate pure native policy where it enables meaningful lightweight tests. Consolidate duplicated mechanics and reorganize documentation around the resulting owners.

Observable progress should include: an assembly record that identifies the actual outputs; machine-readable aggregate readiness; explicit ownership for persistent native effects; checks that run from declared fixtures; and a validation report that distinguishes completed, waived and unavailable evidence. Line-count reduction is useful, but is a secondary measure of architectural progress.

**Evidence and limits**

This pass used read-only source inspection and the previous audit's verified snapshot and test results. It did not rerun builds or game checks, author implementation code, or change repository files. The report is an architectural assessment, not a runtime fault reproduction or a proof of all gameplay semantics.

The earlier audit verified all 224 source files against Git blob hashes. With toolkit source at pinned commit `8419adcb2bb04343dd672f5328097bec5d18593c`, its final Python runs reported 252 game/helper tests with 3 skipped and 108 merge tests with 33 skipped; both suites succeeded. These are inherited results, not new executions in this pass.

Windows C++ builds, native installation tests, actual game checks, reference-install round trips, and a complete real-data build/gate remain unexecuted in this environment. Additional local game-check configuration and installed dependency behavior may supply context absent from the tracked sources. Recommendations involving loader ownership or game startup refusal require confirmation of the external runtime contract before implementation.
