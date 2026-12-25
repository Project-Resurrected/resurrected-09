# Code-level rule changes from 1.09d to D2R 3.3

Answers [#17](https://github.com/Project-Resurrected/resurrected-09/issues/17). Lists the gameplay rules that changed in engine **code**
between LoD 1.09d and D2R 3.3 build 93847, which the 1.09d tables alone cannot bring back. These rows are the engine work
list and the starting point for `docs/deviations.md`. The D2R code and UI conveniences are listed separately, for
[#18](https://github.com/Project-Resurrected/resurrected-09/issues/18).

Status: research only. Nothing here has been run in game. Rows marked **unverified** come from patch notes or
community knowledge and have not been confirmed in a binary. Gaps are listed at the end.

## Method and evidence

1. **Patch notes.** For 1.10 to 1.13d, Blizzard's own text survives only as mirrors. Sources used: the 1.10 beta change
   list on Blizzard's classic.battle.net ([B1]); the Basin Wiki copy of the 1.10 notes and earlier patches ([B2]); and
   secondary summaries for 1.11 to 1.13d ([S1], [S2]). For D2R, Blizzard News posts cover 2.4, 2.5, 2.7 (Ladder Season 4),
   PTR 3.2 and 3.3 (Ladder Season 15) ([D1]-[D5]), plus launch-era articles on the conveniences ([D6], [D7]). Pages that
   could not be read: Blizzard's 1.13 PTR post (Lurker Lounge mirror, HTTP 409), the PureDiablo and DiabloWiki copies of
   the 1.11 to 1.13 notes (HTTP 403), Fandom (HTTP 402), the Wayback Machine (blocked), D2R 2.3, 2.6 and 3.0/3.1 notes.
2. **Ghidra.**
   - A new project: `D2Game.dll`, `D2Common.dll` and `D2Client.dll` of 1.09d,
     copied from `d2-patches/LoD/1.09d` into it and auto-analysed (about 1 minute).
   - The 1.13c project, program `D2Game.dll` (vanilla 1.13c).
   - The D2R project, program `D2RLoader_6ab3782c_dump.exe` (93847).
   - Queries used the toolkit's `Decompile.java` and `StringXrefs.java` through a scratch runner (the toolkit's
     `ghidra_query.ps1` only knows the D2R and PD2 projects), plus a one-off immediate-operand search script.
3. **Table schemas compiled into D2Common.** 1.09d's `D2Common.dll` contains the column names it reads from its excel
   tables, as 1.13c's does. Diffing the two string sets gives the columns 1.10 to 1.13c added. A column that exists in
   1.13c/D2R but not in 1.09d means the rule was hard-coded in 1.09d (or did not exist). When the 1.09d table is loaded
   into D2R, that column has to be filled with the value that reproduces 1.09d's behaviour. This is data work, but it is
   not "free": the converter must know 1.09d's hard-coded value.
4. **pd2-resurrected.** Read `plugin/core-rules/*`, `docs/core-rules.md`, `docs/deviations.md` and
   `docs/research/{core-rules-inventory,ir3-combat-stats,w34-gate-b,plrmodes}.md`.

### Finding 1: 1.09d tables use an older schema

Confirmed from the D2Common column strings (1.09d against 1.13c):

| Table | 1.09d columns | 1.10+ / D2R columns | Consequence |
|---|---|---|---|
| skills | `MinDam MaxDam LevDam1-3`, `EMin EMax ELev1-3`, `ELen ELevLen1-3` | `MinLevDam1-5 MaxLevDam1-5`, `EMinLev1-5 EMaxLev1-5`, `DmgSymPerCalc EDmgSymPerCalc ELenSymPerCalc`, `calc1-4`, `aurastat*`, `passivestat*`, `srvdofunc` etc. by these names | No synergies in 1.09d: leave the `*SymPerCalc` columns empty. 1.09d has 3 damage brackets where D2R has 5; copy bracket 3 into 4 and 5 (the bracket boundaries are an open check, Gap 3) |
| monstats | `CanStealFrom`, `DamageResist(N/H)`, `FireResist`..., `AIParam1-5` (not per difficulty), `A1ToHit` | `Drain(N/H)`, `ResDm/ResFi...(N/H)`, `aip1-8(N/H)`, `aidel(N/H)`, `aidist(N/H)`, `TH(N/H)` | Leech per monster: `CanStealFrom` 1 maps to `Drain` 100 (see Finding 2). The AI parameters are the same for every difficulty: copy them into the (N) and (H) columns |
| experience | no `ExpRatio` | `ExpRatio` | 1.09d divides by 2, 3, 4 and 5 above character level 75, 80, 85 and 90 in code (D2Game `0x6fcb1070`; #354 corrects the "no penalty" this row said). Set `ExpRatio` to that share of 1024 |
| itemstatcost | no `itemevent1/2`, `itemeventfunc1/2`, `descfunc`, `op` | event and op columns | 1.09d hard-codes item events (crushing blow, open wounds, knockback, and so on) and `op` stats in code. D2R runs them only through these columns, so the converter must add them, and each D2R event function must match 1.09d's code (CB and OW rows below) |
| difficultylevels | `LifeStealDivisor ManaStealDivisor MonsterColdDivisor MonsterFreezeDivisor AiCurseDivisor DeathExpPenalty ResistPenalty UberCodeOdds*/UltraCodeOdds*` | renamed columns plus `GambleRare/Set/Unique/Uber/Ultra` | The gamble odds are hard-coded in 1.09d code. D2R reads them from the table, so put 1.09d's values there (the values are an open item, Gap 4) |
| hireling, itemratio | present in both (`lvlperlvl1-6`, `Unique/UniqueDivisor/UniqueMin`) | D2R 2.4 added hireling columns ([D1]) | Map the columns; check that D2R's added columns default to 1.09d's behaviour |

### Finding 2: life/mana leech (Ghidra, all three binaries)

- **1.09d** `D2Game` `0x6fcaf4a0` (SUnitDmg.cpp): leech applies only if the monster's monstats byte `+0x1c7`
  (`CanStealFrom`) is set. The **leech percent** is then integer-divided by the difficulty record's `+0x28`/`+0x2c`
  (life/mana steal divisor, asserted next to `nMonsterColdDivisor`): `pct / divisor`, then `damage * pct / 100`. For
  example, 3% life steal with a divisor of 2 gives 1%.
- **1.13c** `D2Game` `0x6fcfba40` and **D2R** `0x450c90`: the same steps, except that the percent is first shifted
  `<< 6` (1/64 fixed point), multiplied by the monster's per-difficulty `Drain` byte (1.13c record `+0xa0`, D2R `+0xf2`),
  and divided by the difficultylevels divisors (D2R record `+0x1c`/`+0x20`).
- Classification: **both**. Data: `Drain` = 100 or 0 from `CanStealFrom`, plus the divisors. Code: 1.09d drops the
  fraction of the divided percent, and D2R keeps it. The difference is small and only matters in Nightmare and Hell.
  Restoring it needs a hook on `0x450c90` (or a rounding approximation), size S.

## Rule table

`data` = fixable with the 1.09d tables plus the schema transform. `code` = needs plugin work. `both` = table values plus
code. "pd2-res" says whether pd2-resurrected's `plugin/core-rules` already restores the behaviour. None of its rows
restore vanilla 1.13c. It ports PD2's own rules, but several hooks sit at the same D2R function and can be reused.
Size: S under 1 session, M 1-2, L 3+ (estimates).

| Rule | 1.09d behaviour | D2R 3.3 behaviour | Data or code | Evidence | pd2-res | Size |
|---|---|---|---|---|---|---|
| Skill synergies | none | per-skill synergy calcs | data | Finding 1; [B1] | n/a | S (converter) |
| Skill damage past level 20/28 | 3 damage brackets | 5 brackets, "nearly all skills gain damage above skill level 20" | data (bracket boundaries unverified) | Finding 1; [B1] | n/a | S |
| Hard-coded skill functions (per-skill damage and effect code in srvdofunc/cltdofunc/prg/missile functions) | 1.09d function bodies | 1.10+ bodies (1.10 rewrote many skills: Bone Wall, Clay Golem slow, Werewolf/Werebear, Raise Skeleton caps; D2R 2.4 rewrote Holy Fire/Freeze/Shock distance scaling, Impale, Thorns flat damage, finisher charges, Strafe) | **code** (with data for some) | [B1], [D1]; per-skill diff not done | no (pd2-res adds PD2's own functions in free slots; the same hook pattern) | **L**: largest item, needs a per-skill diff (Gap 1) |
| Experience penalty at high levels | 1/2 to 1/5 above level 75, in code (#354) | `ExpRatio` curve | data | Finding 1; [B1] | n/a | S |
| Life/mana leech | `CanStealFrom` flag; percent integer-divided by the difficulty divisor | per-monster `Drain` %, 1/64 fixed point | both | Finding 2 (Ghidra) | no; pd2-res hooks D2R's add-life `0x451820`, called from the leech `0x450c90`: same area | S |
| Item events (CB, OW, knockback, and so on) dispatched from code | hard-coded in D2Game | itemstatcost `itemevent*`/`itemeventfunc*` | both | Finding 1 | partly: pd2-res found D2R event 16 `0x583150`, the CB body `0x581bd0` (jump slot `0x3e2a448`) and OW event 15 `0x584170` (`docs/research/ir3-combat-stats.md`), and noted the events were not seen firing on a player's melee hit | M |
| Crushing blow formula | 1.09d formula (not decoded; CB chance bug fixed in 1.10) | D2R `0x581bd0` called with divisors {4, 10, 10} and a missile flag (1.13c rule: 1/4 monsters, less on bosses/players/hirelings, halved for ranged) | **code** (unverified for 1.09d) | [B2]; pd2-res ir3 | reusable slot: pd2-res writes its own formula into `0x3e2a448` | S-M |
| Open wounds formula | 1.09d formula (not decoded) | D2R event 15 `0x584170`: damage from character level, quartered or halved on players, state 62 | **code** (unverified for 1.09d) | pd2-res ir3 | located, not ported | S-M |
| Player damage-reduction cap | 75% | 50% | **code** (unverified; constant search found no clear site) | [B1] | no | S |
| Lower Resist / Conviction against immune monsters | full effect (can break immunity) | 1/5 effect on immune monsters | **code** (unverified for 1.09d) | [B1], [D2] | no | S-M |
| Cold Mastery / elemental pierce against immune monsters | do not apply | apply | **code** | [B1] | no | S |
| Reduce Defense, Ignore Target Defense on bosses | flat; ITD works on bosses | percentage, halved on bosses; ITD ignored by SuperUniques, act bosses, hirelings | both | [B1] | no | S |
| Block lock | blocks can chain ("block lock") | block cooldown scales with block speed; D2R 2.4: blocking no longer interrupts attacks or skills | **code** | [B1], [D1] | no | M |
| Attack speed formulas | 1.09d: werebear/werewolf and dual-wield speeds by old formulas; 1.10 fixed "very fast attack speeds missed targets" | D2R 2.4: new werewolf/werebear formula (cap +150%), new dual-wield formula; 2.5: claw speed made consistent | **code** | [B2], [D1], [D2] | no | M (breakpoint tables per class are Gap 2) |
| Interruptibility | 1.09d rules | D2R 2.4: Werebear attacks, Impale uninterruptible; dodge/avoid can be interrupted; no one-frame interrupt window | **code** | [D1] | no | S-M |
| Hit recovery / request window | 1.09d (not checked) | server allows the next request at 1 frame left (`0x42d700`); PvP hit recovery has diminishing returns (2.4) | code | pd2-res `w34-gate-b.md`, [D1] | pd2-res patches it for PD2 (`HitRecoveryGate`); vanilla 1.13c value not established | S |
| Casting delay | shared between skills? (not checked) | D2R 2.4: not shared; 2.7: next hit delay only from the same skill's missiles | **code** | [D1], [D3] | no | S |
| Monster HP by player count | 1.09d formula | 1.10 formula: more HP in one-player games, smaller rise per player | both (monstats HP plus the code formula) | [B1], [B2] | no | S |
| Monster AI | 1.09d AI functions, the same AI parameters on every difficulty | 1.10+ AI functions (Blood Raven, Mephisto, Andariel and others), faster decisions in Nightmare/Hell; D2R 2.4 Ravens; 3.3 "some bosses no longer lose their AI" | both (parameters are data; AI function bodies are code) | Finding 1; [B1], [D1], [D5] | no | **L** (needs a per-AI diff, Gap 1) |
| Unique monster mods triggering each other | yes (1.09d) | D2R 2.5: no longer trigger each other | **code** | [D2] | no | S |
| Corpse/experience recovery | 50% experience back (Nightmare/Hell) | 75% | **code** (unverified) | [B1], [B2] | no | S |
| Hireling rules | no requirement check on gear; 1.09d leash, revive cost, regen, level on hire | can't equip gear above its requirements (1.10); level within 1-5 of the character (1.11); 2.4: hired at the character's level, Rogue uses Amazon bows and Amazon +skills, Barbarian gets +Barbarian skills, fixed damage bonus; 1.13d: multiple auras; 2.5: Act V hireling dual-wield swings twice, quick-equip | **code** (stats are data) | [B1], [S1], [S2], [D1], [D2] | no (pd2-res `merc_rules` only adds PD2's Ascendant hire) | M |
| Pets and summons | 1.09d | 2.4: Druid summons lose hidden random HP, several summon types at once; pets teleport to the player | both | [D1] | no | S |
| Werewolf/Werebear switching | through human form | 2.7: switch directly | **code** | [D3] | no | S |
| Assassin traps | 1.09d scaling | 2.7: benefit from +% elemental skill damage | code | [D3] | no | S |
| Gambling odds | hard-coded in 1.09d (`UberCodeOdds`/`UltraCodeOdds` only in the table) | `GambleRare/Set/Unique/Uber/Ultra` in difficultylevels | data (values must be read from 1.09d code) | Finding 1 | n/a | S |
| Item generation (affix level, rare affix counts, magic find curve, quality caps) | 1.09d rules | 1.10+ rules: drop quality caps, "items cannot be created with level requirements above 99", item skills give lower levels to classes that have the skill | both: itemratio/affixes are data; the alvl formula and the qlvl/requirement rules are code | [B1] | no (pd2-res adds PD2's rare minimums via a companion) | M (Gap 5: not checked in Ghidra) |
| Treasure classes for guest monsters | 1.09d | 1.10: guest monsters' TC recomputed at their new level | both | [B1] | no | S |
| Town portal past unfinished quests | allowed | blocked (Tristram, Canyon, Durance, WSK, cows); 2.4: Compelling Orb required for Durance | **code** | [B1], [D1] | no | S |
| Quest items | not auto-identified; lower-difficulty items accepted | auto-ID on drop; refused across difficulties | **code** | [B1] | no | S |
| Absentee skills in town | persist | end when the player enters town | **code** | [B2] | no | S |
| Atma heals | no | heals on talk | **code** | [B2] | no | S |
| Ancients experience | uncapped | capped at one level | **code** | [B1] | no | S |
| Respec | none | Akara free respec after Den of Evil; Token of Absolution from Hell essences (1.13) | code (Akara menu, quest reward) plus data (token, cube) | [S1] | no | S (to cut) |
| Stash gold cap | rises with level (1.09d) | 2.5M flat since 1.13; D2R shared stash holds gold | **code** (unverified for 1.09d) | [S1], [D6] | no | S |
| Uber Tristram, Pandemonium, Diablo Clone, Hellfire Torch | none | present (1.11+) | data unreachable without the recipes; the code remains but is inert | [S2] | n/a | none: cut by leaving out the data |
| Terror Zones, Sunder Charms, Heralds, Colossal Ancients | none | D2R 2.5 / 3.x | code plus data, switched by settings and tables | [D2], [D4], [D5] | n/a | S (switch off, check) |
| Monster immunity in Hell | resist ≥100 = immune | the same (D2R states it explicitly for Sunder) | data | [D2] | n/a | none |

## D2R code and UI conveniences

For the keep-or-cut decisions in [#18](https://github.com/Project-Resurrected/resurrected-09/issues/18). Each one is engine or UI code
with no 1.09d equivalent.

1. Shared stash (3 tabs of 10x10 at launch; holds gold) and the larger personal stash (6x8 to 10x10) [D6].
2. Auto gold pickup (setting) [D7].
3. Item-name label toggle (show items on hold or toggle) [D6].
4. Advanced character stats panel (not documented in the sources read; launch feature).
5. Controller support, including buying pre-filled tomes and keys and bulk keys from Hratli [D1], [D5].
6. Quick-move and quick-equip: Ctrl-click and right-click between inventory, stash and cube; quick-equip onto the
   hireling, rings to an open hand slot [D1], [D2].
7. Hireling: equipment swap warning when hiring a new one; drag an item onto the hireling portrait [D2].
8. Akara respec (also a rule row above) [S1], [D3].
9. Mini-map/overlay and Terror Zone waypoint indicators [D2].
10. Legacy graphics toggle (presentation only) [D1].
11. Bindable WASD movement (reintroduced 3.2) [D4].
12. Off-screen item names fix and other label rendering (3.3) [D5].
13. Already noted on #18: Chronicle, Loot Filter, stackable stash tabs (RotW data; unverified on LoD characters).
14. Arrow/bolt stacks of 500 (2.4, `misc.txt` data, not code) [D1].

## Gaps (not done this session)

1. **No per-function diff of skill and AI code.** 1.10 rewrote many skill functions and AI routines. The next step is a
   function-by-function comparison of 1.09d `SKILLS\*.cpp` and `Ai\*.cpp` (assert paths found in 1.09d D2Game) against
   1.13c and D2R. This is the biggest unknown and probably the biggest engine item.
2. Attack-speed, cast and hit-recovery formulas and the frame tables in 1.09d were not read (breakpoints).
3. The 1.09d damage-bracket boundaries (which levels use `LevDam1-3`) were not read from D2Common code.
4. The hard-coded gamble odds and other difficulty constants in 1.09d were not extracted.
5. Item generation code (affix level, rare affix counts, magic find, quality rules) and the 1.09d crushing blow and
   open wounds bodies were not decoded. A constant search for stat ids 135/136 found only assert lines and monster-class
   comparisons: 1.09d reaches these stats through other code. The 75%/50% damage-reduction cap site was not found.
6. Official text missing: 1.11 to 1.13d (only secondary summaries were readable), D2R 2.3, 2.6, 3.0 and 3.1.
7. Conveniences: the full launch feature list (stats panel, minimap) needs D2R's own launch notes or an in-game check.

## Sources

- [B1] Blizzard, Diablo II 1.10 beta patch changes: https://classic.battle.net/diablo2exp/beta/patchchanges.shtml
- [B2] Basin Wiki, 1.10 (and earlier) patch notes copy: https://theamazonbasin.com/wiki/index.php?title=1.10
- [S1] Search summaries of 1.13 notes (Phrozen Keep thread https://d2mods.info/forum/viewtopic.php?f=10&t=52630&start=100 ;
  Basin Wiki Token of Absolution https://www.theamazonbasin.com/wiki/index.php/Token_of_Absolution) and 1.13d (GameBanshee
  https://gamebanshee.com/k4ww): secondary
- [S2] AlteredGamer, 1.11/1.11b/1.12 overview: https://www.alteredgamer.com/diablo-2/3975-the-latest-patch-notes (secondary)
- [D1] Blizzard News, D2R Patch 2.4: https://news.blizzard.com/en-us/article/23788293/diablo-ii-resurrected-patch-2-4-ladder-now-live
- [D2] Blizzard News, D2R Patch 2.5 / Ladder Season Two: https://news.blizzard.com/en-gb/diablo2/23827590/diablo-ii-resurrected-patch-2-5-now-live
- [D3] Blizzard News, Ladder Season 4 / Patch 2.7: https://news.blizzard.com/en-us/diablo2/23938388/
- [D4] Blizzard News, PTR 3.2: https://news.blizzard.com/en-us/article/24266710/diablo-ii-resurrected-ptr-3-2-now-live
- [D5] Blizzard News, Ladder Season 15 / Patch 3.3: https://news.blizzard.com/en-us/article/24296140/diablo-ii-resurrected-ladder-season-15-now-live
- [D6] Blizzard News, Technical Alpha Learnings: https://news.blizzard.com/en-gb/article/23695734/technical-alpha-learnings
- [D7] Blizzard News, accessibility (auto gold pickup): https://news.blizzard.com/en-us/article/23700733/how-were-making-diablo-ii-resurrectedtm-more-accessible-to-everyone
- Binaries: `d2-patches/LoD/1.09d` and `1.13c` (`D2Common.dll` column strings); Ghidra projects listed under Method.
- pd2-resurrected: `docs/core-rules.md`, `docs/research/ir3-combat-stats.md`, `docs/research/w34-gate-b.md`.

## Item generation, breakpoints and combat formulas (#21)

Answers [#21](https://github.com/Project-Resurrected/resurrected-09/issues/21): closes Gaps 2, 4 and 5 above and part of Gap 6.
The evidence is Ghidra on the three projects listed under Method:
- 1.09d addresses are RVAs in D2Game (base `0x6fc30000`) or D2Common (base `0x6fd40000`).
- 1.13c addresses are RVAs in the 1.13c project.
- D2R addresses are RVAs in the 93847 dump.

Nothing was run in game. 1.09d table values were read from the DLLs' `.rdata`/`.data` with a small PE reader. The
`.txt` tables inside `Patch_D2.mpq` were not extracted.

### Findings

1. **Quality roll** (unique, set, rare, magic, superior, normal). 1.09d does it inline in the treasure-class drop
   function `0x1f250` (Items.cpp). 1.13c `0xfc40` and D2R `0x4421b0` use the same formula:
   chance = (ratio - (ilvl - qlvl) / divisor) * 128, then less the TC's per-quality ratio / 1024, then
   rand(chance) < 128. Magic find is diminished above 10: unique 250·MF/(250+MF), set 500, rare 600, magic not
   diminished. That is the same in all three, so the 1.09 MF curve is the same as now. Two differences:
   - 1.09d **never reads the `UniqueMin`/`SetMin`/`RareMin`/`MagicMin` columns**. 1.13c and D2R raise the chance to
     at least Min. *Data:* write 0 in every Min column. With 0, D2R's clamp gives the 1.09d result: 1.09d gives the
     quality at once when the chance is below 1, and D2R does the same after clamping to 0. 1.09d applies the TC
     ratio before MF and D2R after it, so the integer rounding differs by at most one.
   - **Item-type gate.** 1.09d skips unique, set and rare together when the itemtypes Rare flag (1.09d record
     `+0x19`) is 0. D2R rolls unique and set for every type and gates only rare (`+0x15`). 1.09d has no unique or set
     charm, so in D2R a charm that wins the unique roll falls back to whatever D2R makes of a failed unique (not
     checked). *Code*, or set the charm types' Rare flag in data if D2R's fallback turns out harmless.
2. **Gambling.** 1.09d `0x88760` (SUNITNPC.CPP) takes r = rand(100000): magic below 92000, rare 92000-99988, set
   99989-99998, unique 99999. That is 7.989% rare, 0.01% set and 0.001% unique. 1.13c `0xbe2a0` and D2R use
   difficultylevels: unique if r < GambleUnique, set below GambleUnique + GambleSet, rare below GambleRare.
   *Data:* GambleRare 8000, GambleSet 10, GambleUnique 1 reproduce 1.09d exactly, on every difficulty. Item level
   (clvl - 5 + rand, clamped to 5-99) and the first two slots offering a ring and an amulet are the same in both.
   This confirms [B1] ("Improved gambling by increasing the chances for Rare, Set, and Unique items"). It contradicts
   the 1.09-era PlanetDiablo page [W1] (7% rare, 5% set, 3% unique).
3. **Affix level.** 1.09d `0x20540` (ItemsMagic.cpp) already has the formula usually credited to 1.10: ilvl =
   max(ilvl, qlvl). Without `magic lvl`, alvl = ilvl - qlvl/2 if ilvl < 99 - qlvl/2, else 2·ilvl - 99. With it,
   alvl = ilvl + magic lvl. The result is clamped to 1-99. The same as 1.10+, so no work.
   Rare affix count, 1.09d `0x20a00`: 3 + rand(4) affixes, jewels (type 58) 3 + rand(2), at most 3 prefixes and
   3 suffixes, each slot a 50/50 pick. This matches the 1.10+ rule as the Basin describes it; D2R's copy was not
   disassembled. A failed set becomes magic with doubled durability, and a failed rare becomes magic (`0x1adb0`
   cases 5 and 6). The unique case was not read.
4. **Monster level (sets item level).** 1.09d `0x29710` (Monster.cpp) sets the level stat from monstats
   `Level`/`Level(N)`/`Level(H)` (record `+0x1c4` + difficulty). Hit points come straight from `MinHP`/`MaxHP` of
   that difficulty, plus the player-count bonus, with no monlvl lookup. The area level (`levels.MonLvl*`, through
   D2Common ordinal 11247) is used only for Act V summoned minions (`0x337f0`) and object drops (`0x1e5d0`).
   MonsterUnique.cpp sets no extra level for champions or uniques. 1.10+/D2R: in Nightmare and Hell, normal monsters
   take the area level (champions +2, uniques +3). HP and other stats are monlvl.txt values times a monstats percent
   ([P1]; [#16](https://github.com/Project-Resurrected/resurrected-09/issues/16) found the percent schema). The D2R site was not
   disassembled. So the item level of every Nightmare and Hell drop changes, and with it every TC and quality roll.
   *Code*: the converter cannot express a per-monster level, so D2R's monster level/stat init needs a hook.
5. **Breakpoints.** 1.09d's animation-rate function is D2Common ordinal 10376 (`0x6f390`). Its constants table at
   `0x6fdc2038` holds five rows of {diminish flag, constant, three stat ids}: attack 120 (stats 92-94), hit recovery
   120 (98-100), cast 120 (104-106), block 120 (101-103), walk/run 150 (95-97). Each is diminished as
   c·x/(c+x). The rates:
   - Attack: `attackrate` + EIAS. Dual-wield adds avg(weapon A, weapon B) - weapon A. Sequence mode (18) takes -30.
     Clamped to 15-175, times the mode's base rate / 100.
   - Cast: 100 + EFCR, at most 175.
   - Hit recovery: 50 + EFHR.
   - Block: 50 + EFBR, or 100 + EFBR with the state 101 (Holy Shield) bonus.
   - Run/walk: velocity + EFRW, at least 25.
   1.13c `0x33110` matches this branch for branch, so the 1.09 breakpoint tables differ from 1.10's only through
   data (WSM, animdata, skill IAS) and paths not compared here.

   D2R `0x350b40` differs in code:
   - Dual-wield averages the two full rates, each computed with that weapon's stats (2.4's new formula).
   - It adds stat 213 (0xd5).
   - The cap is raised from 175 to 250 under state 39 plus a further check (the 2.4 shapeshift cap, by its value).
   1.09d's shapeshift path (D2Common `0x6fa90`, the werewolf/werebear frame table) was not decoded.
6. **Crushing blow, 1.09d** `0xb44f0`, stat 136, reached through the SkillItem stat-event table at `0x6fd1e3f8`:
   - rand(100) < CB.
   - Blow = target life / 4. The divisor is 10 when the target is a player, a hireling or a boss/champion
     (`0x6fc617d0`/`0x6fc61810`). It is doubled when the event's melee flag is 0.
   - The blow is less the target's `damageresist` %, capped at 100. Life is set to life - blow, with the kill flag
     at 0.

   D2R event 16 `0x583150` makes the same roll and passes {4, 10, 10, missile} to `0x581bd0`, whose body (through
   the jump slot `0x3e2a448`) was not decoded. [B1]'s 1.10 fix ("works at the percentage chance stated") is not in
   this function; it must be in the event dispatch.
7. **Open wounds, 1.09d** `0xb43e0`, stat 135. On rand(100) < OW, it applies a timed `hpregen` (stat 74) of
   -(9·clvl + 40), halved on players and bosses, with state 62, through the generic timed-stat helper `0xbbf30`
   (length 100 frames as passed; units not checked). D2R event 15 `0x584170` uses a piecewise level curve: 9·clvl + 31
   below level 16, then 18·clvl - 104, 27·clvl - 374, 36·clvl - 779, and 45·clvl - 1319 from 61. It divides by 8
   on players for melee and by 4 otherwise, and halves on some monsters. *Code*, S.
8. **Damage-reduction cap.** 1.09d `0x7e350` (SUnitDmg.cpp) loops over a 12-row resist chart at `0x6fd03858`
   {damage field, resist stat, max-resist stat, ...}. For players and hirelings the cap is 75 + max-resist stat,
   at most 95. Physical `damageresist` (36) has no max stat, so it is capped at **75**. 1.13c `0xdb3c0` and D2R
   `0x4523e0` take 50 (`0x32`) when the max stat is -1 and the stat is 36. This confirms [B1]. *Code*: a one-byte
   patch of the `0x32` in `0x4523e0`, S.

### D2R 2.3, 2.6 and 3.0 notes (Gap 6)

These rows are not yet in the table above. All are **code** and unverified in the binary. 2.3 was read from a
secondary copy [D8], 2.6 from Blizzard [D9], and 3.0 from the Basin wiki and a fan site [D10], [D11]. Blizzard's own
3.0 post was not found.

- 2.3: Telekinesis no longer needs line of sight. Overlapping Fire Wall/Blaze missiles no longer stack damage.
  Summons, pets and hirelings warp to the player. Conviction and Throw can be bound while using a bow.
- 2.6: auras from others no longer remove a skill's own passive bonuses. Blessed Aim no longer overwrites
  Penetrate. Traps benefit from -% enemy resistance. Martial Arts charge-ups gain +% elemental skill damage.
  Strafe and Power Strike apply their attack rating, and Strafe lost the 75%-damage penalty. Cold Mastery works at
  1/5 after an immunity is broken. Fire Mastery boosts Enchant. Terror Zones come to offline games.
- 3.0 (RotW): daggers can't be gambled, new sets, uniques, runewords and Colossal content (all RotW data, so they
  stay out with the 1.09d tables). Stash gold is shared across tabs with a 12.5M cap.

### Rule table (#21)

| Rule | 1.09d behaviour | D2R 3.3 behaviour | Data or code | Evidence | Size |
|---|---|---|---|---|---|
| Quality chance formula and MF curve | ratio formula, MF diminished 250/500/600 above 10 | the same | none | Finding 1: `0x1f250` vs `0x4421b0` (1.13c `0xfc40`) | none |
| itemratio `*Min` columns | ignored | chance raised to Min | data: write 0 in every Min column | Finding 1 | S (converter) |
| Unique/set roll per item type | skipped when itemtypes Rare = 0 (charms) | rolled for every type; only rare is gated | code (or data if D2R's failed-unique fallback is harmless) | Finding 1 | S |
| Gamble odds | 7.989% rare, 0.01% set, 0.001% unique (rand 100000) | difficultylevels `GambleRare/Set/Unique` | data: 8000 / 10 / 1 on every difficulty | Finding 2: `0x88760`, 1.13c `0xbe2a0`; confirms [B1], contradicts [W1] | S (converter) |
| Gamble item level, ring/amulet slots | clvl-5+rand, 5-99 | the same | none | Finding 2 | none |
| Affix level (alvl) | 1.10 formula already | the same | none | Finding 3: `0x20540` | none |
| Rare affix count | 3-6, jewels 3-4 | 3-6, jewels 3-4 (D2R not disassembled) | none | Finding 3: `0x20a00` | none |
| Monster level in Nightmare/Hell (sets item level) | monstats `Level(N/H)`; no champion/unique bonus found | area level; champions +2, uniques +3 | **code** (hook D2R's monster init) | Finding 4: `0x29710`; [P1] | M |
| Monster HP/stats in Nightmare/Hell | absolute monstats values | monlvl × monstats percent | both: the converter writes percents, and with the level hook they reproduce 1.09d | Finding 4; [#16](https://github.com/Project-Resurrected/resurrected-09/issues/16) | S with the level hook |
| IAS/FCR/FHR/FBR/FRW diminishing and caps | 120/120/120/120/150; rates 15-175 | the same constants (1.13c branch for branch) | none | Finding 5: `0x6f390`, 1.13c `0x33110` | none |
| Dual-wield attack rate | base + avg(WSM A, WSM B) - WSM A | average of the two full rates (2.4) | **code** | Finding 5: D2R `0x350b40` | S |
| Extra attack-rate stat 213 and 250 cap | none, cap 175 | added; cap 250 in shapeshift (2.4) | **code** | Finding 5 | S (with the dual-wield hook) |
| Werewolf/Werebear frame path | D2Common `0x6fa90` (not decoded) | 2.4 formula | **code** | Finding 5; Gap 2 kept for the frame table | S-M |
| Crushing blow | rand(100) < CB; life /4, /10 on player/hireling/boss, ranged ×2; less DR% | event 16 rolls the same and passes {4,10,10,missile}; body not decoded | probably none; check the body | Finding 6 | S (check) |
| Open wounds | -(9·clvl+40) hpregen, halved on players/bosses, state 62 | piecewise 5-segment curve, /8 or /4 on players | **code** (hook event 15 `0x584170`) | Finding 7 | S |
| Physical damage-reduction cap | 75% | 50% (`0x4523e0`) | **code**, one byte | Finding 8; confirms [B1] | S |
| Telekinesis line of sight, Fire Wall/Blaze stacking | 1.09d | changed in 2.3 | code (unverified) | [D8] | S each |
| 2.6 skill fixes (auras vs passives, Blessed Aim/Penetrate, trap -res, Martial Arts, Strafe, Power Strike, Cold Mastery 1/5, Fire Mastery/Enchant) | 1.09d | changed | code (unverified); joins the per-skill diff (Gap 1) | [D9] | in Gap 1 |

### Conveniences not on #18's list

From [D8], [D9], [D10]:
- Quick Cast, Force Move and the Active Skill Bindings bar (2.3).
- The offline difficulty slider (2.3, the same as `/players`).
- PvP miss text and NVIDIA DLSS (2.3).
- Controller "Loot to Cube" (2.6).
- RotW: 2 more shared stash tabs (5), shared stash gold across tabs up to 12.5M, 2 more character slots, loot
  filter profiles with JSON import/export.

### Gaps left by #21

1. D2R's bodies for the failed-unique fallback, the CB jump-slot target and the rare affix count were not
   disassembled. The quality-gate row needs the fallback to be sized.
2. The 1.09d werewolf/werebear speed path (D2Common `0x6fa90`) was not decoded, nor were the frame tables per class.
   The community 1.09 breakpoint tables were not compared against this code.
3. The 1.09d `.txt` tables in `Patch_D2.mpq` were not extracted, so whether the Min columns hold non-zero values in
   1.09d data is unchecked (the converter zeroes them either way).
4. The D2R monster level/HP init site was not located. Finding 4's D2R side rests on [P1] and #16.
5. Blizzard's own 2.3 and 3.0 notes were not read: 2.3 comes from Dexerto, 3.0 from the Basin wiki and DiabloBytes.

### Sources (#21)

- [W1] PlanetDiablo, Items v1.09 and earlier, Gambling (GameSpy archive):
  https://gamespy-archives.quaddicted.com/sites/www.planetdiablo.com/diablo2/items_09/gambling.html
- [P1] Monster level in Nightmare/Hell: the area level, with champions +2 and uniques +3 (search summaries of Lurker
  Lounge threads and Phrozen Keep KB https://www.d2mods.info/forum/kb/viewarticle?a=360; secondary, not opened)
- [D8] D2R 2.3 notes, Dexerto copy: https://www.dexerto.com/diablo/diablo-2-resurrected-update-2-3-patch-notes-1702033
- [D9] Blizzard News, D2R Patch 2.6: https://news.blizzard.com/en-us/article/23899624
- [D10] Amazon Basin wiki, Reign of the Warlock: https://theamazonbasin.com/wiki/index.php/RotW
- [D11] DiabloBytes, Patch 3.0 notes: https://diablobytes.com/d2-resurrected/news/patch-notes-3-0/ (secondary)
- Diablowiki "V1.09 Item Generation" (https://diablo2.diablowiki.net/V1.09_Item_Generation) returned HTTP 403.
