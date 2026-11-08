# Deviation list

Every deviation from 1.09d gameplay, and why (see [GLOSSARY.md](../GLOSSARY.md)). The table-diff gate checks the
merged tables against this list. No table deviation is listed yet; the skill-function rows below are engine deviations not yet ported.

Each row has a status:

- **kept**: a D2R feature that stays on purpose.
- **cut**: a D2R feature switched off, so the game plays as 1.09d.
- **not yet**: known to differ from 1.09d, or not yet compared, and still D2R's; a build ticket removes the row.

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

From [#53](https://github.com/synpoox/resurrected-09/issues/53) ([docs/research/skill-functions.md](research/skill-functions.md)): every skill whose server or client functions differ from 1.09d, or are not yet compared. Missiles are listed in the research file.

| Deviation | Status | Why |
|---|---|---|
| 0 Attack: Common skill code not yet compared (unresolved) (cltdo, srvst) | not yet | Common skill-functions ticket |
| 1 Kick: Common skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Common skill-functions ticket |
| 2 Throw: Common skill code differs (cltdo, srvst) | not yet | Common skill-functions ticket |
| 3 Unsummon: Common skill code not yet compared (unresolved) (cltst, srvdo) | not yet | Common skill-functions ticket |
| 4 Left Hand Throw: Common skill code differs (cltdo, srvst) | not yet | Common skill-functions ticket |
| 5 Left Hand Swing: Common skill code not yet compared (unresolved) (cltdo, cltst, srvst) | not yet | Common skill-functions ticket |
| 8 Inner Sight: Amazon skill code not yet compared (unresolved) (srvdo) | not yet | Amazon skill-functions ticket |
| 10 Jab: Amazon skill code not yet compared (unresolved) (cltdo, srvst) | not yet | Amazon skill-functions ticket |
| 12 Multiple Shot: Amazon skill code not yet compared (unresolved) (cltst, srvst) | not yet | Amazon skill-functions ticket |
| 14 Power Strike: Amazon skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Amazon skill-functions ticket |
| 15 Poison Javelin: Amazon skill code not yet compared (unresolved) (cltst) | not yet | Amazon skill-functions ticket |
| 17 Slow Missiles: Amazon skill code not yet compared (unresolved) (srvdo) | not yet | Amazon skill-functions ticket |
| 19 Impale: Amazon skill code not yet compared (unresolved) (cltst, srvdo, srvst) | not yet | Amazon skill-functions ticket |
| 22 Guided Arrow: Amazon skill code not yet compared (unresolved) (srvst) | not yet | Amazon skill-functions ticket |
| 24 Charged Strike: Amazon skill code not yet compared (unresolved) (cltdo, srvst) | not yet | Amazon skill-functions ticket |
| 25 Plague Javelin: Amazon skill code not yet compared (unresolved) (cltst) | not yet | Amazon skill-functions ticket |
| 30 Fend: Amazon skill code not yet compared (unresolved) (cltst, srvst) | not yet | Amazon skill-functions ticket |
| 34 Lightning Strike: Amazon skill code differs (cltdo, srvdo, srvst) | not yet | Amazon skill-functions ticket |
| 40 Frozen Armor: Sorceress skill code differs (cltst) | not yet | Sorceress skill-functions ticket |
| 41 Inferno: Sorceress skill code not yet compared (unresolved) (cltst, srvdo) | not yet | Sorceress skill-functions ticket |
| 42 Static Field: Sorceress skill code not yet compared (unresolved) (srvdo) | not yet | Sorceress skill-functions ticket |
| 43 Telekinesis: Sorceress skill code differs (cltst, srvdo, srvst) | not yet | Sorceress skill-functions ticket |
| 46 Blaze: Sorceress skill code differs (srvdo) | not yet | Sorceress skill-functions ticket |
| 50 Shiver Armor: Sorceress skill code differs (cltst) | not yet | Sorceress skill-functions ticket |
| 52 Enchant: Sorceress skill code differs (cltdo, srvdo) | not yet | Sorceress skill-functions ticket |
| 56 Meteor: Sorceress skill code not yet compared (unresolved) (cltdo) | not yet | Sorceress skill-functions ticket |
| 57 Thunder Storm: Sorceress skill code not yet compared (unresolved) (srvst) | not yet | Sorceress skill-functions ticket |
| 58 Energy Shield: Sorceress skill code differs (cltst, srvdo) | not yet | Sorceress skill-functions ticket |
| 60 Chilling Armor: Sorceress skill code differs (cltst) | not yet | Sorceress skill-functions ticket |
| 64 Frozen Orb: Sorceress skill code differs (srvdo) | not yet | Sorceress skill-functions ticket |
| 66 Amplify Damage: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 67 Teeth: Necromancer skill code not yet compared (unresolved) (cltst, srvdo) | not yet | Necromancer skill-functions ticket |
| 68 Bone Armor: Necromancer skill code not yet compared (unresolved) (srvdo) | not yet | Necromancer skill-functions ticket |
| 70 Raise Skeleton: Necromancer skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Necromancer skill-functions ticket |
| 71 Dim Vision: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 72 Weaken: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 73 Poison Dagger: Necromancer skill code not yet compared (unresolved) (srvdo) | not yet | Necromancer skill-functions ticket |
| 74 Corpse Explosion: Necromancer skill code not yet compared (unresolved) (srvdo) | not yet | Necromancer skill-functions ticket |
| 75 Clay Golem: Necromancer skill code not yet compared (unresolved) (srvdo) | not yet | Necromancer skill-functions ticket |
| 76 Iron Maiden: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 77 Terror: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 78 Bone Wall: Necromancer skill code differs (cltst, srvdo) | not yet | Necromancer skill-functions ticket |
| 80 Raise Skeletal Mage: Necromancer skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Necromancer skill-functions ticket |
| 81 Confuse: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 82 Life Tap: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 83 Poison Explosion: Necromancer skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Necromancer skill-functions ticket |
| 84 Bone Spear: Necromancer skill code not yet compared (unresolved) (cltst) | not yet | Necromancer skill-functions ticket |
| 85 BloodGolem: Necromancer skill code not yet compared (unresolved) (srvdo) | not yet | Necromancer skill-functions ticket |
| 86 Attract: Necromancer skill code differs (cltdo, cltst, srvdo, srvst) | not yet | Necromancer skill-functions ticket |
| 87 Decrepify: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 88 Bone Prison: Necromancer skill code not yet compared (unresolved) (cltst, srvdo) | not yet | Necromancer skill-functions ticket |
| 90 IronGolem: Necromancer skill code not yet compared (unresolved) (cltst, srvdo, srvst) | not yet | Necromancer skill-functions ticket |
| 91 Lower Resist: Necromancer skill code not yet compared (unresolved) (cltdo) | not yet | Necromancer skill-functions ticket |
| 94 FireGolem: Necromancer skill code not yet compared (unresolved) (srvdo) | not yet | Necromancer skill-functions ticket |
| 95 Revive: Necromancer skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Necromancer skill-functions ticket |
| 96 Sacrifice: Paladin skill code differs (cltdo, cltst, srvst) | not yet | Paladin skill-functions ticket |
| 97 Smite: Paladin skill code differs (cltst, srvdo, srvst) | not yet | Paladin skill-functions ticket |
| 99 Prayer: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 102 Holy Fire: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 103 Thorns: Paladin skill code differs (srvdo) | not yet | Paladin skill-functions ticket |
| 106 Zeal: Paladin skill code not yet compared (unresolved) (cltdo, cltst, srvst) | not yet | Paladin skill-functions ticket |
| 107 Charge: Paladin skill code not yet compared (unresolved) (cltdo, cltst, srvdo) | not yet | Paladin skill-functions ticket |
| 108 Blessed Aim: Paladin skill code differs (srvdo) | not yet | Paladin skill-functions ticket |
| 109 Cleansing: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 111 Vengeance: Paladin skill code differs (cltst, srvdo, srvst) | not yet | Paladin skill-functions ticket |
| 114 Holy Freeze: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 115 Vigor: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 116 Conversion: Paladin skill code differs (cltst, srvdo, srvst) | not yet | Paladin skill-functions ticket |
| 117 Holy Shield: Paladin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Paladin skill-functions ticket |
| 118 Holy Shock: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 119 Sanctuary: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 123 Conviction: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 124 Redemption: Paladin skill code not yet compared (unresolved) (srvdo) | not yet | Paladin skill-functions ticket |
| 126 Bash: Barbarian skill code differs (cltst, srvdo, srvst) | not yet | Barbarian skill-functions ticket |
| 131 Find Potion: Barbarian skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Barbarian skill-functions ticket |
| 132 Leap: Barbarian skill code not yet compared (unresolved) (cltdo) | not yet | Barbarian skill-functions ticket |
| 133 Double Swing: Barbarian skill code not yet compared (unresolved) (cltdo, cltst, srvdo, srvst) | not yet | Barbarian skill-functions ticket |
| 137 Taunt: Barbarian skill code not yet compared (unresolved) (srvdo) | not yet | Barbarian skill-functions ticket |
| 138 Shout: Barbarian skill code not yet compared (unresolved) (srvdo) | not yet | Barbarian skill-functions ticket |
| 139 Stun: Barbarian skill code differs (cltst, srvdo, srvst) | not yet | Barbarian skill-functions ticket |
| 140 Double Throw: Barbarian skill code not yet compared (unresolved) (cltst, srvdo) | not yet | Barbarian skill-functions ticket |
| 142 Find Item: Barbarian skill code not yet compared (unresolved) (srvdo) | not yet | Barbarian skill-functions ticket |
| 143 Leap Attack: Barbarian skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Barbarian skill-functions ticket |
| 144 Concentrate: Barbarian skill code differs (cltst, srvdo, srvst) | not yet | Barbarian skill-functions ticket |
| 146 Battle Cry: Barbarian skill code not yet compared (unresolved) (cltdo) | not yet | Barbarian skill-functions ticket |
| 147 Frenzy: Barbarian skill code differs (cltdo, cltst, srvdo, srvst) | not yet | Barbarian skill-functions ticket |
| 149 Battle Orders: Barbarian skill code not yet compared (unresolved) (cltdo) | not yet | Barbarian skill-functions ticket |
| 150 Grim Ward: Barbarian skill code not yet compared (unresolved) (cltst, srvdo, srvst) | not yet | Barbarian skill-functions ticket |
| 151 Whirlwind: Barbarian skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Barbarian skill-functions ticket |
| 152 Berserk: Barbarian skill code differs (cltst, srvdo) | not yet | Barbarian skill-functions ticket |
| 154 War Cry: Barbarian skill code not yet compared (unresolved) (cltdo) | not yet | Barbarian skill-functions ticket |
| 155 Battle Command: Barbarian skill code not yet compared (unresolved) (cltdo) | not yet | Barbarian skill-functions ticket |
| 156 Fire Hit: Monster skill code differs (cltdo, srvst) | not yet | Monster skill-functions ticket |
| 159 MaggotEgg: Monster skill code differs (cltdo, cltst, srvst) | not yet | Monster skill-functions ticket |
| 161 MagottUp: Monster skill code differs (cltst, srvdo, srvst) | not yet | Monster skill-functions ticket |
| 162 MagottDown: Monster skill code not yet compared (unresolved) (srvdo) | not yet | Monster skill-functions ticket |
| 163 MagottLay: Monster skill code not yet compared (unresolved) (srvdo) | not yet | Monster skill-functions ticket |
| 164 AndrialSpray: Monster skill code not yet compared (unresolved) (cltdo, cltst, srvdo, srvst) | not yet | Monster skill-functions ticket |
| 167 Nest: Monster skill code not yet compared (unresolved) (cltst) | not yet | Monster skill-functions ticket |
| 168 Quick Strike: Monster skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Monster skill-functions ticket |
| 169 VampireFireball: Monster skill code differs (srvdo) | not yet | Monster skill-functions ticket |
| 170 VampireFirewall: Monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Monster skill-functions ticket |
| 171 VampireMeteor: Monster skill code not yet compared (unresolved) (cltdo) | not yet | Monster skill-functions ticket |
| 172 GargoyleTrap: Monster skill code not yet compared (unresolved) (srvdo) | not yet | Monster skill-functions ticket |
| 173 SpiderLay: Monster skill code differs (srvdo, srvst) | not yet | Monster skill-functions ticket |
| 177 FetishAura: Monster skill code not yet compared (unresolved) (cltdo) | not yet | Monster skill-functions ticket |
| 178 FetishInferno: Monster skill code differs (cltdo, cltst, srvdo) | not yet | Monster skill-functions ticket |
| 179 ZakarumHeal: Monster skill code differs (cltst, srvdo, srvst) | not yet | Monster skill-functions ticket |
| 181 Resurrect: Monster skill code differs (cltst, srvdo, srvst) | not yet | Monster skill-functions ticket |
| 182 Bestow: Monster skill code differs (srvdo, srvst) | not yet | Monster skill-functions ticket |
| 183 MissileSkill1: Monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Monster skill-functions ticket |
| 185 PrimeLightning: Monster skill code differs (srvdo) | not yet | Monster skill-functions ticket |
| 187 PrimeBlaze: Monster skill code differs (srvdo) | not yet | Monster skill-functions ticket |
| 188 PrimeFirewall: Monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Monster skill-functions ticket |
| 189 PrimeSpike: Monster skill code differs (srvdo) | not yet | Monster skill-functions ticket |
| 191 PrimePoisonball: Monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Monster skill-functions ticket |
| 192 PrimePoisonNova: Monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Monster skill-functions ticket |
| 193 DiabLight: Monster skill code not yet compared (unresolved) (cltdo, cltst, srvdo) | not yet | Monster skill-functions ticket |
| 194 DiabCold: Monster skill code not yet compared (unresolved) (srvdo) | not yet | Monster skill-functions ticket |
| 196 FingerMageSpider: Monster skill code not yet compared (unresolved) (srvdo) | not yet | Monster skill-functions ticket |
| 199 DiabPrison: Monster skill code differs (srvdo, srvst) | not yet | Monster skill-functions ticket |
| 200 PoisonBallTrap: Monster skill code differs (srvdo) | not yet | Monster skill-functions ticket |
| 201 AndyPoisonBolt: Monster skill code differs (srvdo) | not yet | Monster skill-functions ticket |
| 202 HireableMissile: Monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Monster skill-functions ticket |
| 204 ArcaneTower: Monster skill code not yet compared (unresolved) (srvdo) | not yet | Monster skill-functions ticket |
| 205 MonBlizzard: Monster skill code not yet compared (unresolved) (cltdo) | not yet | Monster skill-functions ticket |
| 207 CursedBallTrapRight: Monster skill code differs (srvdo) | not yet | Monster skill-functions ticket |
| 208 CursedBallTrapLeft: Monster skill code differs (srvdo) | not yet | Monster skill-functions ticket |
| 209 MonFrozenArmor: Monster skill code differs (cltst) | not yet | Monster skill-functions ticket |
| 210 MonBoneArmor: Monster skill code not yet compared (unresolved) (srvdo) | not yet | Monster skill-functions ticket |
| 212 MonCurseCast: Monster skill code not yet compared (unresolved) (cltdo, cltst) | not yet | Monster skill-functions ticket |
| 213 HellMeteor: Monster skill code differs (srvdo, srvst) | not yet | Monster skill-functions ticket |
| 214 RegurgitatorEat: Monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Monster skill-functions ticket |
| 215 MonFrenzy: Monster skill code differs (cltdo, cltst, srvdo, srvst) | not yet | Monster skill-functions ticket |
| 222 Plague Poppy: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 223 Wearwolf: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 225 Firestorm: Druid skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Druid skill-functions ticket |
| 226 Oak Sage: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 227 Summon Spirit Wolf: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 228 Wearbear: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 230 Arctic Blast: Druid skill code not yet compared (unresolved) (cltst, srvdo) | not yet | Druid skill-functions ticket |
| 231 Cycle of Life: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 232 Feral Rage: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 233 Maul: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 234 Eruption: Druid skill code not yet compared (unresolved) (cltdo) | not yet | Druid skill-functions ticket |
| 235 Cyclone Armor: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 236 Heart of Wolverine: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 237 Summon Fenris: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 238 Rabies: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 239 Fire Claws: Druid skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Druid skill-functions ticket |
| 240 Twister: Druid skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Druid skill-functions ticket |
| 241 Vines: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 242 Hunger: Druid skill code differs (cltdo, cltst, srvdo) | not yet | Druid skill-functions ticket |
| 244 Volcano: Druid skill code differs (cltdo) | not yet | Druid skill-functions ticket |
| 245 Tornado: Druid skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Druid skill-functions ticket |
| 246 Spirit of Barbs: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 248 Fury: Druid skill code not yet compared (unresolved) (cltdo, cltst, srvst) | not yet | Druid skill-functions ticket |
| 249 Armageddon: Druid skill code not yet compared (unresolved) (srvdo) | not yet | Druid skill-functions ticket |
| 251 Fire Trauma: Assassin skill code differs (cltdo, srvdo) | not yet | Assassin skill-functions ticket |
| 253 Psychic Hammer: Assassin skill code not yet compared (unresolved) (cltdo, cltst, srvdo) | not yet | Assassin skill-functions ticket |
| 254 Tiger Strike: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 255 Dragon Talon: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 259 Fists of Fire: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 260 Dragon Claw: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 261 Charged Bolt Sentry: Assassin skill code not yet compared (unresolved) (srvdo) | not yet | Assassin skill-functions ticket |
| 262 Wake of Fire Sentry: Assassin skill code not yet compared (unresolved) (srvdo) | not yet | Assassin skill-functions ticket |
| 265 Cobra Strike: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 266 Blade Fury: Assassin skill code not yet compared (unresolved) (cltst, srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 269 Claws of Thunder: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 270 Dragon Tail: Assassin skill code not yet compared (unresolved) (cltst, srvst) | not yet | Assassin skill-functions ticket |
| 271 Lightning Sentry: Assassin skill code not yet compared (unresolved) (srvdo) | not yet | Assassin skill-functions ticket |
| 272 Inferno Sentry: Assassin skill code not yet compared (unresolved) (srvdo) | not yet | Assassin skill-functions ticket |
| 273 Mind Blast: Assassin skill code not yet compared (unresolved) (srvdo) | not yet | Assassin skill-functions ticket |
| 274 Blades of Ice: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 275 Dragon Flight: Assassin skill code not yet compared (unresolved) (cltst, srvst) | not yet | Assassin skill-functions ticket |
| 276 Death Sentry: Assassin skill code not yet compared (unresolved) (srvdo) | not yet | Assassin skill-functions ticket |
| 277 Blade Shield: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 280 Royal Strike: Assassin skill code not yet compared (unresolved) (srvdo, srvst) | not yet | Assassin skill-functions ticket |
| 281 Wake Of Destruction Sentry: Expansion monster skill code differs (cltdo, cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
| 282 Imp Inferno: Expansion monster skill code not yet compared (unresolved) (cltdo) | not yet | Expansion monster skill-functions ticket |
| 283 Imp Fireball: Expansion monster skill code differs (srvdo) | not yet | Expansion monster skill-functions ticket |
| 284 Baal Taunt: Expansion monster skill code differs (cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
| 285 Baal Corpse Explode: Expansion monster skill code differs (cltst, srvdo) | not yet | Expansion monster skill-functions ticket |
| 286 Baal Monster Spawn: Expansion monster skill code differs (cltdo, srvdo) | not yet | Expansion monster skill-functions ticket |
| 287 Catapult Charged Ball: Expansion monster skill code differs (cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
| 288 Catapult Spike Ball: Expansion monster skill code differs (cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
| 289 Suck Blood: Expansion monster skill code not yet compared (unresolved) (srvst) | not yet | Expansion monster skill-functions ticket |
| 292 Teleport 2: Expansion monster skill code not yet compared (unresolved) (cltdo, cltst, srvdo) | not yet | Expansion monster skill-functions ticket |
| 294 Vine Attack: Expansion monster skill code differs (cltdo, cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
| 295 Overseer Whip: Expansion monster skill code not yet compared (unresolved) (srvdo) | not yet | Expansion monster skill-functions ticket |
| 296 Barbs Aura: Expansion monster skill code not yet compared (unresolved) (srvdo) | not yet | Expansion monster skill-functions ticket |
| 297 Wolverine Aura: Expansion monster skill code not yet compared (unresolved) (srvdo) | not yet | Expansion monster skill-functions ticket |
| 298 Oak Sage Aura: Expansion monster skill code not yet compared (unresolved) (srvdo) | not yet | Expansion monster skill-functions ticket |
| 300 Impregnate: Expansion monster skill code not yet compared (unresolved) (srvdo) | not yet | Expansion monster skill-functions ticket |
| 301 Siege Beast Stomp: Expansion monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Expansion monster skill-functions ticket |
| 302 MinionSpawner: Expansion monster skill code not yet compared (unresolved) (srvst) | not yet | Expansion monster skill-functions ticket |
| 303 CatapultBlizzard: Expansion monster skill code differs (cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
| 304 CatapultPlague: Expansion monster skill code differs (cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
| 305 CatapultMeteor: Expansion monster skill code differs (cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
| 307 CorpseCycler: Expansion monster skill code not yet compared (unresolved) (cltst, srvst) | not yet | Expansion monster skill-functions ticket |
| 308 DeathMaul: Expansion monster skill code not yet compared (unresolved) (cltdo, srvdo) | not yet | Expansion monster skill-functions ticket |
| 309 Defense Curse: Expansion monster skill code not yet compared (unresolved) (cltdo, cltst) | not yet | Expansion monster skill-functions ticket |
| 310 Blood Mana: Expansion monster skill code not yet compared (unresolved) (cltdo, cltst) | not yet | Expansion monster skill-functions ticket |
| 311 inferno sentry: Expansion monster skill code differs (cltst, srvdo) | not yet | Expansion monster skill-functions ticket |
| 312 death sentry: Expansion monster skill code not yet compared (unresolved) (cltdo, cltst, srvdo) | not yet | Expansion monster skill-functions ticket |
| 313 sentry lightning: Expansion monster skill code differs (srvdo) | not yet | Expansion monster skill-functions ticket |
| 314 fenris rage: Expansion monster skill code not yet compared (unresolved) (cltdo, cltst, srvdo) | not yet | Expansion monster skill-functions ticket |
| 317 Baal Inferno: Expansion monster skill code not yet compared (unresolved) (cltdo, cltst, srvdo, srvst) | not yet | Expansion monster skill-functions ticket |
