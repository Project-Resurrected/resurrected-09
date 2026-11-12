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

D2RLoader redirects some slots to a thunk area (`0x3e2b6xx`, jumping through pointers outside the image, for example `0x3e2add0`): srvstfunc 64, srvdofunc 23 (Blaze) and 157, cltstfunc 61, pSrvHitFunc 49, pCltDoFunc 77. The running code of these slots is not in the dump, so they count as differs until read in a live process. Four D2R slots are plain thunks to the real function (`0x4550e0` to `0x463100`, `0x2b39f0` to `0x2b3c20`, `0x568910` to `0x568920`, `0x568f30` to `0x568f40`); the comparison follows them.

### D2R reads from the tables what 1.09d hard-codes

Read pair, Charged Bolt (1.09d `0x6fcf06d0`, D2R srvdofunc 17 `0x5533d0`): both make n bolts toward random points (1.09d `0x6fcede40`, D2R `0x432b70`) and create one missile each (`0x6fc52a00` / `0x5371a0`). 1.09d passes its own skill id (`Ordinal_10996(0x26, …)`) and a fixed missile. D2R takes the count from calc1 (record +0x190) and the missile from `srvmissile`. The same pattern recurs across the classes: 1.09d has one function per skill with the skill id inside, D2R one generic function per behaviour, driven by `skills.txt`. Examples: Paladin auras (1.09d Thorns `0x6fcf2f70`, Blessed Aim `0x6fcf1ff0`, each with its id; D2R both srvdofunc 65 `0x563d90`), and the Assassin martial arts (1.09d one function each, `0x6fcd9390`-`0x6fcdabb0`; D2R srvdofunc 34/35 plus the prg columns). So "same" in this file means the same steps, with D2R taking the numbers from the columns. The import must still write 1.09d's hard-coded numbers into those columns.

### Read by hand

| Item | 1.09d | D2R | Verdict |
|---|---|---|---|
| Charged Bolt server | `0x6fcf06d0` | srvdo 17 `0x5533d0` | same (above) |
| BoltSentry server | `0x6fce1a10` | srvdo 17 `0x5533d0` | same: the Charged Bolt pattern, skill `0x105` |
| Telekinesis server | `0x6fcf0d80` | srvdo 21 `0x554880` | **differs**: monster/player steps match (hostility `0x6fcad8e0` / `0x492790`, towns, knockback roll, damage); the item branch differs (1.09d refuses 6 item types via `Ordinal_10731`, D2R one check `0x33f170` then pick-up `0x471950` or message 0x14). `LineOfSight` is 0 for Telekinesis on both builds and the function has no line-of-sight test, so 2.3's line-of-sight change is in shared targeting code, not found here |
| Thorns, Blessed Aim server | `0x6fcf2f70`, `0x6fcf1ff0` | srvdo 65 `0x563d90` | **differs** in structure: per-aura functions with area effect `0x6fceeb30`; Blessed Aim adds a stat callback `0x6fcf1f70`, where 2.6's "Blessed Aim no longer overwrites Penetrate" would live. Not proven to differ in effect |
| Blaze server | `0x6fcf07b0` (state list, skill `0x2e`) | srvdo 23, D2RLoader thunk | **differs** (unreadable D2R side) |
| Fire Wall / Blaze missile server do | `0x6fc54ca0` | pSrvDo 5 `0x458160` | same: the frame loop matches line for line; D2R reads the frame bytes from the missile record (+0x1a9/+0x1aa). So 2.3's "overlapping Fire Wall/Blaze no longer stack" is **not** in the missile functions; it lives in the shared damage path |
| Power Strike, Impale use | `0x6fcebec0` (the Kick use function) | srvdo 2 `0x430240` (Kick's) | both builds use the generic melee function; their start functions are scored below |

## Method for the rest

1. Every function in both builds' charts and tables (413 1.09d D2Game, 316 D2Client, 526 D2R plus 4 thunk targets) was decompiled with Ghidra 12.2.
2. **Helper map.** For every pair, the callees of the 1.09d function and the D2R function were counted. A 1.09d helper and a D2R helper that keep appearing together (lift ≥ 2.5, at least 3 pairs, each present in at least 35% of the other's pairs) are taken as the same helper: 239 pairs. They agree with every address already known: create missile `0x6fc52a00`=`0x5371a0`, skill target point `0x6fcede40`=`0x432b70`, skill formula `Ordinal_10996`=`0x3b5160`, skill record `Ordinal_10997`=`0x97790`, skill target unit `0x6fcacde0`=`0x48fe20`, missile owner `0x6fcac060`=`0x490300`, set stat `Ordinal_10517`=`0x2f7d10`, client create missile `0x6fb3daf0`=`0x1b7760`, client target point `0x6fab90d0`=`0x214c80`.
3. **Score.** Of each pair's mapped helpers, the share both call. Data reads D2R adds (record, formula, data tables, allocator, the 0x40 "used" flag) and helpers called by more than 40 distinct functions on either side are left out.
4. **Verdict per function pair**, first rule that applies: hand-read; D2R slot is a D2RLoader thunk → differs; code on one build only → differs; score ≥ 0.7 → same; lower score → **unresolved**; no shared helpers → same if loop/switch/branch/call counts agree (≥ 0.8), else unresolved. A skill or missile differs if any of its pairs is, unresolved if any is, otherwise same.

Calibration (3 random pairs from each side of the threshold): of the 3 scored ≥ 0.7, BoltSentry was read and is the same; DiabWall's client do and Baal Cold Missiles' server use were not read. Of the 3 scored < 0.4, Bone Spear's client start and Vampire Meteor's client do do the same thing with the missile taken from `cltmissile` instead of a constant; Whirlwind's server use was not settled. **A low score therefore does not show a difference**, which is why those pairs are "unresolved" and not "differs".

## Result

| | Same | Differs | Unresolved | Total |
|---|---|---|---|---|
| Skills | 115 (39 with no function on either build: passives, plain missile skills) | 156 | 48 | 319 |
| Missiles | 525 | 11 | 108 | 644 |

"Differs" here is structural (one-sided code, a thunk, or read). It means "port or check", not a proven change in effect.

## Assumptions and gaps

- **The 148 first-pass unresolved skills were read in #71, then re-checked twice.** The first pass settled them with side-by-side reads; reviews of PR #98 found wrong "same" verdicts, so every "same" was re-read in Ghidra. **A skill is "same" only if every one of its pairs was read by hand and is same.** Pairs that rest only on #69's automated helper match ("helpers 1.0", "shape 0.875") with no hand read are "not settled" and marked "#69 auto only" in the evidence cell. A pair is "differs" where a one-sided step was found and "not settled" otherwise; the reason is in the Evidence cell. Result for the 148: 4 same (254, 260, 265, 280), 96 differs, 48 not settled. 108 missiles stay unresolved. The owner's call on #53: differing and not-settled skills are kept deviations that use the D2R function (`docs/deviations.md`), and no port tickets are filed. The bindings and addresses here stay for any later port.
- **Recurring D2R-only steps.** `0x553e60` and `0x575de0` add owner/skill tagging stats 0x15e/0x15f/0xca and a skill-count gate; `0x2b05d0` clamps the curse radius (-3 offset, minimum 2); `0x220be0` sets the state-0xc timer to 7 where 1.09d `0x6fac46e0` sets 6; `0x575bc0` (creepers) lacks the 1.09d life scaling and events 0x126/0x133. The golem start `0x55c080` reaches `0x55b040`, which calls `0x55fb50`, `0x55ef80` and `0x55ec60` (the Summon Resist rule); the 1.09d iron-golem item step in `0x6fce9240` runs only for skill 0x5a, so Clay (75) does not take it and Clay stays not settled.
- **Assassin skills (254, 259, 260, 265, 269, 274, 280).** The attack roll moves from the start frame in 1.09d to the use frame in D2R; the effect is the same. Flag 0x40 at unit +0xe8 (D2R +0x124) is not a hand choice but "use function already ran": 1.09d (dispatcher `0x6fced3a0`) runs the use function again while it is clear, so 259, 269 and 274 hit twice per use with any weapons; D2R `0x570650` leaves it clear only with two claws (type 0x2d) and otherwise hits once, so those three differ. **Charge-ups:** 1.09d reads Tiger Strike's (skill 0xfe) record for all six charge skills: Param3 = 225 (duration of all progressive skills, `Ordinal_10992`) and Param4 = 50 (to-hit per charge, stat 0x145, `Ordinal_10993`). D2R `0x56dae0` uses each skill's own `auralencalc` (375 in 93847) and `aurastatcalc2` (par4 = 50; Royal Strike par7 = 25). The import must write 225 and 50 into all six. `0x56dae0` also writes the tag stats 0x15e/0x15f; they are bookkeeping and weighed the same way as for 68, 117, 210 and 235.
- **Method limit.** "Same" rests on reading the two decompiles, not on running either build. Where a helper was not opened (for example the shield type helpers in 117) the note says so.
- **Pair verdicts that conflict between skills.** Three pairs carry different verdicts under different skills. `0x6fce8e60`/`0x55ffb0` (74 differs by hand read: town stop; 83 had the same pair not settled) is settled as differs for both. `0x6fac4280`/`0x2af700` (106 not settled, 248 differs) is settled as same by the hand read that both face the target. `0x6fac21c0`/`0x223ab0` (183 differs for its form remap, 202 not settled) stays split: the 183 read is about a per-skill remap, no hand read of 202 exists. Also `0x6fcebec0`/`0x430240` is differs under 1, 14, 19 and 239 (hand reads) and unresolved under 111, 126, 139 and 152, which are outside the 148 and differ through other pairs; their pair rows are left as #69 had them.
- "Code on one build only" usually means D2R added a generic start or client function (Throw's srvstfunc 65, Bone Wall's cltstfunc 22) or 1.09d had a client effect D2R drives from data. Each still needs a look.
- Not compared: `auraeventfunc` (D2R's armor/Life Tap/golem events; 1.09d does these in other code), `srvstopfunc`/`cltstopfunc` (Whirlwind only), `pSrvDmgFunc`, item spells, the monster AI that casts these skills ([#54](https://github.com/synpoox/resurrected-09/issues/54)).
- The patch changes the ticket names that are not in skill functions belong to shared code: Telekinesis line of sight (targeting), Fire Wall/Blaze stacking (damage path), auras against passives and Blessed Aim against Penetrate (stat-list stacking), Fire Mastery on Enchant (elemental damage `0x437d00`), Strafe and Power Strike attack rating (to-hit path). They are listed under their skills as unresolved or differs; checking them would mean looking in those paths.
- Skill names, ids and D2R function indices are cited from both builds' tables as findings. No table file is committed.

## Every skill

Function cell: `<function> <1.09d address> / <D2R index>:<D2R RVA>`; `-` = none on that build. Functions: srvst/srvdo = server start/use (1.09d pfnStart/pfnUse), cltst/cltdo = client start/do.

### Common (skills 0-5)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 0 | Attack | **differs** | srvst 0x6fcec7d0 / 1:0x42f990<br>srvdo 0x6fcec920 / 1:0x42feb0<br>cltst 0x6fab9650 / 1:0x213580<br>cltdo 0x6fab96b0 / 1:0x213770 | srvst differs: D2R drops 1.09d 0x8b/0x8c Assassin special-skill branches and the plain melee attack-struct path; keys on state 0x27 instead; srvdo not settled: #69 auto only, no hand read (helpers 0.75); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: D2R drops FUN_6fab94f0 check and the facing-direction fallback target; uses one get-target helper |
| 1 | Kick | **differs** | srvst 0x6fcecce0 / 2:0x42fba0<br>srvdo 0x6fcebec0 / 2:0x430240 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (get skill target, build attack struct (damage from skill record), melee-hit helper); srvdo differs: D2R adds skill-record driven state/stat/cooldown steps around the hit; 1.09d only sets flag and does melee hit |
| 2 | Throw | **differs** | srvst - / 65:0x42fa40<br>srvdo 0x6fcecb40 / 3:0x430610<br>cltst 0x6fab9820 / 2:0x2135e0<br>cltdo 0x6fab9840 / 2:0x213810 | code on D2R only; helpers 0.3; 1.09d-only ['FUN_6fab94f0', 'Ordinal_10025', 'Ordinal_10175', 'Ordinal_10176', 'Ordinal_10751']; D2R-only ['FUN_140213f50', 'FUN_140214c80'] |
| 3 | Unsummon | **not settled** | srvst 0x6fcecd60 / 3:0x42fd50<br>srvdo 0x6fcecde0 / 4:0x4305c0<br>cltst 0x6fab9a70 / 3:0x213620 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Both wrap a pet/summon helper (1.09d 6fc71130 vs D2R 4ffd30+500fb0) with equivalent steps; skill-record fields replace 1.09d constants); cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (checks current skill slot matches and is an allowed type; D2R reads allowed-type flag from skill table) |
| 4 | Left Hand Throw | **differs** | srvst - / 65:0x42fa40<br>srvdo 0x6fcecea0 / 5:0x430810<br>cltst 0x6fab9820 / 2:0x2135e0<br>cltdo 0x6fab9840 / 2:0x213810 | code on D2R only; helpers 0.3; 1.09d-only ['FUN_6fab94f0', 'Ordinal_10025', 'Ordinal_10175', 'Ordinal_10176', 'Ordinal_10751']; D2R-only ['FUN_140213f50', 'FUN_140214c80'] |
| 5 | Left Hand Swing | **differs** | srvst 0x6fcec7d0 / 1:0x42f990<br>srvdo 0x6fcece20 / 1:0x42feb0<br>cltst 0x6fab96a0 / 4:0x213760<br>cltdo 0x6fab96b0 / 1:0x213770 | srvst differs: same as Attack: D2R drops Assassin 0x8b/0x8c branches and plain attack-struct path; keys on state 0x27; srvdo not settled: #69 auto only, no hand read (helpers 0.714); cltst same: both return 1 (re-read); cltdo differs: same as Attack: D2R drops FUN_6fab94f0 check and direction fallback target |

### Amazon (skills 6-35)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 6 | Magic Arrow | **same** | none on either build | no function on either build |
| 7 | Fire Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 8 | Inner Sight | **not settled** | srvdo 0x6fcd5bc0 / 6:0x556f70 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (area apply of timed state to valid targets in radius; D2R reads radius/duration/state from skill record and uses callback) |
| 9 | Critical Strike | **same** | none on either build | no function on either build |
| 10 | Jab | **differs** | srvst 0x6fcd5d20 / 5:0x558900<br>srvdo 0x6fcd5df0 / 7:0x557260<br>cltst 0x6fabb510 / 12:0x2afb10<br>cltdo 0x6fabb540 / 16:0x2aec50 | srvst differs: D2R stub only returns record!=0; melee attack and state set-up of 1.09d start not in stub, attack happens in D2R do function; srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (no shared helpers; shape 0.875); cltdo differs: 1.09d 0x6fabb540 plays the monster effect 0x124 only for monster class 0xd3 (Duriel); D2R 0x2aec50 plays record +0x15a for every monster (scarabs, act 2 hirelings and guards, lancers also use Jab) |
| 11 | Cold Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 12 | Multiple Shot | **differs** | srvst 0x6fcd5ea0 / 4:0x558250<br>srvdo 0x6fcd5ef0 / 8:0x557840<br>cltst 0x6fabb620 / 11:0x2af6e0<br>cltdo 0x6fabb640 / 17:0x2af010 | srvst differs: D2R drops the ranged-weapon (Ordinal_10890) refusal; keeps the out-of-range approach steps; srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (ranged and can-fire check; D2R folded into single helper FUN_140214f50 (body not shown)); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 13 | Dodge | **same** | none on either build | no function on either build |
| 14 | Power Strike | **differs** | srvst 0x6fcd6050 / 6:0x558c70<br>srvdo 0x6fcebec0 / 2:0x430240 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (melee hit with state 8 and on-hit elemental (lightning) damage; D2R reads calcs from skill record); srvdo differs: D2R adds skill-record driven state/stat/cooldown steps around the hit; 1.09d only sets flag and does melee hit |
| 15 | Poison Javelin | **differs** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabb590 / 11:0x2af6e0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); cltst differs: D2R drops the client effect 0x8b8 trigger (level-scaled); returns only a helper result |
| 16 | Exploding Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 17 | Slow Missiles | **not settled** | srvdo 0x6fcd60e0 / 6:0x556f70 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (area apply of timed state (0x57) to valid targets; 1.09d skips targets failing Ordinal_11065 (may be inside D2R callback, not shown)) |
| 18 | Avoid | **same** | none on either build | no function on either build |
| 19 | Impale | **differs** | srvst 0x6fcd6250 / 7:0x558590<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fabb5e0 / 55:0x2afa90 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (melee hit with on-hit damage and weapon durability loss; D2R data-driven from record calcs (item type check hidden in helper)); srvdo differs: D2R adds skill-record driven state/stat/cooldown steps around the hit; 1.09d only sets flag and does melee hit; cltst differs: 1.09d plays two fixed effects (0x8c7 and the 0x6fb4ccc0 result); D2R plays one effect from record +0x1d8 |
| 20 | Lightning Bolt | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 21 | Ice Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 22 | Guided Arrow | **differs** | srvst 0x6fcd6430 / 4:0x558250<br>srvdo 0x6fcd6450 / 10:0x556cf0<br>cltst 0x6fabba30 / 11:0x2af6e0<br>cltdo 0x6fabba40 / 18:0x2aea60 | srvst differs: D2R 0x42bde0/0x42bcb0 are out-of-ammo handlers (1.09d has them in Attack ranged path 0x6fc74060/0x6fc742f0), D2R returns 1 when the ammo check passes; 1.09d 0x6fcd6430 has no such step; srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 23 | Penetrate | **same** | none on either build | no function on either build |
| 24 | Charged Strike | **not settled** | srvst 0x6fcd6570 / 6:0x558c70<br>srvdo 0x6fcd6600 / 11:0x5562b0<br>cltdo 0x6fabbb20 / 19:0x2ae540 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (melee hit with state 8 and on-hit elemental damage via skill calcs); srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (spawns N charged bolts around target; D2R count from record calc 0x190) |
| 25 | Plague Javelin | **differs** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabb590 / 11:0x2af6e0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); cltst differs: D2R drops the client effect 0x8b8 trigger (level-scaled); returns only a helper result |
| 26 | Strafe | **same** | srvst 0x6fcd66f0 / 8:0x558ee0<br>srvdo 0x6fcd6820 / 12:0x557c10<br>cltst 0x6fabb770 / 13:0x2afb40<br>cltdo 0x6fabb8a0 / 20:0x2af310 | helpers 0.75; helpers 0.8; helpers 1.0 |
| 27 | Immolation Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 28 | Dopplezon | **same** | srvdo 0x6fcd6d70 / 15:0x556560 | helpers 1.0 |
| 29 | Evade | **same** | none on either build | no function on either build |
| 30 | Fend | **differs** | srvst 0x6fcd69f0 / 9:0x5583d0<br>srvdo 0x6fcd6a80 / 13:0x5568e0<br>cltst 0x6fabbbe0 / 14:0x2af8b0<br>cltdo 0x6fabbc90 / 21:0x2ae7d0 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (stores fend hit count, target type and id in skill slot; D2R caps count by calc and reads from record); srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst differs: D2R drops client effect 0x8cb; otherwise stores count/type/id and faces target; cltdo not settled: #69 auto only, no hand read (helpers 0.875) |
| 31 | Freezing Arrow | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |
| 32 | Valkyrie | **same** | srvdo 0x6fcd6e70 / 16:0x558000 | helpers 0.714 |
| 33 | Pierce | **same** | none on either build | no function on either build |
| 34 | Lightning Strike | **differs** | srvst 0x6fcd6bb0 / 10:0x558930<br>srvdo 0x6fcd6c60 / 14:0x557510<br>cltdo 0x6fabbd80 / - | code on 1.09d only; helpers 0.667; D2R-only ['FUN_1404331d0']; no shared helpers; shape 0.408 |
| 35 | Lightning Fury | **same** | srvst 0x6fcd7030 / 4:0x558250<br>cltst 0x6fabba30 / 11:0x2af6e0 | helpers 1.0 |

### Sorceress (skills 36-65)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 36 | Fire Bolt | **same** | none on either build | no function on either build |
| 37 | Warmth | **same** | none on either build | no function on either build |
| 38 | Charged Bolt | **same** (read) | srvdo 0x6fcf06d0 / 17:0x5533d0<br>cltdo 0x6fac4a10 / 23:0x21fb70 | helpers 1.0; read: n bolts to random target points; D2R takes count (calc1) and missile from skills.txt |
| 39 | Ice Bolt | **same** | none on either build | no function on either build |
| 40 | Frozen Armor | **differs** | srvdo 0x6fcefcb0 / 18:0x553e60<br>cltst 0x6fac4ae0 / - | code on 1.09d only |
| 41 | Inferno | **differs** | srvst 0x6fcefc60 / 11:0x555300<br>srvdo 0x6fcefb30 / 19:0x554460<br>cltst 0x6fac4760 / 15:0x220be0<br>cltdo 0x6fac49a0 / 24:0x2203d0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo differs: 1.09d 6fcef9d0 (id 0x29) vs D2R record-driven delegate 554460: step/target rules differ in the shared helper; cltst differs: 1.09d 0x6fac46e0 sets the state-0xc timer to 6; D2R 0x220be0 sets 7; D2R also plays record cast effects 0x162/0x164; cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 42 | Static Field | **not settled** | srvdo 0x6fcf0af0 / 20:0x5546b0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (area drain of percent of life with difficulty cap, scaled by calc; D2R reads values from record and uses area callback) |
| 43 | Telekinesis | **differs** (read) | srvst 0x6fcf0d50 / 12:0x555440<br>srvdo 0x6fcf0d80 / 21:0x554880<br>cltst 0x6fac4b80 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10397']; read: same hostility/town/knockback steps; item and object branches differ (1.09d refuses 6 item types, D2R one check 0x33f170 then pick-up 0x471950) |
| 44 | Frost Nova | **same** | srvdo 0x6fcf1020 / 22:0x553cf0<br>cltdo 0x6fac4eb0 / 25:0x220140 | helpers 1.0 |
| 45 | Ice Blast | **same** | none on either build | no function on either build |
| 46 | Blaze | **differs** (read) | srvdo 0x6fcf07b0 / 23:0x3e2b700 | read: 1.09d lays a state list with skill 0x2e; D2R slot 23 is a D2RLoader thunk (2.3 changed Blaze stacking) |
| 47 | Fire Ball | **same** | none on either build | no function on either build |
| 48 | Nova | **same** | srvdo 0x6fcf0630 / 22:0x553cf0<br>cltdo 0x6fac4c30 / 25:0x220140 | helpers 1.0 |
| 49 | Lightning | **same** | none on either build | no function on either build |
| 50 | Shiver Armor | **differs** | srvdo 0x6fcefde0 / 18:0x553e60<br>cltst 0x6fac4b00 / - | code on 1.09d only |
| 51 | Fire Wall | **same** | srvdo 0x6fcf08c0 / 24:0x553950<br>cltdo 0x6fac4c60 / 26:0x21fdc0 | helpers 1.0 |
| 52 | Enchant | **differs** | srvdo 0x6fcf09e0 / 25:0x553650<br>cltdo 0x6fac4e90 / - | code on 1.09d only; helpers 0.5; 1.09d-only ['FUN_6fcadb40'] |
| 53 | Chain Lightning | **same** | srvdo 0x6fcf0a80 / 26:0x553250<br>cltdo 0x6fac4d70 / 27:0x21fa50 | helpers 1.0 |
| 54 | Teleport | **same** | srvdo 0x6fceff50 / 27:0x554c40 | helpers 1.0 |
| 55 | Glacial Spike | **same** | none on either build | no function on either build |
| 56 | Meteor | **differs** | srvdo 0x6fceffd0 / 28:0x554560<br>cltdo 0x6fac4dc0 / 28:0x2206e0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: 1.09d sets flag and plays effect 0x985 on child unit 0x65; D2R instead spawns a skill-slot effect via generic helper |
| 57 | Thunder Storm | **differs** | srvst 0x6fcf0020 / 13:0x555640<br>srvdo 0x6fcf0070 / 29:0x554cf0 | srvst differs: 1.09d also calls FUN_6fc345a0(game,unit,8) after setting slot (-1/1); D2R only sets slot fields; srvdo not settled: #69 auto only, no hand read (helpers 0.875) |
| 58 | Energy Shield | **differs** | srvdo 0x6fcf0230 / 23:0x3e2b700<br>cltst 0x6fac4c10 / - | D2R slot is a D2RLoader thunk (code not in the dump); code on 1.09d only |
| 59 | Blizzard | **same** | srvdo 0x6fcf02a0 / 28:0x554560<br>cltdo 0x6fac4e20 / 28:0x2206e0 | helpers 1.0 |
| 60 | Chilling Armor | **differs** | srvdo 0x6fcf02e0 / 18:0x553e60<br>cltst 0x6fac4b00 / - | code on 1.09d only |
| 61 | Fire Mastery | **same** | none on either build | no function on either build |
| 62 | Hydra | **same** | srvst 0x6fcf0390 / 14:0x555270<br>srvdo 0x6fcf0400 / 144:0x554130<br>cltst 0x6fac4b20 / 17:0x220b30 | helpers 0.714; helpers 1.0 |
| 63 | Lightning Mastery | **same** | none on either build | no function on either build |
| 64 | Frozen Orb | **differs** | srvdo 0x6fcf0600 / -<br>cltdo 0x6fac4e60 / 29:0x2202b0 | code on 1.09d only |
| 65 | Cold Mastery | **same** | none on either build | no function on either build |

### Necromancer (skills 66-95)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 66 | Amplify Damage | **differs** | srvdo 0x6fcea020 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac30b0 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: 1.09d curse helper 6fac30c0 uses fixed radius; D2R 2b05d0 applies a -3 offset and min-2 clamp to the radius |
| 67 | Teeth | **differs** | srvdo 0x6fce8d30 / 8:0x557840<br>cltst 0x6fac2af0 / 19:0x2b1290<br>cltdo 0x6fac2bf0 / 17:0x2af010 | srvdo differs: D2R splits teeth into groups with flag 0x20000 using extra calcs 0x198/0x1a0; 1.09d fires one uniform line of N missiles 0x72; cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (spawns client missile toward target; D2R missile id from record 0x144); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 68 | Bone Armor | **differs** | srvdo 0x6fce90d0 / 18:0x553e60 | srvdo differs: D2R 0x553e60 adds owner/skill tagging stats 0x15e/0x15f/0xca and a step gated on record +0xa4/+0xac (cycle 2 read of 68 found no explicit skill-count gate) (as 210); 1.09d side not re-read beyond the first pass; thin: 0x553e60 has the tag stats (bookkeeping), a remove-and-recreate of state 0xe and a step gated on record +0xa4/+0xac (0x438470), a data-gated question like the others |
| 69 | Skeleton Mastery | **same** | none on either build | no function on either build |
| 70 | Raise Skeleton | **not settled** | srvst 0x6fce9c30 / 15:0x560430<br>srvdo 0x6fce9c50 / 31:0x55e440<br>cltst 0x6fac2f00 / 20:0x2b0fc0<br>cltdo 0x6fac2fb0 / 31:0x2b0ac0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (raise skeleton from corpse with scaled stats; D2R summon is record-driven (class-gated self-hit likely in FUN_14055edb0, hidden)); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (spawns client effect from stored slot data then clears slot) |
| 71 | Dim Vision | **differs** | srvdo 0x6fcea260 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac31c0 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 |
| 72 | Weaken | **differs** | srvdo 0x6fcea2a0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac31b0 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 |
| 73 | Poison Dagger | **differs** | srvst 0x6fceac70 / 16:0x5601a0<br>srvdo 0x6fcebec0 / 32:0x55cc50 | srvst differs: D2R 0x5601a0 returns early when the target stands in a town (levels 1, 40, 75, 103, 109 via 0x327850); 1.09d 0x6fceac70 has no town check; cycle 2 hand read; srvdo same: sets flag 0x40, finds target, one melee hit (0x6fcb0090 vs 0x44b2b0) (re-read) |
| 74 | Corpse Explosion | **differs** | srvst 0x6fce8e60 / 17:0x55ffb0<br>srvdo 0x6fce90a0 / 55:0x559dc0<br>cltst 0x6fac2cd0 / 21:0x2b0cf0<br>cltdo 0x6fac2e70 / 32:0x2b0110 | srvst differs: D2R 0x55ffb0 returns early when the target stands in a town (levels 1, 40, 75, 103, 109 via 0x327850); 1.09d 0x6fce8e60 has no town check; cycle 2 hand read; srvdo same: both check the corpse, then the HP-based area damage with level-ratio scaling; element split from record (reviewer and re-read); cltst same: corpse/self check, stores x, y, id (cycle 2 hand read); cltdo not settled: D2R 0x2b0110 adds an overlay scale from monstats +0x7c, plays the sound only when 0x9a570(unit) is null (1.09d 0x6fac2e70 always plays 0x99a) and returns early on x/y = 0; not weighed further |
| 75 | Clay Golem | **not settled** | srvdo 0x6fce9230 / 56:0x55c080 | srvdo not settled: the iron-golem item step in 1.09d 0x6fce9240 runs only for skill 0x5a, so Clay (0x4b) does not take it; Clay case not yet compared with D2R 0x55c080 -> 0x55b040 -> 0x55fb50/0x55ef80/0x55ec60 |
| 76 | Iron Maiden | **differs** | srvdo 0x6fcea2e0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac31d0 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 |
| 77 | Terror | **differs** | srvdo 0x6fcea3a0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac31e0 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 |
| 78 | Bone Wall | **differs** | srvdo 0x6fceae60 / 60:0x55d1c0<br>cltst - / 22:0x2b0c40 | code on D2R only; helpers 0.545; 1.09d-only ['Ordinal_10175', 'Ordinal_10176', 'Ordinal_10517', 'Ordinal_10564']; D2R-only ['FUN_140432b70'] |
| 79 | Golem Mastery | **same** | none on either build | no function on either build |
| 80 | Raise Skeletal Mage | **not settled** | srvst 0x6fce9c30 / 15:0x560430<br>srvdo 0x6fce9c50 / 31:0x55e440<br>cltst 0x6fac2f00 / 20:0x2b0fc0<br>cltdo 0x6fac2fb0 / 31:0x2b0ac0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (raise skeletal mage from corpse; same shared function as Raise Skeleton, D2R record-driven); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (spawns client effect from stored slot data then clears slot) |
| 81 | Confuse | **differs** | srvdo 0x6fcea840 / 61:0x55d6b0<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac3430 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 |
| 82 | Life Tap | **differs** | srvdo 0x6fcea780 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac3240 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 |
| 83 | Poison Explosion | **differs** | srvst 0x6fce8e60 / 17:0x55ffb0<br>srvdo 0x6fceacf0 / 63:0x55e2b0<br>cltst 0x6fac3250 / 21:0x2b0cf0<br>cltdo 0x6fac32b0 / 33:0x2b0800 | srvst differs: same pair as 74 srvst (hand read, cycle 2): D2R 0x55ffb0 returns early when the target stands in a town; 1.09d 0x6fce8e60 has no town check; srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (requires corpse target, explodes it into poison missile and removes corpse); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (D2R 2b0800 forwards record fields to 2b0870 which spawns the unit and plays the effect, same as 1.09d) |
| 84 | Bone Spear | **not settled** | cltst 0x6fac2af0 / 19:0x2b1290 | cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (spawns client missile toward target; D2R missile id from record 0x144) |
| 85 | BloodGolem | **not settled** | srvdo 0x6fce96e0 / 56:0x55c080 | srvdo not settled: D2R 0x55c080 -> 0x55b040 -> 0x55fb50/0x55ef80 plus summon-resist rule 0x55ec60 plausibly match the blood-golem case of 0x6fce9240, not confirmed line by line |
| 86 | Attract | **differs** | srvst 0x6fcea430 / 18:0x213760<br>srvdo 0x6fcea4b0 / 59:0x55ccb0<br>cltst 0x6fac31f0 / 18:0x2b0df0<br>cltdo - / 30:0x2b05d0 | code on D2R only; helpers 0.0; 1.09d-only ['Ordinal_10950']; helpers 0.333; 1.09d-only ['Ordinal_10950']; D2R-only ['FUN_1402b0df0']; helpers 0.375; 1.09d-only ['FUN_6fcabfd0', 'FUN_6fcbc860', 'FUN_6fcebf30', 'Ordinal_10950']; D2R-only ['FUN_1404371e0'] |
| 87 | Decrepify | **differs** | srvdo 0x6fcea9f0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac3440 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 |
| 88 | Bone Prison | **differs** | srvst 0x6fceb0d0 / 19:0x55ff70<br>srvdo 0x6fceb100 / 62:0x55cf90<br>cltst 0x6fac3060 / 22:0x2b0c40 | srvst not settled: #69 auto only, no hand read (no shared helpers; shape 0.875); srvdo differs: 1.09d spawns bone walls at 10 offsets with life scaled by level; D2R loops 12 offsets via helper FUN_14055fd60; cltst differs: D2R 0x2b0c40 adds a unit-on-tile test 0x2f0750 that a record flag (+0x25) can bypass; 1.09d 0x6fac3060 only tests the tile |
| 89 | Summon Resist | **same** | none on either build | no function on either build |
| 90 | IronGolem | **differs** | srvst 0x6fce96f0 / 20:0x55fff0<br>srvdo 0x6fce9740 / 57:0x55c3f0<br>cltst 0x6fac3080 / 23:0x2b0f00 | srvst differs: D2R adds item lookup in owner's item list with state 0x804 refusal, level<0x33, item mode and quality checks; 1.09d only type/flag check; srvdo differs: D2R repeats the extra item checks and builds the golem from the item; 1.09d only item type/flag check then generic golem 0x5a; cltst differs: D2R adds item mode 3, flag 0x10, owner and slot checks; 1.09d only checks item type |
| 91 | Lower Resist | **differs** | srvdo 0x6fceaae0 / 30:0x55c840<br>cltst 0x6fac3040 / 18:0x2b0df0<br>cltdo 0x6fac3450 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 |
| 92 | Poison Nova | **same** | srvdo 0x6fce8e30 / 22:0x553cf0<br>cltdo 0x6fac2ed0 / 25:0x220140 | helpers 1.0 |
| 93 | Bone Spirit | **same** | srvdo 0x6fcead60 / 10:0x556cf0<br>cltdo 0x6fac3460 / 18:0x2aea60 | helpers 1.0 |
| 94 | FireGolem | **not settled** | srvdo 0x6fce97a0 / 56:0x55c080 | srvdo not settled: fire-resist exception matches via 0x55ec60, but the Holy Fire aura (0x66, level from the 0x5e calc capped at 20) and event 0xa4 of 1.09d are not found in D2R 0x55b040/0x55ef80/0x55fb50 |
| 95 | Revive | **not settled** | srvst 0x6fce97b0 / 21:0x560470<br>srvdo 0x6fce9810 / 58:0x55e7e0<br>cltst 0x6fac3540 / 24:0x2b10a0 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (D2R 560470->55a510 validity check matches 1.09d inline monster/corpse/mode checks); srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (revive corpse as friendly with rescaled life, state 0x60, timer; D2R record-driven); cltst not settled: #69 auto only, no hand read (helpers 1.0) |

### Paladin (skills 96-125)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 96 | Sacrifice | **differs** | srvst 0x6fcf1540 / 29:0x565240<br>srvdo 0x6fcf15f0 / 64:0x5645c0<br>cltst 0x6fac3f40 / -<br>cltdo 0x6fac3f80 / 34:0x22db40 | code on 1.09d only; helpers 0.667; 1.09d-only ['Ordinal_10984']; no shared helpers; shape 0.661 |
| 97 | Smite | **differs** | srvst 0x6fcf16c0 / -<br>srvdo 0x6fcebec0 / 150:0x564930<br>cltst 0x6fac4210 / - | code on 1.09d only; helpers 0.2; 1.09d-only ['FUN_6fcebec0']; D2R-only ['FUN_1403351b0', 'FUN_140348650', 'FUN_14044d710'] |
| 98 | Might | **same** | srvdo 0x6fcf1ec0 / 65:0x563d90 | helpers 1.0 |
| 99 | Prayer | **not settled** | srvdo 0x6fcf18e0 / 65:0x563d90 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (aura pulse: mana check toggles flag 0x55, heals caster and party in radius via callback; D2R from record) |
| 100 | Resist Fire | **same** | srvdo 0x6fcf2630 / 65:0x563d90 | helpers 1.0 |
| 101 | Holy Bolt | **same** | none on either build | no function on either build |
| 102 | Holy Fire | **not settled** | srvdo 0x6fcf2a70 / 66:0x5630e0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Holy Fire: applies fire aura (stats from skill record) plus aura-start notify; D2R generic aura same steps) |
| 103 | Thorns | **differs** (read) | srvdo 0x6fcf2f70 / 65:0x563d90 | read: 1.09d per-aura function, skill id hard-coded, area effect 0x6fceeb30; D2R generic aura 65 from aurastat columns |
| 104 | Defiance | **same** | srvdo 0x6fcf3580 / 65:0x563d90 | helpers 1.0 |
| 105 | Resist Cold | **same** | srvdo 0x6fcf2760 / 65:0x563d90 | helpers 1.0 |
| 106 | Zeal | **differs** | srvst 0x6fcf43b0 / 37:0x5582a0<br>srvdo 0x6fcf4460 / 13:0x5568e0<br>cltst 0x6fac4280 / 53:0x2af700<br>cltdo 0x6fac4340 / 21:0x2ae7d0 | srvst differs: No target and none found: 1.09d returns 0 (start fails); D2R sets hit count 0 and returns 1; srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst same: both face the target (hand read under 248, cycle 2); cltdo differs: D2R 0x2ae7d0 re-checks hostility (0x348650) on the stored target, which 1.09d 0x6fac4340 does not; its Fury branch runs only for skill 0xf8 and is dead code for Zeal |
| 107 | Charge | **differs** | srvst 0x6fcf37c0 / 31:0x564dc0<br>srvdo 0x6fcf3a00 / 67:0x5622c0<br>cltst 0x6fac39c0 / 25:0x22e1a0<br>cltdo 0x6fac3bd0 / 37:0x22d420 | srvst not settled: #69 auto only, no hand read (helpers 0.8); srvdo differs: D2R adds skill-record extra effect (0x19c calc/0x284 flag) and per-monster-class hit mode table; 1.09d only special-cases class 0xd3; cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Charge start: melee if target in reach else set charge mode/target and speed from stat 0x43 and skill velocity); cltdo differs: D2R drops 1.09d per-monster frame events (0xd3 frame 5 anim, 0x1b9 frame 0x10 effect, 0x49 start effect) |
| 108 | Blessed Aim | **differs** (read) | srvdo 0x6fcf1ff0 / 65:0x563d90 | read: as Thorns plus a per-aura stat callback 0x6fcf1f70 (where 2.6's Blessed Aim/Penetrate overwrite would live) |
| 109 | Cleansing | **differs** | srvdo 0x6fcf3630 / 65:0x563d90 | srvdo differs: 1.09d real work in 6fcf3680 vs D2R aura body 563d90: aura state/stat set-up differs |
| 110 | Resist Lightning | **same** | srvdo 0x6fcf2890 / 65:0x563d90 | helpers 1.0 |
| 111 | Vengeance | **differs** | srvst 0x6fcf3d90 / 35:0x565520<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fac4090 / - | code on 1.09d only; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480']; helpers 0.5; 1.09d-only ['Ordinal_10434', 'Ordinal_10950', 'Ordinal_10984'] |
| 112 | Blessed Hammer | **same** | srvdo 0x6fcf33d0 / 73:0x561f80<br>cltdo 0x6fac40d0 / 35:0x22d250 | helpers 1.0 |
| 113 | Concentration | **same** | srvdo 0x6fcf2140 / 65:0x563d90 | helpers 1.0 |
| 114 | Holy Freeze | **not settled** | srvdo 0x6fcf2bd0 / 81:0x563720 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Holy Freeze: applies cold aura (state/params from record) plus aura-start notify; D2R generic aura same steps) |
| 115 | Vigor | **not settled** | srvdo 0x6fcf1cc0 / 65:0x563d90 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (1.09d 6fcf1b50 aura apply vs D2R 563d90: same aura state and stats, record-driven) |
| 116 | Conversion | **differs** | srvst 0x6fcf4020 / 32:0x5695d0<br>srvdo 0x6fcf4080 / 79:0x562990<br>cltst 0x6fac4090 / - | code on 1.09d only; helpers 0.692; 1.09d-only ['FUN_6fcbc860', 'Ordinal_10480']; D2R-only ['FUN_1402f7c00', 'FUN_1404371e0']; no shared helpers; shape 0.625 |
| 117 | Holy Shield | **differs** | srvst 0x6fcf4320 / 36:0x565200<br>srvdo 0x6fcf4340 / 18:0x553e60 | srvst same: requires an equipped shield: 0x6fcf4320 and 0x565200 both fetch the slot item and test it (re-read; the type helpers were not opened); srvdo differs: D2R 0x553e60 adds owner/skill tagging stats 0x15e/0x15f/0xca and a step gated on record +0xa4/+0xac (cycle 2 read of 68 found no explicit skill-count gate) (as 210); 1.09d side not re-read beyond the first pass |
| 118 | Holy Shock | **differs** | srvdo 0x6fcf2de0 / 66:0x5630e0 | srvdo differs: 1.09d sets aura stat 0x32 to 1 when caster has lightning min damage; D2R generic aura lacks that step |
| 119 | Sanctuary | **not settled** | srvdo 0x6fcf3090 / 66:0x5630e0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Sanctuary: applies aura with skill duration and aura-start notify; D2R generic aura same steps) |
| 120 | Meditation | **same** | srvdo 0x6fcf1d90 / 65:0x563d90 | helpers 1.0 |
| 121 | Fist of the Heavens | **same** | srvdo 0x6fcf45a0 / 80:0x562ee0<br>cltdo 0x6fac4180 / 36:0x22d920 | helpers 1.0 |
| 122 | Fanaticism | **same** | srvdo 0x6fcf22f0 / 65:0x563d90 | helpers 0.75 |
| 123 | Conviction | **not settled** | srvdo 0x6fcf23f0 / 66:0x5630e0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Conviction: aura-start notify then apply aura; D2R generic aura same steps) |
| 124 | Redemption | **not settled** | srvdo 0x6fcf3320 / 82:0x564260 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Redemption: aura-start notify then apply aura; D2R aura variant with own callback does same) |
| 125 | Salvation | **same** | srvdo 0x6fcf29c0 / 65:0x563d90 | helpers 1.0 |

### Barbarian (skills 126-155)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 126 | Bash | **differs** | srvst 0x6fcdc030 / 32:0x5695d0<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fabd380 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['FUN_6fcb0460', 'Ordinal_10999']; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 127 | Sword Mastery (D2R: Blade Mastery) | **same** | none on either build | no function on either build |
| 128 | Axe Mastery | **same** | none on either build | no function on either build |
| 129 | Mace Mastery | **same** | none on either build | no function on either build |
| 130 | Howl | **same** | srvdo 0x6fcdc3a0 / 22:0x553cf0<br>cltdo 0x6fabd260 / 25:0x220140 | helpers 1.0 |
| 131 | Find Potion | **not settled** | srvst 0x6fcdc3f0 / 33:0x569bb0<br>srvdo 0x6fcdc400 / 69:0x567bd0<br>cltst 0x6fabd2b0 / 26:0x230410<br>cltdo 0x6fabd2f0 / 38:0x22f550 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (Target must be a valid corpse not yet looted); srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Roll skill chance; pick potion tier and drop it; mark corpse used (state 0x68 vs 0x76)); cltst not settled: #69 auto only, no hand read (no shared helpers; shape 0.938); cltdo not settled: #69 auto only, no hand read (no shared helpers; shape 1.0) |
| 132 | Leap | **differs** | srvst 0x6fcdcb70 / 40:0x569c60<br>srvdo 0x6fcdd310 / 77:0x568690<br>cltst 0x6fabd7c0 / 29:0x230470<br>cltdo 0x6fabe110 / 43:0x22f9a0 | srvst not settled: #69 auto only, no hand read (helpers 0.889); srvdo not settled: #69 auto only, no hand read (helpers 0.833); cltst not settled: #69 auto only, no hand read (helpers 0.875); cltdo differs: D2R adds flag-0x2 branch (restores anim state and clears flags; special-cases class 0x4e) absent from 1.09d |
| 133 | Double Swing | **differs** | srvst 0x6fcdc0e0 / 68:0x569b20<br>srvdo 0x6fcdc170 / 70:0x5678b0<br>cltst 0x6fabd720 / 27:0x230390<br>cltdo 0x6fabd760 / 39:0x22f260 | srvst differs: 1.09d fails with no target and prepares attack data; D2R just sets attack-rate from calc and succeeds without target; srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Alternate swings: hit current target then retarget nearby second target; D2R keys this off swing parity); cltst differs: 1.09d sets anim speed and fires start effect; D2R only sets anim speed from calc; cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Plays swing sound and retargets/faces second target on second swing) |
| 134 | Pole Arm Mastery | **same** | none on either build | no function on either build |
| 135 | Throwing Mastery | **same** | none on either build | no function on either build |
| 136 | Spear Mastery | **same** | none on either build | no function on either build |
| 137 | Taunt | **not settled** | srvdo 0x6fcdc610 / 71:0x568ad0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Taunt: validate monster target or find nearby one, apply taunt state with tohit/damage stats, set AI target) |
| 138 | Shout | **not settled** | srvdo 0x6fcdc880 / 68:0x567500<br>cltdo 0x6fabd330 / 25:0x220140 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Shout: applies buff to party in range then shout-specific follow-up); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 139 | Stun | **differs** | srvst 0x6fcdc8e0 / 32:0x5695d0<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fabd380 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10999']; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 140 | Double Throw | **not settled** | srvdo 0x6fcdc970 / 74:0x567a20<br>cltst 0x6fabd5d0 / 11:0x2af6e0<br>cltdo 0x6fabd5e0 / 42:0x22f3f0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Double Throw: throws second-hand item as missile (special path for item type 0x26), sets damage% and tohit stats); cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (D2R 2af6e0->214f50 throwable check equivalent to 1.09d both-hand check); cltdo not settled: #69 auto only, no hand read (helpers 0.75) |
| 141 | Increased Stamina | **same** | none on either build | no function on either build |
| 142 | Find Item | **differs** | srvst 0x6fcdca20 / 34:0x569c00<br>srvdo 0x6fcdca50 / 72:0x567d00<br>cltst 0x6fabd690 / 28:0x230440<br>cltdo 0x6fabd6d0 / 40:0x22f5b0 | srvst not settled: #69 auto only, no hand read (no shared helpers; shape 0.917); srvdo differs: Failed chance roll: D2R returns 0 (corpse already marked); 1.09d marks corpse and returns 1; cltst not settled: #69 auto only, no hand read (no shared helpers; shape 0.938); cltdo not settled: #69 auto only, no hand read (no shared helpers; shape 1.0) |
| 143 | Leap Attack | **differs** | srvst 0x6fcdd470 / 41:0x56a150<br>srvdo 0x6fcdd590 / 78:0x568910<br>cltst 0x6fabe180 / 30:0x230770<br>cltdo 0x6fabe2a0 / 44:0x22fb90 | srvst not settled: #69 auto only, no hand read (helpers 0.8); srvdo differs: Leap: D2R 568920 uses 56b5e0/56ad90/56bb10 vs 1.09d 6fcdd060/760/fb0; phase handling and landing hit differ; cltst not settled: #69 auto only, no hand read (helpers 0.75); cltdo differs: D2R adds flag-0x2 branch (restore anim state) and overlay/sound trigger on landing absent from 1.09d |
| 144 | Concentrate | **differs** | srvst 0x6fcde780 / 32:0x5695d0<br>srvdo 0x6fcde870 / 2:0x430240<br>cltst 0x6fabd380 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10478', 'Ordinal_10480', 'Ordinal_10999']; helpers 0.333; 1.09d-only ['FUN_6fcb0460']; D2R-only ['FUN_14044b2b0', 'FUN_14048b720', 'FUN_140574480'] |
| 145 | Iron Skin | **same** | none on either build | no function on either build |
| 146 | Battle Cry | **not settled** | srvdo 0x6fcdd800 / 68:0x567500<br>cltdo 0x6fabe370 / 25:0x220140 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Sets flag 0x40 and plays skill overlay at self; D2R takes overlay from skill data) |
| 147 | Frenzy | **differs** | srvst 0x6fcdd820 / 67:0x569c30<br>srvdo 0x6fcdd8e0 / 9:0x567e80<br>cltst 0x6fabd3c0 / -<br>cltdo 0x6fabd3f0 / 39:0x22f260 | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10344', 'Ordinal_10999']; helpers 0.5; 1.09d-only ['Ordinal_10344', 'Ordinal_10999']; D2R-only ['FUN_1404331d0']; helpers 0.5; D2R-only ['FUN_140213c90', 'FUN_140349560', 'FUN_14034e0c0'] |
| 148 | Increased Speed | **same** | none on either build | no function on either build |
| 149 | Battle Orders | **not settled** | srvdo 0x6fcdde40 / 68:0x567500<br>cltdo 0x6fabe410 / 25:0x220140 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Sets flag 0x40 and plays skill overlay at self; D2R takes overlay from skill data) |
| 150 | Grim Ward | **differs** | srvst 0x6fcdde70 / 33:0x569bb0<br>srvdo 0x6fcddea0 / 75:0x5682e0<br>cltst 0x6fabe440 / 26:0x230410<br>cltdo 0x6fabe4e0 / 41:0x22f610 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (Target must be valid unused corpse); srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Creates totem object (type by monster class) at corpse and removes corpse); cltst differs: 1.09d records corpse target and totem object id (0xf9/0xfc/0xff) by monster class; D2R only checks target is dead; cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 151 | Whirlwind | **differs** | srvst 0x6fcddfb0 / 38:0x56a420<br>srvdo 0x6fcde250 / 76:0x568f30<br>cltst 0x6fabe5d0 / 31:0x230a10<br>cltdo 0x6fabe8d0 / 45:0x22fdd0 | srvst differs: D2R also applies optional skill-record state stat list and queues two follow-up events; 1.09d only sets path/target and stat 0x12; srvdo differs: Whirlwind: D2R 568f40 per-frame loop differs from 1.09d hit loop in target and step rules; cltst not settled: #69 auto only, no hand read (helpers 0.714); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 152 | Berserk | **differs** | srvst 0x6fcde5e0 / 39:0x569670<br>srvdo 0x6fcebec0 / 2:0x430240<br>cltst 0x6fabd590 / - | code on 1.09d only; helpers 0.4; D2R-only ['FUN_140349020', 'FUN_14048b720', 'FUN_140574480'] |
| 153 | Natural Resistance | **same** | none on either build | no function on either build |
| 154 | War Cry | **differs** | srvdo 0x6fcde730 / 68:0x567500<br>cltdo 0x6fabe3a0 / 25:0x220140 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: 1.09d also calls FUN_6fb2e550(unit,0xaa,0) after the overlay; D2R generic path has no such call |
| 155 | Battle Command | **not settled** | srvdo 0x6fcde750 / 68:0x567500<br>cltdo 0x6fabe3e0 / 25:0x220140 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Sets flag 0x40 and plays skill overlay at self; D2R takes overlay from skill data) |

### Monster (skills 156-216)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 156 | Fire Hit | **differs** | srvst 0x6fce5470 / 42:0x57ddd0<br>srvdo 0x6fce5540 / 83:0x57ad60<br>cltdo 0x6fac0d10 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10984']; D2R-only ['FUN_140339040'] |
| 157 | UnHolyBolt | **same** | srvdo 0x6fce5410 / 85:0x57d400 | helpers 1.0 |
| 158 | SkeletonRaise | **same** | none on either build | no function on either build |
| 159 | MaggotEgg | **differs** | srvst 0x6fce5570 / 43:0x57e6d0<br>srvdo 0x6fce55e0 / 84:0x57b880<br>cltst 0x6fab96a0 / -<br>cltdo 0x6fac0b00 / 46:0x223cb0 | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10592', 'Ordinal_10983']; helpers 0.0; D2R-only ['FUN_14034d9e0'] |
| 160 | ShamanFire | **same** | srvdo 0x6fce53b0 / 85:0x57d400 | helpers 1.0 |
| 161 | MagottUp | **differs** | srvst 0x6fce56d0 / 44:0x57e550<br>srvdo 0x6fce5810 / -<br>cltst 0x6fac0b10 / 32:0x2250a0 | code on 1.09d only; helpers 0.333; 1.09d-only ['Ordinal_10025']; D2R-only ['FUN_140363cf0']; helpers 0.5; 1.09d-only ['Ordinal_10025']; D2R-only ['FUN_140363cf0'] |
| 162 | MagottDown | **differs** | srvst 0x6fce5750 / 45:0x57e470<br>srvdo 0x6fce5790 / 86:0x57b6e0<br>cltst 0x6fac0c20 / 33:0x224fc0<br>cltdo 0x6fac1960 / 47:0x223c70 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo differs: 1.09d drops HP to max/10 if below 75% of max; D2R heals HP by calc percent capped at max HP; cltst not settled: #69 auto only, no hand read (helpers 1.0); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 163 | MagottLay | **not settled** | srvdo 0x6fce5820 / 87:0x57ba20 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns monster at offset from target position, flags it, clears state) |
| 164 | AndrialSpray | **differs** | srvst 0x6fce5930 / 46:0x57dac0<br>srvdo 0x6fce5980 / 88:0x578df0<br>cltst 0x6fac0c60 / 34:0x224870<br>cltdo 0x6fac0d60 / 48:0x221ec0 | srvst same: needs a target and stores its x,y in the skill slot (re-read); srvdo differs: D2R loops over every step between previous and current frame spawning each; 1.09d spawns one object per call; cltst differs: No target: 1.09d returns 1; D2R returns 0 (also needs skill state); cltdo differs: D2R loops over every missed step spawning effect each (effect id from record); 1.09d one fixed effect 0x20 per call |
| 165 | Jump | **same** | srvst 0x6fce5e90 / 47:0x57e020<br>srvdo 0x6fce6010 / 89:0x57b2f0 | helpers 0.778; helpers 0.889 |
| 166 | Swarm Move | **same** | srvst 0x6fce62c0 / 48:0x57eb50<br>srvdo 0x6fce6340 / 90:0x57d610<br>cltst 0x6fac0ca0 / 35:0x2256f0<br>cltdo 0x6fac0fe0 / 49:0x2245f0 | helpers 0.75; helpers 1.0 |
| 167 | Nest | **not settled** | srvst 0x6fce6390 / 49:0x57e870<br>srvdo 0x6fce6450 / 91:0x57c590<br>cltst 0x6fac2330 / 36:0x225590<br>cltdo 0x6fac23c0 / 50:0x223fa0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Computes target location, stores it in skill state, calls same room-move helper with (1,0x100)); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 168 | Quick Strike | **differs** | srvst 0x6fce6540 / 50:0x57e9a0<br>srvdo 0x6fce6560 / 92:0x57cad0 | srvst differs: D2R builds attack struct and attacks only with a target; 1.09d 6fc5b650 attack set-up steps absent without target; srvdo differs: D2R returns 0 without target and adds optional srvmissile spawn; 1.09d attacks if target then FUN_6fc5bbd0, returns 1 |
| 169 | VampireFireball | **differs** | srvdo 0x6fce65a0 / - | code on 1.09d only |
| 170 | VampireFirewall | **differs** | srvdo 0x6fce65d0 / 24:0x553950<br>cltdo 0x6fac1020 / 26:0x21fdc0 | srvdo differs: D2R uses calc1 level per missile and registers hook, no 0x40 flag; 1.09d sets 0x40; both make three missiles; cltdo differs: D2R reads cltmissile record, extra FUN_1402150c0 check, optional collision skip, hook, no 0x40; 1.09d sets 0x40 |
| 171 | VampireMeteor | **differs** | srvdo 0x6fce6700 / 28:0x554560<br>cltdo 0x6fac1130 / 28:0x2206e0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: 1.09d makes fixed object 0x85 mode 4 with sound 0x985 and flag; D2R creates data-driven client missile |
| 172 | GargoyleTrap | **not settled** | srvdo 0x6fce6730 / 93:0x57adf0<br>cltdo 0x6fac1180 / 51:0x223750 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Both compute dx/dy, step 4 on major axis, create type-3 missile; D2R id from record); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 173 | SpiderLay | **differs** | srvst 0x6fce6a90 / -<br>srvdo - / 23:0x3e2b700 | D2R slot is a D2RLoader thunk (code not in the dump); code on 1.09d only |
| 174 | VampireHeal | **same** | none on either build | no function on either build |
| 175 | VampireRaise | **same** | none on either build | no function on either build |
| 176 | Submerge | **same** | srvst 0x6fce6d80 / 51:0x57eb10<br>srvdo 0x6fce6da0 / 94:0x57d5d0<br>cltst 0x6fac1940 / 37:0x2256c0<br>cltdo 0x6fac1960 / 52:0x223c70 | helpers 1.0; no shared helpers; shape 0.812 |
| 177 | FetishAura | **differs** | srvdo 0x6fce6be0 / 111:0x57a7c0<br>cltdo 0x6fac1660 / 53:0x222fe0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: 1.09d spawns fixed 0x8e effect with (level>>1)+3; D2R spawns record client missile with calc params min 1 |
| 178 | FetishInferno | **differs** | srvst 0x6fce7550 / 53:0x57dba0<br>srvdo 0x6fce75a0 / 95:0x57bc40<br>cltst - / 54:0x224b70<br>cltdo 0x6fac16b0 / 54:0x2231a0 | code on D2R only; helpers 0.0; D2R-only ['FUN_140214c80', 'FUN_1403416c0']; helpers 0.625; 1.09d-only ['Ordinal_10188', 'Ordinal_10372', 'Ordinal_10377'] |
| 179 | ZakarumHeal | **differs** | srvst 0x6fce6ce0 / -<br>srvdo - / 96:0x57d790<br>cltst 0x6fac1920 / - | code on 1.09d only; code on D2R only |
| 180 | Emerge | **same** | srvst 0x6fce6dd0 / 52:0x57dd90<br>cltst 0x6fabff90 / 38:0x224b30 | no shared helpers; shape 0.812 |
| 181 | Resurrect | **differs** | srvst 0x6fce6ea0 / -<br>srvdo - / 97:0x57cdf0<br>cltst 0x6fac1990 / 39:0x225690 | code on 1.09d only; code on D2R only; no shared helpers; shape 0.733 |
| 182 | Bestow | **differs** | srvst 0x6fce6f90 / -<br>srvdo - / 96:0x57d790 | code on 1.09d only; code on D2R only |
| 183 | MissileSkill1 | **differs** | srvdo 0x6fce5d10 / 110:0x57b120<br>cltdo 0x6fac21c0 / 66:0x223ab0 | srvdo differs: 1.09d per-skill switch (form remaps, stat counts); D2R generic form remap, requires target, alt create path by flag; cltdo differs: 1.09d per-skill client remaps; D2R generic form remap with alternate path by skill flag |
| 184 | MonTeleport | **same** | srvdo 0x6fce71c0 / 98:0x57d6d0 | helpers 1.0 |
| 185 | PrimeLightning | **differs** | srvdo 0x6fce7170 / - | code on 1.09d only |
| 186 | PrimeBolt | **same** | srvdo 0x6fce7060 / 17:0x5533d0<br>cltdo 0x6fac19e0 / 23:0x21fb70 | helpers 1.0 |
| 187 | PrimeBlaze | **differs** | srvdo 0x6fce71a0 / 23:0x3e2b700 | D2R slot is a D2RLoader thunk (code not in the dump) |
| 188 | PrimeFirewall | **differs** | srvdo 0x6fce65d0 / 24:0x553950<br>cltdo 0x6fac1020 / 26:0x21fdc0 | srvdo differs: Same pair as 170 srv_use: calc1 level per missile, hook, no 0x40 on D2R; cltdo differs: Same pair as 170 clt_do: record missile, extra check, hook, no 0x40 on D2R |
| 189 | PrimeSpike | **differs** | srvdo 0x6fce7250 / - | code on 1.09d only |
| 190 | PrimeIceNova | **same** | srvdo 0x6fce7280 / 22:0x553cf0<br>cltdo 0x6fac1ad0 / 25:0x220140 | helpers 1.0 |
| 191 | PrimePoisonball | **differs** | srvdo 0x6fce72d0 / 8:0x557840<br>cltdo 0x6fac1b20 / 17:0x2af010 | srvdo differs: 1.09d one missile 0xab plus 3 random-offset ones; D2R fires calc-count line toward target with calc params; cltdo differs: Same client-side contrast as srv_use: fixed random pattern vs calc-count line |
| 192 | PrimePoisonNova | **not settled** | srvdo 0x6fce7390 / 99:0x57c7e0<br>cltdo 0x6fac1c10 / 55:0x224030 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Poison nova two ring loops over offset tables, missile 0xdc; D2R data-driven ring step from calc2); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Client version of the same two rings) |
| 193 | DiabLight | **differs** | srvst 0x6fce7550 / 53:0x57dba0<br>srvdo 0x6fce75a0 / 152:0x57a2f0<br>cltst 0x6fac1890 / 40:0x224a60<br>cltdo 0x6fac18b0 / 56:0x222910 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo differs: 1.09d picks missile and mode length by monster class; D2R generic from record with calc cooldown; cltst differs: 1.09d only zeroes counter; D2R also sets calc-based interval; cltdo differs: 1.09d fires every call; D2R gated by counter vs calc interval, needs valid position, increments index |
| 194 | DiabCold | **differs** | srvdo 0x6fce7a60 / 100:0x579aa0 | srvdo differs: 1.09d damage from 0xc2 missile table and target mode 6; D2R damage from skill record plus optional state +0x6e |
| 195 | DiabFire | **same** | srvdo 0x6fce7280 / 22:0x553cf0<br>cltdo 0x6fac1ad0 / 25:0x220140 | helpers 1.0 |
| 196 | FingerMageSpider | **not settled** | srvdo 0x6fce7b60 / 101:0x57a960<br>cltdo 0x6fac1dc0 / 57:0x223340 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Type-3 missile toward target or own target location; D2R data-driven, level via calc1); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 197 | DiabWall | **same** | srvdo 0x6fce7cb0 / 102:0x578bb0<br>cltdo 0x6fac1fb0 / 58:0x221c80 | helpers 1.0 |
| 198 | DiabRun | **same** | srvst 0x6fce7dd0 / 54:0x57dc60<br>srvdo 0x6fce7e40 / 103:0x579e60<br>cltst 0x6fac20c0 / 41:0x224b00<br>cltdo 0x6fac20e0 / 59:0x222ae0 | helpers 0.75; helpers 0.917; helpers 1.0 |
| 199 | DiabPrison | **differs** | srvst 0x6fce7ff0 / -<br>srvdo - / 104:0x579d30 | code on 1.09d only; code on D2R only |
| 200 | PoisonBallTrap | **differs** | srvdo 0x6fce5c80 / - | code on 1.09d only |
| 201 | AndyPoisonBolt | **differs** | srvdo 0x6fce5c50 / - | code on 1.09d only |
| 202 | HireableMissile | **differs** | srvdo 0x6fce5d10 / 110:0x57b120<br>cltdo 0x6fac21c0 / 66:0x223ab0 | srvdo differs: D2R requires target unit and has alternate create path by flag; 1.09d neither; cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Default case creates client missile; form remaps do not apply to this id) |
| 203 | DesertTurret | **same** | srvdo 0x6fce6870 / 105:0x579760<br>cltdo 0x6fac12e0 / 60:0x2225e0 | helpers 1.0 |
| 204 | ArcaneTower | **not settled** | srvdo 0x6fce69b0 / 106:0x579130<br>cltdo 0x6fac1400 / 61:0x222160 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Requires target, sets flag, creates missile at target; D2R params from record); cltdo not settled: #69 auto only, no hand read (helpers 0.8) |
| 205 | MonBlizzard | **differs** | srvdo 0x6fce8060 / 28:0x554560<br>cltdo 0x6fac2430 / 28:0x2206e0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: 1.09d creates object 0x6a without 0x40; D2R sets flag and adds FUN_1402150c0 check (minor) |
| 206 | Mosquito | **same** | srvst 0x6fce8080 / 55:0x57e710<br>srvdo 0x6fce8130 / 107:0x57bf20<br>cltst 0x6fac2440 / 42:0x2253e0<br>cltdo 0x6fac24f0 / 62:0x223cd0 | helpers 1.0 |
| 207 | CursedBallTrapRight | **differs** | srvdo 0x6fce5cb0 / - | code on 1.09d only |
| 208 | CursedBallTrapLeft | **differs** | srvdo 0x6fce5ce0 / - | code on 1.09d only |
| 209 | MonFrozenArmor | **differs** | srvdo 0x6fce8300 / 18:0x553e60<br>cltst 0x6fac4ae0 / - | code on 1.09d only |
| 210 | MonBoneArmor | **differs** | srvdo 0x6fce8390 / 18:0x553e60 | srvdo differs: D2R 0x553e60 adds owner/skill tagging stats 0x15e/0x15f/0xca, callback 0x574600 and a step gated on record +0xa4/+0xac (cycle 2 read of 68 found no explicit skill-count gate); 1.09d 0x6fce8390 only sets the 0x84/0x85 amounts |
| 211 | MonBoneSpirit | **same** | srvdo 0x6fce8450 / 10:0x556cf0<br>cltdo 0x6fac2560 / 18:0x2aea60 | helpers 1.0 |
| 212 | MonCurseCast | **differs** | srvdo 0x6fce87b0 / 112:0x5794b0<br>cltst 0x6fac2700 / 18:0x2b0df0<br>cltdo 0x6fac2640 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Creates client missile on cast start, returns 1 even if none); cltdo differs: D2R 0x2b05d0 applies a -3 offset and min-2 clamp to the radius; 1.09d 0x6fac2640 uses (per_level*(lvl-1))/2+base with no clamp |
| 213 | HellMeteor | **differs** | srvst 0x6fce8830 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fac2720 / 44:0x224bd0 | code on 1.09d only; code on D2R only |
| 214 | RegurgitatorEat | **differs** | srvdo 0x6fce7c60 / 108:0x57cbe0<br>cltdo 0x6fac1ec0 / 63:0x2243a0 | srvdo differs: Both need dead monster target; D2R removes corpse and heals caster by calc% of corpse HP, extra check; 1.09d no heal; cltdo differs: 1.09d spawns objects with random +-3 offset; D2R at unit position, no offset, optional second effect |
| 215 | MonFrenzy | **differs** | srvst 0x6fce8850 / 67:0x569c30<br>srvdo 0x6fce8900 / 9:0x567e80<br>cltst 0x6fac2860 / -<br>cltdo 0x6fac2890 / - | code on 1.09d only; helpers 0.0; 1.09d-only ['Ordinal_10999']; helpers 0.125; 1.09d-only ['FUN_6fc34830', 'Ordinal_10478', 'Ordinal_10480', 'Ordinal_10999']; D2R-only ['FUN_14042bcb0', 'FUN_14042bde0', 'FUN_1404331d0'] |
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
| 222 | Plague Poppy | **differs** | srvdo 0x6fcdfd50 / 115:0x575bc0 | srvdo differs: 1.09d 0x6fcdfd70 scales life stats 6/7 by a per-level percent and registers events 0x126 (0x133 for 0x1a9/0x1aa); D2R 0x575bc0 sets stat 0xc from a calc and calls 0x55ef80, no such events seen |
| 223 | Wearwolf | **differs** | srvdo 0x6fcdeac0 / 116:0x5775b0<br>cltst 0x6fabf3e0 / 45:0x2b22e0 | srvdo differs: 1.09d toggles form states 0x8b/0x8c with revert; D2R generic toggle with calc duration, stats 0x15e/0x15f, HP scaling; cltst not settled: #69 auto only, no hand read (helpers 1.0) |
| 224 | Shape Shifting | **same** | none on either build | no function on either build |
| 225 | Firestorm | **not settled** | srvdo 0x6fcdf490 / 117:0x5764e0<br>cltdo 0x6fabeb80 / 67:0x2b19a0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Both delegate to equivalent helpers (D2R 5764e0); args line up); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Both delegate to equivalent helpers; args 0x200 and 1 match) |
| 226 | Oak Sage | **differs** | srvdo 0x6fcdfd20 / 119:0x575990 | srvdo differs: 1.09d creeper helper 6fcdfd70 uses fixed pet/count/skills; D2R generic record-driven summon (mapping ok) differs in count/level/skill rules |
| 227 | Summon Spirit Wolf | **differs** | srvdo 0x6fcdefa0 / 119:0x575990 | srvdo differs: 1.09d spirit wolf kills old pet types 0xf/0xc and scales via 6fcdf0d0; D2R generic summon has no such cull or scaling |
| 228 | Wearbear | **differs** | srvdo 0x6fcdecd0 / 116:0x5775b0<br>cltst 0x6fabf420 / 45:0x2b22e0 | srvdo differs: Same as 223: state toggle with revert vs generic calc-duration toggle with stats; cltst not settled: #69 auto only, no hand read (helpers 1.0) |
| 229 | Molten Boulder | **same** | none on either build | no function on either build |
| 230 | Arctic Blast | **differs** | srvst 0x6fce00f0 / 11:0x555300<br>srvdo 0x6fce0170 / 19:0x554460<br>cltst 0x6fabed70 / 15:0x220be0<br>cltdo 0x6fabedd0 / 24:0x2203d0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Both spawn the missile via shared caster helper (6fcef9d0 vs 551730) with record-supplied missile; same effect); cltst differs: 1.09d 0x6fac46e0 sets the state-0xc timer to 6; D2R 0x220be0 sets 7 (re-read in Ghidra); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 231 | Cycle of Life | **differs** | srvdo 0x6fcdfe80 / 115:0x575bc0 | srvdo differs: 1.09d 0x6fcdfd70 scales life stats 6/7 by a per-level percent and registers events 0x126 (0x133 for 0x1a9/0x1aa); D2R 0x575bc0 sets stat 0xc from a calc and calls 0x55ef80, no such events seen |
| 232 | Feral Rage | **differs** | srvst 0x6fce0450 / 56:0x5779e0<br>srvdo 0x6fce0510 / 120:0x576160 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo differs: 1.09d fixed-constant summon path (6fcee690) vs D2R 576160 shared with 233; summon level/count/skill rules differ |
| 233 | Maul | **differs** | srvst 0x6fce06d0 / 56:0x5779e0<br>srvdo 0x6fce0780 / 120:0x576160 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo differs: Same D2R fn as 232; 1.09d per-skill constants and pet level cap (6fceebb0, 20) not mirrored in D2R |
| 234 | Eruption | **differs** | srvdo 0x6fce0280 / 28:0x554560<br>cltdo 0x6fabee20 / 28:0x2206e0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: D2R 0x2206e0 adds the 0x2150c0 validity check and a skill-slot lookup before spawning; 1.09d sets flag 0x40 and spawns effect 0x1cd unconditionally |
| 235 | Cyclone Armor | **differs** | srvdo 0x6fce02b0 / 18:0x553e60 | srvdo differs: D2R 0x553e60 adds owner/skill tagging stats 0x15e/0x15f/0xca and a step gated on record +0xa4/+0xac (cycle 2 read of 68 found no explicit skill-count gate) (as 210); 1.09d side not re-read beyond the first pass |
| 236 | Heart of Wolverine | **differs** | srvdo 0x6fcdf830 / 119:0x575990 | srvdo differs: 1.09d fixed pet constants via 6fcdf6d0; D2R generic summon (mapping ok) uses record count/level formulas instead |
| 237 | Summon Fenris | **differs** | srvdo 0x6fcdf260 / 119:0x575990 | srvdo differs: 1.09d dedicated summon helper with own count/level rules; D2R generic summon differs (record calc +0x114/+0x194) |
| 238 | Rabies | **differs** | srvst 0x6fcdf970 / 57:0x577f00<br>srvdo 0x6fcdf9f0 / 121:0x576bb0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo differs: 1.09d applies timed poison state 0x70 plus sub-effect; D2R builds combat struct with form check, missile and damage |
| 239 | Fire Claws | **differs** | srvst 0x6fce01c0 / 58:0x577c90<br>srvdo 0x6fcebec0 / 2:0x430240 | srvst differs: 1.09d validates unit and builds fire damage struct; D2R uses record flags and calc damage via FUN_14044c030; srvdo differs: Both set flag and attack; D2R also applies optional state +0x6e and timed state +0xa2 with calc duration |
| 240 | Twister | **not settled** | srvdo 0x6fcdf650 / 118:0x5772d0<br>cltdo 0x6fabee40 / 68:0x2b1fc0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Thunk to twister missile spawner 6fcdf4c0; D2R 5769f0->1405371a0 equivalent spawn; callback table entry not verified); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Client missile spawn 6fabebb0 vs 2b1c40; same steps) |
| 241 | Vines | **differs** | srvdo 0x6fcdfea0 / 115:0x575bc0 | srvdo differs: 1.09d 0x6fcdfd70 scales life stats 6/7 by a per-level percent and registers events 0x126 (0x133 for 0x1a9/0x1aa); D2R 0x575bc0 sets stat 0xc from a calc and calls 0x55ef80, no such events seen |
| 242 | Hunger | **differs** | srvdo 0x6fcdfec0 / 122:0x576630<br>cltst 0x6fab96a0 / -<br>cltdo 0x6fabedc0 / - | code on 1.09d only; helpers 0.333; 1.09d-only ['FUN_6fcae140', 'Ordinal_10999'] |
| 243 | Shock Wave | **same** | srvdo 0x6fcdffe0 / 8:0x557840<br>cltdo 0x6fabee70 / 17:0x2af010 | helpers 1.0 |
| 244 | Volcano | **differs** | srvdo 0x6fce0840 / 123:0x577420<br>cltdo - / 97:0x2b2120 | code on D2R only |
| 245 | Tornado | **not settled** | srvdo 0x6fcdf680 / 118:0x5772d0<br>cltdo 0x6fabef70 / 69:0x2b1e60 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Same twister-style missile spawner as 240; equivalent in D2R); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Client missile spawn 6fabebb0 vs 2b1c40; same steps) |
| 246 | Spirit of Barbs | **differs** | srvdo 0x6fcdf6a0 / 119:0x575990 | srvdo differs: 1.09d fixed-constant summon helper; D2R generic record-driven summon (mapping ok) differs in count/level/skills |
| 247 | Summon Grizzly | **same** | srvdo 0x6fcdf390 / 119:0x575990 | helpers 0.8 |
| 248 | Fury | **differs** | srvst 0x6fcf43b0 / 37:0x5582a0<br>srvdo 0x6fcf4460 / 13:0x5568e0<br>cltst 0x6fac4280 / 53:0x2af700<br>cltdo 0x6fac4340 / 21:0x2ae7d0 | srvst differs: No target: 1.09d tries to create one and returns 0 on failure; D2R falls back then zeroes count and returns 1 (minor); srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst same: both face the target: 1.09d 0x6fac4280 calls its path at 0x6fac42ea with the target x/y; D2R 0x2af700 adds the facing update (cycle 2 hand read); cltdo differs: D2R queues action with hit parity for skill 0xf8 and sets skill-based anim; 1.09d simple mode change |
| 249 | Armageddon | **differs** | srvdo 0x6fce0920 / 124:0x575de0 | srvdo differs: D2R 0x575de0 adds a random roll, a skill-count gate, owner/skill stats 0x15e/0x15f/0xca on the timer and callback 0x574480; 1.09d 0x6fce0920 only sets the timer and state 0x91 |
| 250 | Hurricane | **same** | srvdo 0x6fce0a60 / 124:0x575de0 | helpers 0.8 |

### Assassin (skills 251-280)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 251 | Fire Trauma | **differs** | srvdo 0x6fcd7390 / -<br>cltdo 0x6fabbfe0 / - | code on 1.09d only |
| 252 | Claw Mastery | **same** | none on either build | no function on either build |
| 253 | Psychic Hammer | **differs** | srvst 0x6fcd7bb0 / 22:0x572270<br>srvdo 0x6fcd7c00 / 33:0x570d70<br>cltst 0x6fabc220 / 5:0x2b3dd0<br>cltdo 0x6fabc270 / 3:0x2b3310 | srvst not settled: #69 auto only, no hand read (no shared helpers; shape 0.902); srvdo differs: D2R adds per-target-type chance flag (cols 0x194-0x19c), caps damage by target life stat, drops hit-class 9 and mode-6 set; cltst differs: Same target/dead/type 0-1 checks but D2R adds an extra FUN_1400971e0 target validity check; cltdo differs: 1.09d sets mode 0xbe and spawns overlay 0x950; D2R only re-checks target and sets flag 1, no effect |
| 254 | Tiger Strike | **same** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd9390 / 34:0x570a70 | srvst same: 1.09d combo prep (6fcb0780 flags, 6fcb08b0 register) done inline in D2R use fn (44b720/44b600); stub only sets counter (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); srvdo same: Attack target, on hit raise charge-up counter (cap 3) and set charge state with timer (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) |
| 255 | Dragon Talon | **differs** | srvst 0x6fcda910 / 24:0x5721e0<br>srvdo 0x6fcdabb0 / 42:0x570420<br>cltst 0x6fabc360 / 6:0x2b3b90<br>cltdo 0x6fabc3b0 / 4:0x2b2f90 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (Combo prep relocated into D2R use fn (44b720 flags, 44b600 register); start stub only sets counter at +0x24); srvdo differs: D2R 0x570420 adds a final-kick chance roll by target class (record +0x194/0x198/0x19c, 100% on ordinary monsters) and ORs 0xc (get-hit, knockback) into hit flags via 0x572eb0; 1.09d 0x6fcdabb0 has neither; cltst not settled: #69 auto only, no hand read (no shared helpers; shape 0.875); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 256 | Shock Field | **same** | srvdo 0x6fcd73c0 / 43:0x571400<br>cltdo 0x6fabc050 / 5:0x2b33b0 | helpers 1.0; no shared helpers; shape 0.857 |
| 257 | Blade Sentinel | **same** | srvdo 0x6fcd77f0 / 44:0x56f370 | helpers 1.0 |
| 258 | Quickness | **same** | srvdo 0x6fcdba00 / 18:0x553e60 | helpers 1.0 |
| 259 | Fists of Fire | **differs** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd96f0 / 35:0x570650 | srvst same: Combo prep relocated into D2R use fn; stub only resets counter (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); srvdo differs: flag 0x40 at unit +0xe8 (D2R +0x124) means "use function already ran": 1.09d dispatcher 0x6fced3a0 runs the use function again while it is clear (cleared in the first phase by 0x6fcd96f0/0x6fcd9b80/0x6fcd99a0), so every use hits twice with any weapons; D2R 0x570650 leaves it clear only with two claws (type 0x2d), else sets it and hits once; both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) |
| 260 | Dragon Claw | **same** | srvst 0x6fcd9ef0 / 25:0x571f10<br>srvdo 0x6fcda140 / 46:0x56fb50 | srvst same: Combo prep relocated into D2R use fn; stub only resets counter (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); srvdo same: Dual-hand attack alternating by phase; charge-up handling moved to D2R helpers (reviewer re-read; Assassin attack roll moved from the start frame to the use frame) |
| 261 | Charged Bolt Sentry | **not settled** | srvdo 0x6fcd7710 / 45:0x5714e0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Get/apply/release pending attack (80460/80090/7f750) vs D2R 44d660/44b2b0 inline; same effect) |
| 262 | Wake of Fire Sentry | **not settled** | srvdo 0x6fcd7460 / 45:0x5714e0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns Wake of Fire sentry via generic sentry helper) |
| 263 | Weapon Block | **same** | none on either build | no function on either build |
| 264 | Cloak of Shadows | **same** | srvdo 0x6fcd79d0 / 47:0x56f750<br>cltst 0x6fabc340 / 7:0x2b3a00 | helpers 1.0 |
| 265 | Cobra Strike | **same** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd94b0 / 34:0x570a70 | srvst same: Combo prep relocated into D2R use fn; stub only resets counter (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); srvdo same: Attack target, on hit raise charge-up counter (cap 3) and set charge state with timer (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) |
| 266 | Blade Fury | **differs** | srvst 0x6fcd9d60 / 26:0x571af0<br>srvdo 0x6fcd9df0 / 48:0x56f1e0<br>cltst 0x6fabc100 / 8:0x2b39f0<br>cltdo 0x6fabc150 / 6:0x2b2cf0 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (Mana-gated start; sets state 0xc timer for Blade Fury channel); srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Per-tick fires Blade Fury missiles at target and extends channel timer); cltst differs: Client state 0xc refresh: 1.09d 6fac46e0 timer 6, create timer 0x14, mode 8, flag 0x500; D2R 2b3c20 timer 7 plus record effect/sound; cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 267 | Fade | **same** | srvdo 0x6fcdb2a0 / 18:0x553e60 | helpers 1.0 |
| 268 | Shadow Warrior | **same** | srvdo 0x6fcdb4b0 / 49:0x5710c0 | helpers 0.875 |
| 269 | Claws of Thunder | **differs** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd9b80 / 35:0x570650 | srvst same: Combo prep relocated into D2R use fn; stub only resets counter (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); srvdo differs: flag 0x40 at unit +0xe8 (D2R +0x124) means "use function already ran": 1.09d dispatcher 0x6fced3a0 runs the use function again while it is clear (cleared in the first phase by 0x6fcd96f0/0x6fcd9b80/0x6fcd99a0), so every use hits twice with any weapons; D2R 0x570650 leaves it clear only with two claws (type 0x2d), else sets it and hits once; both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) |
| 270 | Dragon Tail | **differs** | srvst 0x6fcda420 / 27:0x571f40<br>srvdo 0x6fcda7b0 / 50:0x570000<br>cltst 0x6fabc2f0 / 9:0x2b3b40<br>cltdo 0x6fabc310 / 7:0x2b2ef0 | srvst differs: D2R 0x571f40 adds an optional hit-count threshold (record col 0x1d4); first-pass note, not re-traced; srvdo not settled: #69 auto only, no hand read (helpers 0.8); cltst same: starts the client animation with a speed value; D2R reads it from record +0x1c4 (re-read); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 271 | Lightning Sentry | **not settled** | srvdo 0x6fcd7790 / 45:0x5714e0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns Lightning Sentry via generic sentry helper) |
| 272 | Inferno Sentry | **not settled** | srvdo 0x6fcdb3d0 / 45:0x5714e0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns Inferno Sentry via generic sentry helper) |
| 273 | Mind Blast | **not settled** | srvdo 0x6fcd81b0 / 51:0x570780<br>cltdo 0x6fabc410 / 8:0x2b3020 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Area effect on units around target with skill damage range; D2R builds it from skill record cols); cltdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 274 | Blades of Ice | **differs** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd99a0 / 35:0x570650 | srvst same: Combo prep relocated into D2R use fn; stub only resets counter (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); srvdo differs: flag 0x40 at unit +0xe8 (D2R +0x124) means "use function already ran": 1.09d dispatcher 0x6fced3a0 runs the use function again while it is clear (cleared in the first phase by 0x6fcd96f0/0x6fcd9b80/0x6fcd99a0), so every use hits twice with any weapons; D2R 0x570650 leaves it clear only with two claws (type 0x2d), else sets it and hits once; both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) |
| 275 | Dragon Flight | **differs** | srvst 0x6fcdbb10 / 12:0x555440<br>srvdo 0x6fcdbb20 / 52:0x56fc80<br>cltst 0x6fabc3f0 / 5:0x2b3dd0 | srvst differs: 1.09d only requires a target; D2R adds range check, target type 0/1 and dead checks, resets counter; srvdo not settled: #69 auto only, no hand read (helpers 0.7); cltst differs: 1.09d only checks target type 0/1; D2R adds dead-unit checks for both and extra FUN_1400971e0 check |
| 276 | Death Sentry | **not settled** | srvdo 0x6fcdb440 / 45:0x5714e0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns Death Sentry via generic sentry helper) |
| 277 | Blade Shield | **differs** | srvst 0x6fcdae70 / 28:0x571ce0<br>srvdo 0x6fcdaf60 / 54:0x56f610 | srvst differs: 1.09d sets state 8 timer and weapon check then spawns missile; D2R spawns missile with stats 0x15e/0x15f/0xca, no state-8 timer; srvdo differs: 1.09d maintains state 0x9e expiry and hits units in radius; D2R only calls area-attack helper, no state upkeep |
| 278 | Venom | **same** | srvdo 0x6fcdb140 / 18:0x553e60 | helpers 0.8 |
| 279 | Shadow Master | **same** | srvdo 0x6fcdb700 / 49:0x5710c0 | helpers 0.875 |
| 280 | Royal Strike | **same** | srvst 0x6fcd9330 / 23:0x571f10<br>srvdo 0x6fcd95d0 / 34:0x570a70 | srvst same: Combo prep relocated into D2R use fn; stub only resets counter (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); srvdo same: Attack target, on hit raise charge-up counter (cap 3) and set charge state with timer (reviewer re-read; Assassin attack roll moved from the start frame to the use frame); both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) |

### Expansion monster (skills 281-318)

| Id | Skill | Verdict | Functions: 1.09d / D2R index:RVA | Evidence |
|---|---|---|---|---|
| 281 | Wake Of Destruction Sentry | **differs** | srvst 0x6fce0f80 / -<br>srvdo - / 125:0x5875a0<br>cltst 0x6fabf640 / -<br>cltdo - / 70:0x2b8e00 | code on 1.09d only; code on D2R only |
| 282 | Imp Inferno | **differs** | srvst 0x6fce1030 / 59:0x587ce0<br>srvdo 0x6fce1080 / 126:0x5864f0<br>cltdo 0x6fabf6f0 / 71:0x2b80d0 | srvst not settled: #69 auto only, no hand read (helpers 1.0); srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltdo differs: 1.09d spawns two Imp Inferno objects in a loop; D2R spawns a single object using skill-record speed and range |
| 283 | Imp Fireball | **differs** | srvdo 0x6fce1220 / -<br>cltdo 0x6fabf8e0 / 72:0x2b7ee0 | code on 1.09d only |
| 284 | Baal Taunt | **differs** | srvst 0x6fce1240 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabf940 / 46:0x2b9360 | code on 1.09d only; code on D2R only; helpers 0.0; 1.09d-only ['FUN_6fab93a0'] |
| 285 | Baal Corpse Explode | **differs** | srvdo 0x6fce1420 / 141:0x585610<br>cltst 0x6fabf970 / - | code on 1.09d only; no shared helpers; shape 0.429 |
| 286 | Baal Monster Spawn | **differs** | srvdo 0x6fce14d0 / -<br>cltdo 0x6fabfbb0 / - | code on 1.09d only |
| 287 | Catapult Charged Ball | **differs** | srvst 0x6fce14f0 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfa70 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 288 | Catapult Spike Ball | **differs** | srvst 0x6fce1510 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfbf0 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 289 | Suck Blood | **not settled** | srvst 0x6fce1590 / 60:0x5877e0<br>srvdo 0x6fce1630 / 127:0x585cf0 | srvst not settled: first-pass same not re-confirmed in the Ghidra re-check (Attack that on hit adds skill-record bonus damage and life/mana steal values); srvdo not settled: #69 auto only, no hand read (helpers 1.0) |
| 290 | Cry Help | **same** | srvdo 0x6fce1730 / 128:0x585f10 | helpers 1.0 |
| 291 | Healing Vortex | **same** | none on either build | no function on either build |
| 292 | Teleport 2 | **differs** | srvdo 0x6fce23d0 / 98:0x57d6d0<br>cltst 0x6fabfc70 / 48:0x2b9940<br>cltdo 0x6fabfcf0 / 73:0x2b8720 | srvdo differs: 1.09d is monster-id specific (0x1ec) with target teleport and effects; D2R generic teleport to position; cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns teleport-start client effect; D2R reads effect id from skill record instead of monster id); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns teleport-end client effect; D2R reads effect id from skill record instead of monster id) |
| 293 | Self-resurrect | **same** | srvst 0x6fce1af0 / 61:0x587da0<br>cltst 0x6fabff90 / 38:0x224b30 | helpers 1.0; no shared helpers; shape 0.812 |
| 294 | Vine Attack | **differs** | srvst 0x6fce1b20 / -<br>srvdo - / 130:0x5874a0<br>cltst 0x6fabfdc0 / 49:0x2b9b10<br>cltdo 0x6fab1b80 / - | code on 1.09d only; code on D2R only; helpers 0.0; 1.09d-only ['FUN_6fab90d0'] |
| 295 | Overseer Whip | **not settled** | srvdo 0x6fce1dc0 / 131:0x586e60 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Chance to enrage minion class 0x1c5 else applies buff state/stats to it) |
| 296 | Barbs Aura | **not settled** | srvdo 0x6fce1fa0 / 65:0x563d90 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Aura cast; D2R uses generic aura handler reading stats from skill record) |
| 297 | Wolverine Aura | **not settled** | srvdo 0x6fce2050 / 65:0x563d90 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Aura cast; D2R uses generic aura handler reading stats from skill record) |
| 298 | Oak Sage Aura | **not settled** | srvdo 0x6fce2140 / 65:0x563d90 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Aura cast; D2R uses generic aura handler reading stats from skill record) |
| 299 | Imp Fire Missile | **same** | srvdo 0x6fce1260 / 132:0x5863c0 | helpers 1.0 |
| 300 | Impregnate | **not settled** | srvdo 0x6fce1310 / 133:0x586d20 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Applies state 0x6e to monster target, excludes classes 0x222 and 0x227 and already-affected units) |
| 301 | Siege Beast Stomp | **differs** | srvdo 0x6fce1840 / 134:0x587100<br>cltdo 0x6fabffd0 / 75:0x2b8650 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Area damage from skill record with knockback flags); cltdo differs: Same screen shake from skill values; D2R drops the extra effect call FUN_6fb59550(0xc5) |
| 302 | MinionSpawner | **differs** | srvst 0x6fce17d0 / 62:0x587e20<br>srvdo 0x6fce1930 / 135:0x587330 | srvst same: stores four computed spawn values in the skill slot (re-read); srvdo differs: D2R 0x587330 calls owner link 0x34ef50(minion, caster) for every spawn (state 0x62, flag 0x400); 1.09d 0x6fce1930 links only when the caster base class is 0x219 (Ancient statue); cycle 2 hand read |
| 303 | CatapultBlizzard | **differs** | srvst 0x6fce1530 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfc10 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 304 | CatapultPlague | **differs** | srvst 0x6fce1550 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfc30 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 305 | CatapultMeteor | **differs** | srvst 0x6fce1570 / -<br>srvdo - / 28:0x554560<br>cltst 0x6fabfc50 / 47:0x2b9470 | code on 1.09d only; code on D2R only; helpers 0.0; D2R-only ['FUN_140193a80', 'FUN_140193ad0', 'FUN_140214020'] |
| 306 | BoltSentry | **same** | srvdo 0x6fce1a10 / 17:0x5533d0<br>cltdo 0x6fac0090 / 23:0x21fb70 | helpers 1.0 |
| 307 | CorpseCycler | **differs** | srvst 0x6fce1d00 / 63:0x587b50<br>cltst 0x6fabffb0 / 49:0x2b9b10 | srvst differs: D2R marks target with state 0x76 (1.09d 0x9a), adds already-marked and corpse lookup checks, spawns via missile helper; cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Client start sets same state/anim steps as D2R 2b9b10) |
| 308 | DeathMaul | **differs** | srvdo 0x6fce24f0 / 136:0x586040<br>cltdo 0x6fac0160 / 76:0x2b7790 | srvdo differs: D2R 0x586040 spawns via 0x433700 and scales damage/life by distance and record calcs; 1.09d 0x6fce24f0 creates missile 0x1f6 and sets one flag; cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns trail missiles along the path then the lead missile) |
| 309 | Defense Curse | **differs** | srvdo 0x6fce87b0 / 30:0x55c840<br>cltst 0x6fac2700 / 18:0x2b0df0<br>cltdo 0x6fac2640 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns the curse overlay on the caster); cltdo differs: D2R 0x2b05d0 applies a -3 offset and min-2 clamp to the radius; 1.09d 0x6fac2640 has no clamp (same as 212) |
| 310 | Blood Mana | **differs** | srvdo 0x6fce87b0 / 30:0x55c840<br>cltst 0x6fac2700 / 18:0x2b0df0<br>cltdo 0x6fac2640 / 30:0x2b05d0 | srvdo not settled: #69 auto only, no hand read (helpers 1.0); cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns the curse overlay on the caster); cltdo differs: D2R 0x2b05d0 applies a -3 offset and min-2 clamp to the radius; 1.09d 0x6fac2640 has no clamp (same as 212) |
| 311 | inferno sentry (D2R: mon inferno sentry) | **differs** | srvst 0x6fce7550 / 53:0x57dba0<br>srvdo 0x6fce75a0 / 95:0x57bc40<br>cltst - / 52:0x2b9880<br>cltdo 0x6fac0410 / 77:0x2b8560 | code on D2R only; helpers 0.625; 1.09d-only ['Ordinal_10188', 'Ordinal_10372', 'Ordinal_10377'] |
| 312 | death sentry (D2R: mon death sentry) | **differs** | srvdo 0x6fce26c0 / 55:0x559dc0<br>cltst 0x6fac0360 / 50:0x2b96d0<br>cltdo 0x6fac03b0 / 78:0x2b7c20 | srvdo differs: 1.09d 6fce8e90: two area hits with halved dmg, missile 0x73, corpse removed; D2R 55da50 record-driven elem conversion, state 0x68, cb 55a350; cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Stores target x,y in client skill data); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Spawns two client effects at stored position, plus overlay) |
| 313 | sentry lightning | **differs** | srvdo 0x6fce26f0 / - | code on 1.09d only |
| 314 | fenris rage | **not settled** | srvdo 0x6fce2730 / 137:0x5861f0<br>cltst 0x6fac0460 / 51:0x2b97a0<br>cltdo 0x6fac04c0 / 79:0x2b7dd0 | srvdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Marks target with state 0x68 and applies skill effect); cltst not settled: first-pass same not re-confirmed in the Ghidra re-check (Stores target x,y and extra id in client skill data); cltdo not settled: first-pass same not re-confirmed in the Ghidra re-check (Moves unit to stored position and spawns client effect) |
| 315 | Baal Tentacle | **same** | srvdo 0x6fce2820 / 140:0x5859e0 | helpers 0.75 |
| 316 | Baal Nova | **same** | srvdo 0x6fce27f0 / 22:0x553cf0<br>cltdo 0x6fac0530 / 25:0x220140 | helpers 1.0 |
| 317 | Baal Inferno | **differs** | srvst 0x6fce2990 / 53:0x57dba0<br>srvdo 0x6fce29b0 / 95:0x57bc40<br>cltst 0x6fac0560 / 54:0x224b70<br>cltdo 0x6fac0570 / 54:0x2231a0 | srvst differs: 1.09d Baal Inferno start vs D2R 57dba0: different set-up steps/checks; srvdo differs: 1.09d fires batch of missiles in one use; D2R fires one missile per tick as a timed channel; cltst differs: Client Baal Inferno start: state/timer handling differs from D2R 224b70; cltdo differs: 1.09d spawns the whole batch at once; D2R spawns per tick timer-gated with incrementing index |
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
| 85 | ImmolationArrow | **differs** | clthit 0x6fb37040 / - | code on 1.09d only |
| 86 | GuidedArrow | **unresolved** | srvhit 0x6fc560c0 / 10:0x45d3f0<br>clthit 0x6fb373d0 / 13:0x1acfa0 | helpers 0.143; 1.09d-only ['FUN_6fcef280', 'Ordinal_10142', 'Ordinal_10170', 'Ordinal_10397', 'Ordinal_11143']; D2R-only ['FUN_1404331d0']; helpers 0.333; 1.09d-only ['FUN_6fb2ddc0', 'Ordinal_10142', 'Ordinal_10170', 'Ordinal_10397', 'Ordinal_11143']; D2R-only ['FUN_140213c90'] |
| 87 | FreezingArrow | **unresolved** | srvhit 0x6fc53940 / 4:0x45ddb0 | helpers 0.0; 1.09d-only ['FUN_6fcb18c0']; D2R-only ['FUN_1404639a0'] |
| 93 | ChainLightning | **unresolved** | srvhit 0x6fc541e0 / 12:0x45d5e0<br>clthit 0x6fb357f0 / 16:0x1ad450 | helpers 0.667; 1.09d-only ['FUN_6fabac10']; helpers 0.667; D2R-only ['FUN_1404331d0'] |
| 101 | MeteorCenter | **unresolved** | srvhit 0x6fc54710 / 14:0x45e0b0 | helpers 0.5; D2R-only ['FUN_140465420'] |
| 106 | MonBlizCenter | **unresolved** | srvdo 0x6fc55f00 / 8:0x4586d0<br>cltdo 0x6fb38a70 / 10:0x1b6870 | helpers 0.2; 1.09d-only ['FUN_6fc59230', 'FUN_6fcace00', 'Ordinal_10119']; D2R-only ['FUN_140463100']; helpers 0.333; 1.09d-only ['FUN_6fb5dea0', 'FUN_6fb5ded0'] |
| 115 | CorpseExplosion | **unresolved** | cltdo 0x6fb372a0 / 69:0x1b69e0 | helpers 0.5; 1.09d-only ['FUN_6fb2dee0']; D2R-only ['FUN_1401b8e60', 'FUN_14034f8d0'] |
| 119 | FrostNova | **unresolved** | clthit 0x6fb39190 / 10:0x1acd10 | helpers 0.5; D2R-only ['FUN_1401acd10'] |
| 129 | VampireFireball | **differs** | srvhit - / 1:0x45bc40 | code on D2R only |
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
| 233 | FistoftheHeavensDelay | **differs** | srvhit 0x6fc54360 / 22:0x45f060<br>clthit 0x6fb35970 / - | code on 1.09d only; helpers 0.4; 1.09d-only ['Ordinal_10042']; D2R-only ['FUN_1402f7d10', 'FUN_140465420'] |
| 235 | Warcry | **unresolved** | clthit 0x6fb36ff0 / 10:0x1acd10 | helpers 0.0; D2R-only ['FUN_140150280', 'FUN_1401acd10'] |
| 236 | BattleCommand | **unresolved** | srvhit 0x6fc53ae0 / 18:0x45e9a0 | no shared helpers; shape 0.667 |
| 237 | BattleOrders | **unresolved** | srvhit 0x6fc53b10 / 18:0x45e9a0 | no shared helpers; shape 0.667 |
| 238 | PantherPotOrange | **differs** | srvhit - / 24:0x45c070<br>clthit 0x6fb35f60 / 3:0x1ac970 | code on D2R only; helpers 0.0; D2R-only ['FUN_14009b5e0'] |
| 239 | PantherPotGreen | **unresolved** | srvhit 0x6fc53f70 / 25:0x45f4c0<br>clthit 0x6fb36230 / 28:0x1adf70 | no shared helpers; shape 0.267; no shared helpers; shape 0.355 |
| 250 | GrimWardSmall | **unresolved** | srvhit 0x6fce5810 / 27:0x213760 | no shared helpers; shape 0.75 |
| 253 | GrimWardMedium | **unresolved** | srvhit 0x6fce5810 / 27:0x213760 | no shared helpers; shape 0.75 |
| 256 | GrimWardLarge | **unresolved** | srvhit 0x6fce5810 / 27:0x213760 | no shared helpers; shape 0.75 |
| 259 | GrimWardScare | **unresolved** | srvhit 0x6fc55110 / 28:0x45f920 | helpers 0.5; 1.09d-only ['Ordinal_10397'] |
| 260 | FrozenOrb | **unresolved** | cltdo 0x6fb36320 / 19:0x1a8880 | no shared helpers; shape 0.547 |
| 267 | ChainLightning | **unresolved** | srvhit 0x6fc541e0 / 12:0x45d5e0<br>clthit 0x6fb357f0 / 16:0x1ad450 | helpers 0.667; 1.09d-only ['FUN_6fabac10']; helpers 0.667; D2R-only ['FUN_1404331d0'] |
| 283 | DesertFireBall | **differs** | clthit 0x6fb35b50 / - | code on 1.09d only |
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
| 404 | ImpFireball | **differs** | clthit 0x6fb3abb0 / - | code on 1.09d only |
| 407 | CatapultChargedBall | **unresolved** | srvhit 0x6fc575c0 / 38:0x4607e0 | no shared helpers; shape 0.562 |
| 409 | Imp Spawn Monsters | **unresolved** | srvhit 0x6fc576c0 / 39:0x460810 | no shared helpers; shape 0.667 |
| 411 | Catapult Spike Ball | **unresolved** | srvhit 0x6fc576f0 / 40:0x4608e0 | no shared helpers; shape 0.604 |
| 416 | Catapult Cold Ball | **unresolved** | srvhit 0x6fc53940 / 1:0x45bc40 | helpers 0.5; D2R-only ['FUN_14045bc40'] |
| 419 | Catapult Plague Ball | **unresolved** | clthit 0x6fb3ca40 / 2:0x1ac8f0 | no shared helpers; shape 0.55 |
| 420 | Catapult Plague Cloud | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 422 | Catapult Meteor Ball | **unresolved** | srvhit 0x6fc57fd0 / 14:0x45e0b0<br>clthit 0x6fb3c7b0 / 50:0x1af340 | helpers 0.333; 1.09d-only ['FUN_6fcec440']; D2R-only ['FUN_140465420']; no shared helpers; shape 0.55 |
| 431 | LightingTrailingJavalin | **unresolved** | srvhit 0x6fc57c10 / 45:0x460d40 | no shared helpers; shape 0.403 |
| 436 | PlagueJavelin | **differs** | clthit - / 2:0x1ac8f0 | code on D2R only |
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
| 507 | BladeFury2 | **differs** | srvhit - / 52:0x461690 | code on D2R only |
| 509 | BladeFury3 | **differs** | srvhit - / 52:0x461690 | code on D2R only |
| 517 | Wake of Destruction maker | **unresolved** | cltdo 0x6fb3c320 / 52:0x1aba10 | helpers 0.667; 1.09d-only ['FUN_6fb3d780'] |
| 520 | TigerFury | **unresolved** | srvdo 0x6fc58730 / 32:0x45b530<br>cltdo 0x6fb3cc30 / 53:0x1abbf0 | helpers 0.333; D2R-only ['FUN_1400971e0', 'FUN_140324fc0', 'FUN_140340e70', 'FUN_140341a40']; helpers 0.4; D2R-only ['FUN_140324fc0', 'FUN_140340e70', 'FUN_140491b50'] |
| 540 | Vine Recycler Delay | **unresolved** | cltdo 0x6fb3b490 / 51:0x1ab610 | helpers 0.0; 1.09d-only ['Ordinal_10377'] |
| 541 | Ancient Death Center | **unresolved** | cltdo 0x6fb3cf70 / 55:0x1b43f0 | no shared helpers; shape 0.482 |
| 546 | Baal Taunt Control | **unresolved** | srvdo 0x6fc587f0 / 34:0x45b7d0<br>cltdo 0x6fb3d060 / 56:0x1abe60 | helpers 0.2; 1.09d-only ['FUN_6fc53b40', 'FUN_6fc59050']; D2R-only ['FUN_140458060', 'FUN_1404639a0']; helpers 0.333; D2R-only ['FUN_1401b8e60', 'FUN_14034f8d0'] |
| 549 | Baal Taunt Poison | **unresolved** | cltdo 0x6fb37720 / 4:0x1b5bb0 | helpers 0.111; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378'] |
| 557 | FistsOfFireFirewall | **unresolved** | cltdo 0x6fb3d5b0 / 5:0x1b5c40 | helpers 0.0; 1.09d-only ['FUN_6faab980', 'FUN_6fb2ddc0', 'FUN_6fb3d780', 'FUN_6fb5e360', 'Ordinal_10226', 'Ordinal_10374', 'Ordinal_10375', 'Ordinal_10378']; D2R-only ['FUN_1401b5c40', 'FUN_140349560'] |
| 563 | RoyalStrikeMeteor | **differs** | srvhit - / 14:0x45e0b0 | code on D2R only |
| 564 | RoyalStrikeMeteorCenter | **unresolved** | srvhit 0x6fc54710 / 4:0x45ddb0 | helpers 0.0; 1.09d-only ['FUN_6fcb18c0']; D2R-only ['FUN_1404639a0'] |
| 568 | RoyalStrikeChainLightning | **differs** | srvhit 0x6fc541e0 / -<br>clthit 0x6fb357f0 / - | code on 1.09d only |
| 577 | ArmageddonControl | **unresolved** | srvhit 0x6fc58aa0 / 56:0x452ca0 | helpers 0.25; 1.09d-only ['FUN_6fcab3d0']; D2R-only ['FUN_140437820', 'FUN_140465420'] |
| 578 | ArmageddonRock | **unresolved** | clthit 0x6fb3ac70 / 55:0x1afb30 | no shared helpers; shape 0.446 |
| 589 | Baal Cold Maker | **unresolved** | cltdo 0x6fb3c320 / 52:0x1aba10 | helpers 0.667; 1.09d-only ['FUN_6fb3d780'] |
| 606 | NehlithakControl | **unresolved** | cltdo 0x6fb3b8b0 / 62:0x1b2d50 | helpers 0.0; 1.09d-only ['FUN_6fb5dea0', 'Ordinal_11142'] |
| 625 | BaalFX Control | **unresolved** | cltdo 0x6fb3bc30 / 64:0x1b30b0 | helpers 0.0; 1.09d-only ['Ordinal_11143'] |
| 639 | Worldstone shake | **unresolved** | cltdo 0x6fb3c1d0 / 66:0x1b3aa0 | helpers 0.667; 1.09d-only ['FUN_6fb3d780']; D2R-only ['FUN_1403bc110'] |
