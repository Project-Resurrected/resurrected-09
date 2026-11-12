# Quest item rules

Answers the research half of [#48](https://github.com/synpoox/resurrected-09/issues/48). Static read in Ghidra and of the shipped tables only; nothing was run in game. Where a link was not read to the bottom it says **not settled**.

## Result

**Both rules are D2R data gates on D2R code, and one column switches both off: `questdiffcheck`.** `knowledge/classic-109d-vs-d2r.md` lists this as "code"; that is wrong. No code patch is needed.

- **Cross-difficulty (refused in D2R, accepted in 1.09d).** D2R stamps a quest item with the game difficulty when it is created (item stat 356, `questitemdifficulty`, id `0x164`), and every reader that cares compares that stamp with the current difficulty. Each of those readers tests `quest != 0 && questdiffcheck != 0` first. 1.09d has no stamp (no stat 356 in its `itemstatcost.txt`, no `questdiffcheck` column) and none of its quest-item code reads a difficulty.
- **Auto-ID on drop (D2R yes, 1.09d no).** The auto-identify is in the same D2R routine as the stamp, behind the same two columns. Setting `questdiffcheck` to 0 skips the whole branch, so the item is neither stamped nor force-identified. In 1.09d the identified bit of a new item is copied from the spawn request and nothing forces it for quest items.

**Fix: data.** In D2R's `misc.txt` and `weapons.txt`, set `questdiffcheck` to `0` on every row where it is `1` (25 rows, listed below). Keep `quest`: it drives the quest events. 1.09d's tables have no `questdiffcheck` column, so [merge](../../merge/README.md) leaves D2R's cell on every row D2R has; the fix needs an explicit override, same as [#47](town-portal-47.md) (`patches/47-town-portal-quest-gates.json`, the `set` op).

Rows with `quest` set in D2R 3.3 build 93847 (`quest` id in brackets). All have `questdiffcheck` = 1 except the Horadric Cube, which is blank already (nothing to change).

| Table | Rows (code, quest id) |
|---|---|
| `misc.txt` | Amulet of the Viper `vip` (10); Scroll of Inifuss `bks` (5); Key to the Cairn Stones `bkd` (5); The Black Tower Key `luv` (20); Potion of Life `xyz` (19); A Jade Figurine `j34` (19); The Golden Bird `g34` (19); Lam Esen's Tome `bbb` (16); Horadric Scroll `tr1` (10); Mephisto's Soulstone `mss` (25); Book of Skill `ass` (15); Khalim's Eye `qey` (17); Khalim's Heart `qhr` (17); Khalim's Brain `qbr` (17); Malah's Potion `ice` (32); Scroll of Resistance `tr2` (32); Horadric Cube `box` (10, blank, keep) |
| `weapons.txt` | Decoy Gidbinn `d33` (18); The Gidbinn `g33` (18); Wirt's Leg `leg` (1); Horadric Malus `hdm` (4); Hellforge Hammer `hfh` (25); Horadric Staff `hst` (10); Staff of Kings `msf` (10); Khalim's Flail `qf1` (17); Khalim's Will `qf2` (17) |
| `armor.txt` | none |

Columns: `misc.txt` `quest` is column 47, `questdiffcheck` 48; `weapons.txt` 69 and 70; `armor.txt` 63 and 64. 1.09d has the same set of rows with `quest` set (the Horadric Cube included), in `misc` column 43, `weapons` column 65, `armor` column 55. The ids match except Mephisto's Soulstone: 23 in 1.09d, 25 in D2R (see not settled 5).

## What stays not settled

1. **Whether the unidentified state of a quest item is visible at all.** Quest items are normal quality, so the identified bit may change nothing a player sees. The 0x10 bit of the item flag word (`+0x18`) is identified by its use in the `.d2s` format; I did not confirm the in-game effect. Test 1 below settles it.
2. **Other quest-item drop paths in 1.09d.** The 1.09d spawn (`0x6fc4d1c0`) copies the identified bit from the spawn request (`param[0x11] & 0x10`). I did not read what each caller (monster drop, object, quest reward) puts in that request, so I cannot say a quest item is never identified at creation in 1.09d, only that this routine does not force it. The NPC/quest add path `0x6fc83380` sets 0x10 on its item (see below), so items given that way are identified in both builds.
3. **The client-message handler `0x4f40c0` (PlrMsg.cpp).** D2R refuses an item id from the client when `quest && questdiffcheck && stamp != difficulty`, and logs a stats validation failure (`0x4e5010`). Which message this is was not found. It is gated by the same columns, so the fix removes it.
4. **D2RCore.dll (stamp `0x6ab37824`).** Its `.data` list of 24-byte records (an RVA then 20 zero bytes) has entries for the item spawn `0x43cd50`, the quest-item lookup `0x441980`, the tooltip `0x1e1d80` and the flag setter `0x36d8f0`. It has none for the finalize routine `0x43ef10` or the other readers. What the list does (a detour table or a registration list) is **not settled**; the [cold mastery](cold-mastery-34.md) note reached the same point. Because the fix is data only, this matters only if D2RCore replaces the spawn path; the entry-bytes check below settles it.
5. **Mephisto's Soulstone quest id.** 23 in 1.09d, 25 in D2R. D2R's own turn-in (`0x5e5210`) looks the stone up by code (`mss `), not by this id. The id feeds the quest event dispatch (`quest - 1`); whether the numbering shift is a renumbered quest list or a real change was not followed. **Not settled.**
6. **Unread D2R references.** The toolkit shows other references to the item record `+0x13a`/`+0x13b`. I read the ones listed in the table below; I did not enumerate every one. Any reader I missed gates on the same two columns only if it was written like the rest. The tests settle it.

## Builds and addresses

D2R 3.3 build 93847, memory dump `D2RLoader_6ab3782c_dump.exe`, image base `0x140000000`; all D2R addresses are RVAs. 1.09d is `D2Game.dll` (base `0x6fc30000`) and `D2Common.dll` (base `0x6fd40000`), full addresses; D2Common calls are by ordinal. Read in private copies of both Ghidra projects.

D2R item record (getter `FUN_140314110(dataFlag, index)`, stride `0x1c0`): `+0x13a` is `quest`, `+0x13b` is `questdiffcheck`. 1.09d item record (stride 564): `quest` at `+0x1b8` (found by matching the shipped `weapons.bin` and `misc.bin` to their `.txt`), item code dword at `+0x144`.

| Link | D2R 3.3 | 1.09d |
|---|---|---|
| Item spawn | `0x43cd50` (Items.cpp), then `0x43ef10` | `0x6fc4d1c0` (copies identified bit from the request, `param[0x11] & 0x10`; no quest read) |
| Stamp and auto-ID | `0x43ef10` tail (Items.cpp ~0x728): if `quest && questdiffcheck`, set stat `0x164` to game difficulty (`game + 0x104`), then `FUN_14036d8f0(item, 0x10, 1)` (identified). Callers pass spawn params with `param_4 = 1` (`0x43cd50`, `0x48dc50`); `0x5269c0` passes none and is skipped | none |
| Flag word setter | `FUN_14036d8f0` (`0x36d8f0`), ORs or ANDs item `+0x18` | `Ordinal_10708` (`0x6fd897b0`) |
| Stamp save and load | load `0x3780d0` (D2Common Items.cpp 0x1900), save `0x37ca20`: stat `0x164` is stored when `quest && questdiffcheck` | none; 1.09d `itemstatcost.txt` has 329 rows, max id 326 |
| Find quest item by code | `0x441980` (game, player, code): returns the item only if `quest == 0 \|\| questdiffcheck == 0 \|\| stamp == game difficulty`; `0x43c580` is the same with a given difficulty | `0x6fc4e560`: by code and mode only, no difficulty |
| Hellforge, Khalim's Will turn-in | `0x5e5210` (`hfh `, `mss `), `0x5e9de0` (`qf2 `): use `0x441980` | `0x6fca1030` and `0x6fca1167` (`hfh `): lookup without any stamp |
| Quest event on an item | `0x515a50` (Quests.cpp 0x2c4): skips the item if `quest && questdiffcheck && stamp != difficulty`, else event `quest - 1`; also `0x515400`, `0x5154e0`, `0x518ec0` (same test) | `0x6fc4a5b0`: event `quest - 1` with no test; dispatcher `0x6fc568d0` |
| Trade | `0x529d50` (PlrTrade.cpp), stamp check | none found |
| Client item message | `0x4f40c0` (PlrMsg.cpp), refuses on a stamp mismatch, logs via `0x4e5010` | none found |
| Tooltip | `0x1e1d80`: a quest line, red when `questdiffcheck` and stamp differs from the client difficulty (`FUN_14008af40`), else normal colour | no such line |
| Quest NPC and reward item add | not followed | `0x6fc83380` (called from `0x6fc83c00`): creates the item through `0x6fc4d1c0`, then `Ordinal_10708(item, 0x10, 1)` (identified), then for `quest != 0` and code `hst ` or `qf2 ` runs `0x6fc91dd0` / `0x6fc99e90` |
| Quest item use and mixing rules | not followed | `0x6fc41910`, `0x6fc41b80`, `0x6fc4adb0`, `0x6fc4bc50`, `0x6fc4c4f0`, `0x6fc4f250` read `+0x1b8` with no difficulty |

### What each side does

D2R creates every quest item through a routine that, when the item's row has both columns set, writes the current game difficulty into stat 356 and sets the identified bit. The stat is saved with the item. Everything that later looks a quest item up (the cube and NPC turn-ins, the quest event on pickup or use, trading, the client item message, the tooltip) rejects or flags an item whose stamp differs from the current difficulty. A Normal Hellforge Hammer is therefore ignored in Hell.

1.09d creates the item with no quest logic and no stamp. A quest item is found by code, so one carried up from Normal works for the same quest in Nightmare or Hell.

### Why one column is enough

Every D2R reader above tests `questdiffcheck` as well as `quest`. With `questdiffcheck` at 0 on all rows: nothing is stamped, nothing is auto-identified by this branch, the lookup returns any item with the code, the event always dispatches, trading and the client message do not refuse, the tooltip line is never red, and nothing is written to or read from the save. `quest` stays, so quest events still fire.

Existing characters: items already stamped keep stat `0x164` in their save. With the column at 0 the load path skips it (`quest && questdiffcheck` fails), so the stamp is ignored. **Not settled** whether the stat is dropped or kept on the next save; test 4 checks.

## Build plan

| Part | Owner | What |
|---|---|---|
| Set `questdiffcheck` to 0 on the 25 rows above | data/patches op | New `patches/48-quest-item-diff-check.json`, `set` ops on `misc` and `weapons`, keyed by the item name, same shape as `patches/47-town-portal-quest-gates.json`. The Horadric Cube is already blank. |
| Table-gate row | `docs/deviations.md` | One "Gate:" row under Table-diff gate: `misc.*.questdiffcheck` and `weapons.*.questdiffcheck` kept at D2R's column name with 1.09d's value (0); status cut, like the town portal row. |
| Deviations row | `docs/deviations.md` | Under the item rules: "quest items are not auto-identified and a quest item from a lower difficulty is accepted, as 1.09d", cut, with the patch as the how. |
| Plugin code | none | Not needed: the whole D2R branch is skipped. A plugin hook would only be needed if the runtime test below shows D2RCore replaces `0x43ef10` or a reader. |

## Test to settle it (no code, one game)

Written, not run. Needs one D2R install with the mod and a character with a quest item from a lower difficulty (for example a Normal Hellforge Hammer or Khalim's Will carried up, or one dropped from a quest source).

1. Before the fix: drop or receive a quest item (Wirt's Leg) and look at the tooltip and the identified state, then carry it to a higher difficulty. Expect a red quest line there and a refusal at the turn-in. After the fix: no red line, and the turn-in accepts it. This settles the visible part of not settled 1.
2. After the fix: kill the monster or open the chest that drops a quest item, and compare identified state with the same item before the fix. If it shows no difference, the identified bit is invisible on quest items and the sub-rule is moot.
3. After the fix: Hellforge in Hell with a Hammer found in Normal; Khalim's Will rebuilt from parts found in Normal. Both must complete the quest. Also trade a quest item across difficulties between two players and check the client message `0x4f40c0` does not refuse it (not settled 3).
4. Take a save with a stamped item (made before the fix), load it after the fix, save, and read the item bits with a save editor to see whether stat 356 is kept (existing characters).
5. Entry-bytes check of D2RCore.dll `0x6ab37824` at the RVAs `0x43cd50`, `0x43ef10`, `0x441980`, `0x1e1d80` and `0x36d8f0` in the running game (not settled 4): if the first bytes are a jump to D2RCore, a record there is a detour and the plugin may have to follow it; if they match the dump, the list is a registration table and the data fix stands.

Record which of items 1-6 each step answered in the PR that applies the fix.
