# D2RCore exports and SDK services against the 09-rules parts (#322)

Research only, part of #322 and #308. Question: for each part in `plugin/09-rules`, does a D2RLoader 1.3.1 export or SDK service do what the part needs, so the 3.4 slices (#310-#317) use it instead of a signature (AGENTS.md "Engine addresses", preference 1)?

## Result

`plugin.cpp` `g_parts` has **50 rows** (`envguard` and 49 engine parts). The table below has 50 rows, one per row of `g_parts`. Count: 0 yes, 3 partly (`cowportal`, `cursed`, `monlevel`), 47 no.

The reason is the export list, not the parts. D2RLoader 1.3.1 exports eight game functions in the 2000-2999 range (`reimplementation_exports.h`), plus the public 1-99 console/mod-integration API (`core_exports.h`). Ordinal 100 and up is D2RCore's private API and not part of the SDK. The eight are: `GetLevelIdFromUnit` (2000), `GetLevelIdFromRoomContext` (2001), `GetItemHandednessForUnit` (2002), `CanEquipItemPair` (2003), `GenerateUnitCastId` (2004), `SetUnitCastId` (2005), `TryGetMonumodConstant` (2006), `CastAmplifyDamage` (2007). Nothing else in D2RCore is exported. The other services (`GameRuleService`: sockets, stack, skill level, skill allocation; `EncounterService`: herald and boss modifier policy; `DataTableService`: read-only compiled rows; `ItemService`, `InventoryService`, panels, input, events) do not cover the rules these parts change. `InstallInlineHook` and the `Patch*` functions are how a part writes, not a replacement for an address: they take an RVA in the D2R.exe image, so they need the same signature-resolved address a part has today, and they cannot write into D2RCore.dll.

D2RCore stamp checked: `0x6ab37824` on the 3.4 install (`C:\Games\Diablo II Resurrected\D2RCore.dll`), as on 3.3.

## cursed_amplify.cpp first (#322 step 3)

**Verdict: partly. The export cannot be wrapped or replaced to give 1.09d's rule, but it removes the fixed RVA, and the chance half of the patch becomes data.**

What the export is. `CastAmplifyDamage` (ordinal 2007, `game`, `unit`) resolves to D2RCore RVA `0x8208a0`, the very function the part patches (`FunctionRva`, 403 bytes to `0x820a33`). It is slot 3 of Cursed (mod 7): the exe's handler table entry (`0x2396210 + 7*0x30 + 0x18`) reaches it through a thunk and the D2RCore pointer slot. The SDK README says it "applies the retail 3.2 Cursed modifier. Rows 34 and 35 choose the normal and alternate chance. Monster flags decide whether it can run, then D2R's normal radius function applies the curse." That matches the part's reading of the body: skip when monster flags include `0x410`, roll `rand(100) < v` with `v` from the game-version constant row `0x22` (34), or `0x23` (35) for flag `0x800`, level `clvl / 5 + 1`.

What cannot be reached from outside.
- The level formula (`clvl / 5 + 1` against 1.09d's `max(1, clvl >> 2)`) is code inside the export. The export takes only `(game, unit)`; it has no level argument.
- A replacement would need the apply function (exe `0x4346f0` through D2RCore pointer slot `0x708148`) and the unit stat getter. Neither is exported, so a replacement is another fixed or signature address, not an export.
- A wrapper that calls the export cannot change what it does inside. Faking the input (writing `5 * (L - 1)` into the monster's level stat around the call) needs a stat setter and changes live unit state during the apply; not recommended.
- To wrap or replace slot 3, the part would hook the exe handler table entry. That is an exe address the slice has to turn into a signature anyway.

What the export and the SDK do give.
1. **Chance: data, no code.** `TryGetMonumodConstant(gameVersion, row, &v)` reads `monumod.constants` rows. Rows 34 and 35 are the two chances. The table is keyed by game version, not difficulty: the getter (exe `0x300a90`) is given the game byte at `game+0x106`, the same data set 0..3 (`d2r::DataFlag(game)`) that `monster_level.cpp` passes to it, and `TryGetMonumodConstant` takes `gameVersion` (Classic 1, LoD 2, RotW 3). So rows 34 and 35 must be set to 50 in every bank's `monumod.txt` that the mod ships, and the install check reads each version, not one. Setting them gives 1.09d's 50 percent, so the compare patch at `0x82096a` (`FunctionRva + 0xca`) can go. The part can read rows 34 and 35 through the export at install time and fail closed when they are not 50. Not tried in game; the `cursedtrace` words in the part measure it (a roll of 50 or more curses in the patched build; with data, a roll below 50).
2. **Address: from the export, not a fixed RVA.** `GetProcAddress(D2RCore.dll, MAKEINTRESOURCE(2007))` gives the function start on any loader build, so the level patch is at `export + 0xe5` (`0x820985 - 0x8208a0`, 38 bytes). `Stability::Supported` means the ordinal stays. The stamp check and `FunctionRva` go away.
3. **Safety check stays.** Keep the byte check over the whole function, but mask the rip-relative displacements (the `ff 15` slot calls, the `48 8b 0d` and `4c 8b 15` loads, the `0f 8x` branch targets). If a later loader release changes the function body, the check fails and the part reports FAILED, which is today's behaviour on a stamp change, with one difference: a relayout that only moves the function no longer breaks it.

Recommendation for #314: do (1) and (2), keep the level patch, keep the masked whole-function check. The trace half (`cursedtrace`) wraps the exe slot `0x2396210 + 7*0x30 + 0x18` and the D2RCore slot `0x708148`; both stay test-only addresses and need signature entries only if the slice keeps the trace.

## Table

Columns: part (word in `g_parts`), file, export or service, answer, reason. "No" means: the rule lives in D2R.exe code or data, or in D2RCore code, that no export or service reaches.

| Part | File | Export / service | Answer | Reason |
|---|---|---|---|---|
| envguard | plugin.cpp | none | no | Image stamp guard, not a game rule. |
| drcap | dr_cap.cpp | none | no | One immediate inside the resist function (`0x4523e0`); `GameRuleService` covers sockets, stacks and skill levels only. |
| warlock | warlock.cpp | none | no | Writes a byte in the heap `std::map` of classes in the character-create front end; no export reaches it. |
| leech | leech.cpp | none | no | Hooks the damage step (`0x450c90`); no export. |
| crushblow | crushing_blow.cpp | none | no | Patches D2RCore's sink (`0x3cec90` and two sites) that has no export; stamp-gated (see D2RCore note). |
| corpseexp | corpse_exp.cpp | none | no | One immediate in the corpse maker (`0x42c70b`); no export. |
| atma | atma.cpp | none | no | One byte in the exe's built-in NPC record table; not a loader table, `DataTableService` has `Npc` read-only and it is a different table. |
| openwounds | open_wounds.cpp | none | no | Rewrites a body inside D2RCore (`0x3ce6c0`) that has no export; stamp-gated. |
| monlevel | monster_level.cpp | `DataTableService` (`TableId::MonStats`) | partly | `getTable(MonStats)` cannot replace the table-base read (`0x300a90` + `0xf58`/`0xf60`, `TableOf` / `FlagAllTables`): that read exists only to write `noRatio`, and the SDK view is const, read-only, valid only until the next table load (`data_tables.h`) and covers one bank, while the part walks 4 sets; writing through it breaks the contract. Only `DataTablesLoadedEvent` is usable, replacing the polling thread. Loader 1.3.1 ships SDK 0.3.0 services under 0.4.0 headers (`knowledge/d2rloader-capabilities.md`), so the code must check that the service exists and its version or size before calling it. The `noRatio` write and the init wrapper (`0x543120`), the elemental store patches (`0x3a26c0`) stay. A data route for `noRatio` (the `monstats` column) is worth a check in the slice; not an export, not tried. |
| tcdrop | tc_drop.cpp | none | no | Trace hook on the TC step (`0x441300`); `TreasureClasses` is read-only and has no step. |
| monhp | monster_hp.cpp | none | no | Wraps the init struct builder (`0x543b50`) and reads the player count (`0x4251e0`); no export. |
| charmroll | charm_roll.cpp | none | no | Installed "off: not needed" (D2R already matches); nothing to export. |
| ancientsxp | ancients_xp.cpp | none | no | One compare/cmov in the quest reward loop (`0x550cdb`); no export. |
| lootfilter | loot_filter.cpp | `SharedEventService` UI message listener (Consume) | no | The hotkey handler (`0x11c470`) calls the panel opener (`0xcde00`) directly, so there is no UI message to consume, and the key listener cannot know which key the player bound to the stock action. |
| umodtimer | umod_timer.cpp | none | no | Jump and cave in the unique-mod dispatcher (`0x49d240`); `TryGetMonumodConstant` reads constants only, not timers. |
| coldmastery | cold_mastery_pct.cpp | none | no | Patch in the resist pierce step (`0x44f8b0`); no export. |
| evade | evade.cpp | none | no | One byte in the hit reaction (`0x44a9b0`); no export. |
| intgate | interrupt_gate.cpp | none | no | Hook on the takeover gate (`0x42d840`); no export. |
| intwrap | interrupt_gate.cpp | none | no | Trace wrapper on `0x42bfb0`; test only. |
| knockback | knockback_gate.cpp | none | no | Hook in the hit reaction (`0x34ce40` call); no export. |
| dualwield | dual_wield.cpp | none | no | Replaces the animation-rate average (`0x350b40`). `GetItemHandednessForUnit` and `CanEquipItemPair` decide which items can be equipped, not attack rate. |
| itemreq | item_req_cap.cpp | none | no | One cmov in D2RCore's requirement function (`0x3d4170`); no export; stamp-gated. |
| itemreqlog | item_req_trace.cpp | none | no | Trace hook on the same D2RCore function; stamp-gated. |
| blocklock | block_lock.cpp | none | no | In-function jumps in the hit reaction (`0x44a9b0`); no export. |
| hitrec | hit_recovery.cpp | none | no | Hook on the hit-recovery gate (`0x42d700`); no export. |
| hitclick | hit_click_trace.cpp | none | no | Trace wrapper on `0x42bfb0`; test only. |
| curseimmune | curse_immune.cpp | none | no | Hook on the curse stat-value step (`0x55bfb0`); no export. |
| reducedef | reduce_defense.cpp | none | no | Patch in the to-hit roll; no export. |
| cowportal | cow_portal.cpp | `GetLevelIdFromUnit` (2000) | partly | Replaces the two lookups that find the portal's level: `UnitRoom` (`0x34b440`) then `RoomLevelId` (`0x2efc10`). Read in the 3.3 dump and in D2RCore `0x811870`: both walk unit, path, room, level (`room+0x18`, `+0x90`, `+0x1f8`); object type 2 is handled the same way. Differences: the export returns 0 for a null room or level, where the part uses -1; the part only compares with 1 (Rogue Encampment), so 0 is safe. The portal-operate hook (`0x58f680`), the portal destination getter and setter, the quest flag, the partner lookup, the refusal sender and the unit field offsets stay signature entries. |
| hiregear | hire_gear.cpp | none | no | Patches the wear check (`0x36bc50`); `CanEquipItemPair` is the off-hand pair rule, not the class restriction. |
| hirelevel | hire_level.cpp | none | no | Patches the hire list builder (`0x3c17b0`); no export. |
| cursed | cursed_amplify.cpp | `CastAmplifyDamage` (2007) with `TryGetMonumodConstant` (2006) | partly | See "cursed_amplify.cpp first": the chance moves to data, the address comes from the export, the level formula stays a patch inside the export. |
| aicast | ai_cast.cpp | none | no | Hooks the cast helper (`0x4a7bc0`). `GenerateUnitCastId` and `SetUnitCastId` group next-hit delays for custom missiles and skills; not related to the helper's 10-frame idle. |
| ai100small | ai_100_small.cpp | none | no | Byte patches in the MaggotLarva, Brute and similar AI thinks; AI functions are not exported. |
| ai100med1 | ai_100_med1.cpp | none | no | Hooks on SandRaider, FallenShaman, PantherWoman thinks; none exported. |
| ai100med2 | ai_100_med2.cpp | none | no | Hooks and patches on ClawViper, GreaterMummy, ThornHulk, PinHead thinks; none exported. |
| ai100hard | ai_100_hard.cpp | none | no | Reserved stub (#258), no code yet. |
| ai101unres | ai_101_unres.cpp | none | no | Reserved stub (#260), no code yet. |
| ai101small | ai_101_small.cpp | none | no | Hooks on PantherJavelin, FetishBlowgun, ZakarumZealot, Tentacle, SkeletonMage, FingerMage thinks; none exported. |
| ai101med | ai_101_med.cpp | none | no | Hooks on CorruptArcher, CorruptLancer, Megademon, FrogDemon, Regurgitator thinks; none exported. |
| ai101hard1 | ai_101_hard1.cpp | none | no | Reserved stub (#263), no code yet. |
| ai101hard2 | ai_101_hard2.cpp | none | no | Reserved stub (#264), no code yet. |
| ai102med | ai_102_med.cpp | none | no | One jnz in the Ancient think; not exported. |
| ai102hard | ai_102_hard.cpp | none | no | Reserved stub (#267), no code yet. |
| ai104 | ai_104.cpp | none | no | AI table slot fills and hooks (EvilHole, MosquitoNest, MinionSpawner and others); the AI table is exe data, not exported. |
| ai105 | ai_105.cpp | none | no | Patches in the trap and tower thinks; `0x508740` (a region lookup) appears only in a test-note comment (`ai_105.cpp:20`), not in code, and is not `GetLevelIdFromUnit`. |
| ai106med | ai_106_med.cpp | none | no | Notes and a guard only (nothing changes a decision); no export. |
| ai106hard | ai_106_hard.cpp | none | no | Reserved stub (#270), no code yet. |
| ai107small | ai_107_small.cpp | none | no | Hooks on Minion, SuicideMinion, FrozenHorror thinks; none exported. |
| ai107med | ai_107_med.cpp | none | no | Byte patches on ReanimatedHorde, SiegeBeast, SiegeTower thinks; none exported. |

## Other findings for the slices

- **Five parts patch D2RCore.dll at fixed RVAs behind a stamp check**: `crushblow`, `openwounds`, `itemreq`, `itemreqlog` and `cursed` (`crushing_blow.cpp`, `open_wounds.cpp`, `item_req_cap.cpp`, `item_req_trace.cpp`, `cursed_amplify.cpp`). Only `cursed` has an export (above). The other four have none, so the next loader release (new stamp) turns them off even on an unchanged game build. The toolkit's signature lookup (`shared/plugin-common/README.md`, "Engine addresses by signature") is documented for the D2R.exe image; whether it can scan the D2RCore module is not stated, and that is a toolkit question for the owner (no PR in another repo without a go-ahead). Until then the slices (#314, #316, #317) keep the stamp and byte checks as they are; the stamp does not change on 3.4, so these parts work on 3.4 today.
- **Hook and patch services do not read signatures.** `InstallInlineHook`, `PatchBytes` and friends take an RVA in the loaded D2R.exe image and check expected bytes. Parts resolve the RVA from a `sigscan::Entry` first, as AGENTS.md says. Nothing here changes that.
- **`EncounterService`** (herald and boss modifiers) and **`GameRuleService`** are not used by any part: Terror Zones and Heralds are cut in this mod (#24), and no part changes sockets, stacks or skill allocation.
- **Stub parts.** `ai100hard`, `ai101unres`, `ai101hard1`, `ai101hard2`, `ai102hard`, `ai106hard` are reserved stubs with no address; no slice lists them (#258, #260, #263, #264, #267, #270 own them). They follow the AGENTS.md rule when they land.
- `envguard` has no file of its own and belongs to no slice.

## Slice map

| Slice | Files | Yes or partly |
|---|---|---|
| #310 | ai_100_med1, ai_100_med2, ai_100_small, ai_102_med, ai_106_med | none |
| #311 | ai_101_small, ai_101_med | none |
| #312 | ai_104, ai_105, ai_107_med, ai_107_small, ai_cast | none |
| #313 | monster_level, monster_hp, tc_drop, boss_set.h, ancients_xp, corpse_exp, atma, cow_portal | `cowportal` (`GetLevelIdFromUnit`), `monlevel` (`DataTablesLoadedEvent` only) |
| #314 | dual_wield, crushing_blow, leech, cursed_amplify, reduce_defense, dr_cap, cold_mastery_pct | `cursed` (`CastAmplifyDamage`, `TryGetMonumodConstant`) |
| #315 | knockback_gate, interrupt_gate, hit_recovery, evade, curse_immune, hit_click_trace | none |
| #316 | hire_gear, hire_level, item_req_cap, item_req_trace, loot_filter, charm_roll, umod_timer, warlock, warlock.h, near_alloc.h | none |
| #317 | block_lock, open_wounds | none |

## Method and limits

Read: the PluginSDK headers in the toolkit (`core_exports.h`, `reimplementation_exports.h`, `game_rules.h`, `encounters.h`, `data_tables.h`, `shared_events.h`, `input.h`, `hooks.h`, `patching.h`, `services.h`, and also `item_interactions.h`, `custom_tables.h`, `lifecycle_events.h`, `panels.h`; none changes a verdict), the SDK README section on the 2000-2999 exports, `knowledge/d2rloader-capabilities.md`, and the header comment of every part. Spot checks with capstone: the D2RCore export table (ordinals 2000-2007 present, 2007 at `0x8208a0`), `GetLevelIdFromUnit` and `GetLevelIdFromRoomContext` bodies (`0x811870`, `0x811840`), and the 3.3 dump's `RoomLevelId` (`0x2efc10`, `0x360fc0`) and `UnitRoom` (`0x34b440`). The doc comments on `TryGetMonumodConstant` and `CastAmplifyDamage` come from the SDK README; the chance rows 34 and 35 match the part's own reading of the function. Not checked: the other D2RCore internals (read by the earlier part research), a `monumod.txt` constants edit in game, and the 3.4 exe (no 3.4 dump was used; the D2RCore export table is the 3.4 file).
