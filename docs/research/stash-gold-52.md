# Personal stash gold cap: 1.09d by level, D2R flat 2.5M

Research for [#52](https://github.com/Project-Resurrected/resurrected-09/issues/52) (parent [#19](https://github.com/Project-Resurrected/resurrected-09/issues/19)). Nothing is built. The shared stash holding gold is a keep ([#18](https://github.com/Project-Resurrected/resurrected-09/issues/18)) and is left alone.

## Verdict

**Code, not data.** Both builds compute the cap in a small function, not in a table; D2R's is the constant 2,500,000. The fix is one function in D2R (RVA `0x34b310`) replaced by the 1.09d formula, in a new `plugin/09-rules` part. One thing stays "not settled" and needs the runtime test at the end: the hook library's minimum entry size. D2R's shared stash load shares this function's cap at one call site, and that call must be patched (step 4, required).

How this was read: both builds were decompiled by hand in a private copy of the Ghidra projects (1.09d `D2-109d`: D2Common, D2Game, D2Client; D2R build 93847, dump stamp `0x6ab3782c`). No sub-agent was used. Every address below was read in a decompile and, where marked "asm", in the disassembly. Addresses are RVAs; 1.09d VA = RVA + `0x6fc30000` (D2Game) or `+ 0x6fd40000` (D2Common); D2R VA = RVA + `0x140000000`.

## 1.09d

### The formula (D2Common `0x724e0`, export ordinal 10339)

Asm, read twice (the second time in a private Ghidra copy): `stat = GetUnitStat(unit, 0xc)` (D2Common `0x67ec0`, ordinal 10519; stat 12 is the character level, the same read the inventory cap uses), then:

```
(asm: cmp ecx,0x1e; jle -> the level <= 30 branch, so level 30 takes it)
if level <= 30:  cap = (level / 10 + 1) * 50000      (integer division)
else:            cap = (level / 2  + 1) * 50000
```

| Level | Stash gold cap |
|---|---|
| 1 to 9 | 50,000 |
| 10 to 19 | 100,000 |
| 20 to 29 | 150,000 |
| 30 | 200,000 |
| 31 | 800,000 |
| 32, 33 | 850,000 |
| each next pair of levels | +50,000 |
| 98, 99 | 2,500,000 |

So the cap reaches D2R's 2.5M at level 98 and the two builds agree from there up. Below it D2R is higher (2.5M at level 1).

There is no txt column behind it: the 50000, 10 and 2 are immediates (`lea`/`shl` multiply by 3125 then 16, so a scalar search for 50000 does not find it).

### The inventory cap (D2Common `0x71b40`, ordinal 10439)

`GetUnitStat(unit, 0xc) * 10000`, asm read. Players only matter; the caller guards with `unit type == 0`.

### Where 1.09d enforces it (D2Game)

All through `Ordinal_10339` (stash) and `Ordinal_10439` (inventory). Stat 0xe is inventory gold, 0xf is stash gold.

| Site | RVA | What it does |
|---|---|---|
| Stat set with clamp | `0x40600` | Gold stat set: negative, or above the cap (player units only), becomes **0**, not the cap |
| Stat add with clamp | `0x56020` | Same on a delta |
| Stash object handler | `0x53c00` (object class 0x10b) | Deposit (asm `0x53cfe` fetches the stash cap, `0x53d12` compares): all of it if `stash + amount <= cap`, else only `cap - stash` moves, else nothing. Withdraw (asm `0x53d90`): refused (message 0x12) if `inventory + amount` exceeds the inventory cap |
| Gold pickup | `0x11f60` | Takes `min(pile, invCap - inv)`, the rest stays in the pile (asm read). Inventory cap only |
| Load clamp, character file | `0x4fd40` (checks at `0x4ffd3` and `0x50012`) | After stats load: gold below 0 or above its cap is set to **0** (inventory against 10439, stash against 10339) |
| Load clamp, player enter | `0x526c0` (asm `0x526f1` to `0x52746`) | Same check again, `push 0; push 0xe/0xf; call setstat` |

Notes. The load clamp zeroes an over-cap value; it does not clamp it. Other users of the same functions (NPC buying, hireling, death gold drop at `0x40370`) go through the two setters above. D2Client does not need its own table: it calls the same D2Common exports (not read in full; not settled that no client check hard-codes a number, but the 1.09d scalar search for 2,500,000 found nothing in any of the three DLLs).

## D2R 93847

### The cap function (`0x34b310`)

```
34b310: b8 a0 25 26 00     mov eax, 2500000
34b315: c3                 ret
34b316: cc x10             (padding up to 0x34b320)
```

It takes the unit in `rcx` and ignores it (every call site loads `rcx` with the unit; asm read at `0x52820a`: `mov rcx, rbx; call 0x34b310`). Its siblings:

| Function | RVA | Body |
|---|---|---|
| Stash cap (this issue) | `0x34b310` | constant 2,500,000 |
| Inventory cap | `0x34b320` | `GetUnitStat(unit, 0xc) * 10000` via `0x2f5020`. **Matches 1.09d** (level times 10000) |
| Shared stash total | `0x34b2f0` | `FUN_140388c70() * 2500000`, no direct callers. Tab count read from the code as a saved count (or 3) plus 2 when the version byte is 3; 5 tabs would give the 12.5M `docs/differences.md` states (inferred, not run). Unaffected by this issue |

A scalar search for 2,500,000 over the whole dump finds only three places: `0x34b2f0`, `0x34b310`, and a client-side compare at `0x133962` (see below). So there is no second copy of the personal cap.

### Where D2R enforces it

D2R's code is the same code as 1.09d with the unit type test spelled `0x34b9d0(unit) == 0` (returns the unit's type dword; 0 is a player). Call sites, from the reference list of `0x34b310` (21 sites in 14 functions):

| Function | Role |
|---|---|
| `0x5281b0` | stat add with clamp (analogue of 1.09d `0x56020`); over cap becomes 0 |
| `0x5311f0` | player enter, `D2Game\src\Player\PlrSave2.cpp` (analogue of `0x526c0`): stat 0xf above cap or below 0 becomes 0 |
| `0x420280` | second load clamp (likely the analogue of `0x4fd40`; both stats checked, over cap becomes 0) |
| `0x425cb0`, `0x42c110`, `0x4ba580`, `0x53c2b0`, `0x53d850` | deposit, withdraw, trades and similar; each reads stat 0xf and compares against `0x34b310(unit)` |
| `0x4d95c0` | PlrMsg stash gold message |
| `0x5416d0` | clamp helper (only the comparison read) |
| `0x14f5330`, `0x14f5610`, `0x23afe0` | client UI: free room, and the `GoldMax` text of the stash panel, so the panel shows the new cap by itself |

### The shared-stash coupling (settled by review: patch required)

Two places check a stash-tab gold field against 2.5M:

- `0x52fdb0` (`PlrSave2.cpp`, call at **`0x530012`**, `E8 F9 B2 E1 FF`): the **shared-stash load**. It builds a unit per page from a record and sets stat 0xf from the record's gold, first rejecting the record if `gold > 0x34b310(player)`. Evidence, from the PR review (re-read there):
  - each record must start with `0xAA55AA55`, the `.d2i` shared-stash page magic (a personal stash lives in `.d2s` stats and has no such header);
  - after the loop it tops up missing tabs to `FUN_140388c70(player)`, the same tab-count function `0x34b2f0` multiplies by 2.5M;
  - it sets stat 0xb8 on each page unit;
  - it is reached only through data pointers (`0x142134048`, `0x14213405c`, `0x143c50b04`).
  The call passes `param_3`, the player, so the non-player type guard in the hook does not help.
  Record layout: the section size returned by `FUN_140485070` must be at least `0x40` (that is the size check, not a word at +0x10). Gold is the dword at +0xc. The dword at +4 is a version (0 to 2, normalized to 2). The u16 at +0x12 becomes stat 0xb8. The byte at +0x14 selects the tab kind. The client parses the same layout at `0x133610`, next to `SharedStashSoftCoreV2` and `ModernSharedStashHardCoreV2`.
- `0x133962`: client, a literal `cmp eax, 2500000` on the same field. Not a personal-cap check; left alone.

**Failure mode if left on the level cap.** The reject path is `goto LAB_1405304c0`, which skips **every remaining page and the empty-tab top-up**, not just the one tab. A level 1 character loading a shared file with more than 50,000 gold on any tab would lose the rest of the shared stash for that session. If the game then saves, the shared file may be rewritten without those tabs (save-back not verified). That breaks the kept shared stash (#18), so the patch below is required.

Also, the stash-tab units themselves are items: `0x4ba580` (call `0x4bb11b`, no type guard), `0x4d95c0` and client `0x14f5330` can pass a shared tab item, not the player. The old function ignored the argument; the new one must not read a level off an item (the hook's `*(uint32_t*)unit != 0` guard covers this; `0x34b9d0` returns exactly that dword).

`FUN_140530590` (the non-magic record path) also uses the tab count but never calls `0x34b310`; it needs nothing.

## Patch plan (`plugin/09-rules`, new part, e.g. `stash_gold.cpp`)

1. Hook `0x34b310`, which is 6 bytes of code plus 10 `0xCC`, 16 free bytes in all. Expected entry `B8 A0 25 26 00 C3`. The original is never called.
2. Replacement, `int32_t __fastcall(void* unit)`:
   ```
   if (!unit || *(uint32_t*)unit != 0) return 2500000;     // not a player: the flat D2R value
   int L = d2r::api.unitStat(unit, 12, 0);                 // same stat as 0x34b320
   return (L <= 30 ? (L / 10 + 1) : (L / 2 + 1)) * 50000;
   ```
   Keep the part in the 1.09d-only mode set like the other rules, with a switch on `plugin.cpp` like `drcap`.
3. If the hook library cannot steal fewer than its jump size from a 6-byte function: write the 14-byte absolute jump `FF 25 00 00 00 00 <abs64>` over the 16-byte slot with `PatchBytes` (the Patched array built at install). Nothing else lives in the slot (it ends at the `0x34b320` function start).
4. **Required.** Overwrite the 5-byte call at `0x530012` (`E8 F9 B2 E1 FF`) with `B8 A0 25 26 00` (`mov eax,2500000`), via `PatchBytes` with an expected-bytes check. Safe because: same length; the next instruction is `3B 45 CC` (`cmp eax,[rbp-0x34]`), so only `eax` is consumed; the call clobbered more registers than the `mov` does; and there is no rel32 call to a stub that may not reach the plugin DLL within +/-2 GB. Every other site stays on the level cap. (Alternative: a `_ReturnAddress() == base+0x530017` test inside the hook.)
5. The inventory cap needs nothing: `0x34b320` already is `level * 10000`.
6. `docs/differences.md` has no stash cap row today; add none, or remove the row the issue's acceptance mentions once the game check passes. The load-clamp risk is its own section below.
7. Client: `0x23afe0` and `0x14f5610` read the local player's level (stat 0xc), which is replicated, so the stash panel's `GoldMax` follows the new cap with no client patch.

## Load-clamp risk: OWNER DECISION

Neither build clamps an over-cap balance on load: both set it to **0**. In D2R that is `0x5311f0` (player enter) and `0x420280` (save load), both `setstat(unit, 0xf, 0)`; in 1.09d `0x526c0` and `0x4fd40`. (The stat-add clamp `0x5281b0` also zeroes on overflow, but the deposit paths pre-check, so in play only the load matters.)

**Who is hit.** An existing D2R character whose personal stash holds more than its new level cap. On the first load with the rule on, it loses its **whole stash balance, not the excess**. Examples: level 30 with 250,000 (cap 200,000) keeps 0; level 60 with 2,000,000 (cap 1,550,000) keeps 0. It becomes **permanent at the next save**, and turning the rule off afterwards does not bring the gold back. This cannot happen in real 1.09d, where the cap only rises and saves start under it; it is new exposure from existing D2R saves.

**Options** (not chosen here):
- **Accept 1.09d's zeroing.** No extra patch. Matches 1.09d; players with over-cap balances lose them.
- **Clamp to the cap on load.** A small deviation from 1.09d. It needs a second patch at the `setstat(..., 0xf, 0)` calls in `0x5311f0` and `0x420280` so the value becomes the cap instead of 0 (and the same for 1.09d-mode consistency if wanted).
- **Warn players to withdraw first.** No code; the notice must reach players before the rule is switched on.

## Not settled

| Item | Why open |
|---|---|
| D2Client in 1.09d | not read in full; no hard-coded cap found by scalar search |
| Hook library minimum entry size | not read; step 3 covers it |
| Hireling and NPC paths | only the cap comparison was read, not the rest of each handler |

## Runtime test (needs a person and the game; not run)

Build the plugin, then, on a free slot with a Reign of the Warlock character and a Lord of Destruction character:

1. **Cap by level, load clamp.** Edit a level 1 character's stash gold (stat 15) to 50,000, save, load it: gold stays 50,000. Set 50,001: it loads as 0. Repeat at level 10 (100,000 / 100,001), level 30 (200,000 / 200,001), level 31 (800,000 / 800,001) and level 99 (2,500,000 / 2,500,001). Also level 29 (150,000 / 150,001) and the 30 to 31 step: a character at level 30 with 200,000 must keep it, and after leveling to 31 the cap reads 800,000.
2. **Deposit.** Level 1 character, stash 45,000, inventory 10,000: deposit 10,000. Stash should become 50,000 and inventory 5,000 (partial fill).
3. **Panel text.** The stash panel's gold maximum reads the new cap at each of those levels, and after a level-up the text changes.
4. **Inventory cap.** Unchanged: level times 10000 (level 1 holds 10,000).
5. **Shared stash (checks step 4).** First **back up the shared stash `.d2i` files** (both softcore and hardcore) and restore them afterwards. Put 2,500,000 gold into one shared tab (or the largest the shared file allows), then load a level 1 character. The shared gold must still be there and all five tabs must still load. Also run it once with step 4 left out on a copy: the remaining tabs should go missing, confirming the failure mode.
6. **Shared gold flow.** Deposit and withdraw shared gold on the level 1 character; the 12.5M total and per-tab caps are as before the plugin.

A `tests/game/` check is possible for 2 and 3 (read stat 15 and the panel text); 1 needs a save edit helper.
