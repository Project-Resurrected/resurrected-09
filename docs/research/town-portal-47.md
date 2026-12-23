# Town portal past unfinished quests

Answers the research half of [#47](https://github.com/Project-Resurrected/resurrected-09/issues/47). Static read in Ghidra only; nothing was run in game. Where a link was not read to the bottom it says **not settled**.

## Result

**D2R has a quest block on town portals, and it is data, not code.** It is not where the pre-verification looked.

- The block is in the portal's *operate* function (entered through the object `OperateFn` table, `0x58f680`), not in the cast. It reads `levels.txt` `QuestFlag` / `QuestFlagEx` of the destination level and refuses the portal while that quest is not complete.
- It is the generalisation of 1.09d's one hardcoded check, the Secret Cow Level (destination level 39, portal placed in level 1, quest 26 in Classic, 40 in Expansion). 1.09d has no such check for any other level.
- It only fires for an object of class `0x3b` (TownPortal, id 59), and only when the portal is not the player's own (see "Own portal" below). That limits what a player can hit, and is the part that needs a runtime test.
- The cast side (the item spell / skill that creates the portal) refuses on town levels only, as in 1.09d, plus the new per-level `PreventTownPortal` flag, which D2R sets only on the five towns and levels 136 and 137.
- Neither candidate from the pre-verification is a quest block:
  - `misc.txt` `UsageConditionCalc` (struct `+0x108`, read by `0x3b4880` / `0xa234b0`) is empty for `tbk` and `tsc`.
  - `FUN_143e2b5c8` is a heap stub that maps (game type byte, level id) to an act number. It is used by the portal cast (`0x46fa70`) to find the destination town. It reads no quest state.

**Fix: data.** In D2R's `levels.txt`, for every row except Id 39, set `QuestFlag` and `QuestFlagEx` to `0` (blank is read as 0; the towns already are). Keep Id 39 at `26` / `40`. That makes the portal-entry check pass for every destination but the cow level, which is what 1.09d does. No code patch is needed.

The rows to change (shipped 3.3 build 93847 values):

| Id | Name | QuestFlag | QuestFlagEx | to |
|---|---|---|---|---|
| 46 | Act 2 - Valley of the Kings | 13 | 13 | 0 / 0 |
| 50-54 | Act 2 - Harem, Corrupt Harem 1, Basement 1-3 | 11 | 11 | 0 / 0 |
| 66-73 | Act 2 - Tomb Tal 1-7 and Duriel's Lair | 13 | 13 | 0 / 0 |
| 74 | Act 2 - Arcane | 11 | 11 | 0 / 0 |
| 100-102 | Act 3 - Mephisto 1-3 | 18 | 18 | 0 / 0 |
| 128-132 | Act 5 - Baal Temple 1-3, Throne Room, World Stone | 39 | 39 | 0 / 0 |
| 39 | Act 1 - Moo Moo Farm | 26 | 40 | keep |

The Id/name pairs are from D2R's own `levels.txt`; the quest numbers are the raw column values, not names. `Quest` (column 57) is a different column and is not touched.

1.09d's `levels.txt` has no `QuestFlag` column, so [merge](../../merge/README.md) leaves D2R's cell on every row D2R has. The fix needs an explicit override, same as the other data fixes under `patches/` (the `set` op).

## What stays not settled

1. **Own portal.** The check is skipped when the portal's unit id equals `FUN_140425260(player)` (player data `+0xa0`) or when the partner portal's unit id does. I believe `+0xa0` is the id of the portal the player last opened, so a player's own portals are never quest-blocked and a solo player cannot hit this block at all. I did not find where `+0xa0` is written. **Not settled**: if it is something else (a party id), solo play would be blocked too, and that is what #47 reports. The runtime test below settles it.
2. **Tristram (level 38) and the Compelling Orb for Durance.** `levels.txt` has no `QuestFlag` on 38, and I found no data or code gate for the orb. If either is blocked in game, the block is somewhere not found here. **Not settled.**
3. **Class `0x3c` (PortalPermanent, id 60).** The quest check only runs for class `0x3b`. The cube cow portal and the Red Portal are made by cube outputs; I did not follow which class they create. If the cow portal is class 60, D2R lets anyone in, where 1.09d requires the quest. **Not settled**, and it is the opposite direction to #47.
4. **Extra D2R gates in the same function.** A 5000 ms throttle (`FUN_140507bd0(player) + 5000 <= now`) and a "just used a portal" state `0x66` (`FUN_1403351b0`, set at the end of the operate). I did not compare them to 1.09d's operate, only to its disassembly's early gates (`0x6fc6fbd0`, `0x6fc705a0`), whose purpose I did not resolve. **Not settled** whether 1.09d has the same.
5. **Other readers of `QuestFlag`.** I found this one reader of the leveldefs `+0` / `+4` fields. I did not enumerate all references, so clearing the column could change something else (a waypoint or level-entry check). **Not settled.**

## Builds and addresses

D2R 3.3 build 93847, memory dump `D2RLoader_6ab3782c_dump.exe`, image base `0x140000000`; all D2R addresses are RVAs. 1.09d is `D2Game.dll` (base `0x6fc30000`) and `D2Common.dll` (base `0x6fd40000`), full addresses. Read in private copies of both Ghidra projects.

| Link | D2R 3.3 | 1.09d |
|---|---|---|
| Item spell dispatch (tome / scroll use) | `0x5817f0`, table `0x1d3ea30` | `0x6fce3660`, table `0x6fd1dec0` (16-byte entries) |
| Cast: make the portal | `0x46fa70` (thunk `0x580f00`) | `0x6fce3050` |
| Cast gate on the current level | `FUN_1402f0750` is nonzero, or levels `+0x184` (`PreventTownPortal`) nonzero | `Ordinal_10082` (`D2Common 0x6fd7d8b0`) then `0x6fd660c0`: levels 1, 0x28, 0x4b, 0x67, 0x6d only; reply code `0x17` |
| Portal operate function | object `OperateFn` 15 -> `0x58f680` (table `0x1423a51c0`, dispatcher `0x593630`) | `0x6fc6cdc0` (table `0x6fd0b52c`, dispatcher `0x6fc6c950`) |
| Quest block | `0x58f680`, calls `FUN_14032c200` (leveldefs) and `FUN_140325c50(questData, id, 0)` | `0x6fc6cdc0`, calls `0x6fcf4c92(questData, id, 0)` for level 39 only |
| Level -> act | `FUN_143e2b5c8` (heap stub, body not in the dump; role from its call sites) | n/a |

Object ids 59 (TownPortal) and 60 (PortalPermanent) are `OperateFn` 15 in both builds (D2R `objects.txt`; the 1.09d `d2exp.mpq` objects.txt).

### What each side does

1.09d cast (`0x6fce3050`): sets a flag on the unit, resolves the level, and returns reply `0x17` if the level is a town (`Ordinal_10082` -> `0x6fd660c0`, the five-level switch above). It has no per-level flag and no quest read.

D2R cast (`0x46fa70`): returns 0 if the current level is a town (`FUN_1402f0750`) or `levels +0x184 != 0`; it then looks up a free spot, checks the same two conditions on that room, and picks the town with `FUN_143e2b5c8`. No quest read.

1.09d portal operate (`0x6fc6cdc0`): after its early checks it reads the portal's destination, and only when the portal's level is 1 (`0x6fcf4a1c` returns 1) and the destination row byte `+4` is `0x27` (39) does it call `0x6fcf4c92(questData, quest, 0)`; the quest is 26 (Classic) or 40 (Expansion). Any failure falls to the generic error reply.

D2R portal operate (`0x58f680`): the same shape with the hardcoding replaced by a table read. For class `0x3b` portals that are not the player's own, it reads the destination level's leveldefs entry (`FUN_14032c200`, stride `0x9c`; `QuestFlag` at `+0`, or `QuestFlagEx` at `+4` when the game type byte is not 1). If the value is above `0x29` (41) the portal is refused; if it is nonzero and `FUN_140325c50(questData, value, 0)` is 0 (not complete) it is refused.

## Test to settle it (no code, one game)

Needs one D2R install with the mod, one character in Act 2 that has **not** finished the Horadric Staff quest chain (quest 11) and not killed Duriel (13), and a second character or a second player.

1. Alone: with the character, cast a town portal in Act 2 outside town. Enter it, then use the portal back, then walk to a level in the table above (for instance Arcane Sanctuary, Id 74) by waypoint or a portal from another character. Report whether the portal opens and whether you can step through it. This settles item 1: if you can, the check does not fire for your own portal (solo play is not blocked).
2. With two players in one game: the second player (who has finished the quests, or has the waypoint) opens a town portal that leads to a quest-gated level of the table, say Duriel's Lair (73). The first player (quest not finished) clicks it. The expected result with the current data is a refusal; the same step after the data fix must pass.
3. After the fix, repeat 2. Then try the cow portal (Wirt's Leg + a Tome of Town Portal) on a character that has not completed quest 26 (Classic) or 40 (Expansion) and confirm it is still refused, then once with it done and confirm it opens (this also checks item 3).
4. Try a portal to Tristram and to Durance of Hate with and without the Compelling Orb and note the result (item 2).

Record which of items 1-5 each step answered in the PR that applies the fix.
