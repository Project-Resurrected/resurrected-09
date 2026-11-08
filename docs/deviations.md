# Deviation list

Every deviation from 1.09d gameplay, and why (see [GLOSSARY.md](../GLOSSARY.md)). The table-diff gate checks the
merged tables against this list. No table deviation is listed yet; the skill-function rows below are engine deviations.

Each row has a status:

- **kept**: a D2R feature that stays on purpose.
- **cut**: a D2R feature switched off, so the game plays as 1.09d.

## D2R conveniences

Decided on [#18](https://github.com/synpoox/resurrected-09/issues/18). None of the kept ones exists in 1.09d.

| Deviation | Status | Why |
|---|---|---|
| Shared stash, with gold in it: Reign of the Warlock's 5 shared tabs, gold shared across them up to 12.5M | kept | owner's call: it moves items and gold between characters |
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
| Chronicle, if it shows up on Lord of Destruction characters | kept | |
| Terror Zones and their indicators | cut | content 1.09d does not have |
| Heralds, Sunder charms and Colossal Ancients | cut | content 1.09d does not have; off with the Terror Zones (`patches/24-d2r-only-content.json`, [#24](https://github.com/synpoox/resurrected-09/issues/24)) |
| Arrow and bolt stacks of 500 | cut | the 1.09d `misc` table puts the old stack sizes back |
| D2R's built-in Loot Filter and its profiles | cut | the Pyre loot filter ships as a companion plugin instead |

## Skill functions

From [#53](https://github.com/synpoox/resurrected-09/issues/53) ([docs/research/skill-functions.md](research/skill-functions.md)): every skill whose server or client functions differ from 1.09d, or were not compared (unresolved). The owner's call on #53: these skills keep D2R's function as an approximation of 1.09d instead of a port. Missiles are listed in the research file.

| Deviation | Status | Why |
|---|---|---|
| 0 Attack: Common skill code not compared (unresolved) (cltdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 1 Kick: Common skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 2 Throw: Common skill code differs (cltdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 3 Unsummon: Common skill code not compared (unresolved) (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 4 Left Hand Throw: Common skill code differs (cltdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 5 Left Hand Swing: Common skill code not compared (unresolved) (cltdo, cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 8 Inner Sight: Amazon skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 10 Jab: Amazon skill code not compared (unresolved) (cltdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 12 Multiple Shot: Amazon skill code not compared (unresolved) (cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 14 Power Strike: Amazon skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 15 Poison Javelin: Amazon skill code not compared (unresolved) (cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 17 Slow Missiles: Amazon skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 19 Impale: Amazon skill code not compared (unresolved) (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 22 Guided Arrow: Amazon skill code not compared (unresolved) (srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 24 Charged Strike: Amazon skill code not compared (unresolved) (cltdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 25 Plague Javelin: Amazon skill code not compared (unresolved) (cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 30 Fend: Amazon skill code not compared (unresolved) (cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 34 Lightning Strike: Amazon skill code differs (cltdo, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 40 Frozen Armor: Sorceress skill code differs (cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 41 Inferno: Sorceress skill code not compared (unresolved) (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 42 Static Field: Sorceress skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 43 Telekinesis: Sorceress skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 46 Blaze: Sorceress skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 50 Shiver Armor: Sorceress skill code differs (cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 52 Enchant: Sorceress skill code differs (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 56 Meteor: Sorceress skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 57 Thunder Storm: Sorceress skill code not compared (unresolved) (srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 58 Energy Shield: Sorceress skill code differs (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 60 Chilling Armor: Sorceress skill code differs (cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 64 Frozen Orb: Sorceress skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 66 Amplify Damage: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 67 Teeth: Necromancer skill code not compared (unresolved) (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 68 Bone Armor: Necromancer skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 70 Raise Skeleton: Necromancer skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 71 Dim Vision: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 72 Weaken: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 73 Poison Dagger: Necromancer skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 74 Corpse Explosion: Necromancer skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 75 Clay Golem: Necromancer skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 76 Iron Maiden: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 77 Terror: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 78 Bone Wall: Necromancer skill code differs (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 80 Raise Skeletal Mage: Necromancer skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 81 Confuse: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 82 Life Tap: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 83 Poison Explosion: Necromancer skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 84 Bone Spear: Necromancer skill code not compared (unresolved) (cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 85 BloodGolem: Necromancer skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 86 Attract: Necromancer skill code differs (cltdo, cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 87 Decrepify: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 88 Bone Prison: Necromancer skill code not compared (unresolved) (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 90 IronGolem: Necromancer skill code not compared (unresolved) (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 91 Lower Resist: Necromancer skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 94 FireGolem: Necromancer skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 95 Revive: Necromancer skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 96 Sacrifice: Paladin skill code differs (cltdo, cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 97 Smite: Paladin skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 99 Prayer: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 102 Holy Fire: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 103 Thorns: Paladin skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 106 Zeal: Paladin skill code not compared (unresolved) (cltdo, cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 107 Charge: Paladin skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 108 Blessed Aim: Paladin skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 109 Cleansing: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 111 Vengeance: Paladin skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 114 Holy Freeze: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 115 Vigor: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 116 Conversion: Paladin skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 117 Holy Shield: Paladin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 118 Holy Shock: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 119 Sanctuary: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 123 Conviction: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 124 Redemption: Paladin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 126 Bash: Barbarian skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 131 Find Potion: Barbarian skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 132 Leap: Barbarian skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 133 Double Swing: Barbarian skill code not compared (unresolved) (cltdo, cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 137 Taunt: Barbarian skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 138 Shout: Barbarian skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 139 Stun: Barbarian skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 140 Double Throw: Barbarian skill code not compared (unresolved) (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 142 Find Item: Barbarian skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 143 Leap Attack: Barbarian skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 144 Concentrate: Barbarian skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 146 Battle Cry: Barbarian skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 147 Frenzy: Barbarian skill code differs (cltdo, cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 149 Battle Orders: Barbarian skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 150 Grim Ward: Barbarian skill code not compared (unresolved) (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 151 Whirlwind: Barbarian skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 152 Berserk: Barbarian skill code differs (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 154 War Cry: Barbarian skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 155 Battle Command: Barbarian skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 156 Fire Hit: Monster skill code differs (cltdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 159 MaggotEgg: Monster skill code differs (cltdo, cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 161 MagottUp: Monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 162 MagottDown: Monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 163 MagottLay: Monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 164 AndrialSpray: Monster skill code not compared (unresolved) (cltdo, cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 167 Nest: Monster skill code not compared (unresolved) (cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 168 Quick Strike: Monster skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 169 VampireFireball: Monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 170 VampireFirewall: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 171 VampireMeteor: Monster skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 172 GargoyleTrap: Monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 173 SpiderLay: Monster skill code differs (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 177 FetishAura: Monster skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 178 FetishInferno: Monster skill code differs (cltdo, cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 179 ZakarumHeal: Monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 181 Resurrect: Monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 182 Bestow: Monster skill code differs (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 183 MissileSkill1: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 185 PrimeLightning: Monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 187 PrimeBlaze: Monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 188 PrimeFirewall: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 189 PrimeSpike: Monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 191 PrimePoisonball: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 192 PrimePoisonNova: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 193 DiabLight: Monster skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 194 DiabCold: Monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 196 FingerMageSpider: Monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 199 DiabPrison: Monster skill code differs (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 200 PoisonBallTrap: Monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 201 AndyPoisonBolt: Monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 202 HireableMissile: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 204 ArcaneTower: Monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 205 MonBlizzard: Monster skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 207 CursedBallTrapRight: Monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 208 CursedBallTrapLeft: Monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 209 MonFrozenArmor: Monster skill code differs (cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 210 MonBoneArmor: Monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 212 MonCurseCast: Monster skill code not compared (unresolved) (cltdo, cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 213 HellMeteor: Monster skill code differs (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 214 RegurgitatorEat: Monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 215 MonFrenzy: Monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 222 Plague Poppy: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 223 Wearwolf: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 225 Firestorm: Druid skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 226 Oak Sage: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 227 Summon Spirit Wolf: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 228 Wearbear: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 230 Arctic Blast: Druid skill code not compared (unresolved) (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 231 Cycle of Life: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 232 Feral Rage: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 233 Maul: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 234 Eruption: Druid skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 235 Cyclone Armor: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 236 Heart of Wolverine: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 237 Summon Fenris: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 238 Rabies: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 239 Fire Claws: Druid skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 240 Twister: Druid skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 241 Vines: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 242 Hunger: Druid skill code differs (cltdo, cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 244 Volcano: Druid skill code differs (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 245 Tornado: Druid skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 246 Spirit of Barbs: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 248 Fury: Druid skill code not compared (unresolved) (cltdo, cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 249 Armageddon: Druid skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 251 Fire Trauma: Assassin skill code differs (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 253 Psychic Hammer: Assassin skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 254 Tiger Strike: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 255 Dragon Talon: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 259 Fists of Fire: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 260 Dragon Claw: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 261 Charged Bolt Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 262 Wake of Fire Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 265 Cobra Strike: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 266 Blade Fury: Assassin skill code not compared (unresolved) (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 269 Claws of Thunder: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 270 Dragon Tail: Assassin skill code not compared (unresolved) (cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 271 Lightning Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 272 Inferno Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 273 Mind Blast: Assassin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 274 Blades of Ice: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 275 Dragon Flight: Assassin skill code not compared (unresolved) (cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 276 Death Sentry: Assassin skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 277 Blade Shield: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 280 Royal Strike: Assassin skill code not compared (unresolved) (srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 281 Wake Of Destruction Sentry: Expansion monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 282 Imp Inferno: Expansion monster skill code not compared (unresolved) (cltdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 283 Imp Fireball: Expansion monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 284 Baal Taunt: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 285 Baal Corpse Explode: Expansion monster skill code differs (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 286 Baal Monster Spawn: Expansion monster skill code differs (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 287 Catapult Charged Ball: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 288 Catapult Spike Ball: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 289 Suck Blood: Expansion monster skill code not compared (unresolved) (srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 292 Teleport 2: Expansion monster skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 294 Vine Attack: Expansion monster skill code differs (cltdo, cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 295 Overseer Whip: Expansion monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 296 Barbs Aura: Expansion monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 297 Wolverine Aura: Expansion monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 298 Oak Sage Aura: Expansion monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 300 Impregnate: Expansion monster skill code not compared (unresolved) (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 301 Siege Beast Stomp: Expansion monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 302 MinionSpawner: Expansion monster skill code not compared (unresolved) (srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 303 CatapultBlizzard: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 304 CatapultPlague: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 305 CatapultMeteor: Expansion monster skill code differs (cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 307 CorpseCycler: Expansion monster skill code not compared (unresolved) (cltst, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 308 DeathMaul: Expansion monster skill code not compared (unresolved) (cltdo, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 309 Defense Curse: Expansion monster skill code not compared (unresolved) (cltdo, cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 310 Blood Mana: Expansion monster skill code not compared (unresolved) (cltdo, cltst) | kept | approximation: uses the D2R function (owner's call, #53) |
| 311 inferno sentry: Expansion monster skill code differs (cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 312 death sentry: Expansion monster skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 313 sentry lightning: Expansion monster skill code differs (srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 314 fenris rage: Expansion monster skill code not compared (unresolved) (cltdo, cltst, srvdo) | kept | approximation: uses the D2R function (owner's call, #53) |
| 317 Baal Inferno: Expansion monster skill code not compared (unresolved) (cltdo, cltst, srvdo, srvst) | kept | approximation: uses the D2R function (owner's call, #53) |
