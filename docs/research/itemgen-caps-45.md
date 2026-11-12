# Item-generation caps (issue #45)

Research only. Nothing was built. Both builds were read in Ghidra and capstone on private copies of the projects: 1.09d (D2Common) and the D2R build 93847 dump (stamp 0x6ab3782c, `D2RLoader_6ab3782c_dump.exe`), plus D2RCore.dll (stamp 0x6ab37824) where the D2R stub leaves the game image. Helper scripts only dumped code and tables; every verdict below was read by hand. #21 already cleared quality, magic find, alvl and rare counts; this is what is left of Gap 5. The rule under test: 1.09d "1.09d rules", D2R "requirements capped at 99, item skills give lower levels to classes that have the skill".

## Verdict

**1. Requirement cap. 1.09d has no cap on the level requirement; D2R caps one quality (crafted) at a runtime value minus 1 (99 if the value is 100). Code in both builds, so the fix is a plugin part. Not settled: whether any other D2R quality is capped, and the exact cap value.**

- **1.09d** `FUN_6fd8b910` (D2Common RVA 0x4b910, Items.cpp): returns the maximum of components with no clamp. Crafted (quality 8) is `max(affix level req) + 10 + 3 per affix` over up to six affixes (`local_8` starts at 10, +3 per non-null affix, case 8), so a crafted item can exceed 99.
- **D2R** D2RCore `0x3d4170` (reached from the game stub `0x376de0`, slot `0x143e2a3c0` = D2RCore `0x833220`, a `jmp` to `0x3d4170`): the crafted path at `0x3d4582..0x3d45ac` calls a runtime-filled slot at D2RCore `0x701c80` with (byte at item `+0x1bd`, 0), subtracts 1 and keeps `min(that, affixMax + 10 + 3n)`. The slot is zero in the file, so the getter is not identified; "max level minus 1 = 99" is an inference.
- **Strength and dexterity**: `FUN_6fd8b180` (RVA 0x4b180, CheckRequirements) reads byte fields (`+0x1a1`, `+0x1a2`), scaled by `item_req_percent` (stat 91), minus 10 for ethereal, no cap. D2R `FUN_14036bc50` (RVA 0x36bc50) reads u16 fields (`+0x11a`, `+0x11c`), same scaling, same minus 10, no cap. Only data limits apply: 1.09d bytes top out at 255, merged max 253 (Thunder Maul).
- **Which 1.09d items can exceed 99.** Only a path that adds to an affix or skill value can: crafted items (affix max plus 10 plus 3n). Raw 1.09d rows with `levelreq` of 72 or more: magicprefix Shocking 92, Hibernal 83, Red 82, Flaming 81, Pestilent 80, Jagged 73; magicsuffix of Vita 83, of Freezing Arrows 86, of Lightning Fury 84, of Lightning Strike 82, of Immolating Arrows 77, of Fending 75, and a row of Vita at 97 with `level` 110 (above item level 99, so never rolled). Four affixes add 22, six add 28, so an affix of 78 (n=4) or 72 (n=6) or more crafts past 99 (Shocking 92 gives 114 with four). Bases (max 69), sets (max 81) and automagic (max 67) stay under 99 in the rows read; uniques were not re-read per row. The merge-wide maximum of 95 (Constricting Ring) and 90 (Standard of Heroes) are not shown to be 1.09d rows.
- **Rare** (quality 6): 1.09d case 6 combines affix values with `FUN_6fd8bf10` and adds nothing, so no +10 and no +3n. D2R rare is in the same quality mask as crafted (`0x150`) in `0x3d4170`; whether it adds 10+3n was not read to a verdict. Not settled.

**2. Item skills. The requirement side and the granted-level side are code and differ for stat 97; the property mapping is data and already recorded.**

- **Requirement from a skill.** 1.09d `0x4b910` epilogue: maximum over the ten single-skill stats (107-109, 181-187; table `DAT_6fdc04f8`, count `DAT_6fdd7088` = 10) of the skill's reqlevel (skill record byte `+0x98`), no class test, no +6. D2R `0x3d4170`: stat 107 gives `max(reqlevel)` unchanged; stat 97 (`item_nonclassskill`, oskill) gives `reqlevel` when the wearer's class has the skill and `reqlevel + 6` when not (or when there is no player). 1.09d has no oskill and no +6, so D2R's +6 is a deviation for any item using stat 97. No enabled 1.09d property reaches stat 97 (existing row), so it does not fire today.
- **Granted level.** D2R `0x33d1e0` (UnitSkillLevel, slot `0x3e2a370` = D2RCore `0x832ed0`) calls D2RCore `0x3ddd80`: stat 97 is capped at 3 when the unit is a player whose class owns the skill (`cmp eax,3 / cmovge` at `0x3ddef8`), uncapped for another class; stat 107 (single skill) is added in full, no cap. This is the "lower levels to classes that have the skill" rule. The 1.09d granted-level function was not found, so the 1.09d side is not settled.
- **Charges.** Stats 204-213 are not in 1.09d's requirement stat table and the D2R requirement loops read only stats 107 and 97, so a charged skill adds no level requirement on either side as far as read. Not settled for D2R (only the two loops were read).

## 1.09d against D2R

| Rule | 1.09d | D2R 3.3 | Result |
|---|---|---|---|
| Level requirement function | `0x6fd8b910` (D2Common RVA 0x4b910) | D2RCore `0x3d4170` via stub `0x376de0` | differs |
| Cap on requirement | none | crafted only: `min(slot-1, affixMax+10+3n)` at `0x3d4582..0x3d45ac` | differs |
| Rare adds 10+3n | no (case 6) | not read | not settled |
| CheckRequirements | `0x6fd8b180` (RVA 0x4b180), bytes, no cap | `0x36bc50`, u16, no cap | same shape |
| Req percent on level | not applied to the level | applied (stat 0x5c sum, then percent at `0x3d48f6`) | differs |
| Single-skill req, any class | reqlevel | stat 107: reqlevel | same |
| Stat 97 req, class lacks skill | no such stat | reqlevel + 6 | differs |
| oskill granted level | no oskill | capped at 3 for an owner class | differs |
| Single skill granted level | not found | full, no cap | not settled |
| Charged skill adds requirement | no (stats 204-213 not in table) | not seen in the two loops | not settled |
| Serialiser level clamp | `0x6fd95a80` clamps item level to 99/127 (not a requirement) | not read | n/a |

## Existing rows (not duplicated)

`docs/deviations.md`: the `itemstatcost` item events row (collapse of the ten single-skill, charged-skill and class-skill stats onto D2R 107/204/83/188), the `item_nonclassskill` (97) placeholder row, and the Gate row listing the collapsed stats. None records a requirement cap or the oskill rules; both would be new rows.

## Not settled

- The getter behind D2RCore `0x701c80` (filled at runtime), so the numeric crafted cap.
- Whether D2R caps rare, magic or other qualities, or whether the callers (`0x371aa0`, `0x1402bd480`, `0x1402bf552`, `0x141454b80`, `0x1403771d3`) clamp the returned value. The final return `0x3d498e` has no cap.
- The 1.09d granted skill level function (stats 107-109/181-187 into a skill level); the candidates in D2Common were not read to an answer.
- The set and unique branch of `0x3d4170` that returns 0 for a class condition.
- Whether Constricting Ring (95) and the 97 suffix row are enabled after the merge.

## Build plan

1. **Level requirement, no cap (plugin, code).** Patch D2RCore `0x3d4170`'s crafted `min` (`0x3d45a4..0x3d45a9`: `cmp ecx,ebx / cmovl ebx,ecx`) so a crafted item keeps `affixMax + 10 + 3n`. Stamp-gated and byte-checked. Needs the cap value first (runtime step 2).
2. **Req percent on level (plugin, code).** Decide separately; D2R applies `item_req_percent` to the level, 1.09d did not. Only matters if a 1.09d item carries stat 91 on a level-requiring base.
3. **oskill +6 and cap of 3 (data).** No enabled 1.09d property reaches stat 97, so no change; keep the merge test that fails if one does.
4. **Single-skill granted level (plugin, code).** Settle the 1.09d function first; D2R adds in full, so a difference would be code.

## Runtime test (written, not run)

1. Give a test character a crafted item with a Shocking affix and three others (cube recipe or spawn); read the required level in the tooltip and the stat dump. Expect 114 under 1.09d rules; record the D2R value (expect 99).
2. In a debugger read the return of the slot at D2RCore `0x701c80` with (item +0x1bd, 0) to settle the cap value.
3. Repeat with a rare that has a 90+ affix to settle whether rare adds 10+3n or is capped.
4. Equip a charged-skill item (stat 204) whose skill reqlevel is above the wearer's level; confirm no requirement is added.
5. For stat 107 items (Stormrider style), read the granted level for a class that owns the skill and one that does not; confirm both full.
6. With a hand-made stat 97 item (none in the enabled set), check the +6 and the cap of 3.
