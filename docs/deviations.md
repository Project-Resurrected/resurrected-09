# Deviation list

Every deviation from 1.09d gameplay, and why (see [GLOSSARY.md](../GLOSSARY.md)). The table-diff gate checks the
merged tables against this list.

Each row has a status:

- **kept**: a D2R feature that stays on purpose.
- **cut**: a D2R feature switched off, so the game plays as 1.09d.
- **not a deviation**: looks like a change but matches 1.09d, so nothing to cut or keep.
- **not yet**: known to differ from 1.09d, or not yet compared, and still D2R's; a build ticket removes the row.

## D2R conveniences

Decided on [#18](https://github.com/synpoox/resurrected-09/issues/18). None of the kept ones exists in 1.09d.

| Deviation | Status | Why |
|---|---|---|
| Shared stash, with gold in it: Reign of the Warlock's 5 shared tabs, gold shared across them up to 12.5M. Reign of the Warlock characters only | kept | owner's call: it moves items and gold between characters |
| Personal stash at D2R's 10x10 (1.09d: 6x8) | kept | owner's call |
| Stackable stash tabs | kept | owner's call |
| Respec: Akara's free one after Den of Evil, and the Token of Absolution (1.09d has none) | kept | owner's call |
| Interface conveniences: auto gold pickup, the item-label toggle, quick-move and quick-equip, the hireling swap warning and dragging items onto the hireling portrait, the minimap overlay, the legacy graphics toggle | kept | presentation and handling, not rules |
| Advanced character stats panel | kept | shows numbers, changes none |
| Controller support, including pre-filled tomes, bulk keys and Loot to Cube | kept | |
| WASD movement | kept | |
| Quick Cast, Force Move and the skill bindings bar | kept | |
| Offline difficulty slider | kept | a menu for `/players`, which 1.09d already has |
| PvP miss text | kept | |
| NVIDIA DLSS | kept | presentation only |
| 2 more character slots | kept | |
| Chronicle: whatever D2R does by default, in every game mode | kept | |
| Terror Zones and their indicators | cut | content 1.09d does not have |
| Heralds, Sunder charms and Colossal Ancients | cut | content 1.09d does not have; off with the Terror Zones (`patches/24-d2r-only-content.json`, [#24](https://github.com/synpoox/resurrected-09/issues/24)) |
| Arrow and bolt stacks of 500 | cut | the 1.09d `misc` table puts the old stack sizes back |
| D2R's built-in Loot Filter and its profiles | cut | the Pyre loot filter ships as a companion plugin instead |
| The Warlock on the character create screen, on HD graphics (legacy graphics still show it) | not a deviation | 1.09d has no Warlock, so hiding it restores 1.09d's class list. The HD layouts make its widget inert in every game version (`patches/75-hide-warlock.json`, [#75](https://github.com/synpoox/resurrected-09/issues/75)); the version dropdown is untouched and keeps Classic, Expansion and Reign of the Warlock |

## Engine rules

Engine behaviour the tables cannot carry, built in the 09-rules plugin. Each rule ticket edits only its own block below.

### Crushing blow ([#28](https://github.com/synpoox/resurrected-09/issues/28))

| Deviation | Status | Why |
|---|---|---|
| Crushing blow on a boss took life / 8 (D2R doubles the divisor 4); now life / 10 as 1.09d (the same divisor as for a player or hireling) | cut | 09-rules `crushblow` hooks D2RCore.dll 0x3cec90, the sink every item crushing blow reaches (D2R 0x581bd0 only jumps there), and feeds it base 5 for a boss so its own doubling gives 10 |
| Crushing blow on a monster in a game with 2 or more players took less: D2R adds divisor * 50 * (players - 1) / 100 to the divisor (players - 2 for 9 or more players; D2RCore `0x3ced39`, `imul ecx, edx, 0x32`); now no such term, as 1.09d | cut | 09-rules `crushblow` patches that imm8 to 0, behind the same stamp and byte checks as the hook; the game check reads the patched byte |
| Crushing blow plays overlay 0x93 on the target; 1.09d plays none | kept | cosmetic only |
| Crushing blow roll (rand(100) < chance with the attacker's seed), 4 / 10 / ranged x2 divisors for normal monsters, players and hirelings, resist reduction and the kill flag | not a deviation | same in D2R's body (0x581bda..0x581ec6, mirrored in D2RCore 0x3cec90) and 1.09d 0x6fce44f0 |
| Which monsters count as a boss for the /10 divisor. D2R's set: the monstats boss flag (record `+0x3c & 0x40`, `0x3aeff0(0, monster)`) plus monster type flag 2, Super Unique (`0x38e870(monster, 2)`); champions and plain uniques take life / 4. 1.09d's set: monsters whose spawn record `*(*(unit+0x70)+8)` has `+0xc` (read by `0x6fc617d0`) or `+0x10` (`0x6fc61810`) set. `+0x10` is the umbrella flag: `0x6fc63e20` (the unique spawn behind `0x6fc63dc0` and the super unique spawn `0x6fc64af0`) sets it, `0x6fc64f10` sets it and `+0xc` (a champion and its pack), `0x6fc64f90` (a promoted monster) and `0x6fc64e60` with its flag argument (the quest and act bosses, mod 0x16) set it. So in 1.09d champions and gold uniques take life / 10 too, besides bosses and super uniques; their minions (`+0x14`, `0x6fc64020`) do not | kept | the sets differ: champions and gold uniques are /10 in 1.09d and /4 in D2R, and the hook feeds the /10 divisor to D2R's own set only; widening it is open |

### Corpse experience ([#41](https://github.com/synpoox/resurrected-09/issues/41))

| Deviation | Status | Why |
|---|---|---|
| Corpse experience: a corpse holds 50% of the lost experience (D2R: 75%) | cut | patches the 75 at D2R 0x42c71d to 50; the 5% / 10% death penalty itself is the difficultylevels table |

### Atma ([#50](https://github.com/synpoox/resurrected-09/issues/50))

| Deviation | Status | Why |
|---|---|---|
| Atma heals on talk (D2R) | cut | 1.09d heals only for classes 148, 178, 255, 405, 513 (D2Game 0x6fcb8d60); 09-rules' atma part clears Atma's heal flag in D2R's built-in NPC table (0x237eb46) |

## Skill functions

From [#53](https://github.com/synpoox/resurrected-09/issues/53) ([docs/research/skill-functions.md](research/skill-functions.md)): every skill whose server or client functions differ from 1.09d, or whose comparison could not be settled (not settled). The owner's call on #53: each is a kept deviation that uses the D2R function instead of a port. Missiles are listed in the research file.

| Deviation | Status | Why |
|---|---|---|
| 0 Attack: Common skill code differs: srvst D2R drops 1.09d 0x8b/0x8c Assassin special-skill branches and the plain melee attack-struct path; keys on state 0x27 instead; cltdo D2R drops FUN_6fab94f0 check and the facing-direction fallback target; uses one get-target helper | kept | uses the D2R function, owner decision #53 |
| 1 Kick: Common skill code differs: srvdo D2R adds skill-record driven state/stat/cooldown steps around the hit; 1.09d only sets flag and does melee hit | kept | uses the D2R function, owner decision #53 |
| 2 Throw: Common skill code differs (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 3 Unsummon: Common skill code not settled: srvst #69 auto only, no hand read (helpers 1.0); srvdo first-pass same not re-confirmed in the Ghidra re-check (Both wrap a pet/summon helper (1.09d 6fc71130 vs D2R 4ffd30+500fb0) with equivalent steps; skill-record fields replace 1.09d constants); cltst first-pass same not re-confirmed in the Ghidra re-check (checks current skill slot matches and is an allowed type; D2R reads allowed-type flag from skill table) | kept | uses the D2R function, owner decision #53 |
| 4 Left Hand Throw: Common skill code differs (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 5 Left Hand Swing: Common skill code differs: srvst same as Attack: D2R drops Assassin 0x8b/0x8c branches and plain attack-struct path; keys on state 0x27; cltdo same as Attack: D2R drops FUN_6fab94f0 check and direction fallback target | kept | uses the D2R function, owner decision #53 |
| 8 Inner Sight: Amazon skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (area apply of timed state to valid targets in radius; D2R reads radius/duration/state from skill record and uses callback) | kept | uses the D2R function, owner decision #53 |
| 10 Jab: Amazon skill code differs: srvst D2R stub only returns record!=0; melee attack and state set-up of 1.09d start not in stub, attack happens in D2R do function; cltdo 1.09d 0x6fabb540 plays the monster effect 0x124 only for monster class 0xd3 (Duriel); D2R 0x2aec50 plays record +0x15a for every monster (scarabs, act 2 hirelings and guards, lancers also use Jab) | kept | uses the D2R function, owner decision #53 |
| 12 Multiple Shot: Amazon skill code differs: srvst D2R drops the ranged-weapon (Ordinal_10890) refusal; keeps the out-of-range approach steps | kept | uses the D2R function, owner decision #53 |
| 14 Power Strike: Amazon skill code differs: srvdo D2R adds skill-record driven state/stat/cooldown steps around the hit; 1.09d only sets flag and does melee hit | kept | uses the D2R function, owner decision #53 |
| 15 Poison Javelin: Amazon skill code differs: cltst D2R drops the client effect 0x8b8 trigger (level-scaled); returns only a helper result | kept | uses the D2R function, owner decision #53 |
| 17 Slow Missiles: Amazon skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (area apply of timed state (0x57) to valid targets; 1.09d skips targets failing Ordinal_11065 (may be inside D2R callback, not shown)) | kept | uses the D2R function, owner decision #53 |
| 19 Impale: Amazon skill code differs: srvdo D2R adds skill-record driven state/stat/cooldown steps around the hit; 1.09d only sets flag and does melee hit; cltst 1.09d plays two fixed effects (0x8c7 and the 0x6fb4ccc0 result); D2R plays one effect from record +0x1d8 | kept | uses the D2R function, owner decision #53 |
| 22 Guided Arrow: Amazon skill code differs: srvst D2R 0x42bde0/0x42bcb0 are out-of-ammo handlers (1.09d has them in Attack ranged path 0x6fc74060/0x6fc742f0), D2R returns 1 when the ammo check passes; 1.09d 0x6fcd6430 has no such step | kept | uses the D2R function, owner decision #53 |
| 24 Charged Strike: Amazon skill code not settled: srvst first-pass same not re-confirmed in the Ghidra re-check (melee hit with state 8 and on-hit elemental damage via skill calcs); srvdo #69 auto only, no hand read (helpers 1.0); cltdo first-pass same not re-confirmed in the Ghidra re-check (spawns N charged bolts around target; D2R count from record calc 0x190) | kept | uses the D2R function, owner decision #53 |
| 25 Plague Javelin: Amazon skill code differs: cltst D2R drops the client effect 0x8b8 trigger (level-scaled); returns only a helper result | kept | uses the D2R function, owner decision #53 |
| 30 Fend: Amazon skill code differs: cltst D2R drops client effect 0x8cb; otherwise stores count/type/id and faces target | kept | uses the D2R function, owner decision #53 |
| 34 Lightning Strike: Amazon skill code differs (cltdo, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 40 Frozen Armor: Sorceress skill code differs (cltst) | kept | uses the D2R function, owner decision #53 |
| 41 Inferno: Sorceress skill code differs: srvdo 1.09d 6fcef9d0 (id 0x29) vs D2R record-driven delegate 554460: step/target rules differ in the shared helper; cltst 1.09d 0x6fac46e0 sets the state-0xc timer to 6; D2R 0x220be0 sets 7; D2R also plays record cast effects 0x162/0x164 | kept | uses the D2R function, owner decision #53 |
| 42 Static Field: Sorceress skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (area drain of percent of life with difficulty cap, scaled by calc; D2R reads values from record and uses area callback) | kept | uses the D2R function, owner decision #53 |
| 43 Telekinesis: Sorceress skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 46 Blaze: Sorceress skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 50 Shiver Armor: Sorceress skill code differs (cltst) | kept | uses the D2R function, owner decision #53 |
| 52 Enchant: Sorceress skill code differs (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 56 Meteor: Sorceress skill code differs: cltdo 1.09d sets flag and plays effect 0x985 on child unit 0x65; D2R instead spawns a skill-slot effect via generic helper | kept | uses the D2R function, owner decision #53 |
| 57 Thunder Storm: Sorceress skill code differs: srvst 1.09d also calls FUN_6fc345a0(game,unit,8) after setting slot (-1/1); D2R only sets slot fields | kept | uses the D2R function, owner decision #53 |
| 58 Energy Shield: Sorceress skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 60 Chilling Armor: Sorceress skill code differs (cltst) | kept | uses the D2R function, owner decision #53 |
| 64 Frozen Orb: Sorceress skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 66 Amplify Damage: Necromancer skill code differs: cltdo 1.09d curse helper 6fac30c0 uses fixed radius; D2R 2b05d0 applies a -3 offset and min-2 clamp to the radius | kept | uses the D2R function, owner decision #53 |
| 67 Teeth: Necromancer skill code differs: srvdo D2R splits teeth into groups with flag 0x20000 using extra calcs 0x198/0x1a0; 1.09d fires one uniform line of N missiles 0x72 | kept | uses the D2R function, owner decision #53 |
| 68 Bone Armor: Necromancer skill code differs: srvdo D2R 0x553e60 adds owner/skill tagging stats 0x15e/0x15f/0xca and a step gated on record +0xa4/+0xac (cycle 2 read of 68 found no explicit skill-count gate) (as 210); 1.09d side not re-read beyond the first pass; thin: 0x553e60 has the tag stats (bookkeeping), a remove-and-recreate of state 0xe and a step gated on record +0xa4/+0xac (0x438470), a data-gated question like the others | kept | uses the D2R function, owner decision #53 |
| 70 Raise Skeleton: Necromancer skill code not settled: srvst #69 auto only, no hand read (helpers 1.0); srvdo first-pass same not re-confirmed in the Ghidra re-check (raise skeleton from corpse with scaled stats; D2R summon is record-driven (class-gated self-hit likely in FUN_14055edb0, hidden)); cltst #69 auto only, no hand read (helpers 1.0); cltdo first-pass same not re-confirmed in the Ghidra re-check (spawns client effect from stored slot data then clears slot) | kept | uses the D2R function, owner decision #53 |
| 71 Dim Vision: Necromancer skill code differs: cltdo Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 | kept | uses the D2R function, owner decision #53 |
| 72 Weaken: Necromancer skill code differs: cltdo Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 | kept | uses the D2R function, owner decision #53 |
| 73 Poison Dagger: Necromancer skill code differs: srvst D2R 0x5601a0 returns early when the target stands in a town (levels 1, 40, 75, 103, 109 via 0x327850); 1.09d 0x6fceac70 has no town check; cycle 2 hand read | kept | uses the D2R function, owner decision #53 |
| 74 Corpse Explosion: Necromancer skill code differs: srvst D2R 0x55ffb0 returns early when the target stands in a town (levels 1, 40, 75, 103, 109 via 0x327850); 1.09d 0x6fce8e60 has no town check; cycle 2 hand read | kept | uses the D2R function, owner decision #53 |
| 75 Clay Golem: Necromancer skill code not settled: srvdo the iron-golem item step in 1.09d 0x6fce9240 runs only for skill 0x5a, so Clay (0x4b) does not take it; Clay case not yet compared with D2R 0x55c080 -> 0x55b040 -> 0x55fb50/0x55ef80/0x55ec60 | kept | uses the D2R function, owner decision #53 |
| 76 Iron Maiden: Necromancer skill code differs: cltdo Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 | kept | uses the D2R function, owner decision #53 |
| 77 Terror: Necromancer skill code differs: cltdo Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 | kept | uses the D2R function, owner decision #53 |
| 78 Bone Wall: Necromancer skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 80 Raise Skeletal Mage: Necromancer skill code not settled: srvst #69 auto only, no hand read (helpers 1.0); srvdo first-pass same not re-confirmed in the Ghidra re-check (raise skeletal mage from corpse; same shared function as Raise Skeleton, D2R record-driven); cltst #69 auto only, no hand read (helpers 1.0); cltdo first-pass same not re-confirmed in the Ghidra re-check (spawns client effect from stored slot data then clears slot) | kept | uses the D2R function, owner decision #53 |
| 81 Confuse: Necromancer skill code differs: cltdo Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 | kept | uses the D2R function, owner decision #53 |
| 82 Life Tap: Necromancer skill code differs: cltdo Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 | kept | uses the D2R function, owner decision #53 |
| 83 Poison Explosion: Necromancer skill code differs: srvst same pair as 74 srvst (hand read, cycle 2): D2R 0x55ffb0 returns early when the target stands in a town; 1.09d 0x6fce8e60 has no town check | kept | uses the D2R function, owner decision #53 |
| 84 Bone Spear: Necromancer skill code not settled: cltst first-pass same not re-confirmed in the Ghidra re-check (spawns client missile toward target; D2R missile id from record 0x144) | kept | uses the D2R function, owner decision #53 |
| 85 BloodGolem: Necromancer skill code not settled: srvdo D2R 0x55c080 -> 0x55b040 -> 0x55fb50/0x55ef80 plus summon-resist rule 0x55ec60 plausibly match the blood-golem case of 0x6fce9240, not confirmed line by line | kept | uses the D2R function, owner decision #53 |
| 86 Attract: Necromancer skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 87 Decrepify: Necromancer skill code differs: cltdo Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 | kept | uses the D2R function, owner decision #53 |
| 88 Bone Prison: Necromancer skill code differs: srvdo 1.09d spawns bone walls at 10 offsets with life scaled by level; D2R loops 12 offsets via helper FUN_14055fd60; cltst D2R 0x2b0c40 adds a unit-on-tile test 0x2f0750 that a record flag (+0x25) can bypass; 1.09d 0x6fac3060 only tests the tile | kept | uses the D2R function, owner decision #53 |
| 90 IronGolem: Necromancer skill code differs: srvst D2R adds item lookup in owner's item list with state 0x804 refusal, level<0x33, item mode and quality checks; 1.09d only type/flag check; srvdo D2R repeats the extra item checks and builds the golem from the item; 1.09d only item type/flag check then generic golem 0x5a; cltst D2R adds item mode 3, flag 0x10, owner and slot checks; 1.09d only checks item type | kept | uses the D2R function, owner decision #53 |
| 91 Lower Resist: Necromancer skill code differs: cltdo Same curse client helper difference: D2R 2b05d0 radius has -3 offset and min-2 clamp not in 1.09d 6fac30c0 | kept | uses the D2R function, owner decision #53 |
| 94 FireGolem: Necromancer skill code not settled: srvdo fire-resist exception matches via 0x55ec60, but the Holy Fire aura (0x66, level from the 0x5e calc capped at 20) and event 0xa4 of 1.09d are not found in D2R 0x55b040/0x55ef80/0x55fb50 | kept | uses the D2R function, owner decision #53 |
| 95 Revive: Necromancer skill code not settled: srvst first-pass same not re-confirmed in the Ghidra re-check (D2R 560470->55a510 validity check matches 1.09d inline monster/corpse/mode checks); srvdo first-pass same not re-confirmed in the Ghidra re-check (revive corpse as friendly with rescaled life, state 0x60, timer; D2R record-driven); cltst #69 auto only, no hand read (helpers 1.0) | kept | uses the D2R function, owner decision #53 |
| 96 Sacrifice: Paladin skill code differs (cltdo, cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 97 Smite: Paladin skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 99 Prayer: Paladin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (aura pulse: mana check toggles flag 0x55, heals caster and party in radius via callback; D2R from record) | kept | uses the D2R function, owner decision #53 |
| 102 Holy Fire: Paladin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Holy Fire: applies fire aura (stats from skill record) plus aura-start notify; D2R generic aura same steps) | kept | uses the D2R function, owner decision #53 |
| 103 Thorns: Paladin skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 106 Zeal: Paladin skill code differs: srvst No target and none found: 1.09d returns 0 (start fails); D2R sets hit count 0 and returns 1; cltdo D2R 0x2ae7d0 re-checks hostility (0x348650) on the stored target, which 1.09d 0x6fac4340 does not; its Fury branch runs only for skill 0xf8 and is dead code for Zeal | kept | uses the D2R function, owner decision #53 |
| 107 Charge: Paladin skill code differs: srvdo D2R adds skill-record extra effect (0x19c calc/0x284 flag) and per-monster-class hit mode table; 1.09d only special-cases class 0xd3; cltdo D2R drops 1.09d per-monster frame events (0xd3 frame 5 anim, 0x1b9 frame 0x10 effect, 0x49 start effect) | kept | uses the D2R function, owner decision #53 |
| 108 Blessed Aim: Paladin skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 109 Cleansing: Paladin skill code differs: srvdo 1.09d real work in 6fcf3680 vs D2R aura body 563d90: aura state/stat set-up differs | kept | uses the D2R function, owner decision #53 |
| 111 Vengeance: Paladin skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 114 Holy Freeze: Paladin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Holy Freeze: applies cold aura (state/params from record) plus aura-start notify; D2R generic aura same steps) | kept | uses the D2R function, owner decision #53 |
| 115 Vigor: Paladin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (1.09d 6fcf1b50 aura apply vs D2R 563d90: same aura state and stats, record-driven) | kept | uses the D2R function, owner decision #53 |
| 116 Conversion: Paladin skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 117 Holy Shield: Paladin skill code differs: srvdo D2R 0x553e60 adds owner/skill tagging stats 0x15e/0x15f/0xca and a step gated on record +0xa4/+0xac (cycle 2 read of 68 found no explicit skill-count gate) (as 210); 1.09d side not re-read beyond the first pass | kept | uses the D2R function, owner decision #53 |
| 118 Holy Shock: Paladin skill code differs: srvdo 1.09d sets aura stat 0x32 to 1 when caster has lightning min damage; D2R generic aura lacks that step | kept | uses the D2R function, owner decision #53 |
| 119 Sanctuary: Paladin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Sanctuary: applies aura with skill duration and aura-start notify; D2R generic aura same steps) | kept | uses the D2R function, owner decision #53 |
| 123 Conviction: Paladin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Conviction: aura-start notify then apply aura; D2R generic aura same steps) | kept | uses the D2R function, owner decision #53 |
| 124 Redemption: Paladin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Redemption: aura-start notify then apply aura; D2R aura variant with own callback does same) | kept | uses the D2R function, owner decision #53 |
| 126 Bash: Barbarian skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 131 Find Potion: Barbarian skill code not settled: srvst first-pass same not re-confirmed in the Ghidra re-check (Target must be a valid corpse not yet looted); srvdo first-pass same not re-confirmed in the Ghidra re-check (Roll skill chance; pick potion tier and drop it; mark corpse used (state 0x68 vs 0x76)); cltst #69 auto only, no hand read (no shared helpers; shape 0.938); cltdo #69 auto only, no hand read (no shared helpers; shape 1.0) | kept | uses the D2R function, owner decision #53 |
| 132 Leap: Barbarian skill code differs: cltdo D2R adds flag-0x2 branch (restores anim state and clears flags; special-cases class 0x4e) absent from 1.09d | kept | uses the D2R function, owner decision #53 |
| 133 Double Swing: Barbarian skill code differs: srvst 1.09d fails with no target and prepares attack data; D2R just sets attack-rate from calc and succeeds without target; cltst 1.09d sets anim speed and fires start effect; D2R only sets anim speed from calc | kept | uses the D2R function, owner decision #53 |
| 137 Taunt: Barbarian skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Taunt: validate monster target or find nearby one, apply taunt state with tohit/damage stats, set AI target) | kept | uses the D2R function, owner decision #53 |
| 138 Shout: Barbarian skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Shout: applies buff to party in range then shout-specific follow-up); cltdo #69 auto only, no hand read (helpers 1.0) | kept | uses the D2R function, owner decision #53 |
| 139 Stun: Barbarian skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 140 Double Throw: Barbarian skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Double Throw: throws second-hand item as missile (special path for item type 0x26), sets damage% and tohit stats); cltst first-pass same not re-confirmed in the Ghidra re-check (D2R 2af6e0->214f50 throwable check equivalent to 1.09d both-hand check); cltdo #69 auto only, no hand read (helpers 0.75) | kept | uses the D2R function, owner decision #53 |
| 142 Find Item: Barbarian skill code differs: srvdo Failed chance roll: D2R returns 0 (corpse already marked); 1.09d marks corpse and returns 1 | kept | uses the D2R function, owner decision #53 |
| 143 Leap Attack: Barbarian skill code differs: srvdo Leap: D2R 568920 uses 56b5e0/56ad90/56bb10 vs 1.09d 6fcdd060/760/fb0; phase handling and landing hit differ; cltdo D2R adds flag-0x2 branch (restore anim state) and overlay/sound trigger on landing absent from 1.09d | kept | uses the D2R function, owner decision #53 |
| 144 Concentrate: Barbarian skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 146 Battle Cry: Barbarian skill code not settled: srvdo #69 auto only, no hand read (helpers 1.0); cltdo first-pass same not re-confirmed in the Ghidra re-check (Sets flag 0x40 and plays skill overlay at self; D2R takes overlay from skill data) | kept | uses the D2R function, owner decision #53 |
| 147 Frenzy: Barbarian skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 149 Battle Orders: Barbarian skill code not settled: srvdo #69 auto only, no hand read (helpers 1.0); cltdo first-pass same not re-confirmed in the Ghidra re-check (Sets flag 0x40 and plays skill overlay at self; D2R takes overlay from skill data) | kept | uses the D2R function, owner decision #53 |
| 150 Grim Ward: Barbarian skill code differs: cltst 1.09d records corpse target and totem object id (0xf9/0xfc/0xff) by monster class; D2R only checks target is dead | kept | uses the D2R function, owner decision #53 |
| 151 Whirlwind: Barbarian skill code differs: srvst D2R also applies optional skill-record state stat list and queues two follow-up events; 1.09d only sets path/target and stat 0x12; srvdo Whirlwind: D2R 568f40 per-frame loop differs from 1.09d hit loop in target and step rules | kept | uses the D2R function, owner decision #53 |
| 152 Berserk: Barbarian skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 154 War Cry: Barbarian skill code differs: cltdo 1.09d also calls FUN_6fb2e550(unit,0xaa,0) after the overlay; D2R generic path has no such call | kept | uses the D2R function, owner decision #53 |
| 155 Battle Command: Barbarian skill code not settled: srvdo #69 auto only, no hand read (helpers 1.0); cltdo first-pass same not re-confirmed in the Ghidra re-check (Sets flag 0x40 and plays skill overlay at self; D2R takes overlay from skill data) | kept | uses the D2R function, owner decision #53 |
| 156 Fire Hit: Monster skill code differs (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 159 MaggotEgg: Monster skill code differs (cltdo, cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 161 MagottUp: Monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 162 MagottDown: Monster skill code differs: srvdo 1.09d drops HP to max/10 if below 75% of max; D2R heals HP by calc percent capped at max HP | kept | uses the D2R function, owner decision #53 |
| 163 MagottLay: Monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Spawns monster at offset from target position, flags it, clears state) | kept | uses the D2R function, owner decision #53 |
| 164 AndrialSpray: Monster skill code differs: srvdo D2R loops over every step between previous and current frame spawning each; 1.09d spawns one object per call; cltst No target: 1.09d returns 1; D2R returns 0 (also needs skill state); cltdo D2R loops over every missed step spawning effect each (effect id from record); 1.09d one fixed effect 0x20 per call | kept | uses the D2R function, owner decision #53 |
| 167 Nest: Monster skill code not settled: srvst #69 auto only, no hand read (helpers 1.0); srvdo #69 auto only, no hand read (helpers 1.0); cltst first-pass same not re-confirmed in the Ghidra re-check (Computes target location, stores it in skill state, calls same room-move helper with (1,0x100)); cltdo #69 auto only, no hand read (helpers 1.0) | kept | uses the D2R function, owner decision #53 |
| 168 Quick Strike: Monster skill code differs: srvst D2R builds attack struct and attacks only with a target; 1.09d 6fc5b650 attack set-up steps absent without target; srvdo D2R returns 0 without target and adds optional srvmissile spawn; 1.09d attacks if target then FUN_6fc5bbd0, returns 1 | kept | uses the D2R function, owner decision #53 |
| 169 VampireFireball: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 170 VampireFirewall: Monster skill code differs: srvdo D2R uses calc1 level per missile and registers hook, no 0x40 flag; 1.09d sets 0x40; both make three missiles; cltdo D2R reads cltmissile record, extra FUN_1402150c0 check, optional collision skip, hook, no 0x40; 1.09d sets 0x40 | kept | uses the D2R function, owner decision #53 |
| 171 VampireMeteor: Monster skill code differs: cltdo 1.09d makes fixed object 0x85 mode 4 with sound 0x985 and flag; D2R creates data-driven client missile | kept | uses the D2R function, owner decision #53 |
| 172 GargoyleTrap: Monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Both compute dx/dy, step 4 on major axis, create type-3 missile; D2R id from record); cltdo #69 auto only, no hand read (helpers 1.0) | kept | uses the D2R function, owner decision #53 |
| 173 SpiderLay: Monster skill code differs (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 177 FetishAura: Monster skill code differs: cltdo 1.09d spawns fixed 0x8e effect with (level>>1)+3; D2R spawns record client missile with calc params min 1 | kept | uses the D2R function, owner decision #53 |
| 178 FetishInferno: Monster skill code differs (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 179 ZakarumHeal: Monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 181 Resurrect: Monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 182 Bestow: Monster skill code differs (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 183 MissileSkill1: Monster skill code differs: srvdo 1.09d per-skill switch (form remaps, stat counts); D2R generic form remap, requires target, alt create path by flag; cltdo 1.09d per-skill client remaps; D2R generic form remap with alternate path by skill flag | kept | uses the D2R function, owner decision #53 |
| 185 PrimeLightning: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 187 PrimeBlaze: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 188 PrimeFirewall: Monster skill code differs: srvdo Same pair as 170 srv_use: calc1 level per missile, hook, no 0x40 on D2R; cltdo Same pair as 170 clt_do: record missile, extra check, hook, no 0x40 on D2R | kept | uses the D2R function, owner decision #53 |
| 189 PrimeSpike: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 191 PrimePoisonball: Monster skill code differs: srvdo 1.09d one missile 0xab plus 3 random-offset ones; D2R fires calc-count line toward target with calc params; cltdo Same client-side contrast as srv_use: fixed random pattern vs calc-count line | kept | uses the D2R function, owner decision #53 |
| 192 PrimePoisonNova: Monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Poison nova two ring loops over offset tables, missile 0xdc; D2R data-driven ring step from calc2); cltdo first-pass same not re-confirmed in the Ghidra re-check (Client version of the same two rings) | kept | uses the D2R function, owner decision #53 |
| 193 DiabLight: Monster skill code differs: srvdo 1.09d picks missile and mode length by monster class; D2R generic from record with calc cooldown; cltst 1.09d only zeroes counter; D2R also sets calc-based interval; cltdo 1.09d fires every call; D2R gated by counter vs calc interval, needs valid position, increments index | kept | uses the D2R function, owner decision #53 |
| 194 DiabCold: Monster skill code differs: srvdo 1.09d damage from 0xc2 missile table and target mode 6; D2R damage from skill record plus optional state +0x6e | kept | uses the D2R function, owner decision #53 |
| 196 FingerMageSpider: Monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Type-3 missile toward target or own target location; D2R data-driven, level via calc1); cltdo #69 auto only, no hand read (helpers 1.0) | kept | uses the D2R function, owner decision #53 |
| 199 DiabPrison: Monster skill code differs (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 200 PoisonBallTrap: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 201 AndyPoisonBolt: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 202 HireableMissile: Monster skill code differs: srvdo D2R requires target unit and has alternate create path by flag; 1.09d neither | kept | uses the D2R function, owner decision #53 |
| 204 ArcaneTower: Monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Requires target, sets flag, creates missile at target; D2R params from record); cltdo #69 auto only, no hand read (helpers 0.8) | kept | uses the D2R function, owner decision #53 |
| 205 MonBlizzard: Monster skill code differs: cltdo 1.09d creates object 0x6a without 0x40; D2R sets flag and adds FUN_1402150c0 check (minor) | kept | uses the D2R function, owner decision #53 |
| 207 CursedBallTrapRight: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 208 CursedBallTrapLeft: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 209 MonFrozenArmor: Monster skill code differs (cltst) | kept | uses the D2R function, owner decision #53 |
| 210 MonBoneArmor: Monster skill code differs: srvdo D2R 0x553e60 adds owner/skill tagging stats 0x15e/0x15f/0xca, callback 0x574600 and a step gated on record +0xa4/+0xac (cycle 2 read of 68 found no explicit skill-count gate); 1.09d 0x6fce8390 only sets the 0x84/0x85 amounts | kept | uses the D2R function, owner decision #53 |
| 212 MonCurseCast: Monster skill code differs: cltdo D2R 0x2b05d0 applies a -3 offset and min-2 clamp to the radius; 1.09d 0x6fac2640 uses (per_level*(lvl-1))/2+base with no clamp | kept | uses the D2R function, owner decision #53 |
| 213 HellMeteor: Monster skill code differs (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 214 RegurgitatorEat: Monster skill code differs: srvdo Both need dead monster target; D2R removes corpse and heals caster by calc% of corpse HP, extra check; 1.09d no heal; cltdo 1.09d spawns objects with random +-3 offset; D2R at unit position, no offset, optional second effect | kept | uses the D2R function, owner decision #53 |
| 215 MonFrenzy: Monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 222 Plague Poppy: Druid skill code differs: srvdo 1.09d 0x6fcdfd70 scales life stats 6/7 by a per-level percent and registers events 0x126 (0x133 for 0x1a9/0x1aa); D2R 0x575bc0 sets stat 0xc from a calc and calls 0x55ef80, no such events seen | kept | uses the D2R function, owner decision #53 |
| 223 Wearwolf: Druid skill code differs: srvdo 1.09d toggles form states 0x8b/0x8c with revert; D2R generic toggle with calc duration, stats 0x15e/0x15f, HP scaling | kept | uses the D2R function, owner decision #53 |
| 225 Firestorm: Druid skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Both delegate to equivalent helpers (D2R 5764e0); args line up); cltdo first-pass same not re-confirmed in the Ghidra re-check (Both delegate to equivalent helpers; args 0x200 and 1 match) | kept | uses the D2R function, owner decision #53 |
| 226 Oak Sage: Druid skill code differs: srvdo 1.09d creeper helper 6fcdfd70 uses fixed pet/count/skills; D2R generic record-driven summon (mapping ok) differs in count/level/skill rules | kept | uses the D2R function, owner decision #53 |
| 227 Summon Spirit Wolf: Druid skill code differs: srvdo 1.09d spirit wolf kills old pet types 0xf/0xc and scales via 6fcdf0d0; D2R generic summon has no such cull or scaling | kept | uses the D2R function, owner decision #53 |
| 228 Wearbear: Druid skill code differs: srvdo Same as 223: state toggle with revert vs generic calc-duration toggle with stats | kept | uses the D2R function, owner decision #53 |
| 230 Arctic Blast: Druid skill code differs: cltst 1.09d 0x6fac46e0 sets the state-0xc timer to 6; D2R 0x220be0 sets 7 (re-read in Ghidra) | kept | uses the D2R function, owner decision #53 |
| 231 Cycle of Life: Druid skill code differs: srvdo 1.09d 0x6fcdfd70 scales life stats 6/7 by a per-level percent and registers events 0x126 (0x133 for 0x1a9/0x1aa); D2R 0x575bc0 sets stat 0xc from a calc and calls 0x55ef80, no such events seen | kept | uses the D2R function, owner decision #53 |
| 232 Feral Rage: Druid skill code differs: srvdo 1.09d fixed-constant summon path (6fcee690) vs D2R 576160 shared with 233; summon level/count/skill rules differ | kept | uses the D2R function, owner decision #53 |
| 233 Maul: Druid skill code differs: srvdo Same D2R fn as 232; 1.09d per-skill constants and pet level cap (6fceebb0, 20) not mirrored in D2R | kept | uses the D2R function, owner decision #53 |
| 234 Eruption: Druid skill code differs: cltdo D2R 0x2206e0 adds the 0x2150c0 validity check and a skill-slot lookup before spawning; 1.09d sets flag 0x40 and spawns effect 0x1cd unconditionally | kept | uses the D2R function, owner decision #53 |
| 235 Cyclone Armor: Druid skill code differs: srvdo D2R 0x553e60 adds owner/skill tagging stats 0x15e/0x15f/0xca and a step gated on record +0xa4/+0xac (cycle 2 read of 68 found no explicit skill-count gate) (as 210); 1.09d side not re-read beyond the first pass | kept | uses the D2R function, owner decision #53 |
| 236 Heart of Wolverine: Druid skill code differs: srvdo 1.09d fixed pet constants via 6fcdf6d0; D2R generic summon (mapping ok) uses record count/level formulas instead | kept | uses the D2R function, owner decision #53 |
| 237 Summon Fenris: Druid skill code differs: srvdo 1.09d dedicated summon helper with own count/level rules; D2R generic summon differs (record calc +0x114/+0x194) | kept | uses the D2R function, owner decision #53 |
| 238 Rabies: Druid skill code differs: srvdo 1.09d applies timed poison state 0x70 plus sub-effect; D2R builds combat struct with form check, missile and damage | kept | uses the D2R function, owner decision #53 |
| 239 Fire Claws: Druid skill code differs: srvst 1.09d validates unit and builds fire damage struct; D2R uses record flags and calc damage via FUN_14044c030; srvdo Both set flag and attack; D2R also applies optional state +0x6e and timed state +0xa2 with calc duration | kept | uses the D2R function, owner decision #53 |
| 240 Twister: Druid skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Thunk to twister missile spawner 6fcdf4c0; D2R 5769f0->1405371a0 equivalent spawn; callback table entry not verified); cltdo first-pass same not re-confirmed in the Ghidra re-check (Client missile spawn 6fabebb0 vs 2b1c40; same steps) | kept | uses the D2R function, owner decision #53 |
| 241 Vines: Druid skill code differs: srvdo 1.09d 0x6fcdfd70 scales life stats 6/7 by a per-level percent and registers events 0x126 (0x133 for 0x1a9/0x1aa); D2R 0x575bc0 sets stat 0xc from a calc and calls 0x55ef80, no such events seen | kept | uses the D2R function, owner decision #53 |
| 242 Hunger: Druid skill code differs (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 244 Volcano: Druid skill code differs (cltdo) | kept | uses the D2R function, owner decision #53 |
| 245 Tornado: Druid skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Same twister-style missile spawner as 240; equivalent in D2R); cltdo first-pass same not re-confirmed in the Ghidra re-check (Client missile spawn 6fabebb0 vs 2b1c40; same steps) | kept | uses the D2R function, owner decision #53 |
| 246 Spirit of Barbs: Druid skill code differs: srvdo 1.09d fixed-constant summon helper; D2R generic record-driven summon (mapping ok) differs in count/level/skills | kept | uses the D2R function, owner decision #53 |
| 248 Fury: Druid skill code differs: srvst No target: 1.09d tries to create one and returns 0 on failure; D2R falls back then zeroes count and returns 1 (minor); cltdo D2R queues action with hit parity for skill 0xf8 and sets skill-based anim; 1.09d simple mode change | kept | uses the D2R function, owner decision #53 |
| 249 Armageddon: Druid skill code differs: srvdo D2R 0x575de0 adds a random roll, a skill-count gate, owner/skill stats 0x15e/0x15f/0xca on the timer and callback 0x574480; 1.09d 0x6fce0920 only sets the timer and state 0x91 | kept | uses the D2R function, owner decision #53 |
| 251 Fire Trauma: Assassin skill code differs (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 253 Psychic Hammer: Assassin skill code differs: srvdo D2R adds per-target-type chance flag (cols 0x194-0x19c), caps damage by target life stat, drops hit-class 9 and mode-6 set; cltst Same target/dead/type 0-1 checks but D2R adds an extra FUN_1400971e0 target validity check; cltdo 1.09d sets mode 0xbe and spawns overlay 0x950; D2R only re-checks target and sets flag 1, no effect | kept | uses the D2R function, owner decision #53 |
| 255 Dragon Talon: Assassin skill code differs: srvdo D2R 0x570420 adds a final-kick chance roll by target class (record +0x194/0x198/0x19c, 100% on ordinary monsters) and ORs 0xc (get-hit, knockback) into hit flags via 0x572eb0; 1.09d 0x6fcdabb0 has neither | kept | uses the D2R function, owner decision #53 |
| 259 Fists of Fire: Assassin skill code differs: srvdo flag 0x40 at unit +0xe8 (D2R +0x124) means "use function already ran": 1.09d dispatcher 0x6fced3a0 runs the use function again while it is clear (cleared in the first phase by 0x6fcd96f0/0x6fcd9b80/0x6fcd99a0), so every use hits twice with any weapons; D2R 0x570650 leaves it clear only with two claws (type 0x2d), else sets it and hits once; both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) | kept | uses the D2R function, owner decision #53 |
| 261 Charged Bolt Sentry: Assassin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Get/apply/release pending attack (80460/80090/7f750) vs D2R 44d660/44b2b0 inline; same effect) | kept | uses the D2R function, owner decision #53 |
| 262 Wake of Fire Sentry: Assassin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Spawns Wake of Fire sentry via generic sentry helper) | kept | uses the D2R function, owner decision #53 |
| 266 Blade Fury: Assassin skill code differs: cltst Client state 0xc refresh: 1.09d 6fac46e0 timer 6, create timer 0x14, mode 8, flag 0x500; D2R 2b3c20 timer 7 plus record effect/sound | kept | uses the D2R function, owner decision #53 |
| 269 Claws of Thunder: Assassin skill code differs: srvdo flag 0x40 at unit +0xe8 (D2R +0x124) means "use function already ran": 1.09d dispatcher 0x6fced3a0 runs the use function again while it is clear (cleared in the first phase by 0x6fcd96f0/0x6fcd9b80/0x6fcd99a0), so every use hits twice with any weapons; D2R 0x570650 leaves it clear only with two claws (type 0x2d), else sets it and hits once; both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) | kept | uses the D2R function, owner decision #53 |
| 270 Dragon Tail: Assassin skill code differs: srvst D2R 0x571f40 adds an optional hit-count threshold (record col 0x1d4); first-pass note, not re-traced | kept | uses the D2R function, owner decision #53 |
| 271 Lightning Sentry: Assassin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Spawns Lightning Sentry via generic sentry helper) | kept | uses the D2R function, owner decision #53 |
| 272 Inferno Sentry: Assassin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Spawns Inferno Sentry via generic sentry helper) | kept | uses the D2R function, owner decision #53 |
| 273 Mind Blast: Assassin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Area effect on units around target with skill damage range; D2R builds it from skill record cols); cltdo #69 auto only, no hand read (helpers 1.0) | kept | uses the D2R function, owner decision #53 |
| 274 Blades of Ice: Assassin skill code differs: srvdo flag 0x40 at unit +0xe8 (D2R +0x124) means "use function already ran": 1.09d dispatcher 0x6fced3a0 runs the use function again while it is clear (cleared in the first phase by 0x6fcd96f0/0x6fcd9b80/0x6fcd99a0), so every use hits twice with any weapons; D2R 0x570650 leaves it clear only with two claws (type 0x2d), else sets it and hits once; both Assassin charge-up skills read Tiger Strike (skill 0xfe) record Param3=225 and Param4=50 in 1.09d, so the import must write 225 and 50; D2R 0x56dae0 uses each skill's own calcs and also writes tag stats 0x15e/0x15f (bookkeeping) | kept | uses the D2R function, owner decision #53 |
| 275 Dragon Flight: Assassin skill code differs: srvst 1.09d only requires a target; D2R adds range check, target type 0/1 and dead checks, resets counter; cltst 1.09d only checks target type 0/1; D2R adds dead-unit checks for both and extra FUN_1400971e0 check | kept | uses the D2R function, owner decision #53 |
| 276 Death Sentry: Assassin skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Spawns Death Sentry via generic sentry helper) | kept | uses the D2R function, owner decision #53 |
| 277 Blade Shield: Assassin skill code differs: srvst 1.09d sets state 8 timer and weapon check then spawns missile; D2R spawns missile with stats 0x15e/0x15f/0xca, no state-8 timer; srvdo 1.09d maintains state 0x9e expiry and hits units in radius; D2R only calls area-attack helper, no state upkeep | kept | uses the D2R function, owner decision #53 |
| 281 Wake Of Destruction Sentry: Expansion monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 282 Imp Inferno: Expansion monster skill code differs: cltdo 1.09d spawns two Imp Inferno objects in a loop; D2R spawns a single object using skill-record speed and range | kept | uses the D2R function, owner decision #53 |
| 283 Imp Fireball: Expansion monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 284 Baal Taunt: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 285 Baal Corpse Explode: Expansion monster skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 286 Baal Monster Spawn: Expansion monster skill code differs (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 287 Catapult Charged Ball: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 288 Catapult Spike Ball: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 289 Suck Blood: Expansion monster skill code not settled: srvst first-pass same not re-confirmed in the Ghidra re-check (Attack that on hit adds skill-record bonus damage and life/mana steal values); srvdo #69 auto only, no hand read (helpers 1.0) | kept | uses the D2R function, owner decision #53 |
| 292 Teleport 2: Expansion monster skill code differs: srvdo 1.09d is monster-id specific (0x1ec) with target teleport and effects; D2R generic teleport to position | kept | uses the D2R function, owner decision #53 |
| 294 Vine Attack: Expansion monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 295 Overseer Whip: Expansion monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Chance to enrage minion class 0x1c5 else applies buff state/stats to it) | kept | uses the D2R function, owner decision #53 |
| 296 Barbs Aura: Expansion monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Aura cast; D2R uses generic aura handler reading stats from skill record) | kept | uses the D2R function, owner decision #53 |
| 297 Wolverine Aura: Expansion monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Aura cast; D2R uses generic aura handler reading stats from skill record) | kept | uses the D2R function, owner decision #53 |
| 298 Oak Sage Aura: Expansion monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Aura cast; D2R uses generic aura handler reading stats from skill record) | kept | uses the D2R function, owner decision #53 |
| 300 Impregnate: Expansion monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Applies state 0x6e to monster target, excludes classes 0x222 and 0x227 and already-affected units) | kept | uses the D2R function, owner decision #53 |
| 301 Siege Beast Stomp: Expansion monster skill code differs: cltdo Same screen shake from skill values; D2R drops the extra effect call FUN_6fb59550(0xc5) | kept | uses the D2R function, owner decision #53 |
| 302 MinionSpawner: Expansion monster skill code differs: srvdo D2R 0x587330 calls owner link 0x34ef50(minion, caster) for every spawn (state 0x62, flag 0x400); 1.09d 0x6fce1930 links only when the caster base class is 0x219 (Ancient statue); cycle 2 hand read | kept | uses the D2R function, owner decision #53 |
| 303 CatapultBlizzard: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 304 CatapultPlague: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 305 CatapultMeteor: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 307 CorpseCycler: Expansion monster skill code differs: srvst D2R marks target with state 0x76 (1.09d 0x9a), adds already-marked and corpse lookup checks, spawns via missile helper | kept | uses the D2R function, owner decision #53 |
| 308 DeathMaul: Expansion monster skill code differs: srvdo D2R 0x586040 spawns via 0x433700 and scales damage/life by distance and record calcs; 1.09d 0x6fce24f0 creates missile 0x1f6 and sets one flag | kept | uses the D2R function, owner decision #53 |
| 309 Defense Curse: Expansion monster skill code differs: cltdo D2R 0x2b05d0 applies a -3 offset and min-2 clamp to the radius; 1.09d 0x6fac2640 has no clamp (same as 212) | kept | uses the D2R function, owner decision #53 |
| 310 Blood Mana: Expansion monster skill code differs: cltdo D2R 0x2b05d0 applies a -3 offset and min-2 clamp to the radius; 1.09d 0x6fac2640 has no clamp (same as 212) | kept | uses the D2R function, owner decision #53 |
| 311 inferno sentry: Expansion monster skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 312 death sentry: Expansion monster skill code differs: srvdo 1.09d 6fce8e90: two area hits with halved dmg, missile 0x73, corpse removed; D2R 55da50 record-driven elem conversion, state 0x68, cb 55a350 | kept | uses the D2R function, owner decision #53 |
| 313 sentry lightning: Expansion monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 314 fenris rage: Expansion monster skill code not settled: srvdo first-pass same not re-confirmed in the Ghidra re-check (Marks target with state 0x68 and applies skill effect); cltst first-pass same not re-confirmed in the Ghidra re-check (Stores target x,y and extra id in client skill data); cltdo first-pass same not re-confirmed in the Ghidra re-check (Moves unit to stored position and spawns client effect) | kept | uses the D2R function, owner decision #53 |
| 317 Baal Inferno: Expansion monster skill code differs: srvst 1.09d Baal Inferno start vs D2R 57dba0: different set-up steps/checks; srvdo 1.09d fires batch of missiles in one use; D2R fires one missile per tick as a timed channel; cltst Client Baal Inferno start: state/timer handling differs from D2R 224b70; cltdo 1.09d spawns the whole batch at once; D2R spawns per tick timer-gated with incrementing index | kept | uses the D2R function, owner decision #53 |

## Tables

From the 1.09d to 1.13c-shaped conversion ([#55](https://github.com/synpoox/resurrected-09/issues/55), `merge/column_map.py`).

| Deviation | Status | Why |
|---|---|---|
| Weapon restrictions of skills: D2R's `itypea`/`itypeb` stay instead of 1.09d's `skills.itemclass1-6` | not yet | 1.09d names weapon classes (`bow`, `1hs`, `!bw`); 1.10 rewrote each skill's restriction as item types, so no value table converts them |
| Monster skill sequences: `monstats.Sk1mode-Sk5mode` take the 1.13c sequence most often paired with each 1.09d `Skill1Seq-Skill5Seq` number | not yet | the numbers index a table built into 1.09d's code; the pairing disagrees for some numbers (0, 1, 20, 30, 51: the most common pair holds for 43-89% of their rows). The exact numbers ride in `*Skill1Seq 1.09d`-`*Skill5Seq 1.09d`; reading 1.09d's table in Ghidra would complete it |
| Item property functions: 1.09d binds each `properties` code to a function in its code (the `ModFuncOffset` comment column, which the loader never reads); D2R's `func1-7`/`stat1-7` for the code stay | not yet | not compared. 1.09d gives each tier its own function (`swing1-3`: `FASTATTACKRATE`/`FASTERATTACKRATE`/`FASTESTATTACKRATE`, likewise `cast`, `block`, `balance`, `move`); 1.13c gives all three func 8 on one stat (`item_fasterattackrate`...). Comparing 1.09d's property functions in Ghidra would settle it |
