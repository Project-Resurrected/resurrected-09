# Absentee skills persist in town: 1.09d against D2R 3.3

Research pass for [#49](https://github.com/Project-Resurrected/resurrected-09/issues/49). Nothing is built. Verdict: **data plus code** for the missile skills (Meteor, Fire Wall, Blaze, Volcano, Blessed Hammer, Immolation fire): D2R has two owner-in-town rules and 1.09d has neither, one in the missile tick (a data flag) and one in the damage gate (code). **Not settled** for Hydra, the sentries and traps, and for the area-change and owner-leaves-game cases.

## Builds and addresses

| Build | File | Notes |
|---|---|---|
| 1.09d | `D2Game.dll` (base `0x6fc30000`), `D2Common.dll` (base `0x6fd40000`) | virtual addresses; D2Game reaches D2Common through `Ordinal_NNNN` thunks, numbered per DLL |
| D2R 3.3 build 93847 | `D2RLoader_6ab3782c_dump.exe` | RVAs (image base `0x140000000`) |

Both were decompiled by me in Ghidra 12.2 headless on private copies of the projects (`-readOnly`, `-noanalysis`). The damage-gate rule below was read again from scratch in fix cycle 1 of PR 149, in a private copy with its own settings and output folders. The town level set is the same on both: levels 1, 0x28, 0x4b, 0x67, 0x6d.

## Case 1: the owner enters town (missiles)

D2R has two separate rules that stop a town-standing caster's missile skill. 1.09d has neither.

### 1.09d: no owner check

Missile tick `FUN_6fc595d0` (D2Game RVA `0x295d0`, MissMode.cpp line 0x14fd) tests only the room the **missile** is in (`Ordinal_10082`, D2Common `0x3d8b0`, a town-level test). If the missile's own room is town it frees the missile (`FUN_6fcab3d0`). Otherwise it calls the per-class mode function `PTR_FUN_6fd00f08[class*3]` and frees the missile only when that returns 2. It never looks up the owner and has no flag to read. 1.09d `missiles.txt` has no `Town`, `SrcTown` or `CltSrcTown` column either. So in 1.09d a Meteor fire patch, Fire Wall, Blaze, Volcano and Immolation fire keep burning when their caster is in town, until their own duration ends. This is a code-absence argument: I read the one function that ends missiles and found no owner path. The PR 149 review searched the rest (all 36 direct callers of `FUN_6fcab3d0` and all 28 callers of the town test) and found none that walks an owner's missiles.

1.09d's missile hit `FUN_6fc53310` (RVA `0x23310`) looks up the owner (`FUN_6fcac060`) and passes the **owner** as the attacker to the damage function `FUN_6fcaeb00` (RVA `0x7eb00`). That function starts with the hostility check `FUN_6fcad8e0` (RVA `0x7d8e0`; it has 18 callers because it also serves targeting and AI). I decompiled it: a monster attacker or defender is mapped to its master (`FUN_6fcbc860`); the same unit returns 0; player against player goes to the PvP check `FUN_6fcaaee0`; everything else goes to the alignment check `Ordinal_10563`. It has **no town test and no missile-to-owner step**. The only town test on the damage path is on the **defender** (`Ordinal_10082` in `0x6fcaeb00`). So in 1.09d an attacker standing in town deals damage.

### D2R rule A: the missile tick (data-driven)

Missile tick `FUN_140466ce0` (RVA `0x466ce0`, MissMode.cpp line 0x2039):

```
owner = FUN_140490300(game, missile);                 // owner lookup
if ((DAT_141d996dc & rec[+0x25]) != 0 && owner != 0
    && (lvl = FUN_14034b440(owner)) != 0 && FUN_1402f0750(lvl))   // owner's level is town
        ownerInTown = true;
if ((FUN_1403bcd00(missile) && FUN_140467150(game, missile))     // linked unit out of range
    || ownerInTown
    || ((DAT_141d996d8 & rec[+0x25]) == 0 && FUN_1402f0750(missileLevel))   // missile's own level is town
    || table[class](game, missile) == 2)
        { FUN_140536ea0; FUN_14048faa0; return; }                // end the missile
```

The mask constants at `0x141d996d0` are 1, 2, 4, 8, 0x10, ... So `DAT_141d996d8` is mask 4 and `DAT_141d996dc` is mask 8, applied to the byte at record `+0x25`, which is bits 8 to 15 of the flag word at `+0x24`. The loader `FUN_1403c2c70` (RVA `0x3c2c70`) maps bit 10 to the column `Town` and bit 11 to `SrcTown`. Meaning:

- `SrcTown` = 1: the missile ends while its **owner** is in town (the absentee rule).
- `Town` = 1: the missile is **allowed** to exist in a town room. With `Town` = 0 it ends in town, which is the 1.09d rule too.

The extra clause `FUN_1403bcd00(missile) && FUN_140467150` is not about town (PR 149 review: it applies only to a missile with a link struct at `+0x10`, and ends it when the linked unit is out of range), so it is not part of this problem.

### D2R rule B: the damage gate (code), a second owner-in-town rule

The missile also has to deal damage. D2R's missile hit `FUN_140462e40` (RVA `0x462e40`) gets the owner from `FUN_140490300` (owner type at unit `+0xe8`, owner id at `+0xec`) and calls the damage function `FUN_14044ce80` (RVA `0x44ce80`, SUnitDmg.cpp) at `0x4630ac` and the second damage function `FUN_14044a9b0` (RVA `0x44a9b0`) at `0x4630ce`, both with the **owner** as attacker (`RSI`) and the hit unit as defender (`R15`). Both start with the hostility check `FUN_14048e060` (RVA `0x48e060`). When it returns 0 and damage flag `0x1000` is not set in the damage struct, `0x44ce80` clears the hit bits (`&= 0xfffc`) and `0x44a9b0` returns. I decompiled and disassembled `0x48e060`:

1. A **monster** attacker (unit type 1) is replaced by its master (`FUN_1404a53c0`). An attacker that is a **missile** (type 3) with unit flag `0x400` is replaced by its owner, found by owner type and id (`0x462e40` does not take this branch, it already passes the owner). The defender gets the same monster-to-master step.
2. It returns 0 when the attacker is null, or the attacker is the defender, or **the attacker is a player (type 0, `FUN_14034b9d0`) whose room is null or is a town room** (`FUN_14034b440`, then the town test `FUN_1402f0750`), or the defender has no room, or the defender is a player in a town room.
3. Otherwise player against player goes to `FUN_140508020`, anything else to the alignment check `FUN_1402f32d0`.

The site in item 2, with bytes (RVAs; every `JNZ`/`JZ` to `0x48e23e` ends the function with `return 0`):

```
48e1aa  e8 21 d8 eb ff   CALL 14034b9d0     ; unit type of RBX (the resolved attacker)
48e1af  85 c0            TEST EAX,EAX
48e1b1  75 19            JNZ  48e1cc        ; not a player: skip this clause
48e1b3  48 8b cb         MOV  RCX,RBX
48e1b6  e8 85 d2 eb ff   CALL 14034b440     ; the attacker's room
48e1bb  48 85 c0         TEST RAX,RAX
48e1be  74 7e            JZ   48e23e        ; no room: return 0
48e1c0  48 8b c8         MOV  RCX,RAX
48e1c3  e8 88 25 e6 ff   CALL 1402f0750     ; town test on the attacker's room
48e1c8  85 c0            TEST EAX,EAX
48e1ca  75 72            JNZ  48e23e        ; town: return 0
```

The defender's mirror (`0x48e1e8` to `0x48e1f2`) is the same test on `RSI` and must stay: a player in town stays unhurt.

So with `SrcTown` and `CltSrcTown` cleared, the Fire Wall stays, but every hit it makes with its caster in town goes to `return 0` and deals no damage. Rule A alone is not a fix; the data change needs rule B undone for these missiles, or the skill stays harmless while it burns.

### What rule B also affects (so a hook must not overreach)

`0x48e060` is called only from the two damage functions, which have 36 and 35 call sites: the missile hit `0x462e40`, the area-damage callback `0x464610` (queued by `0x4576b0`), and about thirty skill functions between `0x51e4b0` and `0x583580`, plus `0x5f2270`, `0x4186f0` and others. Anything damaging that passes a player attacker in town is denied the same way:

- **Melee and direct skill hits** from a player standing in town (1.09d has no such test; D2R's clause makes them deal nothing).
- **Pets and summons**: a monster attacker is mapped to its master first, so a Hydra, golem, sentry or other minion deals no damage while its master is in town. This is the damage-side half of Case 2: 1.09d has no such rule, so a Hydra whose owner went to town keeps hurting. It is a likely deviation, but whether the pet itself persists is still unread (below).
- **Other missiles** that reach the damage functions with the owner as attacker, including those not in the `SrcTown` list (a pet's bolts, a trap missile, Frozen Orb), are denied while the owner is in town.
- **Auras and thorns-type effects** are affected only when they reach `0x44ce80` or `0x44a9b0` with the player as attacker; I did not enumerate them.
- **The bypass**: damage flag `0x1000` skips the denial; I did not trace which callers set it.

Two byte patches would work and are rejected as overreach, because each removes the town test for every player attacker and every pet: `75 72` to `90 90` at `0x48e1ca`, and `75 19` to `eb 19` at `0x48e1b1` (which also drops the no-room test).

### The data history

| Column | Rows set in 93847 `missiles.txt` |
|---|---|
| `SrcTown` (1) | 67 blaze, 69 firewall, 92 blessedhammer, 104 firesmall, 105 firemedium, 230 immolationfire, 240 meteorfire, 479 volcano, 640 blessedhammerex, 681 vampiremeteorfire |
| `CltSrcTown` (a number, not a flag) | 12: 67, 69, 104, 105, 230, 240, 681. 8: 92, 640. 25: 462, 464, 479, 480. 1: 461 |
| `Town` | diablight, diabfire, diabwallmaker, diabwall and the vine beast rows 172, 176, 179, 180, 466 to 470 (not related to this issue; leave alone) |

`CltSrcTown` is stored by the loader as a number at record `+0x154`, so it takes the values 12, 8, 25 and 1 by row, and the meaning of those values was not read. Clearing it on the same rows as `SrcTown` is still the consistent change.

The list above is D2R's. The shipped table is the merged `excel/` superset, which also carries the Warlock rows: `SrcTown` 1 and `CltSrcTown` 12 on 695, 705, 716 and 718, and `CltSrcTown` on 725 (1), 726 (25) and 728 (25). All are placeholder rows that no 1.09d skill can create, so they are left alone.

History matches the patch notes: the 1.10 `missiles.txt` has the same `SrcTown` set minus blessedhammer and blessedhammerex (1.11 added Blessed Hammer); 1.13c equals D2R; 1.09d has none of the three columns.

### The fix (data plus code)

**Data (rule A).** `missiles` is a merged table in this project, so the fix is **not** an edit of D2R's `excel/base/missiles.txt`. `merge_109d.py` writes the table to `excel/` and `excel/base/` (the same bytes) and keeps D2R's cells in the columns 1.09d lacks, which is why the deviation ships today. Editing only `base/` would break the both-sets-identical gate (`table.*.*`) and leave Reign of the Warlock characters on the old rule. The fix is a deliberate write in `merge_109d.py`, to both sets:

- blank `SrcTown` on rows 67, 69, 92, 104, 105, 230, 240, 479 and 640;
- blank `CltSrcTown` on those rows plus 461, 462, 464 and 480 (blank is D2R's own unset value: 728 of 742 rows are blank in `SrcTown`);
- `Town` untouched;
- row 681 vampiremeteorfire is **dropped from the fix**: it has no 1.09d row (`placeholders-109d.tsv`: "row stays as D2R's"), nothing in a 1.09d mod creates it, and editing a placeholder row would need its own gate statement for no gain.

With it come:

- **A matching gate statement** in `table_gate.py` `check_d2r_kept`, written independently of the merge like the other deliberate writes (merge/README.md): those cells are blank on those rows in both `excel/` and `excel/base/`, and every other `SrcTown`, `CltSrcTown` and `Town` cell is still D2R's. A test in `test_table_gate.py` changes one such cell and the gate must name it.
- **The #49 line in `docs/differences.md`** (there is none today). It states that D2R's absentee rule on these nine missiles is removed on purpose, with the hook below, and that the Warlock rows and the unsettled Hydra, sentry and area-change cases are not covered.

**Code (rule B).** A new part in `plugin/09-rules` (for example `absentee_missiles.cpp`), scoped to those missiles:

1. Detour the entry of the missile hit `0x462e40`. On entry read the missile's class the way the tick does (`FUN_140349860(missile, ...)`) and compare it with the set 67, 69, 92, 104, 105, 230, 240, 479, 640. If it is in the set, store the owner (`FUN_140490300`) in a thread-local; clear it on every exit.
2. Redirect the 5-byte `CALL 1402f0750` at `0x48e1c3` (`e8 88 25 e6 ff`) to a stub. The stub returns 0 (not town) when the thread-local is set and the attacker in `RBX` (callee-saved, still the resolved attacker at that point) is the stored owner; otherwise it forwards to `0x1402f0750`. The no-room test at `0x48e1be` and the defender test at `0x48e1eb` stay as they are.
3. Both damage functions reach `0x48e060` from inside `0x462e40`, so both are covered.

Not covered by that hook, and not read: whether Fire Wall, Blaze, Meteor fire and Volcano deal their damage through `0x462e40` or through the area-damage callback `0x464610`. If the runtime test shows no damage on a row after both changes, the flag has to be raised around the callback queued by `0x4576b0` as well. Pets, summons and a player's own melee stay as D2R has them until their own verdict (Case 2).

Caveats:

1. The client rule `CltSrcTown` was found in the loader only. Of the functions I had listed as its consumers, `0x218030` (D2Client Skills.cpp) reads `+0x154` and `+0x25` on a **skill** record, not a missile record, and `0x1af580` and `0x1b7760` are unread. So what the client does with a missile after the server stops ending it is not settled; clearing both columns on the same rows is the consistent change.
2. The runtime test below is the check on all of this.

## Case 2: Hydra, sentries, traps (not settled)

These are pets or summons, not plain missiles. D2R has a `pettype.txt` (22 rows including hydra, assassintrap, pettrap, demon, binddemon) with `warp`, `range` and `unsummon` columns. 1.09d has no `pettype.txt`; its pet types are hard-coded 1..0x12. In 93847, hydra, assassintrap and pettrap have `warp` blank and `range` = 1. I located the loader (`FUN_1403019a0`, RVA `0x3019a0`, string descriptors for `range` at `0x141cf97c4` and `unsummon` at `0x141cfa7f8`) but did **not** resolve the record offsets to their readers. So whether D2R removes or keeps a Hydra or sentry while the owner is in town, and whether that differs from 1.09d, is **not settled** for the pet itself. The damage-side rule B above does apply to them (a monster attacker is mapped to its master, who is a player in town), which 1.09d lacks. The Hydra, Fire Wall and Bone Wall cast code in D2R (`0x553950`, `0x554130`, `0x555270`) only checks the cast target location for town, like 1.09d `0xbdc90`; it is not an owner-persistence rule. The patch-note claim that Hydra and the sentries stop in town is therefore unverified in code here beyond rule B.

## Case 3: the owner changes area or act (not settled)

I did not find the code that ends or keeps timed skill states or summons on an area change in either build, and did not read readers of `remhit`, `active` or `notondead`. 1.09d `states.txt` has only a name column; those columns arrived after 1.09d and are not the mechanism for the missile rule above. The `warp` column of `pettype.txt` (summons teleporting to the owner) is the likely D2R hook, unread.

## Case 4: the owner leaves the game (partial)

- 1.09d: player removal `FUN_6fc32800` calls `FUN_6fc70d90` (RVA `0x40d90`), which loops pet types 1..0x12 calling `FUN_6fc70aa0` and `FUN_6fc70c30`; the latter kills the pet.
- D2R: `FUN_1404ff000` (RVA `0x4ff000`) loops 1..N, where N is the `pettype.txt` row count (`+0x12e0`), calling `FUN_140501120` and then `FUN_1405005a0`.

Both clean up all pets of the leaving owner; D2R's loop covers the extra types (hydra, demon, binddemon). I did not read the per-type bodies, so whether any type survives the owner's exit on D2R is not settled. Missiles already in flight when the owner leaves were not examined.

## Runtime test (confirms the data and code fixes and closes the open cases)

Use a throwaway character and a test build with the merge change and the hook. In both builds a missile in a room that unloads once no player is near is freed with the room, whatever its owner does. That is not a deviation, but it can mask a single-player test, so use step 1 (a second player) and treat step 2 as weaker evidence.

1. Two players in one game. Player A (Sorceress with Fire Wall, Meteor and Blaze) stands in Act 1 beside the approach to the Rogue Encampment, casts Fire Wall across it with Blaze active, then walks into town. Player B stays in the field next to the wall, in the same room, with a monster standing in the Fire Wall. Read, after 5 seconds, whether the Fire Wall and Blaze fire still exist and whether the monster keeps taking damage. Run it three times: stock D2R (the wall should end on town entry), data change only (the wall should stay but deal no damage, which is rule B), and data plus hook (the wall stays and the monster keeps taking damage until the wall's own timer ends). Repeat with a Paladin (Blessed Hammer) and a Druid (Volcano).
2. Single-player variant of step 1 (wall at the town edge, no second player). Room unload can mask it.
3. Hydra and sentry: cast Hydra (Sorceress) and a Lightning Sentry (Assassin), take the owner to town through a portal, and read whether the pet still exists and still attacks. Do this with the hook off and `pettype.txt` unchanged to settle Case 2; expect no damage from rule B even where the pet exists.
4. Area and act change: with the same summons alive, take a waypoint, then a stairway, then an act change; read whether each summon exists and where it is (`warp`).
5. Owner leaves: with a second client in the game, have the owner quit; read whether any hydra, sentry, trap, Fire Wall or meteor fire remains.
