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

## Tables

From the 1.09d to 1.13c-shaped conversion ([#55](https://github.com/synpoox/resurrected-09/issues/55), `merge/column_map.py`).

| Deviation | Status | Why |
|---|---|---|
| Weapon restrictions of skills: D2R's `itypea`/`itypeb` stay instead of 1.09d's `skills.itemclass1-6` | not yet | 1.09d names weapon classes (`bow`, `1hs`, `!bw`); 1.10 rewrote each skill's restriction as item types, so no value table converts them |
| Monster skill sequences: `monstats.Sk1mode-Sk5mode` take the 1.13c sequence most often paired with each 1.09d `Skill1Seq-Skill5Seq` number | not yet | the numbers index a table built into 1.09d's code; the pairing disagrees for some numbers (0, 1, 20, 30, 51: the most common pair holds for 43-89% of their rows). The exact numbers ride in `*Skill1Seq 1.09d`-`*Skill5Seq 1.09d`; reading 1.09d's table in Ghidra would complete it |
| Item property functions: 1.09d binds each `properties` code to a function in its code (the `ModFuncOffset` comment column, which the loader never reads); D2R's `func1-7`/`stat1-7` for the code stay | not yet | not compared. 1.09d gives each tier its own function (`swing1-3`: `FASTATTACKRATE`/`FASTERATTACKRATE`/`FASTESTATTACKRATE`, likewise `cast`, `block`, `balance`, `move`); 1.13c gives all three func 8 on one stat (`item_fasterattackrate`...). Comparing 1.09d's property functions in Ghidra would settle it |
| Token of Absolution, the four essences and their cube recipe stay enabled; the essences drop from the Andariel, Duriel, Mephisto, Diablo and Baal Hell treasure classes again (first free Item slot, D2R's `Prob` on 1.09d's lighter treasure class, so the odds are higher than in D2R: Duriel (H) 7 in 74 instead of 7 in 181, Mephisto, Diablo and Baal (H) 3 in 83 instead of 3 in 180, about 2 to 2.5 times D2R's) | kept | respec convenience ([D2R conveniences](#d2r-conveniences)). `misc` rows `toa`, `tes`, `ceh`, `bet`, `fed` and the one `cubemain` recipe that makes `toa` are the `kept` lines of [`merge/placeholders-109d.tsv`](../merge/placeholders-109d.tsv) |
| Every D2R row with no 1.09d counterpart (the Warlock rows and all content added after 1.09d) stays as a placeholder row, disabled at its number (`spawnable`, `disabled`, `enabled`, `complete` or the recipe's `enabled`, by table); tables with no such column leave the row as D2R's, which no enabled row reaches | cut | no D2R table row is deleted, so D2R's ids and string keys stay valid. Every row is listed in [`merge/placeholders-109d.tsv`](../merge/placeholders-109d.tsv) (generated by `merge/merge_109d.py`) for the table-diff gate. A treasure class names its items directly and 1.09d drops a named item whatever its `spawnable` says, so every `treasureclassex` Item slot that names a placeholder weapon, armor or misc code (the Terrorize classes, the Ancient Statues, the Pandemonium keys) is blanked with its chance; those are the `cut` lines. 1.09d lists 79 uniques and 63 runewords by name only (Bloodmoon, Authority, Beast...): a blank 1.09d cell overwrites D2R's value, so each ends with no base item or no runes and never drops or completes; those are the `blank` lines. Placeholder levels (Pandemonium, Colossal Summit) keep D2R's row, unreachable because their keys no longer drop |
| Every D2R cube recipe except the Token's is disabled; the 99 recipes of 1.09d are appended | cut | D2R's recipes (RotW, runeword and Terror Zone items, post-1.09d) have no 1.09d counterpart; recipes are not numbered, so appending is safe |
| Both table sets (`excel/` and `excel/base/`) hold the same bytes for every table, merged or not; an unmerged table is D2R's `excel/` one | kept | the sets are clones with the 1.09d tables ([#56](https://github.com/synpoox/resurrected-09/issues/56)); `excel/` is the superset of `base/`, so every base row has its place |
| Presentation tables stay D2R's: `sounds`, `soundenviron`, `automap`, `overlay`, `inventory`, `storepage`, `composit`, `colors`, `plrmode`, `monmode`, `objmode`, `plrtype`, `playerclass`, `hitclass`, `armtype`, `bodylocs`, `elemtypes`, `cubemod`, `properties` | kept | art, sound and UI layout, not gameplay; 1.09d's versions would break D2R's assets and loader |
| D2R tables 1.09d has no counterpart for stay D2R's: `monequip`, `monlvl`, `monpreset`, `monprop`, `monseq`, `monsounds`, `montype`, `monumod`, `pettype`, `skillcalc`, `propertygroups` and the rest of D2R-only files; 1.09d tables D2R lacks (`aiparms`, `arena`, `chartemplate`, `cubetype`, `hiredesc`, `monitempercent`, `monname`, `treasureclass`, `uniquetitle`, `weaponclass`) are left out | not yet | not compared; `monlvl` (monster life and damage by level) needs the percent conversion of [#16](https://github.com/synpoox/resurrected-09/issues/16) |
| Columns D2R has and 1.09d lacks keep D2R's value on a merged row, except those 1.09d hard-coded in code (next rows) | not yet | not audited column by column; the build's validation names the spellings D2R rejects |
| 1.09d has no synergies: `DmgSymPerCalc`, `EDmgSymPerCalc` and `ELenSymPerCalc` are blank on every `skills` and `missiles` row, and every `skill('X'.blvl)` term in any other `skills` or `missiles` cell (the 1.10+ cross-skill bonuses in `calc1-10`, `auralencalc`, `aurastatcalc1-6`, `passivecalc1-14`, `prgcalc1`, `petmax`, `SrvCalc1`...) is replaced by 0, which leaves the skill's own formula (`ln34 + (0*par8)` is `ln34`) | kept | 1.09d rule ([research](https://github.com/synpoox/resurrected-09/blob/research/109d-to-d2r-code-changes/docs/research/109d-to-d2r-code-changes.md)). A skill reading its own level, and the Valkyrie reading the player's Dodge, Avoid, Evade, Critical Strike and Penetrate (`sumsk1-4calc`, `ToHitCalc`: she shares those passives in 1.09d), stay. `.lvl` terms (Skeleton and Golem Mastery) stay: they are masteries, not synergies. 1.09d's `skills.txt` calc columns are not in the source tables, so D2R's formulas are the base and this is a text edit of them; Decoy's term in the Valkyrie's resists is treated as a synergy. `skilldesc` description formulas still show the synergy bonus (display only, not fixed here) |
| Damage bracket 3 fills brackets 4 and 5 in `skills` and `missiles` (`MinLevDam`, `MaxLevDam`, `EMinLev`, `EMaxLev`) | kept | 1.09d has 3 brackets; its boundaries were not read from code (research Gap 3) |
| `experience.ExpRatio` is 1024 on every level row; the `MaxLvl` row keeps D2R's value | kept | 1.09d has no experience penalty from level 70 |
| `monstats.Drain`, `Drain(N)`, `Drain(H)` are 100 for a monster whose 1.09d `CanStealFrom` is 1, else 0 | kept | 1.09d leech rule; its integer division of the percent is code, not data |
| `difficultylevels.GambleRare`, `GambleSet`, `GambleUnique` are 8000, 10, 1 on all three difficulties | kept | 1.09d gamble odds (research Finding 2). `GambleUber` (90) and `GambleUltra` (33) stay D2R's. They are the chances that a gambled base is upgraded to its exceptional or elite version, a separate roll from the quality odds above, so they do reach the game. 1.09d's gamble pool lists normal bases only; I have not confirmed from 1.09d's code whether it upgraded gambled items, so this may let gambling roll exceptional and elite bases |
| `itemratio` `UniqueMin`, `RareMin`, `SetMin`, `MagicMin` are 0 on every row | kept | 1.09d ignores the `*Min` columns |
| `itemstatcost` item events (`itemevent1/2`, `itemeventfunc1/2`) keep D2R's value on every stat a 1.09d row maps onto and are blank on D2R-only stats. 1.09d's split chance-to-cast stats `item_skillonattack1-3`, `item_skillonhit1-3` and `item_skillongethit1-3` collapse onto D2R's `item_skillonattack` (195), `item_skillonhit` (198) and `item_skillongethit` (201), so `att-skill`, `hit-skill` and `gethit-skill` keep their events (Stormrider and the other unique, set, affix and recipe properties that use them; tested) | not yet | 1.09d dispatched crushing blow, open wounds and the rest from code; D2R's event bodies are not checked against 1.09d's. D2R's `item_skillonkill` (196), `item_skillondeath` (197) and `item_skillonlevelup` (199) have no 1.09d row and lose their events; a test fails if an enabled 1.09d row uses a property that reaches one of them |
| Gamble pool: 1.09d's list on D2R's rows, with the four daggers (`bld`, `dgr`, `dir`, `kri`) back in | kept | D2R 3.0 took daggers out of the pool |
| Hireling rows: 1.09d's feed both D2R `Version` 0 and 100 rows; D2R's `HireDesc` strings stay, and Version 100 ids 30 and up (Warlock hireling) stay as D2R's | kept | 1.09d has no description keys D2R knows |
| Source spellings D2R's loader rejects are recoded: monster elemental `El1-3Mode`/`El1-3Type` numbers to codes, `0` to blank in `seqnum`, `ScrollSkill`, `BookSkill`, `EType`, `range` to `rng`, `passive` 2 to 1, `Encode` 5 and a non-0/1 `A2mv` to blank, `*code` item properties to blank, `#REF!` cells to D2R's | kept | found by the build's validation; each recode is exact for the values 1.09d has |
