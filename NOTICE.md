# Notice

Era of Destruction is a free, non-commercial fan project. It is not affiliated with, endorsed by or sponsored by Blizzard Entertainment.

- You need your own copy of Diablo II: Resurrected. This repository holds no Blizzard game files, only lists of row names, ids and
  changed values. The build reads the tables from installs you own and writes them to folders git ignores.
- Diablo, Diablo II, Diablo II: Resurrected, Lord of Destruction, Blizzard and Battle.net are trademarks or names of their owners, used
  here only to say what this mod is for.
- Use it at your own risk. Mods and plugins can crash the game and damage characters and saves, so back up yours.

## What the MIT license covers

[LICENSE](LICENSE) (MIT) covers this repository's own code and text. It does not cover, and grants no rights to:

- Blizzard's names, trademarks, game files and game data, including the row names, ids and values listed here
- the font behind the banner lettering, which has its own license (below)
- the loot filter (`plugin/loot-filter/loot-filter.dll`) and the third-party code below, which keep their own licenses

## Third-party code

| Part | Where | License |
|---|---|---|
| [D2RLoader PluginSDK](https://github.com/D2RLoader/PluginSDK) | `third_party/PluginSDK` (submodule), used to build `09-rules` | MIT, D2RLoader contributors |
| [d2rAI-toolkit](https://github.com/Project-Resurrected/d2rAI-toolkit) | not in this repository; its shared plugin library is linked into `09-rules` | MIT, Nugwa628 and contributors |
| Project Resurrected loot filter, with work by PyreFly and Lukaszpg (Unhoarder) | `plugin/loot-filter/loot-filter.dll`, shipped as built | not MIT: all rights reserved by its authors ([PyreFly's license](third_party/loot-filter/LICENSE)); the project distributes the modified binary by permission |
| Loot filter settings page, from [Resurrected Classic](https://github.com/Project-Resurrected/resurrected-classic) | `plugin/loot-filter/aa-settings-host.dll`, shipped as built, and its layout in `files/` | MIT, synpoox, PD2 Resurrected and Resurrected Classic contributors |
| Loot filter beam and glow, from [PD2 Resurrected](https://github.com/Project-Resurrected/pd2-resurrected) | `files/data/hd/vfx/particles/pd2r_private/` | made from the game's own particle effects, which stay Blizzard's |

The lettering in `docs/images/readme-banner.svg` is drawn from [Cinzel](https://github.com/google/fonts/tree/main/ofl/cinzel) (SIL Open Font License 1.1).
