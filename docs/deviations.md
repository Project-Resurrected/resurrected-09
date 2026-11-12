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
| Crushing blow: D2R's behaviour not yet compared with 1.09d | not yet | build ticket #28 |

### Corpse experience ([#41](https://github.com/synpoox/resurrected-09/issues/41))

| Deviation | Status | Why |
|---|---|---|
| Corpse experience: a corpse holds 50% of the lost experience (D2R: 75%) | cut | patches the 75 at D2R 0x42c71d to 50; the 5% / 10% death penalty itself is the difficultylevels table |

### Atma ([#50](https://github.com/synpoox/resurrected-09/issues/50))

| Deviation | Status | Why |
|---|---|---|
| Atma heals on talk (D2R) | cut | 1.09d heals only for classes 148, 178, 255, 405, 513 (D2Game 0x6fcb8d60); 09-rules' atma part clears Atma's heal flag in D2R's built-in NPC table (0x237eb46) |

## Skill functions

From [#53](https://github.com/synpoox/resurrected-09/issues/53) ([docs/research/skill-functions.md](research/skill-functions.md)): every skill whose server or client functions differ from 1.09d, or were not compared (unresolved). The owner's call on #53: each is a kept deviation that uses the D2R function instead of a port. Missiles are listed in the research file.

| Deviation | Status | Why |
|---|---|---|
| 0 Attack: Common skill code not compared (unresolved) (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 1 Kick: Common skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 2 Throw: Common skill code differs (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 3 Unsummon: Common skill code not compared (unresolved) (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 4 Left Hand Throw: Common skill code differs (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 5 Left Hand Swing: Common skill code not compared (unresolved) (cltdo, cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 8 Inner Sight: Amazon skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 10 Jab: Amazon skill code not compared (unresolved) (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 12 Multiple Shot: Amazon skill code not compared (unresolved) (cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 14 Power Strike: Amazon skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 15 Poison Javelin: Amazon skill code not compared (unresolved) (cltst) | kept | uses the D2R function, owner decision #53 |
| 17 Slow Missiles: Amazon skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 19 Impale: Amazon skill code not compared (unresolved) (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 22 Guided Arrow: Amazon skill code not compared (unresolved) (srvst) | kept | uses the D2R function, owner decision #53 |
| 24 Charged Strike: Amazon skill code not compared (unresolved) (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 25 Plague Javelin: Amazon skill code not compared (unresolved) (cltst) | kept | uses the D2R function, owner decision #53 |
| 30 Fend: Amazon skill code not compared (unresolved) (cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 34 Lightning Strike: Amazon skill code differs (cltdo, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 40 Frozen Armor: Sorceress skill code differs (cltst) | kept | uses the D2R function, owner decision #53 |
| 41 Inferno: Sorceress skill code not compared (unresolved) (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 42 Static Field: Sorceress skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 43 Telekinesis: Sorceress skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 46 Blaze: Sorceress skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 50 Shiver Armor: Sorceress skill code differs (cltst) | kept | uses the D2R function, owner decision #53 |
| 52 Enchant: Sorceress skill code differs (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 56 Meteor: Sorceress skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 57 Thunder Storm: Sorceress skill code not compared (unresolved) (srvst) | kept | uses the D2R function, owner decision #53 |
| 58 Energy Shield: Sorceress skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 60 Chilling Armor: Sorceress skill code differs (cltst) | kept | uses the D2R function, owner decision #53 |
| 64 Frozen Orb: Sorceress skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 66 Amplify Damage: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 67 Teeth: Necromancer skill code not compared (unresolved) (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 68 Bone Armor: Necromancer skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 70 Raise Skeleton: Necromancer skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 71 Dim Vision: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 72 Weaken: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 73 Poison Dagger: Necromancer skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 74 Corpse Explosion: Necromancer skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 75 Clay Golem: Necromancer skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 76 Iron Maiden: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 77 Terror: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 78 Bone Wall: Necromancer skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 80 Raise Skeletal Mage: Necromancer skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 81 Confuse: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 82 Life Tap: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 83 Poison Explosion: Necromancer skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 84 Bone Spear: Necromancer skill code not compared (unresolved) (cltst) | kept | uses the D2R function, owner decision #53 |
| 85 BloodGolem: Necromancer skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 86 Attract: Necromancer skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 87 Decrepify: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 88 Bone Prison: Necromancer skill code not compared (unresolved) (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 90 IronGolem: Necromancer skill code not compared (unresolved) (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 91 Lower Resist: Necromancer skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 94 FireGolem: Necromancer skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 95 Revive: Necromancer skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 96 Sacrifice: Paladin skill code differs (cltdo, cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 97 Smite: Paladin skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 99 Prayer: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 102 Holy Fire: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 103 Thorns: Paladin skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 106 Zeal: Paladin skill code not compared (unresolved) (cltdo, cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 107 Charge: Paladin skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 108 Blessed Aim: Paladin skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 109 Cleansing: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 111 Vengeance: Paladin skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 114 Holy Freeze: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 115 Vigor: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 116 Conversion: Paladin skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 117 Holy Shield: Paladin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 118 Holy Shock: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 119 Sanctuary: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 123 Conviction: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 124 Redemption: Paladin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 126 Bash: Barbarian skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 131 Find Potion: Barbarian skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 132 Leap: Barbarian skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 133 Double Swing: Barbarian skill code not compared (unresolved) (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 137 Taunt: Barbarian skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 138 Shout: Barbarian skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 139 Stun: Barbarian skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 140 Double Throw: Barbarian skill code not compared (unresolved) (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 142 Find Item: Barbarian skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 143 Leap Attack: Barbarian skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 144 Concentrate: Barbarian skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 146 Battle Cry: Barbarian skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 147 Frenzy: Barbarian skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 149 Battle Orders: Barbarian skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 150 Grim Ward: Barbarian skill code not compared (unresolved) (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 151 Whirlwind: Barbarian skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 152 Berserk: Barbarian skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 154 War Cry: Barbarian skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 155 Battle Command: Barbarian skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 156 Fire Hit: Monster skill code differs (cltdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 159 MaggotEgg: Monster skill code differs (cltdo, cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 161 MagottUp: Monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 162 MagottDown: Monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 163 MagottLay: Monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 164 AndrialSpray: Monster skill code not compared (unresolved) (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 167 Nest: Monster skill code not compared (unresolved) (cltst) | kept | uses the D2R function, owner decision #53 |
| 168 Quick Strike: Monster skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 169 VampireFireball: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 170 VampireFirewall: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 171 VampireMeteor: Monster skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 172 GargoyleTrap: Monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 173 SpiderLay: Monster skill code differs (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 177 FetishAura: Monster skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 178 FetishInferno: Monster skill code differs (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 179 ZakarumHeal: Monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 181 Resurrect: Monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 182 Bestow: Monster skill code differs (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 183 MissileSkill1: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 185 PrimeLightning: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 187 PrimeBlaze: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 188 PrimeFirewall: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 189 PrimeSpike: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 191 PrimePoisonball: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 192 PrimePoisonNova: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 193 DiabLight: Monster skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 194 DiabCold: Monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 196 FingerMageSpider: Monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 199 DiabPrison: Monster skill code differs (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 200 PoisonBallTrap: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 201 AndyPoisonBolt: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 202 HireableMissile: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 204 ArcaneTower: Monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 205 MonBlizzard: Monster skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 207 CursedBallTrapRight: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 208 CursedBallTrapLeft: Monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 209 MonFrozenArmor: Monster skill code differs (cltst) | kept | uses the D2R function, owner decision #53 |
| 210 MonBoneArmor: Monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 212 MonCurseCast: Monster skill code not compared (unresolved) (cltdo, cltst) | kept | uses the D2R function, owner decision #53 |
| 213 HellMeteor: Monster skill code differs (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 214 RegurgitatorEat: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 215 MonFrenzy: Monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 222 Plague Poppy: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 223 Wearwolf: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 225 Firestorm: Druid skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 226 Oak Sage: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 227 Summon Spirit Wolf: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 228 Wearbear: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 230 Arctic Blast: Druid skill code not compared (unresolved) (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 231 Cycle of Life: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 232 Feral Rage: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 233 Maul: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 234 Eruption: Druid skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 235 Cyclone Armor: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 236 Heart of Wolverine: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 237 Summon Fenris: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 238 Rabies: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 239 Fire Claws: Druid skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 240 Twister: Druid skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 241 Vines: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 242 Hunger: Druid skill code differs (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 244 Volcano: Druid skill code differs (cltdo) | kept | uses the D2R function, owner decision #53 |
| 245 Tornado: Druid skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 246 Spirit of Barbs: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 248 Fury: Druid skill code not compared (unresolved) (cltdo, cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 249 Armageddon: Druid skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 251 Fire Trauma: Assassin skill code differs (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 253 Psychic Hammer: Assassin skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 254 Tiger Strike: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 255 Dragon Talon: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 259 Fists of Fire: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 260 Dragon Claw: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 261 Charged Bolt Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 262 Wake of Fire Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 265 Cobra Strike: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 266 Blade Fury: Assassin skill code not compared (unresolved) (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 269 Claws of Thunder: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 270 Dragon Tail: Assassin skill code not compared (unresolved) (cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 271 Lightning Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 272 Inferno Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 273 Mind Blast: Assassin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 274 Blades of Ice: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 275 Dragon Flight: Assassin skill code not compared (unresolved) (cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 276 Death Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 277 Blade Shield: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 280 Royal Strike: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 281 Wake Of Destruction Sentry: Expansion monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 282 Imp Inferno: Expansion monster skill code not compared (unresolved) (cltdo) | kept | uses the D2R function, owner decision #53 |
| 283 Imp Fireball: Expansion monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 284 Baal Taunt: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 285 Baal Corpse Explode: Expansion monster skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 286 Baal Monster Spawn: Expansion monster skill code differs (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 287 Catapult Charged Ball: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 288 Catapult Spike Ball: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 289 Suck Blood: Expansion monster skill code not compared (unresolved) (srvst) | kept | uses the D2R function, owner decision #53 |
| 292 Teleport 2: Expansion monster skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 294 Vine Attack: Expansion monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 295 Overseer Whip: Expansion monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 296 Barbs Aura: Expansion monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 297 Wolverine Aura: Expansion monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 298 Oak Sage Aura: Expansion monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 300 Impregnate: Expansion monster skill code not compared (unresolved) (srvdo) | kept | uses the D2R function, owner decision #53 |
| 301 Siege Beast Stomp: Expansion monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 302 MinionSpawner: Expansion monster skill code not compared (unresolved) (srvst) | kept | uses the D2R function, owner decision #53 |
| 303 CatapultBlizzard: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 304 CatapultPlague: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 305 CatapultMeteor: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |
| 307 CorpseCycler: Expansion monster skill code not compared (unresolved) (cltst, srvst) | kept | uses the D2R function, owner decision #53 |
| 308 DeathMaul: Expansion monster skill code not compared (unresolved) (cltdo, srvdo) | kept | uses the D2R function, owner decision #53 |
| 309 Defense Curse: Expansion monster skill code not compared (unresolved) (cltdo, cltst) | kept | uses the D2R function, owner decision #53 |
| 310 Blood Mana: Expansion monster skill code not compared (unresolved) (cltdo, cltst) | kept | uses the D2R function, owner decision #53 |
| 311 inferno sentry: Expansion monster skill code differs (cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 312 death sentry: Expansion monster skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 313 sentry lightning: Expansion monster skill code differs (srvdo) | kept | uses the D2R function, owner decision #53 |
| 314 fenris rage: Expansion monster skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | uses the D2R function, owner decision #53 |
| 317 Baal Inferno: Expansion monster skill code not compared (unresolved) (cltdo, cltst, srvdo, srvst) | kept | uses the D2R function, owner decision #53 |

## Monster AI

From [#54](https://github.com/synpoox/resurrected-09/issues/54) ([docs/research/monster-ai-functions.md](research/monster-ai-functions.md)): every monster AI whose D2R think function differs from 1.09d's, or could not be decided (unresolved). D2R's function stays until its build ticket lands. Parameter-slot moves are [#93](https://github.com/synpoox/resurrected-09/issues/93)'s.

| Deviation | Status | Why |
|---|---|---|
| Monster AI Idle (Barricade Door, Barricade Wall Left, Barricade Wall Right and more): D2R's AI functions `0x4a3680` (init/think/next) instead of 1.09d's `none/0x8e250/0x9a0d0` | not yet | differs: 0x9a0d0 == 0x4a3680 (room non-null -> idle 200 frames); but baseids 35,53 use stub 0x8e250 (return, does nothing) where D2R idles 200; baseids 8,23,73,74 have no...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Zombie (DrownedCarcass, Ghoul, HungryDead and more): D2R's AI functions `0x5ba780` (init/think/next) instead of 1.09d's `0x96ec0` | not yet | differs: 1.09d special-cases monster class 8 (DrownedCarcass: unit+4==8) to always run-approach; D2R has no class check (only level 0x11 and mode checks). Rest of tree same...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Bighead (Afflicted, Damned, Disfigured and more): D2R's AI functions `0x5ac6e0` (init/think/next) instead of 1.09d's `0x95930` | not yet | differs: Healthy (hp%>=P1/aip1) not-near: 1.09d only approaches; D2R adds ranged attack (dist<15, target found, rand<aip3 -> mode 5). Hurt branch otherwise same (hard-coded 60...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI BloodHawk (BlackRaptor, BloodHawk, CloudStalker and more): D2R's AI functions `0x5aca20` (init/think/next) instead of 1.09d's `0x95810` | not yet | differs: D2R near branch adds rand<aip3 (5% N) immediate mode-4 attack before the vel50 reposition (7df0 arg 4,1); 1.09d has no such shortcut. Charge/wander/circle...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Fallen (Carver, DarkOne, Devilkin and more): D2R's AI functions `0x5ae650` (init/think/next) instead of 1.09d's `0x962d0` | not yet | differs: Corpse/player proximity scan radius: 1.09d dist (max+min/2) < 0x14 (20), D2R FUN_1405968a0 same metric < 0xf (15). Rest matches (rand(20)==0 event 0x10->0x12, 0xc...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Brute (Brute, Crusher, GargantuanBeast and more): D2R's AI functions `0x5acc20` (init/think/next) instead of 1.09d's `0x8e9c0` | not yet | differs: Near, attack roll fails: 1.09d circle-walks with separate P3 (0 for all Brutes) else idle 0xf; D2R rerolls against aip3 (same param as attack chance, 75 etc) for...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI SandRaider (Assailant, Infidel, Invader and more): D2R's AI functions `0x5b3530` (init/think/next) instead of 1.09d's `0x969f0` | not yet | differs: Regroup retries cap 10 vs 7; circle walk needs dist>3 (and still allowed when charged at P2-35) vs dist>4 and not charged; cycle reset at P5+6 vs max(24,aip5+6); D2R...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Baboon (DoomApe, DuneBeast, JungleHunter and more): D2R's AI functions `0x5abca0` (init/think/next) instead of 1.09d's `0x8f340` | not yet | differs: Rage length rand(5)+1 vs D2R rand%5+2; rage exit at hp>75 runs even when adjacent in 1.09d, D2R only when not near; after failed rage move 1.09d near always mode4,...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI FallenShaman (CarverShaman, DarkShaman, DevilkinShaman and more): D2R's AI functions `0x5b3fd0` (init/think/next) instead of 1.09d's `0x97010` | not yet | differs: 1.09d: on corpse roll P1, if resurrect fails and dist<15 fires skill 160 with no P2 roll; near always mode4. D2R: rerolls aip1 for resurrect, separate aip2 fireball...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI ClawViper (ClawViper, PitViper, Salamander and more): D2R's AI functions `0x5acdb0` (init/think/next) instead of 1.09d's `0x941b0` | not yet | differs: No-target branch differs: 1.09d approaches with rand<P3 first, casts skill 0x6b only if dist<8 and rand<P4; D2R casts only if dist<aip2 and rand<aip1, then a fixed...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI PantherWoman (HellCat, Huntress, NightTiger and more): D2R's AI functions `0x5b2900` (init/think/next) instead of 1.09d's `0x939c0` | not yet | differs: Flag clear, 1.09d order: rand<P1 run-approach (vel 0x4b, approach 7), rand<P5 wander r3, same-class search (callback 0x93b20: max+min/2 minus own size) then approach...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Mummy (Cadaver, Decayed, DriedCorpse and more): D2R's AI functions `0x5b2730` (init/think/next) instead of 1.09d's `0x97800` | not yet | differs: Target branch: 1.09d always attacks (rand<P3 mode 4 else 5); D2R adds an extra gate rand<aip3 before the aip4 mode 4/5 split, else idle aip5 then approach. Idle after...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI GreaterMummy (Baal Subject Mummy, Guardian, HollowOne and more): D2R's AI functions `0x5b05a0` (init/think/next) instead of 1.09d's `0x966c0` | not yet | differs: D2R adds a class 0xe5 special case (FUN_1405a0740, search radius +10), aip5 search radius, separate 0x1c6 cast, and a rand<50 strafe / idle 6 tail; 1.09d tail is only...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Vulture (CarrionBird, HellBuzzard, UndeadScavenger and more): D2R's AI functions `0x5b8620` (init/think/next) instead of 1.09d's `0x8ec10` | not yet | differs: 1.09d sets a think delay after attack mode 4 (rand(100)+17-2*difficulty byte); D2R returns right after mode 4 with no delay. Chase/strafe split also differs: 1.09d...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI WillOWisp (BlackSoul, BurningSoul, Gloam and more): D2R's AI functions `0x5b8e20` (init/think/next) instead of 1.09d's `0x94b20` | not yet | differs: Spawn (0x583 x4/5), trigger rand(1000)<=diff+2, timers, state 1 and event creation match. State 2 with target: 1.09d mode 7, D2R mode 4 or approach; state 3 with no...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Arach (Arach, FlameSpider, PoisonSpinner and more): D2R's AI functions `0x5b4980` (init/think/next) instead of 1.09d's `0x911f0` | not yet | differs: D2R adds a think counter (+0x4c, resets at 0x15) so the flee gate fires only when counter==0; in 1.09d the +0x1c counter is never incremented so the gate runs every...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI ThornHulk (BrambleHulk, Spikefist, ThornedHulk and more): D2R's AI functions `0x5b5880` (init/think/next) instead of 1.09d's `0x8ead0` | not yet | differs: D2R special attack (P4 roll) is gated by cooldown ctr +0x48=3, starts attacking at once, count=aip6 (1.09d: const 5, idles 1 frame first), plus anim-speed tweak;...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Vampire (Banished, BloodLord, DarkLord and more): D2R's AI functions `0x5b7590` (init/think/next) instead of 1.09d's `0x91830` | not yet | differs: D2R adds cast branches on aip5 bits 2/4 (skills 1c6/1c8) with 11-frame cooldown ctr +0x4c; 1.09d has a rand-weighted decision (Ordinal_10342/10057/10001 check,...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI BatDemon (BloodDiver, DarkFamiliar, DesertWing and more): D2R's AI functions `0x5ac1f0/0x5ac640` (init/think/next) instead of 1.09d's `0x98520/0x984b0` | not yet | differs: think differs: D2R scales stat 0x4a by aip5/8 on entering state 1, states 2/3 cast skill (7df0 mode 0xf/0xc) gated by aip1/aip2 and counter +0x48; 1.09d fixed rand...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Fetish (Fetish, Flayer, RatMan and more): D2R's AI functions `0x5aec30` (init/think/next) instead of 1.09d's `0x92740` | not yet | differs: D2R state machine uses aip1/aip2 idles, counter +0x48 vs aip3 and dist>aip4 to cast skill (mode 0xe); 1.09d uses fixed counts (>=5, dist>0x21), rand<0x14 approach and...; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI NpcOutOfTown (DeckardCain, Drehya): D2R's AI functions `0x5c0db0` (init/think/next) instead of 1.09d's `0x99a50` | not yet | not compared to a verdict (unresolved): Same tree: 0x20f flag, early-out helper, no-target idle 0x28, state ctr [5]<2 approach (max 6), state1 helper else state2, [5]>=2 mode 0xc walk-in Unresolved: the...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI Npc (Act 5 Townguard, Akara, Atma and more): D2R's AI functions `0x5c1e80` (init/think/next) instead of 1.09d's `0x98c90` | not yet | not compared to a verdict (unresolved): D2R first helper 5c5100 = 1.09d home-position block (idle 0x14); class switch 0xc9/0xfe/0xff/0x109/0x200 identical (dist<4 mode 8, <3, home x+9, idle 0x28/0x14/0x32),...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI CorruptArcher (BlackArcher, DarkArcher, DarkRanger and more): D2R's AI functions `0x5ad600` (init/think/next) instead of 1.09d's `0x95a90` | not yet | differs: D2R adds skill rolls (sk2 1c6 via aip6, sk3 1c8 via aip7) and sk1 fallback before melee; 1.09d has only melee/charge/retreat branches and a P4+10*x weighted charge; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI CorruptLancer (BlackLancer, DarkLancer, DarkSpearwoman and more): D2R's AI functions `0x5ad9e0` (init/think/next) instead of 1.09d's `0x96150` | not yet | differs: D2R adds sk1/sk2/sk3 rolls (1c4/1c6/1c8 via aip6/aip7/aip8) and state +0x44; 1.09d uses different charge logic (dist>0xf charge) and a single melee-vs-idle roll; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI MaggotLarva (DevourerYoung, GiantLampreyYoung, RockWormYoung and more): D2R's AI functions `0x5b1b50` (init/think/next) instead of 1.09d's `0x94710` | not yet | differs: D2R adds state +0x44: after an attack (P1) the next tick is forced to idle P2; 1.09d attacks on every successful roll. Movement branch same (P3 approach else idle P4); build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI PinHead (Blunderbore, Gorbelly, Mauler and more): D2R's AI functions `0x5b2b10` (init/think/next) instead of 1.09d's `0x943e0` | not yet | differs: D2R adds attack/idle state toggle and skill1/skill2 rolls (aip5/aip6), no distance term; 1.09d idles when rand>=P1+10*x, then rand<P5 spell (mode 0xe) else melee 4; build ticket [#100](https://github.com/synpoox/resurrected-09/issues/100) |
| Monster AI Towner (Dummy, dummy): D2R's AI functions `0x5c4650` (init/think/next) instead of 1.09d's `0x99690` | not yet | not compared to a verdict (unresolved): Same: home-position block (idle 0x14), then two generic NPC helpers, else idle 0xc Unresolved: the hostility and target helpers behind it differ in shape (1.09d...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI FoulCrowNest (BlackVultureNest, BloodHawkNest, CloudStalkerNest and more): D2R's AI functions `0x5b28e0/0x5add80` (init/think/next) instead of 1.09d's `0x983c0/0x97aa0` | not yet | differs: init same. think: far (>=0x15) idle 0x14 in 1.09d vs 0x19 in D2R; spawn failure idle 0x14 vs 0x14+rand(10) in D2R; spawn class 0xce, count limit and interval same...; build ticket [#104](https://github.com/synpoox/resurrected-09/issues/104) |
| Monster AI Duriel (Duriel): D2R's AI functions `0x5adfc0` (init/think/next) instead of 1.09d's `0x97d90` | not yet | differs: D2R close range rolls sk3(aip2) then sk2(aip3) then melee 5/4 by aip4; 1.09d close range is one roll: <33 melee (half 4/5), else single spell; D2R has extra second...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI Sarcophagus (MummyGenerator): D2R's AI functions `0x5b28e0/0x5b38a0` (init/think/next) instead of 1.09d's `0x983c0/0x982e0` | not yet | differs: init same. 1.09d dist>0x19 idle 0x14, count>0x10, interval 0x7c hard-coded, idle rand+0x14; D2R dist>=0x1a idle 0x19, count>aip3, interval aip1, idle rand(10)+0x14;...; build ticket [#104](https://github.com/synpoox/resurrected-09/issues/104) |
| Monster AI ElementalBeast (unused): D2R's AI functions `0x5ae270` (init/think/next) instead of 1.09d's `0x976f0` | not yet | differs: D2R state0 also triggers on LOS (597450) not only dist<aip2; D2R close-range state1 uses mode 8 (1.09d mode 4 melee) and 48b720; idle/approach split uses 8320(8) vs...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI ZakarumZealot (Faithful, Zakarumite, Zealot): D2R's AI functions `0x5ba2f0` (init/think/next) instead of 1.09d's `0x91d80` | not yet | differs: Tail: 1.09d charge roll is rand<P4+10*x (x from 6fc59e30), D2R rand<aip4 only; D2R adds extra gate (143e2b5c8==2, 1403af200) on the player-state-0x15 branch; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI ZakarumPriest (Cantor, Heirophant, Sexton): D2R's AI functions `0x5b9cc0` (init/think/next) instead of 1.09d's `0x92070` | not yet | differs: D2R adds skills 1c4/1c6/1c8/1ca with cooldown counters +0x44/+0x48/+0x4c and target search (596340); 1.09d casts class 0xb8 spell with +0x14 timer and P1/P2/P3 rolls; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI Mephisto (Mephisto): D2R's AI functions `0x5b1ca0` (init/think/next) instead of 1.09d's `0x9adf0` | not yet | not compared to a verdict (unresolved): 1.09d uses a 5-entry jump table (6fccb190) whose state bodies are not in decompile or function disasm; D2R shows an 8-skill roulette with cooldown +0x48 that cannot...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI Diablo (Diablo, unused): D2R's AI functions `0x5c8d40/0x5a8f00` (init/think/next) instead of 1.09d's `0x9b260/0x9b1b0/0x9a0d0` | not yet | differs: Weighted action table and next() equivalent, but D2R adds a pre-switch cast of skill 1d2 (when action != 5) and per-case skill ids; baseid 143 uses stub 9a0d0 (idle...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI FrogDemon (Bog Creature, Slime Prince, Swamp Dweller): D2R's AI functions `0x5afb80/0x5b0020` (init/think/next) instead of 1.09d's `0x91550/0x91480` | not yet | differs: Melee roll: 1.09d cumulative P1,P1+20,+25,+30 over (A1,A2,dbb0(3),approach), idle 0x19; D2R independent aip2/aip1/aip3 rolls (A2,A1,idle aip6 else 7f70(3)); D2R adds...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI Summoner (Summoner): D2R's AI functions `0x5b4d50` (init/think/next) instead of 1.09d's `0x94950` | not yet | differs: D2R picks among sk1-sk5 (1c4-1cc) with cooldowns 0x48/0x4c and aip dist ranges; 1.09d does state++ counter, rand-driven global toggle (_DAT_6fd2c6e8) and fixed mode 7...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI Izual (izual): D2R's AI functions `0x5b0cb0` (init/think/next) instead of 1.09d's `0x9cc40` | not yet | differs: D2R adds cooldown counters (+0x48/+0x4c) and skill1 casts via 4a7bc0 using P3/P5/P6; branch order and approach/idle fallbacks differ from 1.09d (approach if rand<P2,...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI Tentacle (RiverStalkerLimb, StygianWatcherLimb, WaterWatcherLimb): D2R's AI functions `0x5b51c0` (init/think/next) instead of 1.09d's `0x92e40` | not yet | differs: State 1: 1.09d casts skill2 when near (flag!=0 or dist<12) unless class 0xe (then 5%); D2R casts unconditionally when near (flag!=0 or dist<P6) and rolls 5% only when...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI TentacleHead (RiverStalkerHead, StygianWatcherHead, WaterWatcherHead): D2R's AI functions `0x5b55b0` (init/think/next) instead of 1.09d's `0x930c0` | not yet | differs: 1.09d state 1 with flag==0 casts only on rand<0x4b (75%); D2R always casts when dist<P6. Target-find call (6fcd5880) is at the top in 1.09d but at the end in D2R;...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI GoodNpcRanged (RogueScout): D2R's AI functions `0x5be000` (init/think/next) instead of 1.09d's `0x99d40` | not yet | differs: 1.09d has a class 0x10f special case (FUN_6fceebb0(0xca,0x78) plus turn-act); D2R attacks with skill or mode chosen from P2/P3 (14034fba0 gate) and has no class...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI Hireable (Act 5 Hireling 1hs, Act 5 Hireling 2hs, Dummy and more): D2R's AI functions `0x5beac0/0x5af320` (init/think/next) instead of 1.09d's `0x90490/0x92c30` | not yet | differs: Structure matches but default follow thresholds differ: 1.09d defaults 0x14/10 (value 0xb..0x13 kept), D2R defaults 0x18/0x10 (value 0x11..0x13 kept). Pre-idle call...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI SkeletonMage (BaalColdMage, BoneMage, BurningDeadMage and more): D2R's AI functions `0x5b46b0` (init/think/next) instead of 1.09d's `0x98740` | not yet | differs: Core branches map (consts 9/10/30/6/25 to params) but D2R re-rolls ranged approach (dist>P2 and rand<P3, toward primary target) in the fallback, also with no target;...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI FetishShaman (FetishShaman, FlayerShaman, RatManShaman and more): D2R's AI functions `0x5aefb0/0x5af320` (init/think/next) instead of 1.09d's `0x92c80/0x92c30` | not yet | not compared to a verdict (unresolved): Summon/buff skeleton matches and next fn (5af320 vs 92c30) matches, but D2R has two target-search paths (14034c260 choosing 596340 or 5ac920) vs one in 1.09d...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI NecroPet (Bear, BloodGolem, ClayGolem and more): D2R's AI functions `0x5c1400` (init/think/next) instead of 1.09d's `0x8f6c0/0x93620/0x98740` | not yet | differs: D2R uses one wrapper (5c1400) dispatching to 5c1080 or 5c1b20 on +0x44; 1.09d has three separate functions per baseid (8f6c0 golems/wolf, 93620 baseid 164, 98740...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI VileMother (FleshSpawner, Grotesque, StygianHag): D2R's AI functions `0x5b7ea0` (init/think/next) instead of 1.09d's `0x9d030` | not yet | differs: D2R summon gate is count<P1 plus rand>=P3 and range tests with spawn-class lookup; 1.09d uses count<16, nearby<5, rand<35. D2R flag==0 branch adds idle 15 when...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI FingerMage (Groper, StormCaster, Strangler): D2R's AI functions `0x5af7e0` (init/think/next) instead of 1.09d's `0x9a730` | not yet | differs: D2R adds a skill1 cast (P2) in the flag branch and a far-distance idle 15 (dist>=P7); 1.09d uses plain dist>5 approach. Counter cap 5 vs P6.; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI Regurgitator (CorpseSpitter, Corpulent, MawFiend): D2R's AI functions `0x5b3040` (init/think/next) instead of 1.09d's `0x9a9a0` | not yet | differs: 1.09d starts corpse search only in state 0 with rand<20 or via state 1 (rand<P5); D2R searches every tick and rolls rand<P2 if dist<9 else rand<P5. State 3 casts...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI AbyssKnight (AbyssKnight): D2R's AI functions `0x5b6df0` (init/think/next) instead of 1.09d's `0x8e460` | not yet | differs: 1.09d is a cast-then-move alternating state machine in +0x14; D2R uses a cooldown counter (P6 set when dist<P5) and adds idle 15 at dist>=P8; cast gating differs.; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI OblivionKnight (OblivionKnight): D2R's AI functions `0x5b7120` (init/think/next) instead of 1.09d's `0x8e610` | not yet | not compared to a verdict (unresolved): Skeleton similar but D2R is reorganised around skills and cooldowns; decompile-lost args (uStack_4, FUN_6fcbdc20 mode-9 args, cooldown 500 vs P3) block a decision.; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI EvilHole (Dummy): D2R's AI functions `0x5ae410` (init/think/next) instead of 1.09d's `0x9a590/0x9a5b0` | not yet | differs: Open threshold dist<=10 in 1.09d but dist<=5 in D2R; D2R spawn sets extra flags and for class 0x2c7 states 0xb8/0xca. Init lazy in D2R (+0x44=P2+frame, +0x48=P1) vs...; build ticket [#104](https://github.com/synpoox/resurrected-09/issues/104) |
| Monster AI Trap-RightArrow (a trap): D2R's AI functions `0x5b5f60` (init/think/next) instead of 1.09d's `0x9c7e0` | not yet | differs: 1.09d special cast (pick==1) sets own cooldown +0x1c=frame+200 (verified by disassembly; gate is +0x1c, normal 30); D2R sets +0x4c=P4+frame but gates only on +0x44,...; build ticket [#105](https://github.com/synpoox/resurrected-09/issues/105) |
| Monster AI Trap-LeftArrow (a trap): D2R's AI functions `0x5b5b40` (init/think/next) instead of 1.09d's `0x9c930` | not yet | differs: Same as RightArrow: 1.09d special cast sets cooldown +0x1c=frame+200 (gate field); D2R writes +0x4c=P4+frame but only +0x44 is gated, so special lockout is lost....; build ticket [#105](https://github.com/synpoox/resurrected-09/issues/105) |
| Monster AI Trap-Poison (a trap): D2R's AI functions `0x5b5e50` (init/think/next) instead of 1.09d's `0x9c660` | not yet | differs: 1.09d when dist>19 sets mode 0 then idles 0x28 which resets mode to 1 (trap survives); D2R only sets mode 0 (death). Skill-based fire in D2R vs mode 4 turn-act.; build ticket [#105](https://github.com/synpoox/resurrected-09/issues/105) |
| Monster AI JarJar (Kaelan): D2R's AI functions `0x5c0240` (init/think/next) instead of 1.09d's `0x997e0` | not yet | not compared to a verdict (unresolved): Skeleton matches (anchor init, follow logic, rand 1000 constants, range 3..0x17) but hostility/group test differs: 1.09d 2a950 list-contains + 5a930 + 3fbd0 vs D2R...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI InvisoSpawner (Dummy): D2R's AI functions `0x5c00d0` (init/think/next) instead of 1.09d's `0x9cd90/0x9cdb0` | not yet | differs: D2R has no init so timer starts 0 and first spawn is immediate; 1.09d init sets +0x14=frame and waits 0x7c frames. Idle 15 vs 10. Consts 4->P1, 5->P2, 0x7c->P3.; build ticket [#104](https://github.com/synpoox/resurrected-09/issues/104) |
| Monster AI MosquitoNest (BloodHookNest, BloodWingNest, FeederNest and more): D2R's AI functions `0x5c0ba0` (init/think/next) instead of 1.09d's `0x983c0/0x983e0` | not yet | differs: Same first-spawn timing issue (1.09d init timer=frame then waits P1); idle 25 vs 20; D2R requires skill1>=0 and 5a7b70 check. Consts 0x10->P1, 0x1a->P2.; build ticket [#104](https://github.com/synpoox/resurrected-09/issues/104) |
| Monster AI BoneWall (Dummy): D2R's AI functions `0x5bbdf0/0x5bbdb0` (init/think/next) instead of 1.09d's `0x9c360/0x9c380` | not yet | differs: Idle 15 vs 10; lifetime from Ordinal_10991(0x4e) in 1.09d vs skill1 data field +0x1bc in D2R; D2R sets no timer if skill1<=0 so the wall dies immediately.; build ticket [#104](https://github.com/synpoox/resurrected-09/issues/104) |
| Monster AI HighPriest (Council Member): D2R's AI functions `0x5be300` (init/think/next) instead of 1.09d's `0x92430` | not yet | differs: D2R adds skill casts with cooldowns for skills 0x1c4/0x1c6, a minion/skill-count gate and initial +0x44 state; 1.09d is a +0x14 state machine with a +0x18<5 counter.; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI Megademon (Balrog, PitLord, VenomLord): D2R's AI functions `0x5c04f0` (init/think/next) instead of 1.09d's `0x94330` | not yet | differs: D2R adds a skill cast with cooldown (skill1 0x1c4, +0x44 timer) and a 3-way melee choice (aip2/aip3/aip5 incl. 4a7f70 mode 3) absent in 1.09d (approach 80%, P1 attack...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI Trap-Nova (a trap): D2R's AI functions `0x5b5e50` (init/think/next) instead of 1.09d's `0x9c720` | not yet | differs: D2R trap fires up to aip2 casts with idle aip3 between and range aip1; 1.09d casts exactly once (state flag), kills self if dist>19 or no target (then idle 40), no...; build ticket [#105](https://github.com/synpoox/resurrected-09/issues/105) |
| Monster AI ArcaneTower (LightningSpire): D2R's AI functions `0x5bb240` (init/think/next) instead of 1.09d's `0x97650` | not yet | differs: 1.09d alternates mode 0xe cast (+idle P5) and mode 4 with fixed 150-frame idle between; D2R uses skill 0x1c4 with burst counter aip1, cooldowns aip2/aip3/aip4/aip6...; build ticket [#105](https://github.com/synpoox/resurrected-09/issues/105) |
| Monster AI DesertTurret (FireTower, Turret): D2R's AI functions `0x5bc550` (init/think/next) instead of 1.09d's `0x9a0d0/0x97410` | not yet | differs: FireTower(153): 1.09d stub 0x9a0d0 (idle 200), D2R full turret think. Turret(173): 1.09d mode 0xe skill 0xcb with aim rotation; D2R adds burst counts, cooldowns,...; build ticket [#105](https://github.com/synpoox/resurrected-09/issues/105) |
| Monster AI PantherJavelin (HellSlinger, NightSlinger, Slinger and more): D2R's AI functions `0x5c2800` (init/think/next) instead of 1.09d's `0x93b70` | not yet | differs: D2R drops the melee-contact flag from the flee test ((contact//dist<8) in 1.09d, dist<8 only in D2R) and the idle P5 after flee; thresholds 12/30 hard-coded vs...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI FetishBlowgun (Fetish, Flayer, RatMan and more): D2R's AI functions `0x5bd510` (init/think/next) instead of 1.09d's `0x92970` | not yet | differs: 1.09d resets state and idles 10 when no target; D2R has no such branch. Also dist 20 fixed vs aip1, and flee helper args differ (8d750 vs 4a7df0 with 0xe). Otherwise...; build ticket [#101](https://github.com/synpoox/resurrected-09/issues/101) |
| Monster AI AssassinSentry (Charged Bolt Sentry, Inferno Sentry, Lightning Sentry and more): D2R's AI functions `0x5d10f0/0x5cd370` (init/think/next) instead of 1.09d's `0x9d2f0/0x9d390/0x9d2f0/0x9d390` | not yet | differs: 1.09d: per-class skill table (0x19a..0x1a0), state 0xc cleared only for class 0x19f; D2R: monstats skill, shared 1405d1110 removes on owner gone/dead, state 0xc...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI BladeCreeper (Blade Creeper): D2R's AI functions `0x5c7c70/0x5c7900` (init/think/next) instead of 1.09d's `0x9d5c0/0x9d620` | not yet | differs: 1.09d init applies state 0xc via skill 0x101 and think spawns via 0x188 once; D2R init only sets timers, spawn gated by global count (0x1128) vs skill field 0x68,...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI DeathSentry (Death Sentry): D2R's AI functions `0x5d10f0/0x5c8a80` (init/think/next) instead of 1.09d's `0x9d2f0/0x9d860` | not yet | differs: 1.09d hard-codes skill 0x138 with shot counter reaching 0 -> remove; D2R uses monstats skills and shared 1405d1110 (also removes on owner gone/dead). Corpse-first...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI ShadowWarrior (Shadow Warrior): D2R's AI functions `0x5cf3b0/0x5ceea0` (init/think/next) instead of 1.09d's `0x9da70` | not yet | differs: 1.09d hard-coded per-skill state checks (0x115/0x10b/0x102/0x116 vs states 0x9e/0x9f/0x9d/0x1f); D2R picks owner skills with level-weighted chance (aip3, +0x4c) and...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI ShadowMaster (Shadow Master): D2R's AI functions `0x5cec80/0x5cd740` (init/think/next) instead of 1.09d's `0x9e130` | not yet | differs: 1.09d builds the 16-skill list inline on first think (flag 0x1c) with hard-coded self-buff rolls (rand<5..8 vs states 0x9e/0x9f/0x9d/0x1f); D2R init copies all owner...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI Raven (Druid Hawk): D2R's AI functions `0x5ccf80/0x5cca50` (init/think/next) instead of 1.09d's `0x9f940/0x9f980` | not yet | differs: Init matches. Think: D2R adds owner's remembered target (0x1d8/0x1dc) pick and follow-speed scaling (0x68/0x6a); 1.09d uses find-enemy helper only. P1-P5 shift to aip...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI DruidWolf (Druid Fenris, Druid Spirit Wolf): D2R's AI functions `0x5ca610` (init/think/next) instead of 1.09d's `0x9fd00` | not yet | differs: Both dispatch class 0x1a4 to a wolf function else generic pet AI. Generic pet: no owner -> 1.09d walks to last owner pos, D2R casts skill2 (0x1c6) then walks; D2R...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI CycleOfLife (Druid Cycle of Life, Vine Creature): D2R's AI functions `0x5d0880/0x5c83c0` (init/think/next) instead of 1.09d's `0x9f530/0x9f720` | not yet | not compared to a verdict (unresolved): 1.09d picks HP vs mana by class 0x1aa/0x1ab with skill 0x133; D2R is skill-flag driven. Target search differs (1.09d 0xb1c10 vs D2R 0x584ce0, radius clamp 5..50);...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI DruidBear (Druid Bear): D2R's AI functions `0x5c95d0` (init/think/next) instead of 1.09d's `0xa04e0` | not yet | differs: With no target the idle-vs-leash cutoff is dist<=10 in 1.09d but dist<0x11 (<=16) in D2R. Skill 0x61 hard-coded in 1.09d; thresholds 0x32/0x1c/0x12 and helper cases...; build ticket [#106](https://github.com/synpoox/resurrected-09/issues/106) |
| Monster AI SiegeTower (Barricade Tower): D2R's AI functions `0x5c34c0` (init/think/next) instead of 1.09d's `0xa0b90` | not yet | differs: 1.09d skips the target search when ai[+0x10]>=0x14 and filters candidates at <=0x19 (cb 0xa0ae0); D2R has no counter gate and its callback 0x5bd870 uses...; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI ReanimatedHorde (DefiledWarrior, ProwlingDead, ReanimatedHorde and more): D2R's AI functions `0x5c2f50` (init/think/next) instead of 1.09d's `0xa1490` | not yet | differs: 1.09d casts skill 0x6b when 2<dist<10 with rand<P4; D2R casts when 5<dist<aip3 with rand<aip4 and has extra approach/circle/idle branches using aip5-aip7.; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI SiegeBeast (BloodBringer, CrushBiest, DeamonSteed and more): D2R's AI functions `0x5c31a0` (init/think/next) instead of 1.09d's `0xa0900` | not yet | differs: 1.09d tests Ordinal_10562==2, casts skill 0x12d mode 5 behind a cooldown and approaches with mode 0xc; D2R is skill-data driven, idles on aip3 when the flag is set...; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI Minion (FireBoar, GreaterHellSpawn, GreaterIceSpawn and more): D2R's AI functions `0x5c0820` (init/think/next) instead of 1.09d's `0xa15a0` | not yet | differs: 1.09d always attacks with mode 4 (its rand(1) is always 0; the mode 5 call is dead code); D2R takes mode 5 with probability aip2 percent (rand%100<aip2), else mode 4....; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI SuicideMinion (BerserkSlayer, ConsumedFireBoar, ConsumedIceBoar and more): D2R's AI functions `0x5c4000` (init/think/next) instead of 1.09d's `0x8e250/0xa1710` | not yet | differs: 1.09d fires when timer<=frame, D2R when timer<frame. With timer set, not expired and flag 0, 1.09d may approach (rand<P3) while D2R always idles on aip2....; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI Succubus (Blood Temptress, Hell Temptress, StygianHarlot and more): D2R's AI functions `0x5c3c60` (init/think/next) instead of 1.09d's `0xa1d20` | not yet | differs: 1.09d uses one hard-coded skill via 0xbdc20 (mode 9, table index 6 or 7 by HP vs mana, idle 0xf); D2R has four or five data-driven skill slots (+0x1c4..0x1cc) with...; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI SuccubusWitch (Blood Witch, Dominus, Hell Witch and more): D2R's AI functions `0x5c36d0` (init/think/next) instead of 1.09d's `0xa1e40` | not yet | differs: 1.09d picks the skill index by caster HP thresholds 0x50/0x42 and has an extra wander branch; D2R has several data-driven skills, an rand<50 branch via 0x4a7f70 and a...; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI Overseer (BloodBoss, HellWhip, Lasher and more): D2R's AI functions `0x5c2290` (init/think/next) instead of 1.09d's `0xa17c0` | not yet | differs: 1.09d hard-codes skills 0x122/0x123/0x127 and, with the flag set, always melees 50/50 between modes 4 and 5; D2R melees only with probability aip6 with a nested aip7...; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI MinionSpawner (MinionIce/fireBoarSpawner, MinionSlayerSpawner, MinionSpawner and more): D2R's AI functions `0x5b28e0/0x5c0a70` (init/think/next) instead of 1.09d's `0x983c0/0xa1b60` | not yet | differs: Init matches (0x14->0x44, 0x18->0x48). 1.09d hard-codes cap ai[4]>0x14 and count<0x19 and spawns with skill 0x12e; D2R uses aip4/aip2/aip3 and returns without idling...; build ticket [#104](https://github.com/synpoox/resurrected-09/issues/104) |
| Monster AI Imp (Imp1, Imp2, Imp3 and more): D2R's AI functions `0x5c00c0/0x5bf950` (init/think/next) instead of 1.09d's `0xa1170/0xa1180` | not yet | differs: Init matches (writes -1). After the 33% circle roll 1.09d always wanders (0xbd8d0); D2R wanders only 20% and otherwise idles 10, and adds branches for the +0x1ca and...; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI Catapult (CatapultE, CatapultS, CatapultSiege and more): D2R's AI functions `0x5bbe50` (init/think/next) instead of 1.09d's `0xa2000` | not yet | differs: Idle after the failed attack roll is 10 frames in 1.09d but 0xf (15) in D2R; the attack roll uses P1/aip1 in both.; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI FrozenHorror (Frozen Horror1, Frozen Horror2, Frozen Horror3 and more): D2R's AI functions `0x5bd9d0` (init/think/next) instead of 1.09d's `0xa2050` | not yet | differs: 1.09d tries the attack first (rand<P1) then skill 0xe6 mode 0xe and can still approach with the flag set; D2R tries the skill first and has no approach when the flag...; build ticket [#107](https://github.com/synpoox/resurrected-09/issues/107) |
| Monster AI Nihlathak (Nihlathak): D2R's AI functions `0x78d20/0x5cc240/0x5af320` (init/think/next) instead of 1.09d's `0x8e250/0xa27b0/0x92c30` | not yet | differs: Branch order and skills match (0x4a, 0x127, 0xe6, 0x12e, rand<0x3c). Target pick differs: 1.09d callback 0xa1af0 takes the first class-0x1c5 target within radius...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI Ancient (Ancient Barbarian 1, Ancient Barbarian 2, Ancient Barbarian 3): D2R's AI functions `0x5c5f60` (init/think/next) instead of 1.09d's `0xa2b20` | not yet | differs: Madawc: D2R 0x5c6220 checks Shout's target aura on his target, 1.09d 0xa2b20 checks only himself. Talic and Korlic match (class 0x21c/0x21e dispatch; whirlwind 0x97,...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI BaalThrone (Baal Throne): D2R's AI functions `0x78d20/0x5c7070` (init/think/next) instead of 1.09d's `0x8e250/0xa30c0` | not yet | differs: Wave logic matches (counter, 0xfa and 100 frame timers, search radius 0x40). 1.09d sends a 0x22f notify on the wave where the counter is 4 (FUN_6fcb4310); D2R does...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI BaalCrab (Baal Crab): D2R's AI functions `0x5a8b80/0x5a8f00` (init/think/next) instead of 1.09d's `0x8af40/0x8ae90` | not yet | differs: Shared weighted-random action chooser differs: D2R 0x5a95e0 adds a dist>100 term (weight 0x3c) and uses data tables, 1.09d 0x8b560 only has the dist>0x4b term and...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI PutridDefiler (Putrid Defiler1, Putrid Defiler2, Putrid Defiler3 and more): D2R's AI functions `0x5cc900` (init/think/next) instead of 1.09d's `0xa3710` | not yet | differs: D2R gates the target search behind FUN_14034c260 (player with state 0xcf) which 1.09d lacks. Otherwise the same: search radius 0x19, skill 0x12c mode 8 when the...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI BaalToStairs (Baal Crab to Stairs): D2R's AI functions `0x5c7580` (init/think/next) instead of 1.09d's `0xa3330` | not yet | differs: Same radius 0x19 search and dist<P1 exit sequence. D2R also schedules a delayed event on the target (0x14048b720 at frame+1+(x>>8)) when the target is a player; 1.09d...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |
| Monster AI BaalCrabClone (Baal Crab Clone): D2R's AI functions `0x5a8cf0/0x5a8f00` (init/think/next) instead of 1.09d's `0x8c170/0x8ae90` | not yet | differs: Same wrapper (owner dead -> leash, mode remap 7/9/0xe/0xf -> 2, no-target idle 0xf) but it uses the same chooser that differs: D2R 0x5a95e0 adds a dist>100 weight...; build ticket [#102](https://github.com/synpoox/resurrected-09/issues/102) |

## Tables

From the 1.09d to 1.13c-shaped conversion ([#55](https://github.com/synpoox/resurrected-09/issues/55), `merge/column_map.py`).

| Deviation | Status | Why |
|---|---|---|
| Weapon restrictions of skills: D2R's `itypea`/`itypeb` stay instead of 1.09d's `skills.itemclass1-6` | not yet | 1.09d names weapon classes (`bow`, `1hs`, `!bw`); 1.10 rewrote each skill's restriction as item types, so no value table converts them |
| Monster skill sequences: `monstats.Sk1mode-Sk5mode` take the 1.13c sequence most often paired with each 1.09d `Skill1Seq-Skill5Seq` number | not yet | the numbers index a table built into 1.09d's code; the pairing disagrees for some numbers (0, 1, 20, 30, 51: the most common pair holds for 43-89% of their rows). The exact numbers ride in `*Skill1Seq 1.09d`-`*Skill5Seq 1.09d`; reading 1.09d's table in Ghidra would complete it |
| Item property functions: 1.09d binds each `properties` code to a function in its code (the `ModFuncOffset` comment column, which the loader never reads); D2R's `func1-7`/`stat1-7` for the code stay | not yet | not compared. 1.09d gives each tier its own function (`swing1-3`: `FASTATTACKRATE`/`FASTERATTACKRATE`/`FASTESTATTACKRATE`, likewise `cast`, `block`, `balance`, `move`); 1.13c gives all three func 8 on one stat (`item_fasterattackrate`...). Comparing 1.09d's property functions in Ghidra would settle it |
