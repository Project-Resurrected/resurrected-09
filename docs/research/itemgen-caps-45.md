# Item-generation caps (issue #45)

Research only. Nothing was built. Both builds were read in Ghidra and capstone on private copies of the projects: 1.09d (D2Common) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`), plus D2RCore.dll (stamp 0x6ab37824) where the D2R stub leaves the game image. Helper scripts only dumped code and tables; every verdict below was read by hand. #21 already cleared quality, magic find, alvl and rare counts; this is what is left of Gap 5. The rule under test: 1.09d "1.09d rules", D2R "requirements capped at 99, item skills give lower levels to classes that have the skill".

## Verdict

**1. Requirement cap. 1.09d has no cap on the level requirement; D2R caps one quality (crafted) at 98 (experience.txt `MaxLvl` 99, minus 1). Code in both builds, so the fix is a plugin part. Magic and rare are not capped in either build.**

- **1.09d** `FUN_6fd8b910` (D2Common RVA 0x4b910, Items.cpp): returns the maximum of components with no clamp. Crafted (quality 8) is `max(affix level req) + 10 + 3 per affix` over up to six affixes (`local_8` starts at 10, +3 per non-null affix, case 8), so a crafted item can exceed 99.
- **D2R** D2RCore `0x3d4170` (reached from the game stub `0x376de0`, slot `0x143e2a3c0` = D2RCore `0x833220`, a `jmp` to `0x3d4170`): the crafted path at `0x3d4582..0x3d45ac` calls the slot at D2RCore `0x701c80` with (byte at item `+0x1bd`, 0), subtracts 1 (`dec ecx` at `0x3d459f`) and keeps `min(that, affixMax + 10 + 3n)`.
  - **The slot is a D2RCore fixup, so the getter is identified.** The slot is zero in the file. D2RCore's `.d2rsym` fixup table has the entry at `0x83ca60` pairing slot `0x701c80` with init `0x1ccd80` (`add rdx,[rcx+8]; mov [rcx],rdx`), and `[0x701c88]` = `0x300c70`. So the slot holds exe RVA `0x300c70` rebased onto the exe image.
  - Exe `0x300c70(version, class)` clamps the class to 0..7 (above 7 gives 0), then returns `dword[0 * 9 + class]` of `datatables[version] + 0x14e0`. The loader that stores `+0x14e0` (`add rdi, 0x14e0` at `0x30bb7e`, in the function that also references the strings `Amazon` ... `Warlock`, `ExpRatio` at `0x1cf86c0` and `experience` at `0x1cf86d0`) builds experience.txt: nine columns (eight classes plus ExpRatio), so row 0 is the `MaxLvl` row.
  - The merged `experience.txt` has `MaxLvl` 99 in every class column (read in a private merge output and in the D2R base file; `docs/differences.md` keeps D2R's `MaxLvl` row). So the getter returns 99, `dec` makes it 98, and the crafted requirement is `min(98, affixMax + 10 + 3n)`.
  - The same getter is the clamp in the outer `UnitSkillLevel` (`0x832ed0`, see item skills below).
- **Strength and dexterity**: `FUN_6fd8b180` (RVA 0x4b180, CheckRequirements) reads byte fields (`+0x1a1`, `+0x1a2`), scaled by `item_req_percent` (stat 91), minus 10 for ethereal, no cap. D2R `FUN_14036bc50` (RVA 0x36bc50) reads u16 fields (`+0x11a`, `+0x11c`), same minus 10, no cap; its percent is `0x33d4f0(player, item, 0, 6) + stat 91`. The extra term goes through core `0x833070` to `0x3d4ab0` in mode 6, which returns minus the player's stat 203 (`passive_mastery_item_req_percent`). In the merged data only the Warlock's Levitate (skill 383, `passivestat2`) grants stat 203, and the Warlock is hidden (#75), so the term is latent. Only data limits apply: 1.09d bytes top out at 255, merged max 253 (Thunder Maul).
- **Which 1.09d items can exceed 99.** Only a path that adds to an affix or skill value can: crafted items (affix max plus 10 plus 3n). Raw 1.09d rows with `levelreq` of 72 or more (read from the 1.09d tables):
  - magicprefix, all spawnable: Shocking 92, Hibernal 83, Red 82, Flaming 81, Pestilent 80, Jagged 73.
  - magicsuffix, spawnable: of Vita 83 (and a second of Vita row at 97 with `level` 110, above item level 99, so never rolled), of Craftsmanship 77, of Performance 73, and the 72s of Frozen Orbs, of Poison Novas, of Lower Resistance and of Bone Spirits.
  - magicsuffix, class suffixes that are spawnable: of Freezing Arrows (86) and of Lightning Strike (82).
  - magicsuffix, not spawnable: of Lightning Fury 84, of Immolating Arrows 77, of Fending 75, and the 72s of War Cry, Hydras, Hurricane, Revivification, Fist of the Heavens, Fire Golem Summoning, Battle Command and Armageddon.
  - The class suffixes use `classlevelreq` (`+0x68`) when the wearer's class matches the affix class (`+0x67`) and `levelreq` (`+0x65`) otherwise, in both builds. For the owning class, of Freezing Arrows is 33, not 86, and of Lightning Strike 32 (Immolating Arrows 27, Fending 26, the 72s 30). So the high `levelreq` only bites for a non-owner. Bases (max 69), sets (max 81) and automagic (max 67) stay under 99 in the rows read; uniques were not re-read per row. The merge-wide maximum of 95 (Constricting Ring) and 90 (Standard of Heroes) are not shown to be 1.09d rows.
- **Rare and magic: no +10+3n, no cap, same in both builds.** 1.09d case 6 combines the affix values with `FUN_6fd8bf10` and adds nothing; case 4 (magic) takes prefix, suffix and the automagic slot. In D2R the `+10+3n` value is computed into `ebx` for every quality in the `0x150` mask (4, 6, 8), but only the crafted branch at `0x3d4582` uses it. Magic (4) jumps to `0x3d4582` after prefix and suffix, rare (6) after all six affixes, and both then go to `0x3d45b1..0x3d4602`: the maximum over the affixes plus the automagic slot at `data-0x1c`, with no `+10+3n` and no cap. Both builds pick `classlevelreq` when the wearer's class matches the affix class.

**2. Item skills. The requirement side and the granted-level side are code and differ for stat 97; the property mapping is data and already recorded.**

- **Requirement from a skill.** 1.09d `0x4b910` epilogue: maximum over the ten single-skill stats (107-109, 181-187; table `DAT_6fdc04f8`, count `DAT_6fdd7088` = 10) of the skill's reqlevel (skill record byte `+0x98`), no class test, no +6. D2R `0x3d4170`: stat 107 gives `max(reqlevel)` unchanged; stat 97 (`item_nonclassskill`, oskill) gives `reqlevel` when the wearer's class has the skill and `reqlevel + 6` when not (or when there is no player; the +6 is at `0x3d49e2`/`0x3d49ee`, the owner test at `0x3d4a2a..0x3d4a3a`). 1.09d has no oskill and no +6, so D2R's +6 is a deviation for any item using stat 97. It does not fire today: in the merged tables the only rows that still use `oskill` are the runeword Hustle (`complete` 0), the unique Sling (`disabled` 1, `spawnable` 0) and Horazon's Splendor's full-set bonus (all five set items `disabled` 1, `spawnable` 0). `merge/test_merge_109d.py` (around line 325) guards the 1.09d rows.
- **Granted level.** D2R `0x33d1e0` (UnitSkillLevel, slot `0x3e2a370` = D2RCore `0x832ed0`) calls D2RCore `0x3ddd80`: stat 97 is capped at 3 (`cmp eax,3 / cmovge` at `0x3ddef8`) when the unit is a player whose class owns the skill, and also, at `0x3ddeca`, for a non-owner (or a unit whose class is 8 or more) when the skill's base level `[skill+0x40]` is above 0. It is uncapped only for a non-owner with base 0. Stat 107 (single skill) is added in full, no cap. This is the "lower levels to classes that have the skill" rule. The outer `0x832ed0` then clamps the total skill level with the same `0x701c80` getter: `min(MaxLvl = 99, max(0, level))`. The 1.09d granted-level function was not found, so the 1.09d side is not settled.
- **Charges.** Stats 204-213 are not in 1.09d's requirement stat table and the D2R requirement loops read only stats 107 and 97, so a charged skill adds no level requirement on either side as far as read. Not settled for D2R (only the two loops were read).

## 1.09d against D2R

| Rule | 1.09d | D2R 3.3 | Result |
|---|---|---|---|
| Level requirement function | `0x6fd8b910` (D2Common RVA 0x4b910) | D2RCore `0x3d4170` via stub `0x376de0` | differs |
| Cap on requirement | none | crafted only: `min(98, affixMax+10+3n)` at `0x3d4582..0x3d45ac` (98 = experience `MaxLvl` 99 - 1) | differs |
| Rare and magic add 10+3n, or are capped | no / no (cases 4, 6) | no / no (`0x3d45b1..0x3d4602`) | same |
| CheckRequirements (str/dex) | `0x6fd8b180` (RVA 0x4b180), bytes, stat 91 percent, no cap | `0x36bc50`, u16, stat 91 percent plus the player's stat 203 (latent), no cap | same shape; stat 203 term latent |
| Level terms from stat 92 and 209 | none (`0x4b910` and `0x4b180` read neither) | `0x3d48f6..0x3d490f` adds the item's stat 92 (`item_levelreq`); `0x3d4ab0` mode 7 returns minus the player's stat 209 (`passive_mastery_item_level_req_percent`), applied at `0x3d4940..0x3d498c`. `0x3d4170` never reads stat 91 | differs in code, latent in data |
| Single-skill req, any class | reqlevel | stat 107: reqlevel | same |
| Stat 97 req, class lacks skill | no such stat | reqlevel + 6 | differs |
| oskill granted level | no oskill | capped at 3 for an owner class | differs |
| Single skill granted level | not found | full, no cap | not settled |
| Charged skill adds requirement | no (stats 204-213 not in table) | not seen in the two loops | not settled |
| Serialiser level clamp | `0x6fd95a80` clamps item level to 99/127 (not a requirement) | not read | n/a |
| Total skill level clamp | not found | `0x832ed0`: `min(MaxLvl 99, max(0, level))` | not settled |

## Existing rows (not duplicated)

`docs/differences.md`: the `itemstatcost` item events row (collapse of the ten single-skill, charged-skill and class-skill stats onto D2R 107/204/83/188), the `item_nonclassskill` (97) placeholder row, and the Gate row listing the collapsed stats. None records a requirement cap or the oskill rules; both would be new rows.

## Not settled

- Whether the other callers (`0x371aa0`, `0x1402bd480`, `0x1402bf552`, `0x141454b80`) clamp the returned value. The final return `0x3d498e` has no cap, and CheckRequirements (`0x36bc50`, caller `0x1403771d3`) compares the return of `0x376de0` with stat 12 directly, with no clamp.
- The 1.09d granted skill level function (stats 107-109/181-187 into a skill level); the candidates in D2Common were not read to an answer.
- The set and unique branch of `0x3d4170` that returns 0 for a class condition.
- Whether Constricting Ring (95) and the 97 suffix row are enabled after the merge.

## Build plan

1. **Level requirement, no cap (plugin, code).** Patch D2RCore `0x3d4170`'s crafted `min` (`0x3d45a4..0x3d45a9`: `cmp ecx,ebx / cmovl ebx,ecx`) so a crafted item keeps `affixMax + 10 + 3n` instead of `min(98, ...)`. Stamp-gated and byte-checked. The cap value is settled (98), so only crafted items whose top affix is 77 or more (n=4) change.
2. **Stat 92 and stat 209 on the level: latent, no change.** `0x3d4170` adds the item's stat 92 and applies the player's stat 209 percent; 1.09d has neither. Neither is reachable in the merged data (no enabled item row uses the `levelreq` property, whose stat is 92: it appears only in disabled cube recipes; no skill grants stat 209; stat 203 only on the hidden Warlock's Levitate). Optionally add a merge test that fails if an enabled row uses `levelreq` or a skill grants stat 209. Stat 91 is not read by `0x3d4170` and needs nothing.
3. **oskill +6 and cap of 3 (data).** No enabled 1.09d property reaches stat 97, so no change; keep the merge test that fails if one does.
4. **Single-skill granted level (plugin, code).** Settle the 1.09d function first; D2R adds in full, so a difference would be code.

## Runtime test (written, not run)

1. Give a test character a crafted item with a Shocking affix and three others (cube recipe or spawn); read the required level in the tooltip and the stat dump. Expect 114 under 1.09d rules; expect 98 on unpatched D2R, and 114 after build step 1.
2. Optional: in a debugger read the return of the slot at D2RCore `0x701c80` with (item +0x1bd, 0); expect 99 (the code subtracts 1).
3. Repeat with a rare and a magic item that have a 90+ affix; expect the affix value (plus automagic if higher), no +10+3n, no cap, as read.
4. Equip a charged-skill item (stat 204) whose skill reqlevel is above the wearer's level; confirm no requirement is added.
5. For stat 107 items (Stormrider style), read the granted level for a class that owns the skill and one that does not; confirm both full.
6. With a hand-made stat 97 item (none in the enabled set), check the +6 and the cap of 3.
