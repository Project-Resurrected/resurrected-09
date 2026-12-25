<p align="center">
  <img src="docs/images/readme-banner.png" alt="Era of Destruction" width="100%">
</p>

<h3 align="center">Lord of Destruction 1.09d, recreated in Diablo II: Resurrected.</h3>

<p align="center">
  The items, skills, monsters and rules of 1.09d, with D2R's graphics, sound and interface.
</p>

<p align="center">
  <a href="#project-state"><img alt="Release: 0.1.0-alpha" src="https://img.shields.io/badge/release-0.1.0--alpha-B58A54?style=flat-square&amp;labelColor=252127"></a>
  <a href="docs/differences.md"><img alt="Gameplay: 1.09d" src="https://img.shields.io/badge/gameplay-1.09d-8E4B43?style=flat-square&amp;labelColor=252127"></a>
  <img alt="D2R data: 3.4" src="https://img.shields.io/badge/D2R%20data-3.4-455F78?style=flat-square&amp;labelColor=252127">
  <a href="https://www.nexusmods.com/diablo2resurrected/mods/1119?tab=files"><img alt="D2RLoader 1.3.1-beta" src="https://img.shields.io/badge/D2RLoader-1.3.1--beta-68636E?style=flat-square&amp;labelColor=252127"></a>
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-367C73?style=flat-square&amp;labelColor=252127"></a>
  <a href="https://discord.com/invite/KWGqVxmpDR"><img alt="Project Resurrected Discord" src="https://img.shields.io/badge/-Discord-5865F2?style=flat&amp;logo=discord&amp;logoColor=white&amp;labelColor=222226"></a>
</p>

<p align="center">
  <a href="#install">Installation</a> ·
  <a href="#project-state">Project state</a> ·
  <a href="docs/differences.md">Differences from 1.09d</a> ·
  <a href="#development">Development</a> ·
  <a href="https://discord.com/invite/KWGqVxmpDR">Join the Project Resurrected Discord</a>
</p>

---

> [!IMPORTANT]
> **Alpha.** The port is finished and was checked in the game piece by piece, but nobody has played it from start to finish yet. Back up your characters.

## What you get

- **1.09d's items and drops.** Uniques, sets, runewords, affixes, cube recipes, treasure classes and gambling odds come from 1.09d's own tables.
- **1.09d's skills.** Skill values from 1.09d, and no synergies.
- **1.09d's monsters.** Their stats, and for most monsters whose behavior changed after 1.09d, the way they fight as well.
- **1.09d's rules.** Life leech, crushing blow, open wounds, monster attack rating, experience by player count and more follow 1.09d's formulas.
- **A loot filter.** It colors runes, gems and skulls, and hides nothing unless you pick a filter that does ([docs/loot-filter.md](docs/loot-filter.md)).
- **D2R around it.** HD graphics, controller support, the 10x10 personal stash, respecs and auto gold pickup stay.

## Differences from 1.09d

The aim is 1.09d wherever a player would notice. Where D2R already plays about the same, it stays as it is. In short:

| Kept from D2R | Off, because 1.09d has none |
|---|---|
| 10x10 personal stash and the Expansion's shared stash tab | Terror Zones, Heralds, Sunder charms and Colossal Ancients |
| Respecs: Akara's, and the Token of Absolution with the essences that make it | Skill synergies |
| D2R's own skill code, on 1.09d's values | D2R's cube recipes, except the Token's |
| Controller, quick cast, auto gold pickup and other interface features | D2R's built-in loot filter (the mod has its own) |

Every known difference, with the reason for it, is in [docs/differences.md](docs/differences.md).

## Install

The [Project Resurrected launcher](https://github.com/Project-Resurrected/resurrected-launcher) installs and updates the mod, and says what to
do about D2RLoader. To install it by hand, take `Resurrected09-<version>.7z` from the
[releases](https://github.com/Project-Resurrected/resurrected-09/releases):

1. Install D2RLoader **1.3.1-beta** from [Nexus Mods](https://www.nexusmods.com/diablo2resurrected/mods/1119?tab=files). Look under "Old files" if it is not among the main files. Newer
   versions are not supported.
2. Close the game and unpack the archive into the game's `mods` folder, so that `mods\Resurrected09\Resurrected09.mpq\modinfo.json` exists.
3. Start `D2RLoader.exe`. On the character screen open the gear, choose `Resurrected09` as **Default Mod**, press **Apply**, then close the
   game and start `D2RLoader.exe` again.

The mod is built and tested with Diablo II: Resurrected 3.4 (build 95032) on D2RLoader 1.3.1-beta. It is for offline, single-player use, and
you need your own copy of the game. PD2 Resurrected needs a newer D2RLoader: use a separate copy of the game for each. Never play a modified
game on Battle.net. It can cost you your account.

The mod plays Expansion (Lord of Destruction) characters only. Classic and Reign of the Warlock characters stay on the character
select screen, but the game refuses to play them, and trying does not change their files; no character can be converted to Reign of the Warlock.
The Warlock is hidden on the HD character create screen; legacy graphics still show it, but offer it no game version, so
Create does nothing for it: pick another class.

## Project state

- **Done:** the port of 1.09d's tables, rules and monsters ([#354](https://github.com/Project-Resurrected/resurrected-09/issues/354)).
- **Now:** the 0.1.0 alpha. Nobody has played it from start to finish yet.
- **Later:** D2R's stackable stash tabs for Expansion characters ([#126](https://github.com/Project-Resurrected/resurrected-09/issues/126)).

Plans can change; the [open issues](https://github.com/Project-Resurrected/resurrected-09/issues) are the current list.

## Development

The rest of this page is for people who work on the mod. Start here, then read:

- [docs/releasing.md](docs/releasing.md): the branches `next` and `main`, and how a release is made
- [docs/game-checks.md](docs/game-checks.md): checking a change in the running game
- [merge/README.md](merge/README.md): how 1.09d's tables become D2R's, and the table-diff gate
- [docs/offset-calibration.md](docs/offset-calibration.md): how the plugin finds record offsets
- [docs/research/](docs/research/README.md): the evidence behind the differences
- [GLOSSARY.md](GLOSSARY.md): the project's terms

### Layout

| Path | What it is |
|---|---|
| `mod.json` | The modkit project: mod `Resurrected09`, extended saves, the 09-rules plugin |
| `plugin/` | `09-rules`, the engine-rules plugin, on the toolkit's shared plugin library |
| `plugin/loot-filter/` | The loot filter and its settings page, as built, with the commits they come from in `pin.json` |
| `files/` | The settings page's layout |
| `companions/config/` | The loot filter's settings and filters |
| `patches/` | modkit change lists applied at build, after the merge; the number in a file name is its issue |
| `merge/` | The merge of 1.09d's tables onto D2R's, and the table-diff gate |
| `09-baseline.json` | SHA-256 of the 1.09d reference install's two `Game.exe` files; the toolkit's stock 1.09d list holds the other hashes |
| `tests/game/` | Game checks and their offline tests (the shared helpers, `stats.py` and the menu positions among them, are the toolkit's `testing/`) |
| `tools/` | `address_scan.py`, which makes signature patterns for the plugin's engine addresses, and `prepare_release.py`, for the release PR |
| `docs/` | Differences from 1.09d, game checks, research, agent docs |
| `changelog.d/` | One note per player-visible change, folded into the changelog at release |
| `third_party/PluginSDK` | The plugin SDK, pinned at ABI 4 |

### d2rAI-toolkit and PluginSDK

Built and tested with the d2rAI-toolkit commit in [`toolkit.version`](toolkit.version). Point `D2R_TOOLKIT` at a checkout of
that commit (without it, the finder takes the `d2rAI-toolkit` beside this project or a parent folder, and warns when it is
at another commit). `python <toolkit>/tools/doctor.py --project <this repo> --capability plugin` checks the setup.

The PluginSDK is this repo's own submodule, `third_party/PluginSDK`, not the toolkit's. It stays at plugin ABI 4 because
D2RLoader 1.3.1 loads plugins up to ABI 4 and the toolkit's SDK is ABI 5. Newer loaders still load ABI 4 plugins.

### Build

```
git submodule update --init third_party/PluginSDK
python merge/merge_109d.py
powershell -ExecutionPolicy Bypass -File plugin\build.ps1
python -m modkit build <this repo>      (run in <toolkit>)
```

The merge needs D2R 3.4 data (`MODKIT_CACHE`, else the toolkit's `d2r-data`; `modkit fetch` fills it, `modkit fetch --prefix data/hd/global/excel/desecratedzones.json` for the table gate, if no build has fetched it yet) and the 1.09d and 1.13c
installs (`D2_PATCHES`, else the `d2-patches` beside the toolkit; see [merge/README.md](merge/README.md)). It writes the 1.09d tables to `generated/` (git-ignored). `patches/00-require-merge.json` fails the build
without them: D2R's own `monstats` read by 09-rules as 1.09d values makes every monster 20-50 times too strong.

The loot filter's settings and filters are in `companions/config/`. `modkit install` leaves them out, and without them the filter has nothing
to load, so install with the toolkit's companions script, which also runs `modkit install`:

```
python <toolkit>/release/companions.py fetch --root <this repo>
python <toolkit>/release/companions.py install --root <this repo> --game <D2R folder>
```

A release needs the same `fetch` first and `companions = true` under `[stage]` in its `release.toml` ([#62](https://github.com/Project-Resurrected/resurrected-09/issues/62)).

### Tests

Run the ones your change touches:

```
python -m unittest discover -s tests/game -p "test_<area>.py"
python -m unittest discover -s merge -p "test_<area>.py"
python merge/table_gate.py      (the table-diff gate, #57: merged tables against 1.09d; see merge/README.md)
ctest --test-dir plugin\build -C Release -R <part> --no-tests=error      (the plugin's C++ tests; plugin\build.ps1 -Tests runs all)
```

The `Tests` workflow runs everything that needs no game data on a clean hosted machine, on every pull request and on `next` and
`main`. It must be green to merge.

---

Era of Destruction is a fan project, not affiliated with Blizzard Entertainment. Our own code and text are [MIT-licensed](LICENSE);
[NOTICE.md](NOTICE.md) says what that does not cover.
