# Resurrected 09

A Lord of Destruction 1.09d recreation in Diablo II: Resurrected, built as a 3.3 mod on D2RLoader. It also supports every game version on the version dropdown (Classic, Expansion, Reign of the Warlock); the Warlock class stays hidden on the HD character create screen in all of them (legacy graphics still show it).

Status: skeleton. Plan and open decisions: [map issue #12](https://github.com/synpoox/resurrected-09/issues/12).
Differences from 1.09d: [docs/differences.md](docs/differences.md).

## Layout

| Path | What it is |
|---|---|
| `mod.json` | The modkit project: mod `Resurrected09`, extended saves, the 09-rules plugin |
| `plugin/` | `09-rules`, the engine-rules plugin, on the toolkit's shared plugin library |
| `patches/` | modkit change lists applied at build ([#24](https://github.com/synpoox/resurrected-09/issues/24): Terror Zones, Heralds and the Colossal Summit portal off; [#75](https://github.com/synpoox/resurrected-09/issues/75): Warlock hidden on the character create screen) |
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

`--path` must be absolute. `skeleton` checks that 09-rules logs that it loaded, then creates a new Lord of
Destruction (Expansion) character, saves it, restarts the game, loads it and saves it again. It deletes and remakes
the character `lodcheck` in the slot's own save folder. It covers the Expansion version only: no game check makes
a Classic or Reign of the Warlock character yet.
