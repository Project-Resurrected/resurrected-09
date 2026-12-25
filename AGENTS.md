## Agent skills

### Issue tracker

Issues and specs live in GitHub Issues. Before tracker operations, read `docs/agents/issue-tracker.md`.

### Triage labels

Use the five default triage labels. Before triaging, read `docs/agents/triage-labels.md`.

### Tests

Run only the tests your change touches (README.md, Tests) and list them in the PR. The hosted `Tests` workflow runs on every
PR and must be green to merge. A table or patch change also runs `python merge/table_gate.py`.

### Branches and releases

Branch from `next` and target it. Only a promotion changes `main`, and it publishes: read docs/releasing.md first.

### Game checks

Use `/d2r-in-game-testing` and docs/game-checks.md. This project's slots are the ones the machine's slot registry gives
`resurrected-09` (`game_slots.py lock` enforces it). Never write slot numbers or machine paths into this repo. Before
`slot_install.py`, build in this worktree (README.md, Build): the install copies whatever the last build left, and a build
without the merge plays D2R's monster stats as 1.09d's (`patches/00-require-merge.json` fails it).

### Game build

The supported setup is D2RLoader 1.3.1 with D2R 3.4 data (build 95032). The loader does not run `D2R.exe`: it runs
its own embedded game image (stamp `0x6ab3782c`, the D2R 3.3 build 93847 code plus plugin hooks), and the 3.4 data and
`.build.info` load on top, so it logs "3.4.0". This is the owner's chosen target. Loader 1.4 runs the real 95032 code, but 09
does not move to it (#308, closed as not planned). 3.3 players may try the mod, but nothing is checked or fixed for 3.3.
Code addresses target the loader image. The PluginSDK pin (`third_party/PluginSDK`) stays at plugin ABI 4: loader 1.3.1
refuses ABI 5, which the toolkit's own SDK is.

### Engine addresses

New or changed code in `plugin/09-rules` adds no fixed RVA into the game image (the loader image, not `D2R.exe`). In order of preference:

1. A D2RLoader export (PluginSDK `core_exports.h`, `reimplementation_exports.h`, `game_rules.h`), when one does the job.
2. A shared toolkit entry, `d2r::sig::<Name>`, not `d2r::rva::<Name>`.
3. The plugin's own `sigscan::Entry`, with a cache row for every supported build.

Make a pattern from a dump: wildcard rip-relative displacements and branch targets, and check it matches exactly once.
Give the part a `uses` list of every entry it reads, so on a build where one is missing only that part stays off.
Keep the expected-bytes check on every hook. Format and rules: the toolkit's `shared/plugin-common/README.md`,
"Engine addresses by signature" (worked example `plugin-template/src/hook_example.cpp`). Older parts
still use fixed RVAs, which are right for the loader image; converting them is not planned.

### Domain docs

Single-context layout. Before exploring the codebase, read `docs/agents/domain.md`.
