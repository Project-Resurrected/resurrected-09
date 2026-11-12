# Absentee skills persist in town: 1.09d against D2R 3.3

Research pass for [#49](https://github.com/synpoox/resurrected-09/issues/49). Nothing is built. Verdict: **data** for the missile skills (Meteor, Fire Wall, Blaze, Volcano, Blessed Hammer, Immolation fire); **not settled** for Hydra, the sentries and traps, and for the area-change and owner-leaves-game cases.

## Builds and addresses

| Build | File | Notes |
|---|---|---|
| 1.09d | `D2Game.dll` (base `0x6fc30000`), `D2Common.dll` (base `0x6fd40000`) | virtual addresses; D2Game reaches D2Common through `Ordinal_NNNN` thunks, numbered per DLL |
| D2R 3.3 build 93847 | `D2RLoader_6ab3782c_dump.exe` | RVAs (image base `0x140000000`) |

Both were decompiled by me in Ghidra 12.2 headless on private copies of the projects (`-readOnly`, `-noanalysis`). The town level set is the same on both: levels 1, 0x28, 0x4b, 0x67, 0x6d.

## Case 1: the owner enters town (missiles)

### 1.09d: no owner check

Missile tick `FUN_6fc595d0` (D2Game RVA `0x295d0`, MissMode.cpp line 0x14fd) tests only the room the **missile** is in (`Ordinal_10082`, D2Common `0x3d8b0`, a town-level test). If the missile's own room is town it frees the missile (`FUN_6fcab3d0`). Otherwise it calls the per-class mode function `PTR_FUN_6fd00f08[class*3]` and frees the missile only when that returns 2. It never looks up the owner and has no flag to read. 1.09d `missiles.txt` has no `Town`, `SrcTown` or `CltSrcTown` column either. So in 1.09d a Meteor fire patch, Fire Wall, Blaze, Volcano and Immolation fire keep burning when their caster is in town, until their own duration ends. This is a code-absence argument: I read the one function that ends missiles and found no owner path. I did not search every caller that could free a missile.

### D2R: a data-driven owner-in-town kill

Missile tick `FUN_140466ce0` (RVA `0x466ce0`, MissMode.cpp line 0x2039):

```
owner = FUN_140490300(game, missile);                 // owner lookup
if ((DAT_141d996dc & rec[+0x25]) != 0 && owner != 0
    && (lvl = FUN_14034b440(owner)) != 0 && FUN_1402f0750(lvl))   // owner's level is town
        ownerInTown = true;
if ((FUN_1403bcd00(missile) && FUN_140467150(game, missile))     // not read
    || ownerInTown
    || ((DAT_141d996d8 & rec[+0x25]) == 0 && FUN_1402f0750(missileLevel))   // missile's own level is town
    || table[class](game, missile) == 2)
        { FUN_140536ea0; FUN_14048faa0; return; }                // end the missile
```

The mask constants at `0x141d996d0` are 1, 2, 4, 8, 0x10, ... So `DAT_141d996d8` is mask 4 and `DAT_141d996dc` is mask 8, applied to the byte at record `+0x25`, which is bits 8 to 15 of the flag word at `+0x24`. The loader `FUN_1403c2c70` (RVA `0x3c2c70`) maps bit 10 to the column `Town` and bit 11 to `SrcTown`. Meaning:

- `SrcTown` = 1: the missile ends while its **owner** is in town (the absentee rule).
- `Town` = 1: the missile is **allowed** to exist in a town room. With `Town` = 0 it ends in town, which is the 1.09d rule too.

### The data that carries it (93847 `missiles.txt`)

| Column | Rows set to 1 |
|---|---|
| `SrcTown` | 67 blaze, 69 firewall, 92 blessedhammer, 104 firesmall, 105 firemedium, 230 immolationfire, 240 meteorfire, 479 volcano, 640 blessedhammerex, 681 vampiremeteorfire |
| `CltSrcTown` | the ten above plus 461, 462, 464 (erruption) and 480 (volcano overlay fire) |
| `Town` | diablight, diabfire, diabwallmaker, diabwall and the vine beast rows 172, 176, 179, 180, 466 to 470 (not related to this issue; leave alone) |

History matches the patch notes: the 1.10 `missiles.txt` has the same `SrcTown` set minus blessedhammer and blessedhammerex (1.11 added Blessed Hammer); 1.13c equals D2R; 1.09d has none of the three columns.

### The fix (data)

In D2R `data/global/excel/base/missiles.txt` set `SrcTown` = 0 on rows 67, 69, 92, 104, 105, 230, 240, 479, 640, 681, and `CltSrcTown` = 0 on those plus 461, 462, 464, 480. Leave `Town` as it is. No server code change is needed for these missiles, because the kill is gated on the flag.

Caveats:

1. The client rule `CltSrcTown` was found in the loader only; I did not read its client consumers (`0x218030`, `0x1af580`, `0x1b7760`), so what the client does with a missile after the server stops ending it is not settled, though clearing both columns on the same rows is the consistent change.
2. The extra clause `FUN_1403bcd00(missile) && FUN_140467150` in the kill condition was not read; it could end some missiles for a reason unrelated to town.
3. The runtime test below is the check on all of this.

## Case 2: Hydra, sentries, traps (not settled)

These are pets or summons, not plain missiles. D2R has a `pettype.txt` (22 rows including hydra, assassintrap, pettrap, demon, binddemon) with `warp`, `range` and `unsummon` columns. 1.09d has no `pettype.txt`; its pet types are hard-coded 1..0x12. In 93847, hydra, assassintrap and pettrap have `warp` blank and `range` = 1. I located the loader (`FUN_1403019a0`, RVA `0x3019a0`, string descriptors for `range` at `0x141cf97c4` and `unsummon` at `0x141cfa7f8`) but did **not** resolve the record offsets to their readers. So whether D2R removes or keeps a Hydra or sentry while the owner is in town, and whether that differs from 1.09d, is **not settled**. The Hydra, Fire Wall and Bone Wall cast code in D2R (`0x553950`, `0x554130`, `0x555270`) only checks the cast target location for town, like 1.09d `0xbdc90`; it is not an owner-persistence rule. The patch-note claim that Hydra and the sentries stop in town is therefore unverified in code here.

## Case 3: the owner changes area or act (not settled)

I did not find the code that ends or keeps timed skill states or summons on an area change in either build, and did not read readers of `remhit`, `active` or `notondead`. 1.09d `states.txt` has only a name column; those columns arrived after 1.09d and are not the mechanism for the missile rule above. The `warp` column of `pettype.txt` (summons teleporting to the owner) is the likely D2R hook, unread.

## Case 4: the owner leaves the game (partial)

- 1.09d: player removal `FUN_6fc32800` calls `FUN_6fc70d90` (RVA `0x40d90`), which loops pet types 1..0x12 calling `FUN_6fc70aa0` and `FUN_6fc70c30`; the latter kills the pet.
- D2R: `FUN_1404ff000` (RVA `0x4ff000`) loops 1..N, where N is the `pettype.txt` row count (`+0x12e0`), calling `FUN_140501120` and then `FUN_1405005a0`.

Both clean up all pets of the leaving owner; D2R's loop covers the extra types (hydra, demon, binddemon). I did not read the per-type bodies, so whether any type survives the owner's exit on D2R is not settled. Missiles already in flight when the owner leaves were not examined.

## Runtime test (confirms the data fix and closes the open cases)

Use a throwaway character and a test build with the proposed `missiles.txt` edit.

1. Sorceress with Fire Wall, Meteor and Blaze; Paladin with Blessed Hammer; Druid with Volcano. Cast Fire Wall across the approach to the Rogue Encampment in Act 1 with Blaze active, then walk into town. Read, after 5 seconds, whether the Fire Wall and Blaze fire still exist and still damage a monster standing in them. Stock D2R should end them on town entry; with `SrcTown` and `CltSrcTown` at 0 they should keep burning until their own timers end.
2. Repeat with a second player in the game: owner in town, other player in the field; a monster standing in a Fire Wall must keep taking damage.
3. Hydra and sentry: cast Hydra (Sorceress) and a Lightning Sentry (Assassin), take the owner to town through a portal, and read whether the pet still exists and still attacks. Do this with `pettype.txt` unchanged to settle Case 2.
4. Area and act change: with the same summons alive, take a waypoint, then a stairway, then an act change; read whether each summon exists and where it is (`warp`).
5. Owner leaves: with a second client in the game, have the owner quit; read whether any hydra, sentry, trap, Fire Wall or meteor fire remains.
