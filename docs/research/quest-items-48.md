# Quest item rules

Answers the research half of [#48](https://github.com/Project-Resurrected/resurrected-09/issues/48). Static read in Ghidra and of the shipped and merged tables only; nothing was run in game. Where a link was not read to the bottom it says **not settled**.

Fix cycle 1 (review of f16e7f4) reworked the verdict. The first draft said one data column (`questdiffcheck`) fixes both rules. It does not: the column also decides the save format of quest items, and one reader indexes the quest records by the stamp. Both are covered below, with the save choice left to the owner.

## Result

**The two rules are D2R code gated by the `questdiffcheck` column. Clearing the column switches the gates off but changes the save format; keeping it needs engine patches.** `knowledge/classic-109d-vs-d2r.md` lists this as "code"; for the gates it is data-switchable, for the save format and one reader it is code.

- **Cross-difficulty (refused in D2R, accepted in 1.09d).** D2R stamps a quest item with the game difficulty when it is created (item stat 356, `questitemdifficulty`, id `0x164`), and the readers compare that stamp with the current difficulty. Eighteen of them (listed below) test `quest != 0 && questdiffcheck != 0` first. 1.09d has no stamp (no stat 356 in its `itemstatcost.txt`, no `questdiffcheck` column) and none of its quest-item code reads a difficulty.
- **Auto-ID on drop (D2R yes, 1.09d no).** The auto-identify is in the same D2R routine as the stamp (`0x43ef10`), behind the same two columns. In 1.09d the identified bit of a new item is copied from the spawn request and nothing forces it for quest items.
- **The stamp is a save field, not just a stat.** `itemstatcost` 356 has `Save Bits` 2, `Save Add` 0 and a blank `Saved` (merged table). It is written as a fixed 2-bit field in the item bitstream by `0x37ca20` and read by `0x3780d0`, in both only when `quest && questdiffcheck` (read in full below). Clearing the column therefore moves every later bit of every quest item in an existing save.
- **One reader uses the stamp as an index.** The place-item check `0x4734f0` tests `quest` only, then reads the stamp and uses it as the difficulty index into the player's quest records. 1.09d's counterpart uses the game difficulty. With no stamp (0), Nightmare and Hell would read Normal's quest state, whatever happens to the column.

**Recommendation: option (a) below** (leave `questdiffcheck` at D2R's value and patch the engine: 18 tests forced false, plus one patch in `0x4734f0`). It is the only option that leaves every existing save, and every save moved to or from vanilla D2R, readable. Option (b) (clear the column) is data plus one patch, and is cheaper if the owner confirms that no save with a quest item matters. See [Options](#options-for-the-column-and-old-saves).

## The save field, read in both routines

Both read in the D2R dump (stamp `0x6ab3782c`), decompile and disassembly.

- **Save, `0x37ca20(item, bitstream, flag, writer)` (D2Common Items.cpp).** The item record is fetched at the top (`FUN_140314110(dataFlag, classId)`, line `0x1f2c`) and kept in `R12`. After the item body and the extended-item block it does `CMP [R12+0x13a], SIL` at `0x37d015` (JZ `0x37d103`) and `CMP [R12+0x13b], SIL` at `0x37d023` (JZ `0x37d103`; `SIL` is 0). Only when both are non-zero it reads the stat (`FUN_1402f5020(item, 0x164, 0)` at `0x37d0c2`), applies the stat's `Save Add`/`Save Bits` from the `itemstatcost` record, and writes `Save Bits` (2) bits through `FUN_140a1b710`. Then `0x37fd60` writes the item's stat list, and `0x37c970` the rest.
- **Load, `0x3780d0(item, bitstream, flag, version)`.** After the code is read, the record is fetched with `FUN_140314070` at `0x37863f`. Only when the version is above `0x5c`: `CMP [RAX+0x13a],0` at `0x37864d` (JZ `0x378714`), `CMP [RAX+0x13b],0` at `0x37865a` (JZ `0x378714`). When both are set it reads the stat record (`FUN_1402d9730(dataFlag, 0x164)`), reads `Save Bits` bits (`thunk_FUN_140a1ba70`), subtracts `Save Add` and stores the value with `FUN_1402f7c00(..., 0x164, value)` into the item's stat list. Then `0x37bd50` reads the rest of the item from the next bit.
- **Consequence.** A quest item written with the column set carries 2 bits that a loader with the column cleared does not read, and the other way round (a quest item written with the column cleared, read with it set, has 2 bits missing). The rest of that item is read 2 bits off. The expected result is a corrupt item or a failed character load; this was not run. The item location does not matter (inventory, stash, cube, belt, corpse): the field is part of the item.
- **Who has the 2 bits today.** Any quest item saved by a build whose tables have `questdiffcheck` = 1 on its row: all 25 rows below. The Horadric Cube has a blank column, so it never carried the field and never will.
- **Stat 0x164 is written in two places only** (scan of every `MOV reg, 0x164` with a following call to the stat setter `0x2f7c00`): the load `0x3780d0` and the item finalize `0x43ef10`. It is read through the stat getter `0x2f5020` in 15 places, listed in the patch table. The other `0x164` immediates in the dump (`0x108721`, `0x1cc6a0`, `0x304c54`, `0x317c96`, `0x31dc3a`, `0x39173c`, `0x39fcb7`, `0x537ce7`, `0x99aa06`, `0x1903457`, `0x19dc6d9`, `0x19f56f1`) call neither the getter nor the setter and are other constants.

## The quest-record reader, read in full

`0x4734f0(inv, item)` (ItemMode.cpp) is called from the place-item check `0x473ed0` (call at `0x474033`, error "Unable to place item due to class" when it returns 0) and is also referenced from a function-pointer table at `0x143c456e0`, next to `0x473ed0` at `0x143c456f8`. Read from the decompile and the disassembly:

1. It first resolves the item record (`FUN_140314110`, line `0xca1`) and returns early on some paths without touching the stamp (merc and other owner checks). The relevant path starts at `0x473641`: record fetched (line `0xcb5`); `CMP [RAX+0x13a], 0` at `0x473677` (JZ to accept); **no test of `0x13b`**.
2. `FUN_1402f5020(item, 0x164, 0)` at `0x47368f` gives the stamp. `MOVSXD R14, EAX; CMP R14D, 2; JA refuse` follows: a stamp above 2 refuses the item.
3. `FUN_14034b240(owner)` returns the player's quest-record block; the code takes `block + stamp * 8` (`LEA RDI, [RAX + R14*8]`) and reads the quest flags at `+0x40` of that entry with `FUN_140325c50(flags, quest, bit)`.
4. It switches on `quest` (`+0x13a`): cases 4, 5, 10, `0x10`, `0x11`, `0x12`, `0x13`, `0x17` and `0x19` together, `0x22`, plus the code checks for `tr2 ` (`0x20327274`), `ass ` (`0x20737361`) and `xyz ` (`0x207a7978`). Each case refuses the item when a quest flag in that record is in a state that forbids carrying it. The Khalim parts (`quest` 17 = `0x11`) refuse when flag 0 of quest `0x12` is set, which is the case once Khalim's Will is done.

The 1.09d counterpart is `FUN_6fc41910` (D2Game, `0x6fc41910`), read in full in the 1.09d project. It has the same cases and the same codes (`ass `, `j34 `... `xyz `, `g33 `, `tr2 `, `box `, `leg `), reads `+0x1b8` (`quest`) with no `questdiffcheck`, and indexes the quest records by **`*(byte *)(game + 0x6d)`**, the game difficulty (`Ordinal_10424(player) + 0x10 + difficulty * 4`). D2R's equivalent of that index is `game + 0x104` (the same byte the finalize `0x43ef10` stamps from, and the one every other reader compares the stamp with).

So after any fix that leaves new items unstamped (the stamp reads 0), `0x4734f0` reads **Normal's** quest state in Nightmare and Hell. For example, once Normal's Khalim's Will is done, a Khalim's Eye, Heart, Brain or Flail dropped in Nightmare is refused. The `ass`, `xyz` and `tr2` checks and every case above read the wrong difficulty the same way. This is true for options (a) and (b).

## What the first draft got right (re-read, cycle 1)

- The auto-ID in `0x43ef10` is behind both columns (`0x43f3ec`, `0x43f3f9`, then `FUN_14036d8f0(item, 0x10, 1)` at `0x43f482`, with the stamp written just before it by `FUN_1402f7c00(..., 0x164, game+0x104)` at `0x43f472`). Skipping the branch skips both.
- No other identify call is behind `quest` alone. `0x443910` (the unique roll) calls the flag setter with r8 = 0, which clears the flag. `0x43e960` always identifies and then fires the quest event; it is the NPC add path, and 1.09d's `0x6fc83380` also identifies there.
- `0x441980` is `quest && questdiffcheck && stamp == game+0x104`, or `quest == 0 || questdiffcheck == 0`: returns the item. `0x43c580` is the same with a difficulty argument (decompiled both). `0x515a50`, `0x515400`, `0x5154e0`, `0x518ec0` skip an item whose stamp differs (decompiled all four). `0x4f40c0` and `0x529d50` refuse or skip in the same way (the relevant lines decompiled; the functions are 56 and 29 KB and were not read to the bottom).

## Tables

Rows with `quest` set in the **merged** `misc.txt` and `weapons.txt` (a fresh `merge/merge_109d.py` run in a private folder; both table sets, `excel/` and `excel/base/`, identical). The patch `key` is the merged first column, `name`, which carries **1.09d's** names. `quest` is a 1.09d column, so the merged `quest` id is 1.09d's. All have `questdiffcheck` = 1 (a D2R-only column, so the merge keeps D2R's value) except the Horadric Cube, which is blank.

| Table | Rows (`name` in the merge, code, merged `quest` id) |
|---|---|
| `misc.txt` (16 with `questdiffcheck` 1) | `viper amulet` `vip` (10); `Bark Scroll` `bks` (5); `deciphered Bark Scroll` `bkd` (5); `Mephisto Key` `luv` (20); `scroll of self resurrect` `xyz` (19); `jade figurine` `j34` (19); `gold bird` `g34` (19); `lam esen's tome` `bbb` (16); `Scroll of Horadric Quest Info` `tr1` (10); `Mephisto SoulStone` `mss` (23); `Book of Skill` `ass` (15); `KhalimEye` `qey` (17); `KhalimHeart` `qhr` (17); `KhalimBrain` `qbr` (17); `Maguffin` `ice` (32); `Scroll of Malah - Boost Resistances` `tr2` (32). Not changed: `Horadric Cube` `box` (10, blank). |
| `weapons.txt` (9) | `decoy dagger` `d33` (18); `Gidbinn` `g33` (18); `Wirt's Leg` `leg` (1); `Horadric Malus` `hdm` (4); `Hellforge Hammer` `hfh` (25); `Horadric Staff` `hst` (10); `Staff of the Kings` `msf` (10); `KhalimFlail` `qf1` (17); `SuperKhalimFlail` `qf2` (17) |
| `armor.txt` | none |

That is 25 rows with `questdiffcheck` = 1, the same set as D2R's own tables, plus the cube. Columns counted from 1 in the merged files: `misc.txt` `quest` is column 48 and `questdiffcheck` 49; `weapons.txt` 70 and 71; `armor.txt` 64 and 65. (The first draft's numbers were one lower.) The first draft's display names (for example "Amulet of the Viper", "Mephisto's Soulstone") are not the `name` values and must not be used as patch keys.

**Mephisto's Soulstone.** The merged `Mephisto SoulStone` already carries 1.09d's quest id 23, not D2R's 25, because `quest` is a 1.09d column. So what the first draft called not settled 5 is a fact about the merge as it ships, not about this fix. `0x4734f0` handles `0x17` (23) and `0x19` (25) in the same case, so the place-item check treats the stone the same either way. D2R's own turn-in (`0x5e5210`) looks the stone up by code (`mss `), not by this id.

## Builds and addresses

D2R 3.3 build 93847, memory dump `D2RLoader_6ab3782c_dump.exe`, image base `0x140000000`; all D2R addresses are RVAs. 1.09d is `D2Game.dll` (base `0x6fc30000`) and `D2Common.dll` (base `0x6fd40000`), full addresses; D2Common calls are by ordinal. Read in private copies of both Ghidra projects.

D2R item record (getter `FUN_140314110(dataFlag, index)`, stride `0x1c0`): `+0x13a` is `quest`, `+0x13b` is `questdiffcheck`. 1.09d item record (stride 564): `quest` at `+0x1b8` (found by matching the shipped `weapons.bin` and `misc.bin` to their `.txt`), item code dword at `+0x144`. D2R game struct: `+0x104` difficulty, `+0x106` data flag (classic or expansion tables).

| Link | D2R 3.3 | 1.09d |
|---|---|---|
| Item spawn | `0x43cd50` (Items.cpp), then `0x43ef10` | `0x6fc4d1c0` (copies identified bit from the request, `param[0x11] & 0x10`; no quest read) |
| Stamp and auto-ID | `0x43ef10` tail (Items.cpp ~0x728): if `quest && questdiffcheck`, set stat `0x164` to game difficulty (`game + 0x104`), then `FUN_14036d8f0(item, 0x10, 1)` (identified). Callers pass spawn params with `param_4 = 1` (`0x43cd50`, `0x48dc50`); `0x5269c0` passes none and is skipped | none |
| Flag word setter | `FUN_14036d8f0` (`0x36d8f0`), ORs or ANDs item `+0x18` | `Ordinal_10708` (`0x6fd897b0`) |
| Stamp save and load | load `0x3780d0` (version above `0x5c`), save `0x37ca20`: a fixed `Save Bits` (2) field, only when `quest && questdiffcheck` (see above) | none; 1.09d `itemstatcost.txt` has 329 rows, max id 326 |
| Find quest item by code | `0x441980` (game, player, code): returns the item only if `quest == 0 \|\| questdiffcheck == 0 \|\| stamp == game difficulty`; `0x43c580` is the same with a given difficulty | `0x6fc4e560`: by code and mode only, no difficulty (read by the review) |
| Hellforge, Khalim's Will turn-in | `0x5e5210` (`hfh `, `mss `), `0x5e9de0` (`qf2 `): use `0x441980` and a direct `0x13b` test | `0x6fca1030` and `0x6fca1167` (`hfh `): lookup without any stamp |
| Quest event on an item | `0x515a50` (Quests.cpp 0x2c4): skips the item if `quest && questdiffcheck && stamp != difficulty`, else event `quest - 1`; also `0x515400`, `0x5154e0`, `0x518ec0` (same test) | `0x6fc4a5b0`: event `quest - 1` with no test; dispatcher `0x6fc568d0` |
| Trade | `0x529d50` (PlrTrade.cpp), stamp check for item type `0x1c` | none found |
| Client item message | `0x4f40c0` (PlrMsg.cpp, line `0x1490`), refuses on a stamp mismatch, logs via `0x4e5010` | none found |
| Tooltip | `0x1e1d80`: a quest line, red when `questdiffcheck` and stamp differs from the client difficulty (`FUN_14008af40`), else normal colour | no such line |
| Place-item quest check | `0x4734f0`, called by `0x473ed0` and from the table at `0x143c456e0`: tests `quest` only, stamp as the index into the quest records | `0x6fc41910`: same cases, indexed by the game difficulty (`game + 0x6d`) |
| Quest NPC and reward item add | not followed | `0x6fc83380` (called from `0x6fc83c00`): creates the item through `0x6fc4d1c0`, then `Ordinal_10708(item, 0x10, 1)` (identified), then for `quest != 0` and code `hst ` or `qf2 ` runs `0x6fc91dd0` / `0x6fc99e90` |
| Other quest-item rules | not followed | `0x6fc41b80`, `0x6fc4adb0`, `0x6fc4bc50`, `0x6fc4c4f0`, `0x6fc4f250` read `+0x1b8`; not re-read in cycle 1 (the first draft said they use no difficulty; only `0x6fc41910` was read again, and it does use the game difficulty) |

**Every reader of `questdiffcheck` in the D2R item record.** Scan of the whole dump for instructions with a memory operand of displacement `0x13a` or `0x13b` (88 hits in about 46 functions), then each one read. The `+0x13b` hits are:

- the 18 tests in the patch table below;
- the two serializer tests (`0x37865a`, `0x37d023`);
- `0x4e5199`, a log helper (`0x4e5010`) that copies both bytes into its message and decides nothing;
- `0x5dc649` and `0x5e1923`, which are in the quest struct `a1q5` (`0x5dc570`, `0x5e18e0`), not the item record;
- `0xcfa505`, in `0xcfa1e0`, a different record (it reads doubles at `+0x400`, and its record is over `0x1b00` bytes);
- `0x12421c2`, a stack local in `0x1241f20`.

The `+0x13a`-only hits are `quest` readers that never test `questdiffcheck` (among them `0x4734f0`, `0x43e9d3`, `0x443910`). The earlier statement "every reader tests `quest && questdiffcheck` first" was wrong for `0x4734f0` and is not repeated.

**D2RCore.dll (stamp `0x6ab37824`) is settled: its `.data` list is not a detour table.** It is one table of 301 entries at `.data` `0x6fe850` to `0x700470` (inclusive), 24 bytes each: an RVA, then 16 zero bytes. D2RCore's own code calls through field +16 of the entry (examples: `0x42b3c6` and `0x42b706` for `0x43cd50`; `0x423565` and `0x425046` for `0x36d8f0`; `0x31ae2c`, `0x31b518` and `0x31cc3c` for `0x1e1d80`). It is a table of game functions D2RCore calls, filled in at run time. It has **no entry for `0x43ef10` or `0x4734f0`** (it does have `0x473ed0`, `0x441980`, `0x43cd50`, `0x36d8f0` and `0x1e1d80`, as callees; it has none for `0x3780d0`, `0x37ca20`, `0x43c580`, `0x515a50`, `0x4f40c0` or `0x529d50`). A sweep of D2RCore `.text` (1.47 million instructions) for the displacements `0x13a`/`0x13b` and the immediate `0x164` finds only SIMD byte gathers and unrelated structs, no read of the item record's quest bytes and no stat `0x164`; that is a pattern search, not a proof. The entry-bytes check in the tests stays as a cheap confirmation, and the plugin's own byte check (`PatchBytes` and `InstallInlineHook` verify the expected bytes) would fail loudly if D2RCore had replaced a patched function.

## Options for the column and old saves

All three leave 1.09d's behaviour as the goal: no stamp refusals, no auto-ID, quest records indexed by the game difficulty. They differ in what they do to the save format. **Save compatibility is the owner's call**; the facts are above.

### (a) Leave `questdiffcheck` set, patch the engine (recommended)

Nothing changes in the tables, the stat, or the save format. The stamp stays a 2-bit field written for every quest item in the 25 rows (value 0 for new items, since nothing stamps them any more, and whatever an old save held for old ones). Pre-fix mod saves, vanilla D2R saves moved into the mod, and mod saves moved back to vanilla all load. The cost is 19 byte patches in the plugin (below), all with an expected-bytes check and rollback, and they are build-specific: on another build the plugin's build guard leaves them off and the stock refusals return (a safe failure).

### (b) Clear the column, accept the save break

Data only for the gates: `patches/48-quest-item-diff-check.json` (`set` ops on `misc` and `weapons`, keyed by the merged `name` above, `questdiffcheck` = 0), one table-gate row, and still the `0x4734f0` patch. **Who is affected:** every character, shared stash or other item file that holds a quest item from the 25 rows and was saved by a build with `questdiffcheck` = 1 (all builds so far, since D2R ships it set), plus any vanilla D2R character carrying such an item that is moved into the mod. A mod character saved after the change that holds one of these items, and is then opened in vanilla D2R or an unpatched mod build, breaks the same way. Saves with no quest item are unaffected in both directions. If the owner confirms that no such saves exist (or that they may be thrown away), this is the smallest change and also needs no engine patch beyond one.

### (c) Clear the column and keep the format with serializer patches (rejected)

Patching the two serializer tests (`0x37865a`, `0x37d023`, the 6-byte `JZ` after each `CMP [..+0x13b]`) to ignore the column would keep the 2-bit field for every item with `quest != 0`. That includes the Horadric Cube, which has a blank `questdiffcheck` today and carries no field, so every cube in every existing save would shift. Keeping the cube out needs a code-cave test on the item code (`box `), which `PatchBytes` cannot do and which means a trampoline in the middle of two large functions. Not recommended.

## The patches

### The place-item index (both (a) and (b))

One patch in `0x4734f0`, 16 bytes from `0x473684`, replaces the stat read with the game difficulty. Registers: `RBX` is `inv` (`MOV RBX, RCX` at `0x47350a`, read-only up to here, checked in the linear listing from `0x4734f0`), and `inv[2]` (`[RBX+0x10]`) is the game: `0x473ed0` passes `param_1[2]` as the first argument of `0x41ab60`, which reads `+0x104` and `+0x106` from it. `R14` is set from `EAX` right after.

| | Bytes |
|---|---|
| Expected | `45 33 c0 ba 64 01 00 00 48 8b cd e8 8c 19 e8 ff` (`xor r8d,r8d; mov edx,0x164; mov rcx,rbp; call 0x1402f5020`) |
| New | `48 8b 43 10 0f b6 80 04 01 00 00 0f 1f 44 00 00` (`mov rax,[rbx+0x10]; movzx eax,byte [rax+0x104]; nop5`) |

The result is 0, 1 or 2, so the `CMP R14D, 2; JA` that follows never refuses. It clobbers only `RAX`, which the removed call clobbered anyway. If the plugin prefers a hook to a byte patch, the entry of `0x4734f0` can instead take an inline hook: the first 15 bytes `48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18` have no RIP-relative operand (the same prologue shape `leech.cpp` hooks), but a hook would have to re-implement or wrap the whole rule function to change one index, so the byte patch is the smaller change.

### The 18 tests for option (a)

Each is a `CMP byte ptr [reg+0x13b], 0` (or `, R12B`) followed by a conditional jump to the `questdiffcheck == 0` path. Replace the compare with `CMP AL, AL` (`38 c0`) and pad with a multi-byte NOP, so ZF is always set and the jump goes the way a cleared column would send it. In every site below the instruction after the compare is the only user of the flags, and the target path is the "no stamp check" path (returns the item, skips the refusal, or skips the stamp). Padding by length: 7 bytes `38 c0 0f 1f 44 00 00`; 8 bytes `38 c0 66 0f 1f 44 00 00`; 9 bytes `38 c0 0f 1f 80 00 00 00 00`.

| Site | Function | Expected bytes | Next | Effect when forced |
|---|---|---|---|---|
| `0x43f3f9` | `0x43ef10` finalize | `80 b8 3b 01 00 00 00` | JZ `0x43f487` | no stamp written, no auto-ID |
| `0x43c5f1`, `0x43c681` | `0x43c580` lookup | `80 b8 3b 01 00 00 00` | JZ `0x43c60f` / `0x43c69f` | fall to the second test |
| `0x43c618` | `0x43c580` | `80 bb 3b 01 00 00 00` | JNZ `0x43c629` (not taken, returns the item) | item accepted |
| `0x43c6a8` | `0x43c580` | `80 bf 3b 01 00 00 00` | JZ `0x43c6e2` (returns the item) | item accepted |
| `0x441a11`, `0x441aa1` | `0x441980` lookup | `80 b8 3b 01 00 00 00` | JZ `0x441a37` / `0x441abf` | second test |
| `0x441a40` | `0x441980` | `80 bb 3b 01 00 00 00` | JZ `0x441a2f` (returns the item) | item accepted |
| `0x441ac8` | `0x441980` | `80 bf 3b 01 00 00 00` | JZ `0x441b02` (returns the item) | item accepted |
| `0x515afa` | `0x515a50` quest event | `80 b8 3b 01 00 00 00` | JZ `0x515b1e` | event fires |
| `0x51545b` | `0x515400` | `80 b8 3b 01 00 00 00` | JZ `0x515486` | event fires |
| `0x51553b` | `0x5154e0` | `80 b8 3b 01 00 00 00` | JZ `0x515566` | event fires |
| `0x518f0e` | `0x518ec0` | `80 b8 3b 01 00 00 00` | JZ `0x518f36` | event fires |
| `0x52a0c7` | `0x529d50` trade | `41 80 bc 24 3b 01 00 00 00` | JZ `0x52a0f3` | not refused |
| `0x4f41e5` | `0x4f40c0` client message | `44 38 a0 3b 01 00 00` (`CMP [RAX+0x13b], R12B`) | JZ `0x4f424f` | not refused |
| `0x5e5388` | `0x5e5210` Hellforge, Soulstone | `80 b8 3b 01 00 00 00` | JZ `0x5e53b7` | accepted |
| `0x5e9e6c` | `0x5e9de0` Khalim's Will | `80 b8 3b 01 00 00 00` | JZ `0x5e9e9b` | accepted |
| `0x1e219a` | `0x1e1d80` tooltip (client) | `41 80 bf 3b 01 00 00 00` | JZ `0x1e31e9` | no red line |

The first column counts 18 sites (`0x43c5f1` and `0x43c681`, `0x441a11` and `0x441aa1` are two each). The 8-byte pad is for `0x1e219a`, the 9-byte for `0x52a0c7`, the 7-byte for the rest. The narrower alternative at `0x43f3f9` is to leave the stamp and write nothing but the identify: patch the 5-byte `CALL 0x14036d8f0` at `0x43f482` to `0f 1f 44 00 00`; this keeps stat `0x164` set on new items, which no reader then looks at.

I checked each site's compare, the next jump and the target in the disassembly, and the target path in the decompile for `0x43ef10`, `0x43c580`, `0x441980`, `0x515a50`, `0x515400`, `0x518ec0`, `0x4f40c0` (the relevant lines) and `0x529d50` (the relevant lines). `0x5154e0`, `0x5e5210`, `0x5e9de0` and the tooltip I checked in the disassembly and, for the tooltip, the decompile at `0x1e1d80` line `1024`; their targets are the same shape as the siblings, and the in-game tests below must still confirm them.

## Build plan

| Part | Owner | What |
|---|---|---|
| Quest-record index | plugin, new `plugin/09-rules/quest_items.cpp` (the `09-rules/*.cpp` glob picks it up) | The `0x4734f0` byte patch above, through `context->PatchBytes(rva, expected, size, bytes, size)` with `NativeHooks`. Needed under (a) and (b). |
| Gate tests (option (a)) | same file | The 18 patches above. The `0x1e219a` tooltip patch matters on the client; a shared plugin is loaded by host and client (the plugin library notes shared plugins must match). |
| Data (option (b) instead) | data/patches op | New `patches/48-quest-item-diff-check.json`, `set` ops on `misc` and `weapons`, `key` = the merged `name` from the table above, `questdiffcheck` 0. The cube is already blank. Plus one "Gate:" row under Table-diff gate in `docs/differences.md` (`misc.*.questdiffcheck`, `weapons.*.questdiffcheck` at D2R's column name with 1.09d's value 0), like the town portal row. Under (a) no patch file and no gate row: the column keeps D2R's value. |
| Deviations row | `docs/differences.md` | Under the item rules: "quest items are not auto-identified, and a quest item from a lower difficulty is accepted, as 1.09d", cut, with the plugin patches (and the patch file under (b)) as the how. |
| Plugin test | `plugin/tests/quest_items_test.cpp` | The patch tables: each expected block and its replacement have the same length, the replacements decode as `cmp al,al` plus nops, and the `0x4734f0` block decodes as the three instructions above. |

## What stays not settled

1. **Whether the unidentified state of a quest item is visible at all.** Quest items are normal quality, so the identified bit may change nothing a player sees. The 0x10 bit of the item flag word (`+0x18`) is identified by its use in the `.d2s` format; the in-game effect was not confirmed. Test 1 settles it.
2. **Other quest-item drop paths in 1.09d.** The 1.09d spawn (`0x6fc4d1c0`) copies the identified bit from the spawn request (`param[0x11] & 0x10`). What each caller (monster drop, object, quest reward) puts in that request was not read, so the doc cannot say a quest item is never identified at creation in 1.09d, only that this routine does not force it. The NPC/quest add path `0x6fc83380` sets 0x10 on its item, so items given that way are identified in both builds.
3. **Which client message `0x4f40c0` is.** D2R refuses an item id from the client when `quest && questdiffcheck && stamp != difficulty` (PlrMsg.cpp, line `0x1490`) and logs a stats validation failure (`0x4e5010`). Which message this is was not found. It is gated by the same column, so both options remove it.
4. **1.09d's other quest-item functions** (`0x6fc41b80`, `0x6fc4adb0`, `0x6fc4bc50`, `0x6fc4c4f0`, `0x6fc4f250`) were not re-read in cycle 1; `0x6fc41910` was and uses the game difficulty.
5. **Whether the full-function readers I did not read to the bottom** (`0x4f40c0`, `0x529d50`, the tooltip `0x1e1d80`) have a second `questdiffcheck` use. The scan finds exactly one `+0x13b` test in each, so no.

Settled in cycle 1: the D2RCore list (a call table, not detours), the `0x4734f0` reader, the save field, and the Soulstone quest id (merge fact, see Tables).

## Test to settle it (one game)

Written, not run. Needs one D2R install with the mod and a character with a quest item from a lower difficulty, and a second character for the trade.

1. Before the fix: drop or receive a quest item (Wirt's Leg) and look at the tooltip and the identified state, then carry it to a higher difficulty. Expect a red quest line there and a refusal at the turn-in. After the fix: no red line, and the turn-in accepts it. This settles the visible part of not settled 1.
2. After the fix: kill the monster or open the chest that drops a quest item, and compare identified state with the same item before the fix. If it shows no difference, the identified bit is invisible on quest items and the sub-rule is moot.
3. After the fix: Hellforge in Hell with a Hammer found in Normal; Khalim's Will rebuilt from parts found in Normal. Both must complete the quest. Also trade a quest item across difficulties between two players and check the client message `0x4f40c0` does not refuse it (not settled 3).
4. **Quest progression (the `0x4734f0` patch).** Finish Normal's Act 3 (Khalim's Will done), then in Nightmare pick up a Khalim's Eye, Heart, Brain or Flail. Before the patch, with the gates off: the item is refused ("Unable to place item due to class" in the log). After: it is accepted and the quest event fires. Repeat in Hell for the Hellforge Hammer with Normal's Hellforge done, and for a Scroll of Resistance (`tr2`) or Book of Skill (`ass`) after the matching Normal quest state.
5. **Old saves.** Take a save with a quest item in the inventory, stash and cube made before the fix (stamped, 2 bits). Under (a): load it after the fix; every quest item must be intact and stat 356 kept after a save and reload. Under (b): the same load is expected to fail or corrupt the item; run it to show the owner the effect, then discard the save. Also load a save made after the fix in an unpatched build (a) must load, (b) must not. Read the item bits with a save editor in both cases.
6. Entry-bytes check: read the first bytes of D2R at `0x4734f0`, `0x43ef10` and the patch sites in the running game. They must equal the dump; if D2RCore had detoured one, the plugin's byte check fails the patch loudly.

Record which of items 1-6 each step answered in the PR that applies the fix.
