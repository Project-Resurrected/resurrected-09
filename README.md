# Resurrected 09

A Lord of Destruction 1.09d recreation in Diablo II: Resurrected, built as a mod on D2RLoader 1.3.1, with D2R 3.4 data (the game code is the loader's 3.3 image). It also supports every game version on the version dropdown (Classic, Expansion, Reign of the Warlock); the Warlock class stays hidden on the HD character create screen in all of them (legacy graphics still show it).

Status: skeleton. Plan and open decisions: [map issue #12](https://github.com/Project-Resurrected/resurrected-09/issues/12).
Differences from 1.09d: [docs/differences.md](docs/differences.md).

## Layout

| Path | What it is |
|---|---|
| `mod.json` | The modkit project: mod `Resurrected09`, extended saves, the 09-rules plugin |
| `plugin/` | `09-rules`, the engine-rules plugin, on the toolkit's shared plugin library |
| `patches/` | modkit change lists applied at build ([#24](https://github.com/Project-Resurrected/resurrected-09/issues/24): Terror Zones, Heralds and the Colossal Summit portal off; [#75](https://github.com/Project-Resurrected/resurrected-09/issues/75): Warlock hidden on the character create screen) |
| `merge/` | The 1.09d-to-1.13c column map and the converter that applies it ([merge/README.md](merge/README.md)) |
| `tests/game/` | Game checks (the shared helpers, `stats.py` and the menu positions among them, are the toolkit's `testing/`) |
| `docs/` | Differences from 1.09d |

## d2rAI-toolkit

Built and tested with the d2rAI-toolkit commit in [`toolkit.version`](toolkit.version): modkit, `testing/`,
`shared/plugin-common` and `shared/classic_import`. Check that commit out (with `git submodule update --init third_party/PluginSDK`) before you
build. The build, the merge scripts and the game checks find the toolkit with the toolkit's finder (`D2R_TOOLKIT`, else the
`d2rAI-toolkit` beside this project or a parent folder, worktrees included) and warn when it is at another commit. Update
`toolkit.version` on purpose, rebuild and rerun the game checks.

## Build

```
python merge/merge_109d.py
powershell -ExecutionPolicy Bypass -File plugin\build.ps1
python -m modkit build <this repo>      (run in <toolkit>)
```

The merge writes the 1.09d tables to `generated/` (git-ignored). `patches/00-require-merge.json` fails the build
without them: D2R's own `monstats` read by 09-rules as 1.09d values makes every monster 20-50 times too strong.

## Tests

```
python -m unittest discover -s tests/game
python -m unittest discover -s merge
python merge/table_gate.py      (the table-diff gate, #57: merged tables against 1.09d; see merge/README.md)
ctest --test-dir plugin\build -C Release      (the plugin's C++ tests, built by plugin\build.ps1)
```

## Game checks

On this machine the config is `C:\D2RTestSlots\modkit-testing-09.toml`: always pass it explicitly
(`MODKIT_TESTING_CONFIG` or `--config`) so a stray default config is never used. This project owns Slot6 to Slot9;
the toolkit's slot registry (`~/.d2r-modkit/slots.toml`, outside the repo, enforced by `game_slots lock`) records that.
Name a slot every time, never `lock any`. Build (above) right before you install: `slot_install.py` installs whatever
the last build left. The slot needs the test harness (`test-harness.dll`) as its only game-wide plugin.

```
set MODKIT_TESTING_CONFIG=C:\D2RTestSlots\modkit-testing-09.toml
set MODKIT_RUN=<lane>
python <toolkit>/testing/game_slots.py lock 9 <lane>
python <toolkit>/testing/slot_install.py --slot 9 <this repo>
python <toolkit>/testing/game_checks.py --config %MODKIT_TESTING_CONFIG% --path <this repo>/tests/game --module skeleton_checks run skeleton --slot 9
python <toolkit>/testing/game_slots.py unlock 9 <lane>
```

`--path` must be absolute. `skeleton` checks that 09-rules logs that it loaded, then creates a new Reign of the Warlock character, saves it, restarts the game, loads it and saves it again. It deletes and remakes
the character `lodcheck` in the slot's own save folder.

### Monster AI parts

`tests/game/ai_harness.py` proves, in one slot lock, that a monster AI part's 1.09d branch fired: it installs the last build, `save-set`s `lodcheck`, turns the part's trace word on, warps and spawns each monster of a spec (`tests/game/ai_specs/*.json`), and reads the part's trace lines from the plugin log. Per monster it prints passed, failed or skipped with the matching lines, and exits nonzero on any failure. Always, even on failure, it stops its game, puts the slot's save folder back and verifies every file by SHA256, then unlocks. Build first (above); the slot needs `lodcheck` (skeleton checks).

```
python tests/game/ai_harness.py --config C:\D2RTestSlots\modkit-testing-09.toml --slot 9 --lane <lane> tests/game/ai_specs/ai107small.json
```

**What counts as proof:** only PASSED on a pattern that matches the 1.09d branch's own trace line. SKIPPED is not proof, and neither is a pattern that also matches a "D2R only" or fallback line (that shows the think ran, not the branch). Write patterns that only the 1.09d branch can produce.

**Recovering a stuck lock:** the harness takes the slot as a manual (pid 0) lock, so a killed run leaves it held. When the restore did not verify it also keeps `<runs.dir>/<lane>/ai-save-backup`, and a rerun on that lane refuses until you copy those files over the slot's save folder, delete the backup folder, and run `game_slots.py unlock <slot> <lane>`. A second Ctrl-C while the game is stopping is logged and the rest of the cleanup still runs.

One attempt, no waiting: a taken slot exits 3. A new part copies an example spec (part word, trace word, per monster the `cheat mspawn` Id, difficulty, optional `warp`, and regexes with a `min` count; spec format in the script's docstring). Offline tests: `python -m unittest discover -s tests/game`.
