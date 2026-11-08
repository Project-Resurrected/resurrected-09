# Skill and missile functions: 1.09d against D2R 3.3

Answers [#53](https://github.com/synpoox/resurrected-09/issues/53) (parent [#19](https://github.com/synpoox/resurrected-09/issues/19)). Closes Gap 1 of `research/109d-to-d2r-code-changes` as far as one session's reading goes: every skill and missile is listed with its functions on both builds and a verdict, and the verdicts that are not yet proven are marked **unresolved**. They are not guessed.

Every pair is in [`skill-functions.tsv`](skill-functions.tsv) (kind, id, both names, function, 1.09d address, D2R column, index and RVA, verdict, evidence).

## Builds and addresses

| Build | Files | Check |
|---|---|---|
| 1.09d | `D2Game.dll` (base `0x6fc30000`, stamp `0x3c06fed8`), `D2Client.dll` (base `0x6faa0000`, stamp `0x3c0700b0`), `D2Common.dll` | SHA-256 equal to `09-baseline.json` |
| D2R 3.3 build 93847 | `D2RLoader_6ab3782c_dump.exe` (memory dump, toolkit `engine-re.md`) | PE stamp `0x6ab3782c` = 93847 under D2RLoader 1.3.1 |

1.09d addresses are virtual addresses at the DLLs' bases above. D2R addresses are RVAs, the ones plugins use. Ghidra projects: `C:\ghidra-work\109d-project\D2-109d.gpr` and `C:\ghidra-work\project\D2R.gpr`, both queried read-only from private copies. Tables: 1.09d `skills.txt`/`missiles.txt` from the reference MPQs (read with the toolkit's `shared/classic_import/mpq.py`, archives hash-checked), D2R `excel/base/` (the Lord of Destruction table set) from the toolkit's 93847 extract. No game data is committed. Skill rows 0-318 and missile rows 0-643 are the same rows on both builds; only names changed (Sword Mastery is Blade Mastery, the two sentries gained `mon `, and 46 missile names were respelled).

## Verified facts

### 1.09d binds code to rows, not to columns

1.09d `skills.txt` and `missiles.txt` have **no function columns** (`srvstfunc`, `srvdofunc`, `cltstfunc`, `cltdofunc`, `srvprgfunc*`, `cltprgfunc*`, `pSrvDoFunc` and so on). The DLLs hold per-row charts instead:

| Side | Chart | Address | Record |
|---|---|---|---|
| server | skill dispatcher (game, unit, skill, 0 start / 1 use) | `0x6fced3a0` (Skills.cpp) | skills 0-5 through the common chart, the rest through the range table |
| server | common chart `sgppfnCommonSkillChart` | `0x6fd1f038` | 6 x {start, use} |
| server | class range table | `0x6fd03e60` | 10 x {first, count}: Amazon 6, Sorceress 36, Necromancer 66, Paladin 96, Barbarian 126, monsters 156 (61), item 217 (4), Druid 221, Assassin 251, expansion monsters 281 (38) |
| server | class dispatchers {start, use} | `0x6fd1f068` | 10 pairs, same order |
| server | class charts `sgptSkillChart` | Amazon `0x6fd1cee0`, Sorceress `0x6fd1f3c8`, Necromancer `0x6fd1ece0`, Paladin `0x6fd1f668`, Barbarian `0x6fd1d530`, Druid `0x6fd1d7f8`, Assassin `0x6fd1d210`, expansion monsters `0x6fd1db70` | 12 bytes {pfnStart, pfnUse, missile (0xffff none)} |
| server | monster chart | `0x6fd1e990` | 8 bytes {pfnStart, pfnUse} |
| server | item skills | `0x6fd1e718` | {skill id, pfnUse} list, count at `0x6fd1e738` |
| client | skill dispatchers | start `0x6fab9c30`, do `0x6fab9ae0` | common chart `0x6fb6c8a0` (6 x {start, do}), range table `0x6fb6c8d0`, class pairs `0x6fb77220` |
| client | class charts `sgpctSkillChart*` | Amazon `0x6fb6c9f8`, Assassin `0x6fb6cc50`, Barbarian `0x6fb6cec8`, Druid `0x6fb6d120`, expansion monsters `0x6fb6d3d0`, monsters `0x6fb6d898`, Necromancer `0x6fb6dd60`, Paladin `0x6fb6dfb8`, Sorceress `0x6fb6e210` | 20 bytes {overlay, sound, pfnStart, missile, pfnDo}; no item chart |
| server | missile chart `sgptMissileChart` | `0x6fd00f08` (mode `0x6fc595d0`, hit `0x6fc59230`) | 12 bytes {pfnDo, pfnHit, param} x 644 |
| client | missile chart | `0x6fb92500` (users `0x6fb3d4e0`, `0x6fb3d780`) | 20 bytes {pfnDo, pfnHit, +8, overlay, +0x10} x 644 |

So the 1.09d table import ([#55](https://github.com/synpoox/resurrected-09/issues/55)) has no 1.09d value for D2R's function columns. It needs this map: per row, the D2R index whose function does what the 1.09d chart entry does.

### D2R's tables (93847)

| Column | Table | Slots | Found by |
|---|---|---|---|
| skills `srvstfunc` | `0x238e710` | 94 | registry; start `0x43b3e0` |
| skills `srvdofunc` | `0x238ea00` | 191 (172-190 empty) | registry; dispatcher `0x43acb0` |
| skills `cltstfunc` | `0x235f590` | 70, bound at `0x235f7c0` | `0x218030` reads skill +0x148 |
| skills `cltdofunc` | `0x235f7d0` | 130 (110-129 empty) | registry |
| skills `srvprgfunc1-3` | the srvdofunc table | | values 36-41 and 143 are srvdofunc indices |
| skills `cltprgfunc1-3` | the cltdofunc table | | values 9-15, 83, 84, 91-93 |
| missiles `pSrvDoFunc` | `0x2390e80` | 54 | `0x466ce0` reads missile +0x2c |
| missiles `pSrvHitFunc` | `0x2391030` | 71 (61-70 empty) | registry |
| missiles `pCltDoFunc` | `0x2358430` | 92 | registry |
| missiles `pCltHitFunc` | `0x2358710` | bound at `0x2358a64` | `0x1b8e60` reads missile +0x2a |

D2RLoader redirects some slots to a thunk area (`0x3e2b6xx`, jumping through pointers outside the image, for example `0x3e2add0`): srvstfunc 64, srvdofunc 23 (Blaze) and 157, cltstfunc 61, pSrvHitFunc 49, pCltDoFunc 77. The running code of these slots is not in the dump, so they count as different until read in a live process. Four D2R slots are plain thunks to the real function (`0x4550e0` to `0x463100`, `0x2b39f0` to `0x2b3c20`, `0x568910` to `0x568920`, `0x568f30` to `0x568f40`); the comparison follows them.

### D2R reads from the tables what 1.09d hard-codes

Read pair, Charged Bolt (1.09d `0x6fcf06d0`, D2R srvdofunc 17 `0x5533d0`): both make n bolts toward random points (1.09d `0x6fcede40`, D2R `0x432b70`) and create one missile each (`0x6fc52a00` / `0x5371a0`). 1.09d passes its own skill id (`Ordinal_10996(0x26, …)`) and a fixed missile. D2R takes the count from calc1 (record +0x190) and the missile from `srvmissile`. The same pattern recurs across the classes: 1.09d has one function per skill with the skill id inside, D2R one generic function per behaviour, driven by `skills.txt`. Examples: Paladin auras (1.09d Thorns `0x6fcf2f70`, Blessed Aim `0x6fcf1ff0`, each with its id; D2R both srvdofunc 65 `0x563d90`), and the Assassin martial arts (1.09d one function each, `0x6fcd9390`-`0x6fcdabb0`; D2R srvdofunc 34/35 plus the prg columns). So "same" in this file means the same steps, with D2R taking the numbers from the columns. The import must still write 1.09d's hard-coded numbers into those columns.

### Read by hand

| Item | 1.09d | D2R | Verdict |
|---|---|---|---|
| Charged Bolt server | `0x6fcf06d0` | srvdo 17 `0x5533d0` | same (above) |
| BoltSentry server | `0x6fce1a10` | srvdo 17 `0x5533d0` | same: the Charged Bolt pattern, skill `0x105` |
| Telekinesis server | `0x6fcf0d80` | srvdo 21 `0x554880` | **different**: monster/player steps match (hostility `0x6fcad8e0` / `0x492790`, towns, knockback roll, damage); the item branch differs (1.09d refuses 6 item types via `Ordinal_10731`, D2R one check `0x33f170` then pick-up `0x471950` or message 0x14). `LineOfSight` is 0 for Telekinesis on both builds and the function has no line-of-sight test, so 2.3's line-of-sight change is in shared targeting code, not found here |
| Thorns, Blessed Aim server | `0x6fcf2f70`, `0x6fcf1ff0` | srvdo 65 `0x563d90` | **different** in structure: per-aura functions with area effect `0x6fceeb30`; Blessed Aim adds a stat callback `0x6fcf1f70`, where 2.6's "Blessed Aim no longer overwrites Penetrate" would live. Not proven to differ in effect |
| Blaze server | `0x6fcf07b0` (state list, skill `0x2e`) | srvdo 23, D2RLoader thunk | **different** (unreadable D2R side) |
| Fire Wall / Blaze missile server do | `0x6fc54ca0` | pSrvDo 5 `0x458160` | same: the frame loop matches line for line; D2R reads the frame bytes from the missile record (+0x1a9/+0x1aa). So 2.3's "overlapping Fire Wall/Blaze no longer stack" is **not** in the missile functions; it lives in the shared damage path |
| Power Strike, Impale use | `0x6fcebec0` (the Kick use function) | srvdo 2 `0x430240` (Kick's) | both builds use the generic melee function; their start functions are scored below |

## Method for the rest

1. Every function in both builds' charts and tables (413 1.09d D2Game, 316 D2Client, 526 D2R plus 4 thunk targets) was decompiled with Ghidra 12.2.
2. **Helper map.** For every pair, the callees of the 1.09d function and the D2R function were counted. A 1.09d helper and a D2R helper that keep appearing together (lift ≥ 2.5, at least 3 pairs, each present in at least 35% of the other's pairs) are taken as the same helper: 239 pairs. They agree with every address already known: create missile `0x6fc52a00`=`0x5371a0`, skill target point `0x6fcede40`=`0x432b70`, skill formula `Ordinal_10996`=`0x3b5160`, skill record `Ordinal_10997`=`0x97790`, skill target unit `0x6fcacde0`=`0x48fe20`, missile owner `0x6fcac060`=`0x490300`, set stat `Ordinal_10517`=`0x2f7d10`, client create missile `0x6fb3daf0`=`0x1b7760`, client target point `0x6fab90d0`=`0x214c80`.
3. **Score.** Of each pair's mapped helpers, the share both call. Data reads D2R adds (record, formula, data tables, allocator, the 0x40 "used" flag) and helpers called by more than 40 distinct functions on either side are left out.
4. **Verdict per function pair**, first rule that applies: hand-read; D2R slot is a D2RLoader thunk → different; code on one build only → different; score ≥ 0.7 → same; lower score → **unresolved**; no shared helpers → same if loop/switch/branch/call counts agree (≥ 0.8), else unresolved. A skill or missile is different if any of its pairs is, unresolved if any is, otherwise same.

Calibration (3 random pairs from each side of the threshold): of the 3 scored ≥ 0.7, BoltSentry was read and is the same; DiabWall's client do and Baal Cold Missiles' server use were not read. Of the 3 scored < 0.4, Bone Spear's client start and Vampire Meteor's client do do the same thing with the missile taken from `cltmissile` instead of a constant; Whirlwind's server use was not settled. **A low score therefore does not show a difference**, which is why those pairs are "unresolved" and not "different".

## Result

| | Same | Different | Unresolved | Total |
|---|---|---|---|---|
| Skills | 111 (39 with no function on either build: passives, plain missile skills) | 60 | 148 | 319 |
| Missiles | 525 | 11 | 108 | 644 |

"Different" here is structural (one-sided code, a thunk, or read). It means "port or check", not a proven change in effect.

## Assumptions and gaps

- **Unresolved was not read.** 148 skills and 108 missiles would need a person to read the two decompiles. The owner's call on #53: the 60 different and 148 unresolved skills keep D2R's functions as approximations (`docs/deviations.md`, status kept), and no port tickets are filed. The bindings and addresses here stay for any later port.
- "Code on one build only" usually means D2R added a generic start or client function (Throw's srvstfunc 65, Bone Wall's cltstfunc 22) or 1.09d had a client effect D2R drives from data. Each still needs a look.
- Not compared: `auraeventfunc` (D2R's armor/Life Tap/golem events; 1.09d does these in other code), `srvstopfunc`/`cltstopfunc` (Whirlwind only), `pSrvDmgFunc`, item spells, the monster AI that casts these skills ([#54](https://github.com/synpoox/resurrected-09/issues/54)).
- The patch changes the ticket names that are not in skill functions belong to shared code: Telekinesis line of sight (targeting), Fire Wall/Blaze stacking (damage path), auras against passives and Blessed Aim against Penetrate (stat-list stacking), Fire Mastery on Enchant (elemental damage `0x437d00`), Strafe and Power Strike attack rating (to-hit path). They are listed under their skills as unresolved or different; checking them would mean looking in those paths.
- Skill names, ids and D2R function indices are cited from both builds' tables as findings. No table file is committed.

## Every skill

Function cell: `<function> <1.09d address> / <D2R index>:<D2R RVA>`; `-` = none on that build. Functions: srvst/srvdo = server start/use (1.09d pfnStart/pfnUse), cltst/cltdo = client start/do.

### Common (skills 0-5)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 0 | Attack | **unresolved** | srvst 0x6fcec7d0 / 1:0x42f990<br>srvdo 0x6fcec920 / 1:0x42feb0<br>cltst 0x6fab9650 / 1:0x213580<br>cltdo 0x6fab96b0 / 1:0x213770 | helpers 0.286; 1.09d-only ['FUN_6fab94f0', 'Ordinal_10025', 'Ordinal_10175', 'Ordinal_10176']; D2R-only ['FUN_140213f50']; helpers 0.571; 1.09d-only ['Ordinal_10434', 'Ordinal_10487', 'Ordinal_10751'] |
| 1 | Kick | **unresolved** | srvst 0x6fcecce0 / 2:0x42fba0<br>srvdo 0x6fcebec0 / 2:0x430240 | helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480']; no shared helpers; shape 0.435 |
| 2 | Throw | **different** | srvst - / 65:0x42fa40<br>srvdo 0x6fcecb40 / 3:0x430610<br>cltst 0x6fab9820 / 2:0x2135e0<br>cltdo 0x6fab9840 / 2:0x213810 | code on D2R only; helpers 0.3; 1.09d-only ['FUN_6fab94f0', 'Ordinal_10025', 'Ordinal_10175', 'Ordinal_10176', 'Ordinal_10751']; D2R-only ['FUN_140213f50', 'FUN_140214c80'] |
| 3 | Unsummon | **unresolved** | srvst 0x6fcecd60 / 3:0x42fd50<br>srvdo 0x6fcecde0 / 4:0x4305c0<br>cltst 0x6fab9a70 / 3:0x213620 | helpers 0.0; 1.09d-only ['FUN_6fc71130']; no shared helpers; shape 0.361 |
| 4 | Left Hand Throw | **different** | srvst - / 65:0x42fa40<br>srvdo 0x6fcecea0 / 5:0x430810<br>cltst 0x6fab9820 / 2:0x2135e0<br>cltdo 0x6fab9840 / 2:0x213810 | code on D2R only; helpers 0.3; 1.09d-only ['FUN_6fab94f0', 'Ordinal_10025', 'Ordinal_10175', 'Ordinal_10176', 'Ordinal_10751']; D2R-only ['FUN_140213f50', 'FUN_140214c80'] |
| 5 | Left Hand Swing | **unresolved** | srvst 0x6fcec7d0 / 1:0x42f990<br>srvdo 0x6fcece20 / 1:0x42feb0<br>cltst 0x6fab96a0 / 4:0x213760<br>cltdo 0x6fab96b0 / 1:0x213770 | helpers 0.286; 1.09d-only ['FUN_6fab94f0', 'Ordinal_10025', 'Ordinal_10175', 'Ordinal_10176']; D2R-only ['FUN_140213f50']; helpers 0.571; 1.09d-only ['Ordinal_10434', 'Ordinal_10487', 'Ordinal_10751']; no shared helpers; shape 0.75 |

### Amazon (skills 6-35)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 6 | Magic Arrow | **same** | none on either build | no function on either build |
| 7 | Fire Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 8 | Inner Sight | **unresolved** | srvdo 0x6fcd5bc0 / 6:0x556f70 | helpers 0.0; 1.09d-only ['FUN_6fcebf30'] |
| 9 | Critical Strike | **same** | none on either build | no function on either build |
| 10 | Jab | **unresolved** | srvst 0x6fcd5d20 / 5:0x558900<br>srvdo 0x6fcd5df0 / 7:0x557260<br>cltst 0x6fabb510 / 12:0x2afb10<br>cltdo 0x6fabb540 / 16:0x2aec50 | helpers 0.0; 1.09d-only ['Ordinal_10984', 'Ordinal_10999']; no shared helpers; shape 0.781 |
| 11 | Cold Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 12 | Multiple Shot | **unresolved** | srvst 0x6fcd5ea0 / 4:0x558250<br>srvdo 0x6fcd5ef0 / 8:0x557840<br>cltst 0x6fabb620 / 11:0x2af6e0<br>cltdo 0x6fabb640 / 17:0x2af010 | helpers 0.333; 1.09d-only ['Ordinal_10890']; D2R-only ['FUN_1402af6e0']; helpers 0.6; 1.09d-only ['Ordinal_10890']; D2R-only ['FUN_140558250'] |
| 13 | Dodge | **same** | none on either build | no function on either build |
| 14 | Power Strike | **unresolved** | srvst 0x6fcd6050 / 6:0x558c70<br>srvdo 0x6fcebec0 / 2:0x430240 | helpers 0.0; 1.09d-only ['Ordinal_10984']; D2R-only ['FUN_140339040']; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 15 | Poison Javelin | **unresolved** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabb590 / 11:0x2af6e0 | helpers 0.333; 1.09d-only ['Ordinal_10365']; D2R-only ['FUN_1402af6e0'] |
| 16 | Exploding Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 17 | Slow Missiles | **unresolved** | srvdo 0x6fcd60e0 / 6:0x556f70 | helpers 0.0; 1.09d-only ['FUN_6fcebf30'] |
| 18 | Avoid | **same** | none on either build | no function on either build |
| 19 | Impale | **unresolved** | srvst 0x6fcd6250 / 7:0x558590<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fabb5e0 / 55:0x2afa90 | helpers 0.0; 1.09d-only ['FUN_6fb4ccc0']; helpers 0.4; 1.09d-only ['Ordinal_10434', 'Ordinal_10517', 'Ordinal_10984']; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 20 | Lightning Bolt | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 21 | Ice Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 22 | Guided Arrow | **unresolved** | srvst 0x6fcd6430 / 4:0x558250<br>srvdo 0x6fcd6450 / 10:0x556cf0<br>cltst 0x6fabba30 / 11:0x2af6e0<br>cltdo 0x6fabba40 / 18:0x2aea60 | helpers 0.0; D2R-only ['FUN_14042bcb0', 'FUN_14042bde0', 'FUN_140434d10', 'FUN_140558250'] |
| 23 | Penetrate | **same** | none on either build | no function on either build |
| 24 | Charged Strike | **unresolved** | srvst 0x6fcd6570 / 6:0x558c70<br>srvdo 0x6fcd6600 / 11:0x5562b0<br>cltdo 0x6fabbb20 / 19:0x2ae540 | helpers 0.0; 1.09d-only ['Ordinal_10984']; D2R-only ['FUN_140339040']; no shared helpers; shape 0.563 |
| 25 | Plague Javelin | **unresolved** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabb590 / 11:0x2af6e0 | helpers 0.333; 1.09d-only ['Ordinal_10365']; D2R-only ['FUN_1402af6e0'] |
| 26 | Strafe | **same** | srvst 0x6fcd66f0 / 8:0x558ee0<br>srvdo 0x6fcd6820 / 12:0x557c10<br>cltst 0x6fabb770 / 13:0x2afb40<br>cltdo 0x6fabb8a0 / 20:0x2af310 | helpers 0.75; helpers 0.8; helpers 1.0 |
| 27 | Immolation Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 28 | Dopplezon | **same** | srvdo 0x6fcd6d70 / 15:0x556560 | helpers 1.0 |
| 29 | Evade | **same** | none on either build | no function on either build |
| 30 | Fend | **unresolved** | srvst 0x6fcd69f0 / 9:0x5583d0<br>srvdo 0x6fcd6a80 / 13:0x5568e0<br>cltst 0x6fabbbe0 / 14:0x2af8b0<br>cltdo 0x6fabbc90 / 21:0x2ae7d0 | helpers 0.5; 1.09d-only ['FUN_6fcef980']; helpers 0.667; 1.09d-only ['FUN_6fabb4c0'] |
| 31 | Freezing Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 32 | Valkyrie | **same** | srvdo 0x6fcd6e70 / 16:0x558000 | helpers 0.714 |
| 33 | Pierce | **same** | none on either build | no function on either build |
| 34 | Lightning Strike | **different** | srvst 0x6fcd6bb0 / 10:0x558930<br>srvdo 0x6fcd6c60 / 14:0x557510<br>cltdo 0x6fabbd80 / - | code on 1.09d only; helpers 0.667; D2R-only ['FUN_1404331d0']; no shared helpers; shape 0.408 |
| 35 | Lightning Fury | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |

### Sorceress (skills 36-65)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 36 | Fire Bolt | **same** | none on either build | no function on either build |
| 37 | Warmth | **same** | none on either build | no function on either build |
| 38 | Charged Bolt | **same** (read) | srvdo 0x6fcf06d0 / 17:0x5533d0<br>cltdo 0x6fac4a10 / 23:0x21fb70 | helpers 1.0; read: n bolts to random target points; D2R takes count (calc1) and missile from skills.txt |
| 39 | Ice Bolt | **same** | none on either build | no function on either build |
| 40 | Frozen Armor | **different** | srvdo 0x6fcefcb0 / 18:0x553e60<br>cltst 0x6fac4ae0 / - | code on 1.09d only |
| 41 | Inferno | **unresolved** | srvst 0x6fcefc60 / 11:0x555300<br>srvdo 0x6fcefb30 / 19:0x554460<br>cltst 0x6fac4760 / 15:0x220be0<br>cltdo 0x6fac49a0 / 24:0x2203d0 | helpers 0.4; 1.09d-only ['Ordinal_10480']; D2R-only ['FUN_140150280', 'FUN_1403351b0']; no shared helpers; shape 0.562 |
| 42 | Static Field | **unresolved** | srvdo 0x6fcf0af0 / 20:0x5546b0 | helpers 0.0; 1.09d-only ['FUN_6fcaeb00', 'FUN_6fcafa40', 'Ordinal_10564']; D2R-only ['FUN_140337da0'] |
| 43 | Telekinesis | **different** (read) | srvst 0x6fcf0d50 / 12:0x555440<br>srvdo 0x6fcf0d80 / 21:0x554880<br>cltst 0x6fac4b80 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10397']; read: same hostility/town/knockback steps; item and object branches differ (1.09d refuses 6 item types, D2R one check 0x33f170 then pick-up 0x471950) |
| 44 | Frost Nova | **same** | srvdo 0x6fcf1020 / 22:0x553cf0<br>cltdo 0x6fac4eb0 / 25:0x220140 | helpers 1.0 |
| 45 | Ice Blast | **same** | none on either build | no function on either build |
| 46 | Blaze | **different** (read) | srvdo 0x6fcf07b0 / 23:0x3e2b700 | read: 1.09d lays a state list with skill 0x2e; D2R slot 23 is a D2RLoader thunk (2.3 changed Blaze stacking) |
| 47 | Fire Ball | **same** | none on either build | no function on either build |
| 48 | Nova | **same** | srvdo 0x6fcf0630 / 22:0x553cf0<br>cltdo 0x6fac4c30 / 25:0x220140 | helpers 1.0 |
| 49 | Lightning | **same** | none on either build | no function on either build |
| 50 | Shiver Armor | **different** | srvdo 0x6fcefde0 / 18:0x553e60<br>cltst 0x6fac4b00 / - | code on 1.09d only |
| 51 | Fire Wall | **same** | srvdo 0x6fcf08c0 / 24:0x553950<br>cltdo 0x6fac4c60 / 26:0x21fdc0 | helpers 1.0 |
| 52 | Enchant | **different** | srvdo 0x6fcf09e0 / 25:0x553650<br>cltdo 0x6fac4e90 / - | code on 1.09d only; helpers 0.5; 1.09d-only ['FUN_6fcadb40'] |
| 53 | Chain Lightning | **same** | srvdo 0x6fcf0a80 / 26:0x553250<br>cltdo 0x6fac4d70 / 27:0x21fa50 | helpers 1.0 |
| 54 | Teleport | **same** | srvdo 0x6fceff50 / 27:0x554c40 | helpers 1.0 |
| 55 | Glacial Spike | **same** | none on either build | no function on either build |
| 56 | Meteor | **unresolved** | srvdo 0x6fceffd0 / 28:0x554560<br>cltdo 0x6fac4dc0 / 28:0x2206e0 | helpers 0.667; 1.09d-only ['FUN_6faa4400'] |
| 57 | Thunder Storm | **unresolved** | srvst 0x6fcf0020 / 13:0x555640<br>srvdo 0x6fcf0070 / 29:0x554cf0 | helpers 0.5; 1.09d-only ['FUN_6fc345a0'] |
| 58 | Energy Shield | **different** | srvdo 0x6fcf0230 / 23:0x3e2b700<br>cltst 0x6fac4c10 / - | D2R slot is a D2RLoader thunk (code not in the dump); code on 1.09d only |
| 59 | Blizzard | **same** | srvdo 0x6fcf02a0 / 28:0x554560<br>cltdo 0x6fac4e20 / 28:0x2206e0 | helpers 1.0 |
| 60 | Chilling Armor | **different** | srvdo 0x6fcf02e0 / 18:0x553e60<br>cltst 0x6fac4b00 / - | code on 1.09d only |
| 61 | Fire Mastery | **same** | none on either build | no function on either build |
| 62 | Hydra | **same** | srvst 0x6fcf0390 / 14:0x555270<br>srvdo 0x6fcf0400 / 144:0x554130<br>cltst 0x6fac4b20 / 17:0x220b30 | helpers 0.714; helpers 1.0 |
| 63 | Lightning Mastery | **same** | none on either build | no function on either build |
| 64 | Frozen Orb | **different** | srvdo 0x6fcf0600 / -<br>cltdo 0x6fac4e60 / 29:0x2202b0 | code on 1.09d only |
| 65 | Cold Mastery | **same** | none on either build | no function on either build |

### Necromancer (skills 66-95)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 66 | Amplify Damage | **unresolved** | srvdo 0x6fcea020 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac30b0 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 67 | Teeth | **unresolved** | srvdo 0x6fce8d30 / 8:0x557840<br>cltst 0x6fac2af0 / 19:0x2b1290<br>cltdo 0x6fac2bf0 / 17:0x2af010 | helpers 0.0; 1.09d-only ['FUN_6fab90d0']; helpers 0.5; 1.09d-only ['FUN_6fcec300'] |
| 68 | Bone Armor | **unresolved** | srvdo 0x6fce90d0 / 18:0x553e60 | helpers 0.2; 1.09d-only ['Ordinal_10478']; D2R-only ['FUN_1402f7c00', 'FUN_140553e60', 'FUN_140574600'] |
| 69 | Skeleton Mastery | **same** | none on either build | no function on either build |
| 70 | Raise Skeleton | **unresolved** | srvst 0x6fce9c30 / 15:0x560430<br>srvdo 0x6fce9c50 / 31:0x55e440<br>cltst 0x6fac2f00 / 20:0x2b0fc0<br>cltdo 0x6fac2fb0 / 31:0x2b0ac0 | helpers 0.5; 1.09d-only ['FUN_6fcaeb00', 'FUN_6fcafa40', 'Ordinal_10517', 'Ordinal_10564', 'Ordinal_10950']; no shared helpers; shape 0.421 |
| 71 | Dim Vision | **unresolved** | srvdo 0x6fcea260 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac31c0 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 72 | Weaken | **unresolved** | srvdo 0x6fcea2a0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac31b0 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 73 | Poison Dagger | **unresolved** | srvst 0x6fceac70 / 16:0x5601a0<br>srvdo 0x6fcebec0 / 32:0x55cc50 | helpers 0.5; 1.09d-only ['FUN_6fcebec0'] |
| 74 | Corpse Explosion | **unresolved** | srvst 0x6fce8e60 / 17:0x55ffb0<br>srvdo 0x6fce90a0 / 55:0x559dc0<br>cltst 0x6fac2cd0 / 21:0x2b0cf0<br>cltdo 0x6fac2e70 / 32:0x2b0110 | helpers 0.0; D2R-only ['FUN_14033a4f0'] |
| 75 | Clay Golem | **unresolved** | srvdo 0x6fce9230 / 56:0x55c080 | helpers 0.143; D2R-only ['FUN_1402ef4d0', 'FUN_14033a9a0', 'FUN_1404350e0', 'FUN_1404371e0', 'FUN_14048fde0', 'FUN_14058d950'] |
| 76 | Iron Maiden | **unresolved** | srvdo 0x6fcea2e0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac31d0 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 77 | Terror | **unresolved** | srvdo 0x6fcea3a0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac31e0 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 78 | Bone Wall | **different** | srvdo 0x6fceae60 / 60:0x55d1c0<br>cltst - / 22:0x2b0c40 | code on D2R only; helpers 0.545; 1.09d-only ['Ordinal_10175', 'Ordinal_10176', 'Ordinal_10517', 'Ordinal_10564']; D2R-only ['FUN_140432b70'] |
| 79 | Golem Mastery | **same** | none on either build | no function on either build |
| 80 | Raise Skeletal Mage | **unresolved** | srvst 0x6fce9c30 / 15:0x560430<br>srvdo 0x6fce9c50 / 31:0x55e440<br>cltst 0x6fac2f00 / 20:0x2b0fc0<br>cltdo 0x6fac2fb0 / 31:0x2b0ac0 | helpers 0.5; 1.09d-only ['FUN_6fcaeb00', 'FUN_6fcafa40', 'Ordinal_10517', 'Ordinal_10564', 'Ordinal_10950']; no shared helpers; shape 0.421 |
| 81 | Confuse | **unresolved** | srvdo 0x6fcea840 / 61:0x55d6b0<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac3430 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 82 | Life Tap | **unresolved** | srvdo 0x6fcea780 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac3240 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 83 | Poison Explosion | **unresolved** | srvst 0x6fce8e60 / 17:0x55ffb0<br>srvdo 0x6fceacf0 / 63:0x55e2b0<br>cltst 0x6fac3250 / 21:0x2b0cf0<br>cltdo 0x6fac32b0 / 33:0x2b0800 | helpers 0.25; 1.09d-only ['FUN_6fcab3d0', 'Ordinal_10066']; D2R-only ['FUN_14033a4f0']; no shared helpers; shape 0.417 |
| 84 | Bone Spear | **unresolved** | cltst 0x6fac2af0 / 19:0x2b1290 | helpers 0.0; 1.09d-only ['FUN_6fab90d0'] |
| 85 | BloodGolem | **unresolved** | srvdo 0x6fce96e0 / 56:0x55c080 | helpers 0.143; D2R-only ['FUN_1402ef4d0', 'FUN_14033a9a0', 'FUN_1404350e0', 'FUN_1404371e0', 'FUN_14048fde0', 'FUN_14058d950'] |
| 86 | Attract | **different** | srvst 0x6fcea430 / 18:0x213760<br>srvdo 0x6fcea4b0 / 59:0x55ccb0<br>cltst 0x6fac31f0 / 18:0x2b0df0<br>cltdo - / 30:0x2b05d0 | code on D2R only; helpers 0.0; 1.09d-only ['Ordinal_10950']; helpers 0.333; 1.09d-only ['Ordinal_10950']; D2R-only ['FUN_1402b0df0']; helpers 0.375; 1.09d-only ['FUN_6fcabfd0', 'FUN_6fcbc860', 'FUN_6fcebf30', 'Ordinal_10950']; D2R-only ['FUN_1404371e0'] |
| 87 | Decrepify | **unresolved** | srvdo 0x6fcea9f0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac3440 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 88 | Bone Prison | **unresolved** | srvst 0x6fceb0d0 / 19:0x55ff70<br>srvdo 0x6fceb100 / 62:0x55cf90<br>cltst 0x6fac3060 / 22:0x2b0c40 | helpers 0.0; D2R-only ['FUN_140214c80', 'FUN_14038dfb0']; helpers 0.2; 1.09d-only ['FUN_6fc3fc50', 'FUN_6fc64e60', 'FUN_6fcee690', 'Ordinal_10042', 'Ordinal_10517', 'Ordinal_10564']; D2R-only ['FUN_14034ef50', 'FUN_140432b70'] |
| 89 | Summon Resist | **same** | none on either build | no function on either build |
| 90 | IronGolem | **unresolved** | srvst 0x6fce96f0 / 20:0x55fff0<br>srvdo 0x6fce9740 / 57:0x55c3f0<br>cltst 0x6fac3080 / 23:0x2b0f00 | helpers 0.0; D2R-only ['FUN_140341a40', 'FUN_140491b50']; helpers 0.167; D2R-only ['FUN_140341a40', 'FUN_1404350e0', 'FUN_14048fde0', 'FUN_140491b50', 'FUN_14058d950']; no shared helpers; shape 0.646 |
| 91 | Lower Resist | **unresolved** | srvdo 0x6fceaae0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac3450 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_140214c80'] |
| 92 | Poison Nova | **same** | srvdo 0x6fce8e30 / 22:0x553cf0<br>cltdo 0x6fac2ed0 / 25:0x220140 | helpers 1.0 |
| 93 | Bone Spirit | **same** | srvdo 0x6fcead60 / 10:0x556cf0<br>cltdo 0x6fac3460 / 18:0x2aea60 | helpers 1.0 |
| 94 | FireGolem | **unresolved** | srvdo 0x6fce97a0 / 56:0x55c080 | helpers 0.143; D2R-only ['FUN_1402ef4d0', 'FUN_14033a9a0', 'FUN_1404350e0', 'FUN_1404371e0', 'FUN_14048fde0', 'FUN_14058d950'] |
| 95 | Revive | **unresolved** | srvst 0x6fce97b0 / 21:0x560470<br>srvdo 0x6fce9810 / 58:0x55e7e0<br>cltst 0x6fac3540 / 24:0x2b10a0 | helpers 0.0; 1.09d-only ['Ordinal_11017']; helpers 0.438; 1.09d-only ['FUN_6fcadeb0', 'FUN_6fcaeb00', 'FUN_6fcafa40', 'FUN_6fcbc860', 'Ordinal_10126', 'Ordinal_10134', 'Ordinal_10210', 'Ordinal_10564', 'Ordinal_11017'] |

### Paladin (skills 96-125)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 96 | Sacrifice | **different** | srvst 0x6fcf1540 / 29:0x565240<br>srvdo 0x6fcf15f0 / 64:0x5645c0<br>cltst 0x6fac3f40 / -<br>cltdo 0x6fac3f80 / 34:0x22db40 | code on 1.09d only; helpers 0.667; 1.09d-only ['Ordinal_10984']; no shared helpers; shape 0.661 |
| 97 | Smite | **different** | srvst 0x6fcf16c0 / -<br>srvdo 0x6fcebec0 / 150:0x564930<br>cltst 0x6fac4210 / - | code on 1.09d only; helpers 0.2; 1.09d-only ['FUN_6fcebec0']; D2R-only ['FUN_1403351b0', 'FUN_140348650', 'FUN_14044d710'] |
| 98 | Might | **same** | srvdo 0x6fcf1ec0 / 65:0x563d90 | helpers 1.0 |
| 99 | Prayer | **unresolved** | srvdo 0x6fcf18e0 / 65:0x563d90 | helpers 0.4; 1.09d-only ['Ordinal_10517', 'Ordinal_10564']; D2R-only ['FUN_140436a80'] |
| 100 | Resist Fire | **same** | srvdo 0x6fcf2630 / 65:0x563d90 | helpers 1.0 |
| 101 | Holy Bolt | **same** | none on either build | no function on either build |
| 102 | Holy Fire | **unresolved** | srvdo 0x6fcf2a70 / 66:0x5630e0 | helpers 0.5; 1.09d-only ['FUN_6fcebf30'] |
| 103 | Thorns | **different** (read) | srvdo 0x6fcf2f70 / 65:0x563d90 | read: 1.09d per-aura function, skill id hard-coded, area effect 0x6fceeb30; D2R generic aura 65 from aurastat columns |
| 104 | Defiance | **same** | srvdo 0x6fcf3580 / 65:0x563d90 | helpers 1.0 |
| 105 | Resist Cold | **same** | srvdo 0x6fcf2760 / 65:0x563d90 | helpers 1.0 |
| 106 | Zeal | **unresolved** | srvst 0x6fcf43b0 / 37:0x5582a0<br>srvdo 0x6fcf4460 / 13:0x5568e0<br>cltst 0x6fac4280 / 53:0x2af700<br>cltdo 0x6fac4340 / 21:0x2ae7d0 | helpers 0.5; 1.09d-only ['FUN_6fcef980']; helpers 0.625; D2R-only ['FUN_140105cc0', 'FUN_140348650', 'FUN_1403495d0']; helpers 0.667; 1.09d-only ['FUN_6fabb4c0'] |
| 107 | Charge | **unresolved** | srvst 0x6fcf37c0 / 31:0x564dc0<br>srvdo 0x6fcf3a00 / 67:0x5622c0<br>cltst 0x6fac39c0 / 25:0x22e1a0<br>cltdo 0x6fac3bd0 / 37:0x22d420 | helpers 0.5; 1.09d-only ['FUN_6fcef280', 'Ordinal_10372', 'Ordinal_10979']; D2R-only ['FUN_140349560', 'FUN_1404331d0', 'FUN_14048b720', 'FUN_14048b890']; helpers 0.636; 1.09d-only ['Ordinal_10142', 'Ordinal_10983']; D2R-only ['FUN_14033cc00', 'FUN_140342a70']; helpers 0.667; 1.09d-only ['FUN_6fabac10', 'Ordinal_10979']; D2R-only ['FUN_140213c90'] |
| 108 | Blessed Aim | **different** (read) | srvdo 0x6fcf1ff0 / 65:0x563d90 | read: as Thorns plus a per-aura stat callback 0x6fcf1f70 (where 2.6's Blessed Aim/Penetrate overwrite would live) |
| 109 | Cleansing | **unresolved** | srvdo 0x6fcf3630 / 65:0x563d90 | helpers 0.333; D2R-only ['FUN_1402f7c00', 'FUN_140563d90'] |
| 110 | Resist Lightning | **same** | srvdo 0x6fcf2890 / 65:0x563d90 | helpers 1.0 |
| 111 | Vengeance | **different** | srvst 0x6fcf3d90 / 35:0x565520<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fac4090 / - | code on 1.09d only; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480']; helpers 0.5; 1.09d-only ['Ordinal_10434', 'Ordinal_10950', 'Ordinal_10984'] |
| 112 | Blessed Hammer | **same** | srvdo 0x6fcf33d0 / 73:0x561f80<br>cltdo 0x6fac40d0 / 35:0x22d250 | helpers 1.0 |
| 113 | Concentration | **same** | srvdo 0x6fcf2140 / 65:0x563d90 | helpers 1.0 |
| 114 | Holy Freeze | **unresolved** | srvdo 0x6fcf2bd0 / 81:0x563720 | helpers 0.5; 1.09d-only ['FUN_6fcebf30'] |
| 115 | Vigor | **unresolved** | srvdo 0x6fcf1cc0 / 65:0x563d90 | helpers 0.333; D2R-only ['FUN_1402f7c00', 'FUN_140563d90'] |
| 116 | Conversion | **different** | srvst 0x6fcf4020 / 32:0x5695d0<br>srvdo 0x6fcf4080 / 79:0x562990<br>cltst 0x6fac4090 / - | code on 1.09d only; helpers 0.692; 1.09d-only ['FUN_6fcbc860', 'Ordinal_10480']; D2R-only ['FUN_1402f7c00', 'FUN_1404371e0']; no shared helpers; shape 0.625 |
| 117 | Holy Shield | **unresolved** | srvst 0x6fcf4320 / 36:0x565200<br>srvdo 0x6fcf4340 / 18:0x553e60 | helpers 0.25; D2R-only ['FUN_140553e60', 'FUN_140574480', 'FUN_140574600']; no shared helpers; shape 0.708 |
| 118 | Holy Shock | **unresolved** | srvdo 0x6fcf2de0 / 66:0x5630e0 | helpers 0.5; 1.09d-only ['FUN_6fcebf30'] |
| 119 | Sanctuary | **unresolved** | srvdo 0x6fcf3090 / 66:0x5630e0 | helpers 0.5; 1.09d-only ['FUN_6fcebf30'] |
| 120 | Meditation | **same** | srvdo 0x6fcf1d90 / 65:0x563d90 | helpers 1.0 |
| 121 | Fist of the Heavens | **same** | srvdo 0x6fcf45a0 / 80:0x562ee0<br>cltdo 0x6fac4180 / 36:0x22d920 | helpers 1.0 |
| 122 | Fanaticism | **same** | srvdo 0x6fcf22f0 / 65:0x563d90 | helpers 0.75 |
| 123 | Conviction | **unresolved** | srvdo 0x6fcf23f0 / 66:0x5630e0 | helpers 0.5; 1.09d-only ['FUN_6fcebf30'] |
| 124 | Redemption | **unresolved** | srvdo 0x6fcf3320 / 82:0x564260 | helpers 0.5; 1.09d-only ['FUN_6fcebf30'] |
| 125 | Salvation | **same** | srvdo 0x6fcf29c0 / 65:0x563d90 | helpers 1.0 |

### Barbarian (skills 126-155)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 126 | Bash | **different** | srvst 0x6fcdc030 / 32:0x5695d0<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fabd380 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['FUN_6fcb0460', 'Ordinal_10999']; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 127 | Sword Mastery (D2R: Blade Mastery) | **same** | none on either build | no function on either build |
| 128 | Axe Mastery | **same** | none on either build | no function on either build |
| 129 | Mace Mastery | **same** | none on either build | no function on either build |
| 130 | Howl | **same** | srvdo 0x6fcdc3a0 / 22:0x553cf0<br>cltdo 0x6fabd260 / 25:0x220140 | helpers 1.0 |
| 131 | Find Potion | **unresolved** | srvst 0x6fcdc3f0 / 33:0x569bb0<br>srvdo 0x6fcdc400 / 69:0x567bd0<br>cltst 0x6fabd2b0 / 26:0x230410<br>cltdo 0x6fabd2f0 / 38:0x22f550 | helpers 0.0; 1.09d-only ['Ordinal_10057']; D2R-only ['FUN_1403351b0']; helpers 0.0; D2R-only ['FUN_1403351b0'] |
| 132 | Leap | **unresolved** | srvst 0x6fcdcb70 / 40:0x569c60<br>srvdo 0x6fcdd310 / 77:0x568690<br>cltst 0x6fabd7c0 / 29:0x230470<br>cltdo 0x6fabe110 / 43:0x22f9a0 | helpers 0.6; D2R-only ['FUN_140193a80', 'FUN_14034d9e0'] |
| 133 | Double Swing | **unresolved** | srvst 0x6fcdc0e0 / 68:0x569b20<br>srvdo 0x6fcdc170 / 70:0x5678b0<br>cltst 0x6fabd720 / 27:0x230390<br>cltdo 0x6fabd760 / 39:0x22f260 | helpers 0.0; 1.09d-only ['FUN_6fb4ccc0', 'Ordinal_10365']; helpers 0.0; 1.09d-only ['Ordinal_10999']; helpers 0.5; 1.09d-only ['Ordinal_10999']; D2R-only ['FUN_1404331d0']; helpers 0.5; D2R-only ['FUN_140213c90', 'FUN_140349560', 'FUN_14034e0c0'] |
| 134 | Pole Arm Mastery | **same** | none on either build | no function on either build |
| 135 | Throwing Mastery | **same** | none on either build | no function on either build |
| 136 | Spear Mastery | **same** | none on either build | no function on either build |
| 137 | Taunt | **unresolved** | srvdo 0x6fcdc610 / 71:0x568ad0 | helpers 0.429; 1.09d-only ['Ordinal_10474', 'Ordinal_10478', 'Ordinal_10485', 'Ordinal_10487'] |
| 138 | Shout | **unresolved** | srvdo 0x6fcdc880 / 68:0x567500<br>cltdo 0x6fabd330 / 25:0x220140 | helpers 0.5; 1.09d-only ['Ordinal_10590'] |
| 139 | Stun | **different** | srvst 0x6fcdc8e0 / 32:0x5695d0<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fabd380 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10999']; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 140 | Double Throw | **unresolved** | srvdo 0x6fcdc970 / 74:0x567a20<br>cltst 0x6fabd5d0 / 11:0x2af6e0<br>cltdo 0x6fabd5e0 / 42:0x22f3f0 | helpers 0.0; 1.09d-only ['Ordinal_10434', 'Ordinal_10520', 'Ordinal_10759']; D2R-only ['FUN_140214f50', 'FUN_1402af6e0']; helpers 0.571; 1.09d-only ['Ordinal_10434', 'Ordinal_10999']; D2R-only ['FUN_140432f90'] |
| 141 | Increased Stamina | **same** | none on either build | no function on either build |
| 142 | Find Item | **unresolved** | srvst 0x6fcdca20 / 34:0x569c00<br>srvdo 0x6fcdca50 / 72:0x567d00<br>cltst 0x6fabd690 / 28:0x230440<br>cltdo 0x6fabd6d0 / 40:0x22f5b0 | helpers 0.0; D2R-only ['FUN_1403351b0'] |
| 143 | Leap Attack | **unresolved** | srvst 0x6fcdd470 / 41:0x56a150<br>srvdo 0x6fcdd590 / 78:0x568910<br>cltst 0x6fabe180 / 30:0x230770<br>cltdo 0x6fabe2a0 / 44:0x22fb90 | helpers 0.214; 1.09d-only ['FUN_6fcaeb00', 'FUN_6fcafa40', 'Ordinal_10365', 'Ordinal_10437', 'Ordinal_10474', 'Ordinal_10480', 'Ordinal_10485', 'Ordinal_10999']; D2R-only ['FUN_140435980', 'FUN_14048b720', 'FUN_14048b890']; helpers 0.3; 1.09d-only ['FUN_6fb2b560', 'FUN_6fb4ccc0', 'Ordinal_10344', 'Ordinal_10365', 'Ordinal_10979']; D2R-only ['FUN_140193a80', 'FUN_14034d9e0'] |
| 144 | Concentrate | **different** | srvst 0x6fcde780 / 32:0x5695d0<br>srvdo 0x6fcde870 / 2:0x430240<br>cltst 0x6fabd380 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10478', 'Ordinal_10480', 'Ordinal_10999']; helpers 0.333; 1.09d-only ['FUN_6fcb0460']; D2R-only ['FUN_14044b2b0', 'FUN_14048b720', 'FUN_140574480'] |
| 145 | Iron Skin | **same** | none on either build | no function on either build |
| 146 | Battle Cry | **unresolved** | srvdo 0x6fcdd800 / 68:0x567500<br>cltdo 0x6fabe370 / 25:0x220140 | helpers 0.5; D2R-only ['FUN_1403c4860'] |
| 147 | Frenzy | **different** | srvst 0x6fcdd820 / 67:0x569c30<br>srvdo 0x6fcdd8e0 / 9:0x567e80<br>cltst 0x6fabd3c0 / -<br>cltdo 0x6fabd3f0 / 39:0x22f260 | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10344', 'Ordinal_10999']; helpers 0.5; 1.09d-only ['Ordinal_10344', 'Ordinal_10999']; D2R-only ['FUN_1404331d0']; helpers 0.5; D2R-only ['FUN_140213c90', 'FUN_140349560', 'FUN_14034e0c0'] |
| 148 | Increased Speed | **same** | none on either build | no function on either build |
| 149 | Battle Orders | **unresolved** | srvdo 0x6fcdde40 / 68:0x567500<br>cltdo 0x6fabe410 / 25:0x220140 | helpers 0.5; D2R-only ['FUN_1403c4860'] |
| 150 | Grim Ward | **unresolved** | srvst 0x6fcdde70 / 33:0x569bb0<br>srvdo 0x6fcddea0 / 75:0x5682e0<br>cltst 0x6fabe440 / 26:0x230410<br>cltdo 0x6fabe4e0 / 41:0x22f610 | helpers 0.0; D2R-only ['FUN_1403351b0']; helpers 0.5; 1.09d-only ['FUN_6fcab3d0', 'Ordinal_10066']; no shared helpers; shape 0.688 |
| 151 | Whirlwind | **unresolved** | srvst 0x6fcddfb0 / 38:0x56a420<br>srvdo 0x6fcde250 / 76:0x568f30<br>cltst 0x6fabe5d0 / 31:0x230a10<br>cltdo 0x6fabe8d0 / 45:0x22fdd0 | helpers 0.368; 1.09d-only ['FUN_6fcadd50', 'Ordinal_10025', 'Ordinal_10126', 'Ordinal_10182', 'Ordinal_10184', 'Ordinal_10210', 'Ordinal_10434', 'Ordinal_10517', 'Ordinal_10979', 'Ordinal_10983']; D2R-only ['FUN_14048b720', 'FUN_14048b890']; helpers 0.684; D2R-only ['FUN_1402f7c00', 'FUN_1403351b0', 'FUN_140342a50', 'FUN_14048b720', 'FUN_140574480', 'FUN_140574600'] |
| 152 | Berserk | **different** | srvst 0x6fcde5e0 / 39:0x569670<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fabd590 / - | code on 1.09d only; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 153 | Natural Resistance | **same** | none on either build | no function on either build |
| 154 | War Cry | **unresolved** | srvdo 0x6fcde730 / 68:0x567500<br>cltdo 0x6fabe3a0 / 25:0x220140 | helpers 0.5; D2R-only ['FUN_1403c4860'] |
| 155 | Battle Command | **unresolved** | srvdo 0x6fcde750 / 68:0x567500<br>cltdo 0x6fabe3e0 / 25:0x220140 | helpers 0.5; D2R-only ['FUN_1403c4860'] |

### Monster (skills 156-216)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 156 | Fire Hit | **different** | srvst 0x6fce5470 / 42:0x57ddd0<br>srvdo 0x6fce5540 / 83:0x57ad60<br>cltdo 0x6fac0d10 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10984']; D2R-only ['FUN_140339040'] |
| 157 | UnHolyBolt | **same** | srvdo 0x6fce5410 / 85:0x57d400 | helpers 1.0 |
| 158 | SkeletonRaise | **same** | none on either build | no function on either build |
| 159 | MaggotEgg | **different** | srvst 0x6fce5570 / 43:0x57e6d0<br>srvdo 0x6fce55e0 / 84:0x57b880<br>cltst 0x6fab96a0 / -<br>cltdo 0x6fac0b00 / 46:0x223cb0 | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10592', 'Ordinal_10983']; helpers 0.0; D2R-only ['FUN_14034d9e0'] |
| 160 | ShamanFire | **same** | srvdo 0x6fce53b0 / 85:0x57d400 | helpers 1.0 |
| 161 | MagottUp | **different** | srvst 0x6fce56d0 / 44:0x57e550<br>srvdo 0x6fce5810 / -<br>cltst 0x6fac0b10 / 32:0x2250a0 | code on 1.09d only; helpers 0.333; 1.09d-only ['Ordinal_10025']; D2R-only ['FUN_140363cf0']; helpers 0.5; 1.09d-only ['Ordinal_10025']; D2R-only ['FUN_140363cf0'] |
| 162 | MagottDown | **unresolved** | srvst 0x6fce5750 / 45:0x57e470<br>srvdo 0x6fce5790 / 86:0x57b6e0<br>cltst 0x6fac0c20 / 33:0x224fc0<br>cltdo 0x6fac1960 / 47:0x223c70 | helpers 0.667; D2R-only ['FUN_1402f7d10'] |
| 163 | MagottLay | **unresolved** | srvdo 0x6fce5820 / 87:0x57ba20 | helpers 0.6; 1.09d-only ['Ordinal_10592']; D2R-only ['FUN_14034e8d0'] |
| 164 | AndrialSpray | **unresolved** | srvst 0x6fce5930 / 46:0x57dac0<br>srvdo 0x6fce5980 / 88:0x578df0<br>cltst 0x6fac0c60 / 34:0x224870<br>cltdo 0x6fac0d60 / 48:0x221ec0 | helpers 0.5; 1.09d-only ['Ordinal_10379']; D2R-only ['FUN_140214c80']; helpers 0.5; 1.09d-only ['Ordinal_10379']; D2R-only ['FUN_140432b70']; no shared helpers; shape 0.72 |
| 165 | Jump | **same** | srvst 0x6fce5e90 / 47:0x57e020<br>srvdo 0x6fce6010 / 89:0x57b2f0 | helpers 0.778; helpers 0.889 |
| 166 | Swarm Move | **same** | srvst 0x6fce62c0 / 48:0x57eb50<br>srvdo 0x6fce6340 / 90:0x57d610<br>cltst 0x6fac0ca0 / 35:0x2256f0<br>cltdo 0x6fac0fe0 / 49:0x2245f0 | helpers 0.75; helpers 1.0 |
| 167 | Nest | **unresolved** | srvst 0x6fce6390 / 49:0x57e870<br>srvdo 0x6fce6450 / 91:0x57c590<br>cltst 0x6fac2330 / 36:0x225590<br>cltdo 0x6fac23c0 / 50:0x223fa0 | helpers 0.5; D2R-only ['FUN_140363cf0'] |
| 168 | Quick Strike | **unresolved** | srvst 0x6fce6540 / 50:0x57e9a0<br>srvdo 0x6fce6560 / 92:0x57cad0 | helpers 0.5; D2R-only ['FUN_1404333f0']; no shared helpers; shape 0.583 |
| 169 | VampireFireball | **different** | srvdo 0x6fce65a0 / - | code on 1.09d only |
| 170 | VampireFirewall | **unresolved** | srvdo 0x6fce65d0 / 24:0x553950<br>cltdo 0x6fac1020 / 26:0x21fdc0 | helpers 0.25; 1.09d-only ['FUN_6fcede40']; D2R-only ['FUN_14034b8f0', 'FUN_14034b940']; helpers 0.667; D2R-only ['FUN_1402150c0'] |
| 171 | VampireMeteor | **unresolved** | srvdo 0x6fce6700 / 28:0x554560<br>cltdo 0x6fac1130 / 28:0x2206e0 | helpers 0.333; 1.09d-only ['FUN_6faa4400']; D2R-only ['FUN_1402150c0'] |
| 172 | GargoyleTrap | **unresolved** | srvdo 0x6fce6730 / 93:0x57adf0<br>cltdo 0x6fac1180 / 51:0x223750 | no shared helpers; shape 0.606 |
| 173 | SpiderLay | **different** | srvst 0x6fce6a90 / -<br>srvdo - / 23:0x3e2b700 | D2R slot is a D2RLoader thunk (code not in the dump); code on 1.09d only |
| 174 | VampireHeal | **same** | none on either build | no function on either build |
| 175 | VampireRaise | **same** | none on either build | no function on either build |
| 176 | Submerge | **same** | srvst 0x6fce6d80 / 51:0x57eb10<br>srvdo 0x6fce6da0 / 94:0x57d5d0<br>cltst 0x6fac1940 / 37:0x2256c0<br>cltdo 0x6fac1960 / 52:0x223c70 | helpers 1.0; no shared helpers; shape 0.812 |
| 177 | FetishAura | **unresolved** | srvdo 0x6fce6be0 / 111:0x57a7c0<br>cltdo 0x6fac1660 / 53:0x222fe0 | helpers 0.5; 1.09d-only ['FUN_6fb34bb0'] |
| 178 | FetishInferno | **different** | srvst 0x6fce7550 / 53:0x57dba0<br>srvdo 0x6fce75a0 / 95:0x57bc40<br>cltst - / 54:0x224b70<br>cltdo 0x6fac16b0 / 54:0x2231a0 | code on D2R only; helpers 0.0; D2R-only ['FUN_140214c80', 'FUN_1403416c0']; helpers 0.625; 1.09d-only ['Ordinal_10188', 'Ordinal_10372', 'Ordinal_10377'] |
| 179 | ZakarumHeal | **different** | srvst 0x6fce6ce0 / -<br>srvdo - / 96:0x57d790<br>cltst 0x6fac1920 / - | code on 1.09d only; code on D2R only |
| 180 | Emerge | **same** | srvst 0x6fce6dd0 / 52:0x57dd90<br>cltst 0x6fabff90 / 38:0x224b30 | no shared helpers; shape 0.812 |
| 181 | Resurrect | **different** | srvst 0x6fce6ea0 / -<br>srvdo - / 97:0x57cdf0<br>cltst 0x6fac1990 / 39:0x225690 | code on 1.09d only; code on D2R only; no shared helpers; shape 0.733 |
| 182 | Bestow | **different** | srvst 0x6fce6f90 / -<br>srvdo - / 96:0x57d790 | code on 1.09d only; code on D2R only |
| 183 | MissileSkill1 | **unresolved** | srvdo 0x6fce5d10 / 110:0x57b120<br>cltdo 0x6fac21c0 / 66:0x223ab0 | helpers 0.25; 1.09d-only ['Ordinal_10520']; D2R-only ['FUN_1401b9be0', 'FUN_14033b290']; helpers 0.4; 1.09d-only ['FUN_6fcbc860', 'Ordinal_10950']; D2R-only ['FUN_14033b290'] |
| 184 | MonTeleport | **same** | srvdo 0x6fce71c0 / 98:0x57d6d0 | helpers 1.0 |
| 185 | PrimeLightning | **different** | srvdo 0x6fce7170 / - | code on 1.09d only |
| 186 | PrimeBolt | **same** | srvdo 0x6fce7060 / 17:0x5533d0<br>cltdo 0x6fac19e0 / 23:0x21fb70 | helpers 1.0 |
| 187 | PrimeBlaze | **different** | srvdo 0x6fce71a0 / 23:0x3e2b700 | D2R slot is a D2RLoader thunk (code not in the dump) |
| 188 | PrimeFirewall | **unresolved** | srvdo 0x6fce65d0 / 24:0x553950<br>cltdo 0x6fac1020 / 26:0x21fdc0 | helpers 0.25; 1.09d-only ['FUN_6fcede40']; D2R-only ['FUN_14034b8f0', 'FUN_14034b940']; helpers 0.667; D2R-only ['FUN_1402150c0'] |
| 189 | PrimeSpike | **different** | srvdo 0x6fce7250 / - | code on 1.09d only |
| 190 | PrimeIceNova | **same** | srvdo 0x6fce7280 / 22:0x553cf0<br>cltdo 0x6fac1ad0 / 25:0x220140 | helpers 1.0 |
| 191 | PrimePoisonball | **unresolved** | srvdo 0x6fce72d0 / 8:0x557840<br>cltdo 0x6fac1b20 / 17:0x2af010 | helpers 0.0; 1.09d-only ['FUN_6fab9270', 'Ordinal_10170', 'Ordinal_10175', 'Ordinal_10176']; D2R-only ['FUN_140214c80']; helpers 0.5; 1.09d-only ['FUN_6fcec300'] |
| 192 | PrimePoisonNova | **unresolved** | srvdo 0x6fce7390 / 99:0x57c7e0<br>cltdo 0x6fac1c10 / 55:0x224030 | no shared helpers; shape 0.5; no shared helpers; shape 0.505 |
| 193 | DiabLight | **unresolved** | srvst 0x6fce7550 / 53:0x57dba0<br>srvdo 0x6fce75a0 / 152:0x57a2f0<br>cltst 0x6fac1890 / 40:0x224a60<br>cltdo 0x6fac18b0 / 56:0x222910 | helpers 0.0; D2R-only ['FUN_140214c80', 'FUN_1403416c0']; helpers 0.625; 1.09d-only ['Ordinal_10188', 'Ordinal_10372', 'Ordinal_10377']; no shared helpers; shape 0.65 |
| 194 | DiabCold | **unresolved** | srvdo 0x6fce7a60 / 100:0x579aa0 | helpers 0.5; D2R-only ['FUN_140337da0', 'FUN_140349020'] |
| 195 | DiabFire | **same** | srvdo 0x6fce7280 / 22:0x553cf0<br>cltdo 0x6fac1ad0 / 25:0x220140 | helpers 1.0 |
| 196 | FingerMageSpider | **unresolved** | srvdo 0x6fce7b60 / 101:0x57a960<br>cltdo 0x6fac1dc0 / 57:0x223340 | helpers 0.667; D2R-only ['FUN_1403416c0'] |
| 197 | DiabWall | **same** | srvdo 0x6fce7cb0 / 102:0x578bb0<br>cltdo 0x6fac1fb0 / 58:0x221c80 | helpers 1.0 |
| 198 | DiabRun | **same** | srvst 0x6fce7dd0 / 54:0x57dc60<br>srvdo 0x6fce7e40 / 103:0x579e60<br>cltst 0x6fac20c0 / 41:0x224b00<br>cltdo 0x6fac20e0 / 59:0x222ae0 | helpers 0.75; helpers 0.917; helpers 1.0 |
| 199 | DiabPrison | **different** | srvst 0x6fce7ff0 / -<br>srvdo - / 104:0x579d30 | code on 1.09d only; code on D2R only |
| 200 | PoisonBallTrap | **different** | srvdo 0x6fce5c80 / - | code on 1.09d only |
| 201 | AndyPoisonBolt | **different** | srvdo 0x6fce5c50 / - | code on 1.09d only |
| 202 | HireableMissile | **unresolved** | srvdo 0x6fce5d10 / 110:0x57b120<br>cltdo 0x6fac21c0 / 66:0x223ab0 | helpers 0.25; 1.09d-only ['Ordinal_10520']; D2R-only ['FUN_1401b9be0', 'FUN_14033b290']; helpers 0.4; 1.09d-only ['FUN_6fcbc860', 'Ordinal_10950']; D2R-only ['FUN_14033b290'] |
| 203 | DesertTurret | **same** | srvdo 0x6fce6870 / 105:0x579760<br>cltdo 0x6fac12e0 / 60:0x2225e0 | helpers 1.0 |
| 204 | ArcaneTower | **unresolved** | srvdo 0x6fce69b0 / 106:0x579130<br>cltdo 0x6fac1400 / 61:0x222160 | helpers 0.0; D2R-only ['FUN_1403c4860', 'FUN_140435980'] |
| 205 | MonBlizzard | **unresolved** | srvdo 0x6fce8060 / 28:0x554560<br>cltdo 0x6fac2430 / 28:0x2206e0 | helpers 0.5; D2R-only ['FUN_1402150c0'] |
| 206 | Mosquito | **same** | srvst 0x6fce8080 / 55:0x57e710<br>srvdo 0x6fce8130 / 107:0x57bf20<br>cltst 0x6fac2440 / 42:0x2253e0<br>cltdo 0x6fac24f0 / 62:0x223cd0 | helpers 1.0 |
| 207 | CursedBallTrapRight | **different** | srvdo 0x6fce5cb0 / - | code on 1.09d only |
| 208 | CursedBallTrapLeft | **different** | srvdo 0x6fce5ce0 / - | code on 1.09d only |
| 209 | MonFrozenArmor | **different** | srvdo 0x6fce8300 / 18:0x553e60<br>cltst 0x6fac4ae0 / - | code on 1.09d only |
| 210 | MonBoneArmor | **unresolved** | srvdo 0x6fce8390 / 18:0x553e60 | helpers 0.2; 1.09d-only ['Ordinal_10478']; D2R-only ['FUN_1402f7c00', 'FUN_140553e60', 'FUN_140574600'] |
| 211 | MonBoneSpirit | **same** | srvdo 0x6fce8450 / 10:0x556cf0<br>cltdo 0x6fac2560 / 18:0x2aea60 | helpers 1.0 |
| 212 | MonCurseCast | **unresolved** | srvdo 0x6fce87b0 / 112:0x5794b0<br>cltst 0x6fac2700 / 18:0x2b0df0<br>cltdo 0x6fac2640 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_1402b05d0']; helpers 0.5; D2R-only ['FUN_1402b0df0'] |
| 213 | HellMeteor | **different** | srvst 0x6fce8830 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fac2720 / 44:0x224bd0 | code on 1.09d only; code on D2R only |
| 214 | RegurgitatorEat | **unresolved** | srvdo 0x6fce7c60 / 108:0x57cbe0<br>cltdo 0x6fac1ec0 / 63:0x2243a0 | helpers 0.5; D2R-only ['FUN_1402f4d20', 'FUN_1402f7d10']; no shared helpers; shape 0.438 |
| 215 | MonFrenzy | **different** | srvst 0x6fce8850 / 67:0x569c30<br>srvdo 0x6fce8900 / 9:0x567e80<br>cltst 0x6fac2860 / -<br>cltdo 0x6fac2890 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10999']; helpers 0.125; 1.09d-only ['FUN_6fc34830', 'Ordinal_10478', 'Ordinal_10480', 'Ordinal_10999']; D2R-only ['FUN_14042bcb0', 'FUN_14042bde0', 'FUN_1404331d0'] |
| 216 | QueenDeath | **same** | cltdo 0x6fac28d0 / 64:0x224300 | helpers 0.75 |

### Item (skills 217-220)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 217 | Scroll of Identify | **same** | srvdo 0x6fce4ec0 / 113:0x584b60 | helpers 1.0 |
| 218 | Book of Identify | **same** | srvdo 0x6fce4ec0 / 113:0x584b60 | helpers 1.0 |
| 219 | Scroll of Townportal | **same** | srvdo 0x6fce4ec0 / 113:0x584b60 | helpers 1.0 |
| 220 | Book of Townportal | **same** | srvdo 0x6fce4ec0 / 113:0x584b60 | helpers 1.0 |

### Druid (skills 221-250)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 221 | Raven | **same** | srvdo 0x6fcdeee0 / 114:0x576f70 | helpers 1.0 |
| 222 | Plague Poppy | **unresolved** | srvdo 0x6fcdfd50 / 115:0x575bc0 | helpers 0.0; D2R-only ['FUN_1402f7d10', 'FUN_1404350e0', 'FUN_14058d950'] |
| 223 | Wearwolf | **unresolved** | srvdo 0x6fcdeac0 / 116:0x5775b0<br>cltst 0x6fabf3e0 / 45:0x2b22e0 | helpers 0.4; D2R-only ['FUN_1402f7c00', 'FUN_14033dd40', 'FUN_140574480'] |
| 224 | Shape Shifting | **same** | none on either build | no function on either build |
| 225 | Firestorm | **unresolved** | srvdo 0x6fcdf490 / 117:0x5764e0<br>cltdo 0x6fabeb80 / 67:0x2b19a0 | no shared helpers; shape 0.542; no shared helpers; shape 0.545 |
| 226 | Oak Sage | **unresolved** | srvdo 0x6fcdfd20 / 119:0x575990 | helpers 0.0; D2R-only ['FUN_140432b70', 'FUN_1404350e0', 'FUN_140574240', 'FUN_140575990', 'FUN_14058d950'] |
| 227 | Summon Spirit Wolf | **unresolved** | srvdo 0x6fcdefa0 / 119:0x575990 | helpers 0.667; 1.09d-only ['Ordinal_10517']; D2R-only ['FUN_140432b70'] |
| 228 | Wearbear | **unresolved** | srvdo 0x6fcdecd0 / 116:0x5775b0<br>cltst 0x6fabf420 / 45:0x2b22e0 | helpers 0.4; D2R-only ['FUN_1402f7c00', 'FUN_14033dd40', 'FUN_140574480'] |
| 229 | Molten Boulder | **same** | none on either build | no function on either build |
| 230 | Arctic Blast | **unresolved** | srvst 0x6fce00f0 / 11:0x555300<br>srvdo 0x6fce0170 / 19:0x554460<br>cltst 0x6fabed70 / 15:0x220be0<br>cltdo 0x6fabedd0 / 24:0x2203d0 | helpers 0.5; D2R-only ['FUN_1402f7ab0', 'FUN_14034d990']; no shared helpers; shape 0.619 |
| 231 | Cycle of Life | **unresolved** | srvdo 0x6fcdfe80 / 115:0x575bc0 | helpers 0.0; D2R-only ['FUN_1402f7d10', 'FUN_1404350e0', 'FUN_14058d950'] |
| 232 | Feral Rage | **unresolved** | srvst 0x6fce0450 / 56:0x5779e0<br>srvdo 0x6fce0510 / 120:0x576160 | helpers 0.2; D2R-only ['FUN_1402f7ab0', 'FUN_1402f7c00', 'FUN_14048b720', 'FUN_140574480'] |
| 233 | Maul | **unresolved** | srvst 0x6fce06d0 / 56:0x5779e0<br>srvdo 0x6fce0780 / 120:0x576160 | helpers 0.2; D2R-only ['FUN_1402f7ab0', 'FUN_1402f7c00', 'FUN_14048b720', 'FUN_140574480'] |
| 234 | Eruption | **unresolved** | srvdo 0x6fce0280 / 28:0x554560<br>cltdo 0x6fabee20 / 28:0x2206e0 | helpers 0.5; D2R-only ['FUN_1402150c0'] |
| 235 | Cyclone Armor | **unresolved** | srvdo 0x6fce02b0 / 18:0x553e60 | helpers 0.2; 1.09d-only ['Ordinal_10478']; D2R-only ['FUN_1402f7c00', 'FUN_140553e60', 'FUN_140574600'] |
| 236 | Heart of Wolverine | **unresolved** | srvdo 0x6fcdf830 / 119:0x575990 | helpers 0.0; D2R-only ['FUN_140432b70', 'FUN_1404350e0', 'FUN_140574240', 'FUN_140575990', 'FUN_14058d950'] |
| 237 | Summon Fenris | **unresolved** | srvdo 0x6fcdf260 / 119:0x575990 | helpers 0.667; 1.09d-only ['Ordinal_10517']; D2R-only ['FUN_140432b70'] |
| 238 | Rabies | **unresolved** | srvst 0x6fcdf970 / 57:0x577f00<br>srvdo 0x6fcdf9f0 / 121:0x576bb0 | helpers 0.3; 1.09d-only ['FUN_6fc34830', 'Ordinal_10474', 'Ordinal_10478', 'Ordinal_10480', 'Ordinal_10485', 'Ordinal_10487']; D2R-only ['FUN_140339040'] |
| 239 | Fire Claws | **unresolved** | srvst 0x6fce01c0 / 58:0x577c90<br>srvdo 0x6fcebec0 / 2:0x430240 | helpers 0.0; 1.09d-only ['Ordinal_10984', 'Ordinal_10999']; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 240 | Twister | **unresolved** | srvdo 0x6fcdf650 / 118:0x5772d0<br>cltdo 0x6fabee40 / 68:0x2b1fc0 | no shared helpers; shape 0.542; no shared helpers; shape 0.545 |
| 241 | Vines | **unresolved** | srvdo 0x6fcdfea0 / 115:0x575bc0 | helpers 0.0; D2R-only ['FUN_1402f7d10', 'FUN_1404350e0', 'FUN_14058d950'] |
| 242 | Hunger | **different** | srvdo 0x6fcdfec0 / 122:0x576630<br>cltst 0x6fab96a0 / -<br>cltdo 0x6fabedc0 / - | code on 1.09d only; helpers 0.333; 1.09d-only ['FUN_6fcae140', 'Ordinal_10999'] |
| 243 | Shock Wave | **same** | srvdo 0x6fcdffe0 / 8:0x557840<br>cltdo 0x6fabee70 / 17:0x2af010 | helpers 1.0 |
| 244 | Volcano | **different** | srvdo 0x6fce0840 / 123:0x577420<br>cltdo - / 97:0x2b2120 | code on D2R only |
| 245 | Tornado | **unresolved** | srvdo 0x6fcdf680 / 118:0x5772d0<br>cltdo 0x6fabef70 / 69:0x2b1e60 | no shared helpers; shape 0.521; no shared helpers; shape 0.523 |
| 246 | Spirit of Barbs | **unresolved** | srvdo 0x6fcdf6a0 / 119:0x575990 | helpers 0.0; D2R-only ['FUN_140432b70', 'FUN_1404350e0', 'FUN_140574240', 'FUN_140575990', 'FUN_14058d950'] |
| 247 | Summon Grizzly | **same** | srvdo 0x6fcdf390 / 119:0x575990 | helpers 0.8 |
| 248 | Fury | **unresolved** | srvst 0x6fcf43b0 / 37:0x5582a0<br>srvdo 0x6fcf4460 / 13:0x5568e0<br>cltst 0x6fac4280 / 53:0x2af700<br>cltdo 0x6fac4340 / 21:0x2ae7d0 | helpers 0.5; 1.09d-only ['FUN_6fcef980']; helpers 0.625; D2R-only ['FUN_140105cc0', 'FUN_140348650', 'FUN_1403495d0']; helpers 0.667; 1.09d-only ['FUN_6fabb4c0'] |
| 249 | Armageddon | **unresolved** | srvdo 0x6fce0920 / 124:0x575de0 | helpers 0.571; 1.09d-only ['FUN_6fcb41e0', 'Ordinal_10950']; D2R-only ['FUN_1402f7c00'] |
| 250 | Hurricane | **same** | srvdo 0x6fce0a60 / 124:0x575de0 | helpers 0.8 |

### Assassin (skills 251-280)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 251 | Fire Trauma | **different** | srvdo 0x6fcd7390 / -<br>cltdo 0x6fabbfe0 / - | code on 1.09d only |
| 252 | Claw Mastery | **same** | none on either build | no function on either build |
| 253 | Psychic Hammer | **unresolved** | srvst 0x6fcd7bb0 / 22:0x572270<br>srvdo 0x6fcd7c00 / 33:0x570d70<br>cltst 0x6fabc220 / 5:0x2b3dd0<br>cltdo 0x6fabc270 / 3:0x2b3310 | helpers 0.0; 1.09d-only ['FUN_6fb59550']; D2R-only ['FUN_1400971e0']; helpers 0.0; D2R-only ['FUN_1400971e0']; helpers 0.667; 1.09d-only ['Ordinal_11002'] |
| 254 | Tiger Strike | **unresolved** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd9390 / 34:0x570a70 | helpers 0.5; 1.09d-only ['Ordinal_10361']; helpers 0.6; 1.09d-only ['FUN_6fc34830']; D2R-only ['FUN_140339040'] |
| 255 | Dragon Talon | **unresolved** | srvst 0x6fcda910 / 24:0x5721e0<br>srvdo 0x6fcdabb0 / 42:0x570420<br>cltst 0x6fabc360 / 6:0x2b3b90<br>cltdo 0x6fabc3b0 / 4:0x2b2f90 | helpers 0.0; 1.09d-only ['Ordinal_10361', 'Ordinal_10437', 'Ordinal_10950', 'Ordinal_10999', 'Ordinal_11002']; helpers 0.429; 1.09d-only ['Ordinal_10437', 'Ordinal_10950', 'Ordinal_10999', 'Ordinal_11002'] |
| 256 | Shock Field | **same** | srvdo 0x6fcd73c0 / 43:0x571400<br>cltdo 0x6fabc050 / 5:0x2b33b0 | helpers 1.0; no shared helpers; shape 0.857 |
| 257 | Blade Sentinel | **same** | srvdo 0x6fcd77f0 / 44:0x56f370 | helpers 1.0 |
| 258 | Quickness | **same** | srvdo 0x6fcdba00 / 18:0x553e60 | helpers 1.0 |
| 259 | Fists of Fire | **unresolved** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd96f0 / 35:0x570650 | helpers 0.286; 1.09d-only ['FUN_6fc34830', 'FUN_6fcb0090', 'FUN_6fcb0460', 'Ordinal_10361']; D2R-only ['FUN_140373890']; helpers 0.5; 1.09d-only ['Ordinal_10361'] |
| 260 | Dragon Claw | **unresolved** | srvst 0x6fcd9ef0 / 25:0x571f10<br>srvdo 0x6fcda140 / 46:0x56fb50 | helpers 0.0; 1.09d-only ['Ordinal_10437', 'Ordinal_10950', 'Ordinal_10999']; D2R-only ['FUN_140571f10']; helpers 0.5; 1.09d-only ['Ordinal_10437', 'Ordinal_10950', 'Ordinal_10999'] |
| 261 | Charged Bolt Sentry | **unresolved** | srvdo 0x6fcd7710 / 45:0x5714e0 | helpers 0.5; D2R-only ['FUN_140432b70'] |
| 262 | Wake of Fire Sentry | **unresolved** | srvdo 0x6fcd7460 / 45:0x5714e0 | helpers 0.5; D2R-only ['FUN_140432b70'] |
| 263 | Weapon Block | **same** | none on either build | no function on either build |
| 264 | Cloak of Shadows | **same** | srvdo 0x6fcd79d0 / 47:0x56f750<br>cltst 0x6fabc340 / 7:0x2b3a00 | helpers 1.0 |
| 265 | Cobra Strike | **unresolved** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd94b0 / 34:0x570a70 | helpers 0.5; 1.09d-only ['Ordinal_10361']; helpers 0.6; 1.09d-only ['FUN_6fc34830']; D2R-only ['FUN_140339040'] |
| 266 | Blade Fury | **unresolved** | srvst 0x6fcd9d60 / 26:0x571af0<br>srvdo 0x6fcd9df0 / 48:0x56f1e0<br>cltst 0x6fabc100 / 8:0x2b39f0<br>cltdo 0x6fabc150 / 6:0x2b2cf0 | helpers 0.2; 1.09d-only ['Ordinal_10487']; D2R-only ['FUN_1402f7ab0', 'FUN_1402f7c00', 'FUN_14048b720']; helpers 0.2; D2R-only ['FUN_140150280', 'FUN_1402f7ab0', 'FUN_1403351b0', 'FUN_14034d990']; helpers 0.4; 1.09d-only ['Ordinal_10372', 'Ordinal_10487']; D2R-only ['FUN_140339040'] |
| 267 | Fade | **same** | srvdo 0x6fcdb2a0 / 18:0x553e60 | helpers 1.0 |
| 268 | Shadow Warrior | **same** | srvdo 0x6fcdb4b0 / 49:0x5710c0 | helpers 0.875 |
| 269 | Claws of Thunder | **unresolved** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd9b80 / 35:0x570650 | helpers 0.286; 1.09d-only ['FUN_6fc34830', 'FUN_6fcb0090', 'FUN_6fcb0460', 'Ordinal_10361']; D2R-only ['FUN_140373890']; helpers 0.5; 1.09d-only ['Ordinal_10361'] |
| 270 | Dragon Tail | **unresolved** | srvst 0x6fcda420 / 27:0x571f40<br>srvdo 0x6fcda7b0 / 50:0x570000<br>cltst 0x6fabc2f0 / 9:0x2b3b40<br>cltdo 0x6fabc310 / 7:0x2b2ef0 | helpers 0.25; 1.09d-only ['Ordinal_10437', 'Ordinal_10950', 'Ordinal_11002']; no shared helpers; shape 0.688 |
| 271 | Lightning Sentry | **unresolved** | srvdo 0x6fcd7790 / 45:0x5714e0 | helpers 0.5; D2R-only ['FUN_140432b70'] |
| 272 | Inferno Sentry | **unresolved** | srvdo 0x6fcdb3d0 / 45:0x5714e0 | helpers 0.5; D2R-only ['FUN_140432b70'] |
| 273 | Mind Blast | **unresolved** | srvdo 0x6fcd81b0 / 51:0x570780<br>cltdo 0x6fabc410 / 8:0x2b3020 | helpers 0.667; 1.09d-only ['Ordinal_10984'] |
| 274 | Blades of Ice | **unresolved** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd99a0 / 35:0x570650 | helpers 0.286; 1.09d-only ['FUN_6fc34830', 'FUN_6fcb0090', 'FUN_6fcb0460', 'Ordinal_10361']; D2R-only ['FUN_140373890']; helpers 0.5; 1.09d-only ['Ordinal_10361'] |
| 275 | Dragon Flight | **unresolved** | srvst 0x6fcdbb10 / 12:0x555440<br>srvdo 0x6fcdbb20 / 52:0x56fc80<br>cltst 0x6fabc3f0 / 5:0x2b3dd0 | helpers 0.0; D2R-only ['FUN_1400971e0']; no shared helpers; shape 0.531 |
| 276 | Death Sentry | **unresolved** | srvdo 0x6fcdb440 / 45:0x5714e0 | helpers 0.5; D2R-only ['FUN_140432b70'] |
| 277 | Blade Shield | **unresolved** | srvst 0x6fcdae70 / 28:0x571ce0<br>srvdo 0x6fcdaf60 / 54:0x56f610 | helpers 0.167; 1.09d-only ['FUN_6fc345a0', 'FUN_6fcede40', 'Ordinal_11142']; D2R-only ['FUN_1402f7c00', 'FUN_140574480']; helpers 0.25; 1.09d-only ['FUN_6fc34830', 'FUN_6fcb0090', 'Ordinal_10487'] |
| 278 | Venom | **same** | srvdo 0x6fcdb140 / 18:0x553e60 | helpers 0.8 |
| 279 | Shadow Master | **same** | srvdo 0x6fcdb700 / 49:0x5710c0 | helpers 0.875 |
| 280 | Royal Strike | **unresolved** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd95d0 / 34:0x570a70 | helpers 0.5; 1.09d-only ['Ordinal_10361']; helpers 0.6; 1.09d-only ['FUN_6fc34830']; D2R-only ['FUN_140339040'] |

### Expansion monster (skills 281-318)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 281 | Wake Of Destruction Sentry | **different** | srvst 0x6fce0f80 / -<br>srvdo - / 125:0x5875a0<br>cltst 0x6fabf640 / -<br>cltdo - / 70:0x2b8e00 | code on 1.09d only; code on D2R only |
| 282 | Imp Inferno | **unresolved** | srvst 0x6fce1030 / 59:0x587ce0<br>srvdo 0x6fce1080 / 126:0x5864f0<br>cltdo 0x6fabf6f0 / 71:0x2b80d0 | helpers 0.667; 1.09d-only ['Ordinal_10175', 'Ordinal_10176']; D2R-only ['FUN_140214c80'] |
| 283 | Imp Fireball | **different** | srvdo 0x6fce1220 / -<br>cltdo 0x6fabf8e0 / 72:0x2b7ee0 | code on 1.09d only |
| 284 | Baal Taunt | **different** | srvst 0x6fce1240 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabf940 / 46:0x2b9360 | code on 1.09d only; code on D2R only; helpers 0.0; 1.09d-only ['FUN_6fab93a0'] |
| 285 | Baal Corpse Explode | **different** | srvdo 0x6fce1420 / 141:0x585610<br>cltst 0x6fabf970 / - | code on 1.09d only; no shared helpers; shape 0.429 |
| 286 | Baal Monster Spawn | **different** | srvdo 0x6fce14d0 / -<br>cltdo 0x6fabfbb0 / - | code on 1.09d only |
| 287 | Catapult Charged Ball | **different** | srvst 0x6fce14f0 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfa70 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 288 | Catapult Spike Ball | **different** | srvst 0x6fce1510 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfbf0 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 289 | Suck Blood | **unresolved** | srvst 0x6fce1590 / 60:0x5877e0<br>srvdo 0x6fce1630 / 127:0x585cf0 | helpers 0.0; 1.09d-only ['FUN_6fcae140', 'Ordinal_11002'] |
| 290 | Cry Help | **same** | srvdo 0x6fce1730 / 128:0x585f10 | helpers 1.0 |
| 291 | Healing Vortex | **same** | none on either build | no function on either build |
| 292 | Teleport 2 | **unresolved** | srvdo 0x6fce23d0 / 98:0x57d6d0<br>cltst 0x6fabfc70 / 48:0x2b9940<br>cltdo 0x6fabfcf0 / 73:0x2b8720 | helpers 0.0; 1.09d-only ['FUN_6fab93a0', 'FUN_6fb5dea0', 'Ordinal_10377']; helpers 0.0; 1.09d-only ['Ordinal_10377']; helpers 0.167; 1.09d-only ['FUN_6fcede40']; D2R-only ['FUN_14034b8f0', 'FUN_14034b940', 'FUN_14038dfb0', 'FUN_1404a53c0'] |
| 293 | Self-resurrect | **same** | srvst 0x6fce1af0 / 61:0x587da0<br>cltst 0x6fabff90 / 38:0x224b30 | helpers 1.0; no shared helpers; shape 0.812 |
| 294 | Vine Attack | **different** | srvst 0x6fce1b20 / -<br>srvdo - / 130:0x5874a0<br>cltst 0x6fabfdc0 / 49:0x2b9b10<br>cltdo 0x6fab1b80 / - | code on 1.09d only; code on D2R only; helpers 0.0; 1.09d-only ['FUN_6fab90d0'] |
| 295 | Overseer Whip | **unresolved** | srvdo 0x6fce1dc0 / 131:0x586e60 | helpers 0.25; 1.09d-only ['FUN_6fc64e60', 'FUN_6fcebf30']; D2R-only ['FUN_140574480'] |
| 296 | Barbs Aura | **unresolved** | srvdo 0x6fce1fa0 / 65:0x563d90 | helpers 0.667; D2R-only ['FUN_1402f7c00'] |
| 297 | Wolverine Aura | **unresolved** | srvdo 0x6fce2050 / 65:0x563d90 | helpers 0.667; D2R-only ['FUN_1402f7c00'] |
| 298 | Oak Sage Aura | **unresolved** | srvdo 0x6fce2140 / 65:0x563d90 | helpers 0.667; D2R-only ['FUN_1402f7c00'] |
| 299 | Imp Fire Missile | **same** | srvdo 0x6fce1260 / 132:0x5863c0 | helpers 1.0 |
| 300 | Impregnate | **unresolved** | srvdo 0x6fce1310 / 133:0x586d20 | helpers 0.5; 1.09d-only ['FUN_6fcebf30'] |
| 301 | Siege Beast Stomp | **unresolved** | srvdo 0x6fce1840 / 134:0x587100<br>cltdo 0x6fabffd0 / 75:0x2b8650 | helpers 0.5; 1.09d-only ['FUN_6fb59550']; helpers 0.667; 1.09d-only ['FUN_6fc59230'] |
| 302 | MinionSpawner | **unresolved** | srvst 0x6fce17d0 / 62:0x587e20<br>srvdo 0x6fce1930 / 135:0x587330 | helpers 0.0; 1.09d-only ['Ordinal_10983'] |
| 303 | CatapultBlizzard | **different** | srvst 0x6fce1530 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfc10 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 304 | CatapultPlague | **different** | srvst 0x6fce1550 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfc30 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 305 | CatapultMeteor | **different** | srvst 0x6fce1570 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfc50 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 306 | BoltSentry | **same** | srvdo 0x6fce1a10 / 17:0x5533d0<br>cltdo 0x6fac0090 / 23:0x21fb70 | helpers 1.0 |
| 307 | CorpseCycler | **unresolved** | srvst 0x6fce1d00 / 63:0x587b50<br>cltst 0x6fabffb0 / 49:0x2b9b10 | helpers 0.5; 1.09d-only ['Ordinal_10344']; D2R-only ['FUN_1403351b0']; no shared helpers; shape 0.514 |
| 308 | DeathMaul | **unresolved** | srvdo 0x6fce24f0 / 136:0x586040<br>cltdo 0x6fac0160 / 76:0x2b7790 | helpers 0.5; 1.09d-only ['Ordinal_10175', 'Ordinal_10176']; D2R-only ['FUN_140214c80']; helpers 0.5; D2R-only ['FUN_1403bc3e0', 'FUN_140432b70'] |
| 309 | Defense Curse | **unresolved** | srvdo 0x6fce87b0 / 30:0x55c840<br>cltst 0x6fac2700 / 18:0x2b0df0<br>cltdo 0x6fac2640 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_1402b05d0']; helpers 0.5; D2R-only ['FUN_1402b0df0'] |
| 310 | Blood Mana | **unresolved** | srvdo 0x6fce87b0 / 30:0x55c840<br>cltst 0x6fac2700 / 18:0x2b0df0<br>cltdo 0x6fac2640 / 30:0x2b05d0 | helpers 0.333; D2R-only ['FUN_140099e80', 'FUN_1402b05d0']; helpers 0.5; D2R-only ['FUN_1402b0df0'] |
| 311 | inferno sentry (D2R: mon inferno sentry) | **different** | srvst 0x6fce7550 / 53:0x57dba0<br>srvdo 0x6fce75a0 / 95:0x57bc40<br>cltst - / 52:0x2b9880<br>cltdo 0x6fac0410 / 77:0x2b8560 | code on D2R only; helpers 0.625; 1.09d-only ['Ordinal_10188', 'Ordinal_10372', 'Ordinal_10377'] |
| 312 | death sentry (D2R: mon death sentry) | **unresolved** | srvdo 0x6fce26c0 / 55:0x559dc0<br>cltst 0x6fac0360 / 50:0x2b96d0<br>cltdo 0x6fac03b0 / 78:0x2b7c20 | helpers 0.0; 1.09d-only ['Ordinal_11021']; helpers 0.0; D2R-only ['FUN_14033a4f0']; no shared helpers; shape 0.667 |
| 313 | sentry lightning | **different** | srvdo 0x6fce26f0 / - | code on 1.09d only |
| 314 | fenris rage | **unresolved** | srvdo 0x6fce2730 / 137:0x5861f0<br>cltst 0x6fac0460 / 51:0x2b97a0<br>cltdo 0x6fac04c0 / 79:0x2b7dd0 | helpers 0.0; 1.09d-only ['FUN_6fab93a0', 'Ordinal_10170']; helpers 0.0; 1.09d-only ['FUN_6fcbc860', 'FUN_6fcebf30']; no shared helpers; shape 0.766 |
| 315 | Baal Tentacle | **same** | srvdo 0x6fce2820 / 140:0x5859e0 | helpers 0.75 |
| 316 | Baal Nova | **same** | srvdo 0x6fce27f0 / 22:0x553cf0<br>cltdo 0x6fac0530 / 25:0x220140 | helpers 1.0 |
| 317 | Baal Inferno | **unresolved** | srvst 0x6fce2990 / 53:0x57dba0<br>srvdo 0x6fce29b0 / 95:0x57bc40<br>cltst 0x6fac0560 / 54:0x224b70<br>cltdo 0x6fac0570 / 54:0x2231a0 | helpers 0.0; D2R-only ['FUN_1403351b0', 'FUN_14057dba0']; helpers 0.2; 1.09d-only ['Ordinal_10372', 'Ordinal_10487', 'Ordinal_11122']; D2R-only ['FUN_1403416c0']; helpers 0.333; 1.09d-only ['Ordinal_10372']; D2R-only ['FUN_14048b720', 'FUN_14048b890', 'FUN_140578b00']; no shared helpers; shape 0.625 |
| 318 | Baal Cold Missiles | **same** | srvdo 0x6fce2b00 / 139:0x585440<br>cltdo 0x6fac06c0 / 81:0x2b6f20 | helpers 1.0 |

### Missiles that are not the same

Every missile row is in `skill-functions.tsv`; the 525 same ones are left out here.

| Id | Missile | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 39 | PoisonJavCloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 41 | ExplodingArrow | **unresolved** | srvhit 0x6fc53500 / 4:0x45ddb0 | helpers 0.0; 1.09d-only ['FUN_6fc53310', 'FUN_6fcb18c0']; D2R-only ['FUN_1404639a0'] |
| 43 | PlagueJavelin | **unresolved** | srvdo 0x6fc54c10 / 3:0x458060<br>clthit 0x6fb35ec0 / 2:0x1ac8f0 | helpers 0.333; 1.09d-only ['Ordinal_10234']; D2R-only ['FUN_140458060']; no shared helpers; shape 0.55 |
| 44 | OilPotion | **unresolved** | srvhit 0x6fc53920 / 3:0x45cb70<br>clthit 0x6fb35ee0 / 3:0x1ac970 | helpers 0.0; D2R-only ['FUN_14009b5e0']; helpers 0.667; D2R-only ['FUN_140437820'] |
| 45 | ExplosivePotion | **unresolved** | srvhit 0x6fc53920 / 3:0x45cb70<br>clthit 0x6fb35f60 / 3:0x1ac970 | helpers 0.0; D2R-only ['FUN_14009b5e0']; helpers 0.667; D2R-only ['FUN_140437820'] |
| 46 | FulminatingPotion | **unresolved** | srvhit 0x6fc53920 / 3:0x45cb70 | helpers 0.667; D2R-only ['FUN_140437820'] |
| 47 | RancidGasPotion | **unresolved** | clthit 0x6fb360e0 / 2:0x1ac8f0 | no shared helpers; shape 0.55 |
| 48 | ChokingGasPotion | **unresolved** | clthit 0x6fb36100 / 2:0x1ac8f0 | no shared helpers; shape 0.55 |
| 49 | StranglingGasPotion | **unresolved** | clthit 0x6fb36120 / 2:0x1ac8f0 | no shared helpers; shape 0.55 |
| 85 | ImmolationArrow | **different** | clthit 0x6fb37040 / - | code on 1.09d only |
| 86 | GuidedArrow | **unresolved** | srvhit 0x6fc560c0 / 10:0x45d3f0<br>clthit 0x6fb373d0 / 13:0x1acfa0 | helpers 0.143; 1.09d-only ['FUN_6fcef280', 'Ordinal_10142', 'Ordinal_10170', 'Ordinal_10397', 'Ordinal_11143']; D2R-only ['FUN_1404331d0']; helpers 0.333; 1.09d-only ['FUN_6fb2ddc0', 'Ordinal_10142', 'Ordinal_10170', 'Ordinal_10397', 'Ordinal_11143']; D2R-only ['FUN_140213c90'] |
| 87 | FreezingArrow | **unresolved** | srvhit 0x6fc53940 / 4:0x45ddb0 | helpers 0.0; 1.09d-only ['FUN_6fcb18c0']; D2R-only ['FUN_1404639a0'] |
| 93 | ChainLightning | **unresolved** | srvhit 0x6fc541e0 / 12:0x45d5e0<br>clthit 0x6fb357f0 / 16:0x1ad450 | helpers 0.667; 1.09d-only ['FUN_6fabac10']; helpers 0.667; D2R-only ['FUN_1404331d0'] |
| 101 | MeteorCenter | **unresolved** | srvhit 0x6fc54710 / 14:0x45e0b0 | helpers 0.5; D2R-only ['FUN_140465420'] |
| 106 | MonBlizCenter | **unresolved** | srvdo 0x6fc55f00 / 8:0x4586d0<br>cltdo 0x6fb38a70 / 10:0x1b6870 | helpers 0.2; 1.09d-only ['FUN_6fc59230', 'FUN_6fcace00', 'Ordinal_10119']; D2R-only ['FUN_140463100']; helpers 0.333; 1.09d-only ['FUN_6fb5dea0', 'FUN_6fb5ded0'] |
| 115 | CorpseExplosion | **unresolved** | cltdo 0x6fb372a0 / 69:0x1b69e0 | helpers 0.5; 1.09d-only ['FUN_6fb2dee0']; D2R-only ['FUN_1401b8e60', 'FUN_14034f8d0'] |
| 119 | FrostNova | **unresolved** | clthit 0x6fb39190 / 10:0x1acd10 | helpers 0.5; D2R-only ['FUN_1401acd10'] |
| 129 | VampireFireball | **different** | srvhit - / 1:0x45bc40 | code on D2R only |
| 133 | VampireMeteorCenter | **unresolved** | srvhit 0x6fc54710 / 14:0x45e0b0 | helpers 0.5; D2R-only ['FUN_140465420'] |
| 143 | SpiderGooLay | **unresolved** | srvhit 0x6fc565d0 / 15:0x45e460 | no shared helpers; shape 0.375 |
| 146 | SpiderGoo | **unresolved** | srvhit 0x6fc56670 / 16:0x45e610 | helpers 0.0; D2R-only ['FUN_1402f7ab0', 'FUN_14048b720', 'FUN_140574480'] |
| 149 | Shout | **unresolved** | srvhit 0x6fc567e0 / 18:0x45e9a0 | helpers 0.0; 1.09d-only ['FUN_6fcadb40'] |
| 155 | CorpsePoisonCloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 156 | ChillBloodCloud | **unresolved** | cltdo 0x6fb37840 / 4:0x1b5bb0 | helpers 0.0; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378']; D2R-only ['FUN_1401b5bb0'] |
| 158 | BlizzardCenter | **unresolved** | srvdo 0x6fc56080 / 10:0x458960<br>cltdo 0x6fb388d0 / 13:0x1b6fa0 | helpers 0.2; 1.09d-only ['FUN_6fc59230', 'FUN_6fcace00', 'Ordinal_10119']; D2R-only ['FUN_140463100']; helpers 0.333; 1.09d-only ['FUN_6fb5dea0', 'FUN_6fb5ded0'] |
| 159 | Blizzard1 | **unresolved** | clthit 0x6fb354e0 / 19:0x1ad8b0 | helpers 0.0; D2R-only ['FUN_1401ad8b0'] |
| 160 | Blizzard2 | **unresolved** | clthit 0x6fb354e0 / 19:0x1ad8b0 | helpers 0.0; D2R-only ['FUN_1401ad8b0'] |
| 161 | Blizzard3 | **unresolved** | clthit 0x6fb354e0 / 19:0x1ad8b0 | helpers 0.0; D2R-only ['FUN_1401ad8b0'] |
| 162 | Blizzard4 | **unresolved** | clthit 0x6fb354e0 / 19:0x1ad8b0 | helpers 0.0; D2R-only ['FUN_1401ad8b0'] |
| 170 | MonsterLight | **unresolved** | cltdo 0x6fb37bf0 / 8:0x1b6270 | helpers 0.5; D2R-only ['FUN_1401b6270'] |
| 172 | DiabLight | **unresolved** | clthit 0x6fb39160 / 10:0x1acd10 | helpers 0.5; D2R-only ['FUN_1401acd10'] |
| 177 | FingerMageSpider | **unresolved** | clthit 0x6fb39130 / 10:0x1acd10 | helpers 0.5; D2R-only ['FUN_1401acd10'] |
| 179 | DiabWallMaker | **unresolved** | srvdo 0x6fc56900 / 12:0x458d70<br>cltdo 0x6fb38dd0 / 16:0x1a8200 | helpers 0.333; 1.09d-only ['FUN_6fb3d780', 'Ordinal_10950']; helpers 0.667; 1.09d-only ['FUN_6fc59230'] |
| 192 | BoneSpear | **unresolved** | clthit 0x6fb37350 / 24:0x1ad980 | no shared helpers; shape 0.469 |
| 193 | BoneSpirit | **unresolved** | srvhit 0x6fc560c0 / 10:0x45d3f0<br>clthit 0x6fb373d0 / 13:0x1acfa0 | helpers 0.143; 1.09d-only ['FUN_6fcef280', 'Ordinal_10142', 'Ordinal_10170', 'Ordinal_10397', 'Ordinal_11143']; D2R-only ['FUN_1404331d0']; helpers 0.333; 1.09d-only ['FUN_6fb2ddc0', 'Ordinal_10142', 'Ordinal_10170', 'Ordinal_10397', 'Ordinal_11143']; D2R-only ['FUN_140213c90'] |
| 206 | LightningFury | **unresolved** | srvhit 0x6fc56300 / 20:0x45ec20<br>clthit 0x6fb35610 / 25:0x1ada50 | helpers 0.0; 1.09d-only ['FUN_6fb2e5c0', 'Ordinal_10042']; helpers 0.0; 1.09d-only ['Ordinal_10042'] |
| 207 | BoneWallMaker | **unresolved** | srvdo 0x6fc54eb0 / 13:0x458f70 | helpers 0.692; 1.09d-only ['Ordinal_10517', 'Ordinal_10564', 'Ordinal_10950']; D2R-only ['FUN_14034ef50'] |
| 217 | PoisonExplosionCloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 219 | BattleCry | **unresolved** | srvhit 0x6fc54a40 / 21:0x45ef10 | helpers 0.0; 1.09d-only ['FUN_6fcebf30']; D2R-only ['FUN_140574480'] |
| 220 | PrimePoisonCloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 221 | PlagueJavCloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 222 | RancidGasCloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 223 | ChokingGasCloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 224 | StranglingGasCloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 232 | LightningStrike | **unresolved** | srvhit 0x6fc541e0 / 12:0x45d5e0<br>clthit 0x6fb357f0 / 16:0x1ad450 | helpers 0.667; 1.09d-only ['FUN_6fabac10']; helpers 0.667; D2R-only ['FUN_1404331d0'] |
| 233 | FistoftheHeavensDelay | **different** | srvhit 0x6fc54360 / 22:0x45f060<br>clthit 0x6fb35970 / - | code on 1.09d only; helpers 0.4; 1.09d-only ['Ordinal_10042']; D2R-only ['FUN_1402f7d10', 'FUN_140465420'] |
| 235 | Warcry | **unresolved** | clthit 0x6fb36ff0 / 10:0x1acd10 | helpers 0.0; D2R-only ['FUN_140150280', 'FUN_1401acd10'] |
| 236 | BattleCommand | **unresolved** | srvhit 0x6fc53ae0 / 18:0x45e9a0 | no shared helpers; shape 0.667 |
| 237 | BattleOrders | **unresolved** | srvhit 0x6fc53b10 / 18:0x45e9a0 | no shared helpers; shape 0.667 |
| 238 | PantherPotOrange | **different** | srvhit - / 24:0x45c070<br>clthit 0x6fb35f60 / 3:0x1ac970 | code on D2R only; helpers 0.0; D2R-only ['FUN_14009b5e0'] |
| 239 | PantherPotGreen | **unresolved** | srvhit 0x6fc53f70 / 25:0x45f4c0<br>clthit 0x6fb36230 / 28:0x1adf70 | no shared helpers; shape 0.267; no shared helpers; shape 0.355 |
| 250 | GrimWardSmall | **unresolved** | srvhit 0x6fce5810 / 27:0x213760 | no shared helpers; shape 0.75 |
| 253 | GrimWardMedium | **unresolved** | srvhit 0x6fce5810 / 27:0x213760 | no shared helpers; shape 0.75 |
| 256 | GrimWardLarge | **unresolved** | srvhit 0x6fce5810 / 27:0x213760 | no shared helpers; shape 0.75 |
| 259 | GrimWardScare | **unresolved** | srvhit 0x6fc55110 / 28:0x45f920 | helpers 0.5; 1.09d-only ['Ordinal_10397'] |
| 260 | FrozenOrb | **unresolved** | cltdo 0x6fb36320 / 19:0x1a8880 | no shared helpers; shape 0.547 |
| 267 | ChainLightning | **unresolved** | srvhit 0x6fc541e0 / 12:0x45d5e0<br>clthit 0x6fb357f0 / 16:0x1ad450 | helpers 0.667; 1.09d-only ['FUN_6fabac10']; helpers 0.667; D2R-only ['FUN_1404331d0'] |
| 283 | DesertFireBall | **different** | clthit 0x6fb35b50 / - | code on 1.09d only |
| 288 | CairnStones | **unresolved** | cltdo 0x6fb391f0 / 24:0x1a91b0 | helpers 0.5; 1.09d-only ['FUN_6fb5dea0', 'FUN_6fb5ded0'] |
| 291 | TowerMist | **unresolved** | cltdo 0x6fb39430 / 25:0x1a9690 | no shared helpers; shape 0.359 |
| 302 | MephistoFlyingRocksBig | **unresolved** | clthit 0x6fb387d0 / 33:0x1ae9a0 | no shared helpers; shape 0.562 |
| 306 | MephistoDoNotDraw | **unresolved** | cltdo 0x6fb381e0 / 28:0x1a9f00 | no shared helpers; shape 0.561 |
| 307 | AndyControl0 | **unresolved** | cltdo 0x6fb382b0 / 29:0x1aa130 | helpers 0.25; 1.09d-only ['FUN_6fb5dea0', 'FUN_6fb5ded0', 'FUN_6fb5df20'] |
| 312 | AndyFallingDebris1 | **unresolved** | clthit 0x6fb38760 / 19:0x1ad8b0 | helpers 0.0; D2R-only ['FUN_1401ad8b0'] |
| 313 | AndyFallingDebris2 | **unresolved** | clthit 0x6fb38760 / 19:0x1ad8b0 | helpers 0.0; D2R-only ['FUN_1401ad8b0'] |
| 314 | AndyFallingDebris3 | **unresolved** | clthit 0x6fb38760 / 19:0x1ad8b0 | helpers 0.0; D2R-only ['FUN_1401ad8b0'] |
| 329 | MonBoneSpirit | **unresolved** | srvhit 0x6fc560c0 / 10:0x45d3f0<br>clthit 0x6fb373d0 / 13:0x1acfa0 | helpers 0.143; 1.09d-only ['FUN_6fcef280', 'Ordinal_10142', 'Ordinal_10170', 'Ordinal_10397', 'Ordinal_11143']; D2R-only ['FUN_1404331d0']; helpers 0.333; 1.09d-only ['FUN_6fb2ddc0', 'Ordinal_10142', 'Ordinal_10170', 'Ordinal_10397', 'Ordinal_11143']; D2R-only ['FUN_140213c90'] |
| 332 | TowerChestSpawner | **unresolved** | srvdo 0x6fc56d60 / 18:0x459850<br>srvhit 0x6fc56d20 / 33:0x460150<br>cltdo 0x6fb39bd0 / 30:0x1aa3a0 | helpers 0.0; 1.09d-only ['Ordinal_10102']; helpers 0.0; 1.09d-only ['Ordinal_11142', 'Ordinal_11143']; helpers 0.6; 1.09d-only ['Ordinal_11142', 'Ordinal_11143'] |
| 347 | RadamentDeath | **unresolved** | srvdo 0x6fc56f20 / 19:0x454b00 | helpers 0.0; 1.09d-only ['FUN_6fc59230', 'FUN_6fcace00', 'FUN_6fceeb30', 'Ordinal_10119']; D2R-only ['FUN_140463100'] |
| 353 | QueenDeathCenter | **unresolved** | cltdo 0x6fb3a5f0 / 35:0x1b24a0 | no shared helpers; shape 0.456 |
| 357 | HealingBolt | **unresolved** | clthit 0x6fb390b0 / 40:0x1b03d0 | no shared helpers; shape 0.643 |
| 368 | OrbMist | **unresolved** | srvhit 0x6fc57050 / 35:0x460560<br>cltdo 0x6fb39430 / 25:0x1a9690 | helpers 0.667; 1.09d-only ['Ordinal_10102']; no shared helpers; shape 0.359 |
| 373 | HFControl | **unresolved** | cltdo 0x6fb397f0 / 38:0x1b0c00 | helpers 0.667; 1.09d-only ['Ordinal_11142'] |
| 374 | HFFragment1 | **unresolved** | clthit 0x6fb396e0 / 42:0x1b0870 | no shared helpers; shape 0.639 |
| 386 | Bomb on Ground | **unresolved** | srvhit 0x6fc53920 / 3:0x45cb70 | helpers 0.667; D2R-only ['FUN_140437820'] |
| 394 | Distraction Fog | **unresolved** | cltdo 0x6fb3ab90 / 45:0x1aa930 | helpers 0.0; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 404 | ImpFireball | **different** | clthit 0x6fb3abb0 / - | code on 1.09d only |
| 407 | CatapultChargedBall | **unresolved** | srvhit 0x6fc575c0 / 38:0x4607e0 | no shared helpers; shape 0.562 |
| 409 | Imp Spawn Monsters | **unresolved** | srvhit 0x6fc576c0 / 39:0x460810 | no shared helpers; shape 0.667 |
| 411 | Catapult Spike Ball | **unresolved** | srvhit 0x6fc576f0 / 40:0x4608e0 | no shared helpers; shape 0.604 |
| 416 | Catapult Cold Ball | **unresolved** | srvhit 0x6fc53940 / 1:0x45bc40 | helpers 0.5; D2R-only ['FUN_14045bc40'] |
| 419 | Catapult Plague Ball | **unresolved** | clthit 0x6fb3ca40 / 2:0x1ac8f0 | no shared helpers; shape 0.55 |
| 420 | Catapult Plague Cloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 422 | Catapult Meteor Ball | **unresolved** | srvhit 0x6fc57fd0 / 14:0x45e0b0<br>clthit 0x6fb3c7b0 / 50:0x1af340 | helpers 0.333; 1.09d-only ['FUN_6fcec440']; D2R-only ['FUN_140465420']; no shared helpers; shape 0.55 |
| 431 | LightingTrailingJavalin | **unresolved** | srvhit 0x6fc57c10 / 45:0x460d40 | no shared helpers; shape 0.403 |
| 436 | PlagueJavelin | **different** | clthit - / 2:0x1ac8f0 | code on D2R only |
| 437 | PlagueJavlinExplode | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 438 | AdvLightTrailingJav | **unresolved** | srvhit 0x6fc57c10 / 45:0x460d40 | no shared helpers; shape 0.403 |
| 441 | SucFireBall | **unresolved** | cltdo 0x6fb3d5b0 / 68:0x1aac70 | helpers 0.0; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378']; D2R-only ['FUN_140381810'] |
| 452 | Moltenboulder | **unresolved** | srvhit 0x6fc578a0 / 47:0x460f10<br>clthit 0x6fb3af20 / 52:0x1af580 | helpers 0.333; 1.09d-only ['FUN_6fcec440']; D2R-only ['FUN_140465420']; no shared helpers; shape 0.37 |
| 461 | Erruption Center | **unresolved** | srvdo 0x6fc57ab0 / 25:0x45a260<br>cltdo 0x6fb3b250 / 48:0x1aaf30 | helpers 0.2; 1.09d-only ['FUN_6fc59230', 'FUN_6fcace00', 'Ordinal_10119']; D2R-only ['FUN_140463100']; helpers 0.667; 1.09d-only ['Ordinal_10377'] |
| 471 | Vines | **unresolved** | cltdo 0x6fb3b3d0 / 49:0x1ab2b0 | helpers 0.0; 1.09d-only ['Ordinal_10158', 'Ordinal_10161', 'Ordinal_10377'] |
| 472 | Vines Trail | **unresolved** | srvhit 0x6fc57b50 / 16:0x45e610<br>clthit 0x6fb3c450 / 54:0x1afab0 | helpers 0.0; 1.09d-only ['Ordinal_10158', 'Ordinal_10161', 'Ordinal_10377']; helpers 0.0; D2R-only ['FUN_1402f7ab0', 'FUN_14048b720', 'FUN_140574480'] |
| 473 | Vines Wither | **unresolved** | srvhit 0x6fc57b50 / 16:0x45e610 | helpers 0.0; D2R-only ['FUN_1402f7ab0', 'FUN_14048b720', 'FUN_140574480'] |
| 474 | Plague Vines | **unresolved** | cltdo 0x6fb3b3d0 / 49:0x1ab2b0 | helpers 0.0; 1.09d-only ['Ordinal_10158', 'Ordinal_10161', 'Ordinal_10377'] |
| 475 | Plague Vines Trail | **unresolved** | clthit 0x6fb3c450 / 54:0x1afab0 | helpers 0.0; 1.09d-only ['Ordinal_10158', 'Ordinal_10161', 'Ordinal_10377'] |
| 478 | Tornado | **unresolved** | srvdo 0x6fc58110 / 27:0x45a540 | helpers 0.0; 1.09d-only ['FUN_6fc59050', 'FUN_6fcb18c0'] |
| 479 | Volcano | **unresolved** | cltdo 0x6fb3ca60 / 50:0x1ab360 | helpers 0.667; D2R-only ['FUN_1401b9be0'] |
| 481 | Volcano Debris 2 | **unresolved** | srvhit 0x6fc58340 / 51:0x461530<br>clthit 0x6fb3cbc0 / 55:0x1afb30 | no shared helpers; shape 0.341; no shared helpers; shape 0.404 |
| 498 | Recycler Delay | **unresolved** | cltdo 0x6fb3b490 / 51:0x1ab610 | helpers 0.0; 1.09d-only ['Ordinal_10377'] |
| 499 | Recycler Vine | **unresolved** | clthit 0x6fb3c3e0 / 56:0x1afc80 | helpers 0.667; 1.09d-only ['Ordinal_10377'] |
| 507 | BladeFury2 | **different** | srvhit - / 52:0x461690 | code on D2R only |
| 509 | BladeFury3 | **different** | srvhit - / 52:0x461690 | code on D2R only |
| 517 | Wake of Destruction maker | **unresolved** | cltdo 0x6fb3c320 / 52:0x1aba10 | helpers 0.667; 1.09d-only ['FUN_6fb3d780'] |
| 520 | TigerFury | **unresolved** | srvdo 0x6fc58730 / 32:0x45b530<br>cltdo 0x6fb3cc30 / 53:0x1abbf0 | helpers 0.333; D2R-only ['FUN_1400971e0', 'FUN_140324fc0', 'FUN_140340e70', 'FUN_140341a40']; helpers 0.4; D2R-only ['FUN_140324fc0', 'FUN_140340e70', 'FUN_140491b50'] |
| 540 | Vine Recycler Delay | **unresolved** | cltdo 0x6fb3b490 / 51:0x1ab610 | helpers 0.0; 1.09d-only ['Ordinal_10377'] |
| 541 | Ancient Death Center | **unresolved** | cltdo 0x6fb3cf70 / 55:0x1b43f0 | no shared helpers; shape 0.482 |
| 546 | Baal Taunt Control | **unresolved** | srvdo 0x6fc587f0 / 34:0x45b7d0<br>cltdo 0x6fb3d060 / 56:0x1abe60 | helpers 0.2; 1.09d-only ['FUN_6fc53b40', 'FUN_6fc59050']; D2R-only ['FUN_140458060', 'FUN_1404639a0']; helpers 0.333; D2R-only ['FUN_1401b8e60', 'FUN_14034f8d0'] |
| 549 | Baal Taunt Poison | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 557 | FistsOfFireFirewall | **unresolved** | cltdo 0x6fb3d5b0 / 5:0x1b5c40 | helpers 0.0; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378']; D2R-only ['FUN_1401b5c40', 'FUN_140349560'] |
| 563 | RoyalStrikeMeteor | **different** | srvhit - / 14:0x45e0b0 | code on D2R only |
| 564 | RoyalStrikeMeteorCenter | **unresolved** | srvhit 0x6fc54710 / 4:0x45ddb0 | helpers 0.0; 1.09d-only ['FUN_6fcb18c0']; D2R-only ['FUN_1404639a0'] |
| 568 | RoyalStrikeChainLightning | **different** | srvhit 0x6fc541e0 / -<br>clthit 0x6fb357f0 / - | code on 1.09d only |
| 577 | ArmageddonControl | **unresolved** | srvhit 0x6fc58aa0 / 56:0x452ca0 | helpers 0.25; 1.09d-only ['FUN_6fcab3d0']; D2R-only ['FUN_140437820', 'FUN_140465420'] |
| 578 | ArmageddonRock | **unresolved** | clthit 0x6fb3ac70 / 55:0x1afb30 | no shared helpers; shape 0.446 |
| 589 | Baal Cold Maker | **unresolved** | cltdo 0x6fb3c320 / 52:0x1aba10 | helpers 0.667; 1.09d-only ['FUN_6fb3d780'] |
| 606 | NehlithakControl | **unresolved** | cltdo 0x6fb3b8b0 / 62:0x1b2d50 | helpers 0.0; 1.09d-only ['FUN_6fb5dea0', 'Ordinal_11142'] |
| 625 | BaalFX Control | **unresolved** | cltdo 0x6fb3bc30 / 64:0x1b30b0 | helpers 0.0; 1.09d-only ['Ordinal_11143'] |
| 639 | Worldstone shake | **unresolved** | cltdo 0x6fb3c1d0 / 66:0x1b3aa0 | helpers 0.667; 1.09d-only ['FUN_6fb3d780']; D2R-only ['FUN_1403bc110'] |
