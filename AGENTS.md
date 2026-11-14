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

### Domain docs

Single-context layout. Before exploring the codebase, read `docs/agents/domain.md`.
