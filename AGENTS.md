## Agent skills

### Issue tracker

Issues and specs live in GitHub Issues. Before tracker operations, read `docs/agents/issue-tracker.md`.

### Triage labels

Use the five default triage labels. Before triaging, read `docs/agents/triage-labels.md`.

### Game checks

Use `/d2r-in-game-testing`. Our slots are Slot6-Slot9 (config `C:\D2RTestSlots\modkit-testing-09.toml`). Before
`slot_install.py`, build in this worktree: `python merge/merge_109d.py`, `plugin\build.ps1`, `modkit build` (README.md,
Build). The install copies whatever the last build left, and a build without the merge plays D2R's monster stats as
1.09d's (`patches/00-require-merge.json` fails it).

### Game build

We support D2R 3.4 (build 95032) only; 3.3 players may try the mod, but nothing is checked or fixed for 3.3. Game
checks run on 3.4 slots. The move from 3.3 is tracked in #308.

### Engine addresses

New or changed code in `plugin/09-rules` adds no fixed D2R.exe RVA. In order of preference:

1. A D2RLoader export (PluginSDK `core_exports.h`, `reimplementation_exports.h`, `game_rules.h`), when one does the job.
2. A shared toolkit entry, `d2r::sig::<Name>`, not `d2r::rva::<Name>`.
3. The plugin's own `sigscan::Entry`, with a cache row for every supported build.

Make a pattern from a dump: wildcard rip-relative displacements and branch targets, and check it matches exactly once.
Give the part a `uses` list of every entry it reads, so on a build where one is missing only that part stays off.
Keep the expected-bytes check on every hook. Format and rules: the toolkit's `shared/plugin-common/README.md`,
"Engine addresses by signature" (worked example `plugin-template/src/hook_example.cpp`). Until #309 merges and has a
converted part to copy, follow the template example. Work already open as a PR when this rule landed may merge with
fixed RVAs; the #308 slices convert it.

### Domain docs

Single-context layout. Before exploring the codebase, read `docs/agents/domain.md`.
