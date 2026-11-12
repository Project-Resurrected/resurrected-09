# D2R conveniences on every game version, and conversion to RotW

Answers [#58](https://github.com/synpoox/resurrected-09/issues/58) (parent [#19](https://github.com/synpoox/resurrected-09/issues/19)). Game check: [`tests/game/conveniences_checks.py`](../../tests/game/conveniences_checks.py). Run on Slot10 against the skeleton build, D2R 3.3, one Barbarian per version, level 1, empty stash.

## Results

| What | Classic | Lord of Destruction | Reign of the Warlock |
|---|---|---|---|
| Personal stash | 4x6 (24 cells), no tabs, no Shared tab | 10x10, tabs Personal and Shared | 10x10, tabs Personal, Shared, Gems, Materials, Runes |
| Stackable tabs (Gems, Materials, Runes) | absent | absent | present |
| Chronicle (pause menu) | absent | absent | present |
| Loot Filter (pause menu) | absent | absent | present, opens on "Select a Profile" with no profile loaded |
| Character select badge | "II" | "X" | none |

Classic and LoD are D2R's own defaults for those versions; Chronicle absent there is what the owner asked for on #58 ("Chronicle keeps D2R's default behaviour in every mode").

### After converting a Classic or LoD character to RotW

Both converted characters, loaded in game, behave exactly like the RotW baseline:

| Check | Result |
|---|---|
| Stash | 10x10 with all five tabs, Gems, Materials and Runes included. Classic's 4x6 grid becomes 10x10 |
| Pause menu | Loot Filter and Chronicle buttons appear |
| Loot Filter | D2R's built-in filter opens, same empty "Select a Profile" panel as the RotW baseline |
| Chronicle | opens; Unique, Sets and Runewords tabs work; the Sets tab lists a Warlock class tab, the same as the RotW baseline |
| Items, equipment, options | unchanged: the starting hand axe and buckler, the same Gameplay and Controls options |
| Save | the game writes the version byte back as 3 and keeps it (all three checks passed) |

Chronicle searches, same result for the RotW baseline and both converted characters:

| Tab | Search | Result |
|---|---|---|
| Unique | `warlock` | empty, no unique has that word in its name |
| Sets | `sazabi` | "Sazabi's Grand Tribute" listed (a set added after 1.09d) |
| Runewords | `hustle` | empty, for the RotW baseline too, so it does not tell the tables apart |

Warlock content: a Warlock class tab shows in the Chronicle's Sets list on RotW and on converted characters. Whether any Warlock item, skill or class is reachable was not checked; the Chronicle is D2R's own list and says nothing about the 1.09d tables.

1.09d tables: this check cannot say. The tables load from the mod for every character, not from the save, and nothing in the stash, equipment or options differed between the RotW baseline and the converted characters; but the screens used do not show a table value. A conversion changes only the version byte (below), and no table is read from it. The table-diff gate ([#57](https://github.com/synpoox/resurrected-09/issues/57)) remains the check on the tables.

## How conversion to RotW works in D2R 3.3

There is no in-game control. The version dropdown on the create screen applies to a new character only; an existing character keeps its version for life.

The save records the version in one byte, file offset `0xF8` of the `.d2s`: 1 Classic, 2 Lord of Destruction, 3 Reign of the Warlock. It was read off a new character of each version; no other header byte differed, and the character select badges follow it. Setting the byte to 3 and fixing the size field, the checksum and the `.d2rl` sidecar (`modkit.saves.finalize`) converts the character. The game loads it as RotW and writes 3 back on save. `convert_to_rotw()` in the check file does exactly this, game closed.

Caveats: this edits the file, so it is not something a player does in game; going back is the same edit with the old value (the check keeps a backup first). Whether a converted character's items and quests survive when it already holds LoD-only content was not tried, because the test characters were new.

## Follow-up work

From the table above, against the keeps in [docs/deviations.md](../deviations.md) "D2R conveniences":

- Stackable stash tabs are kept but present for RotW only: enable them for Classic and LoD characters.
- Personal stash at 10x10 is kept but a Classic character gets 4x6: enable the 10x10 stash for Classic characters.
- The built-in Loot Filter appears on RotW characters, so every RotW and converted character has it: disable it.
- No action for Chronicle (D2R default) or the RotW-only shared stash (already the decision).
