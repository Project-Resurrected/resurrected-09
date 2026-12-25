# Game checks

How Era of Destruction is checked in the running game. For people who work on the mod.

## Set up and run

Slots and paths are machine config, never in this repo: the testing config (`MODKIT_TESTING_CONFIG` or `--config`, made from the
toolkit's `testing/testing.example.toml`) and the slot registry (`~/.d2r-modkit/slots.toml`), which says which slots this project
owns. The tools take the project's name from `.d2r-project.toml`, and `game_slots.py lock` refuses another project's slot. The
config must set `mod.folder = "Resurrected09"`, and its slots must run D2RLoader 1.3.1-beta. Build ([README.md](../README.md#build)) right before you install:
`slot_install.py` installs whatever the last build left. The slot needs the test harness (`test-harness.dll`) as its only
game-wide plugin. The loot filter's check copies `companions/config/` into the slot itself; for other checks the filter may stay without one.

Run from this repo, with `MODKIT_TESTING_CONFIG` and `MODKIT_RUN=<lane>` set:

```
python <toolkit>/testing/game_slots.py lock <N> <lane>
python <toolkit>/testing/slot_install.py --slot <N> <this repo>
python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module skeleton_checks run skeleton --slot <N>
python <toolkit>/testing/slot_finish.py --slot <N> --sha <full installed commit> --kind candidate --evidence "<what was verified>"
```

`slot_finish.py` records the tested build and unlocks the slot. `--path` must be absolute. `skeleton` checks that 09-rules logs that it loaded, then creates a
new Expansion character, saves it, restarts the game, loads it and saves it again. It deletes and remakes the character `lodcheck` in the slot's own save folder.

## What to check in the game

- Only what a player would notice and an offline test cannot show: one reading per mechanism, not one per row. A table value needs no
  game run: `merge/table_gate.py` proves the merged cells, and a test that states the value proves a cell from `patches/`
  (`tests/game/test_skill_batch.py`). No walks through whole acts or areas.
- No ordinary monster AI, unless the change is plainly visible in play. Bosses are fine.
- Play the slot's own level 99 characters (`testama`, `testsor`, `testnec`, `testpal`, `testbar`, `testdru`, `testasn`: every skill at 20,
  Hell open) through `tests/game/slot_character.py`, which borrows each as an Expansion character (they are Reign of the Warlock ones, which the
  mod refuses to play) and puts them back afterwards
  (after a killed run the next check of the class does; until then the original is in `<runs.dir>/borrowed`). Test a skill on the class that has it. A new
  check never makes a character, unless creating and saving one is what it proves (`skeleton`); some older checks still do.
- `cheat god 1` and `cheat nogethit 1` in every session, or a surrounded character cannot act. A check that measures the
  character being hit sets the one that disturbs it to 0 itself, because the game remembers these cheats between sessions. `easykill` is remembered too: a check
  that needs a monster to live through a hit sends `cheat easykill 0`.

## Expansion characters only

`expansion_only_checks.py` ([#389](https://github.com/Project-Resurrected/resurrected-09/issues/389)) proves that no Classic or Reign of the
Warlock character can be created or played and that their files stay the same. It copies `lodcheck` (any state) for them and removes the copies. A check
never plays such a character: the game refuses it.

## Monster AI parts

`tests/game/ai_harness.py` proves, in one slot lock, that a monster AI part's 1.09d branch fired: it installs the last build, `save-set`s `lodcheck`, turns the part's trace word on, warps and spawns each monster of a spec (`tests/game/ai_specs/*.json`), and reads the part's trace lines from the plugin log. Per monster it prints passed, failed or skipped with the matching lines, and exits nonzero on any failure. Always, even on failure, it stops its game, puts the slot's save folder back and verifies every file by SHA256, then unlocks. If the saves or the off file cannot be put back, the game cannot be stopped, the run is interrupted or the install stops part way, it exits nonzero, keeps the lock (and the save backup, if one was made) and says how to recover. Build first ([README.md](../README.md#build)); the slot needs `lodcheck` (skeleton checks).

```
python tests/game/ai_harness.py --slot <N> --lane <lane> tests/game/ai_specs/ai107small.json
```

Name several specs to run them as one batch: one lock, install, save backup and restore, all trace words on together, one game per difficulty. A failed monster does not stop the rest. A game crash or a refused console command fails the monster it happened on, skips the rest of that spec and restarts the game for the next one. A monster whose part is not on fails, and so does a spec with no passed monster: leave the all-manual `ai106hard-pets.json` out of a batch. The run ends with one table (passed, failed, skipped), also written to `<runs.dir>/<lane>/ai-harness-results.json`. All specs of a batch are for the same plugin.

```
python tests/game/ai_harness.py --slot <N> --lane <lane> tests/game/ai_specs/ai107small.json tests/game/ai_specs/ai107med.json
```

Other checks (`tests/game/*_checks.py`) run directly after the batch in the same lock: take it first with `game_slots.py lock <N> <lane>`, so the harness leaves it held, then run each module on the build the harness installed, with `MODKIT_RUN=<lane>` set, and free the slot with `slot_finish.py` (above):

```
python <toolkit>/testing/game_checks.py --path <this repo>/tests/game --module <module>_checks run <check> --slot <N>
```

Each `game_checks.py` run with the same `MODKIT_RUN` overwrites `results.json` and `summary.txt` in `<runs.dir>/<lane>`: copy them before the next module.

**What counts as proof:** only PASSED on a pattern that matches the 1.09d branch's own trace line. SKIPPED is not proof, and neither is a pattern that also matches a "D2R only" or fallback line (that shows the think ran, not the branch). Write patterns that only the 1.09d branch can produce.

**Recovering a stuck lock:** the harness takes the slot as a manual (pid 0) lock, so a killed run leaves it held. When the restore did not verify it also keeps `<runs.dir>/<lane>/ai-save-backup`, and a rerun on that lane refuses until you copy those files over the slot's save folder, delete the backup folder, and run `game_slots.py unlock <slot> <lane>`. A Ctrl-C keeps the lock and the backup once the saves were copied; a second one while the game is stopping is logged and the rest of the cleanup still runs. Close the game before copying the backup back.

One attempt, no waiting: a taken slot exits 3. A new part copies an example spec (part word, trace word, per monster the `cheat mspawn` Id, difficulty, optional `warp`, `part` when it differs from the spec's, and regexes with a `min` count; spec format in the script's docstring). Offline tests: `python -m unittest discover -s tests/game`.
