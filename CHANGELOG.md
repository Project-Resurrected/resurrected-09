# Changelog

Player-facing changes, newest first. Pull requests add a file to `changelog.d/`; the release folds them in.

### 0.1.0-alpha (2026-12-25)


#### Monsters

- Bone walls now last their full 1200 frames, Blood Hook, Blood Wing and Feeder nests and Evil Hole spawners spawn and idle on 1.09d's timers, the Inviso Spawner makes its four monsters in a burst after 125 frames, and minion spawners (Act 5) make their minions every 100 frames, as in 1.09d.
- Arrow, poison and nova traps, Lightning Spires and Fire Towers now behave as in 1.09d: arrow traps fire their poison dart at the right range with its cooldown, poison and nova traps still vanish after their one cast but stay armed while you are out of range, spires cast, strike and rest in a cycle, and Fire Towers aim and fire on 1.09d's timing. (#105)
- Sand Maggots (Devourers, Lampreys, Rock Worms) now wait 20 to 30 frames, not 10, before acting again after a spell fails to start, as in 1.09d.
- Act I-II basic monsters fight as in 1.09d again: Zombies and Drowned Carcasses approach as often as 1.09d's, Mummies mix their attacks, Blood Hawks charge less and Bigheads circle and idle as 1.09d, Maggot Larvae and Brutes no longer take D2R's extra pauses and circle walks, Arachs check to flee on every step, and Vultures pause after each attack (#255).
- Sand Raiders, Fallen Shamans and Panther Women fight as in 1.09d: Sand Raiders regroup up to ten times, circle and strike on 1.09d's chances and idle their own frames; Shamans always strike when you are in melee and raise a corpse or fire a bolt on a single roll; Panther Women run in, wander and walk to their pack on 1.09d's order and distances. (#256)
- Claw Vipers approach or charge in 1.09d's order, Thorn Hulks start their spike bursts without a rest between, Pin Heads roll to attack on their first swing (and cast Smite), and Greater Mummies keep circling instead of pausing, as in 1.09d.
- Vampires (Ghoul Lords, Dark Lords, Blood Lords), bat demons (Fiends, Blood Divers, Dark Familiars) and Fetishes (Flayers, Rat Men) fight as in 1.09d: Vampires brawl and flee at low life and pick their spells by a weighted roll, bat demons hover, circle and dive on 1.09d's chances and flee at most twenty times, and Fetishes run to a mate's alarm, attack four times and retreat on the fifth contact. (#258)
- Town NPCs that walk a scripted route no longer stop to idle when a step fails, and Fara re-arms her route after acting on 1.09d's chance (built and unit-tested, not yet seen in play). Fetish Shamans 1 to 5 breathe fire in the attack mode again, and raise the corpses of their own pack on 1.09d's chance, rising with every corpse they can see, walking up to one that is far off (the strike when they do not cast was seen in play, the raise was not). (#260)
- Javelin slingers, blowgun Fetishes, Zealots, Watcher limbs and heads, Skeleton Mages and Finger Mages fight as in 1.09d again: slingers back off and close in on 1.09d distances, Fetishes stop when nothing is in sight, Zealots no longer hold back near players, limbs and heads cast their second spell by 1.09d rules, Skeleton Mages back off by difficulty and Finger Mages flee at most five times (#261).
- Corrupt Archers and Lancers, Megademons, Frog Demons, Regurgitators and Vile Mothers fight as in 1.09d again: archers back off and run in on 1.09d distances, lancers charge by difficulty, Megademons cast Inferno in contact, Frog Demons surface and strike by the 1.09d roll, Regurgitators go for corpses by the 1.09d rules, and Vile Mothers summon and attack by the 1.09d rolls (#262).
- Zakarum Priests (Cantor, Heirophant, Sexton) and High Priests (Council Members) fight as in 1.09d again: priests teleport away when hurt, heal hurt Zealots and Cantors, and cast blizzard and missiles on the 1.09d rolls; High Priests run in, cast hydras and heal their most hurt ally by the 1.09d state machine (#263).
- The Summoner fights as in 1.09d: it casts Frost Nova or Glacial Spike and Fire Ball or Fire Wall in turn (leaning to cold against targets that resist cold less than fire), with Weaken now and then. (#264)
- The Abyss Knight now casts, then moves in, in turns, as in 1.09d. (#264)
- Madawc's Shout works as in 1.09d, and Duriel picks his attacks and carries his Holy Freeze aura as in 1.09d. (#266)
- Mephisto casts PrimeBolt, PrimeLightning and his Mephisto missile a third of the time each at the player he is fighting (no new target, no Blizzard or Frost Nova). Next to you, a roll of 10 or less starts that spell volley, otherwise he fights in melee or casts his poison nova, as in 1.09d. Izual walks in before he casts, casts Frost Nova only from within 10, never casts in melee, and thinks again 48 frames after a cast.
- Minions (Fire Boars, Hell Spawn, Ice Spawn and the rest) now always strike with their first attack, as in 1.09d. (#271)
- Suicide Minions (Berserk Slayers, Consumed Boars, Fanatic Minions, Frenzied and Insane Spawn) keep walking at you while their fuse burns, as in 1.09d. (#271)
- Frozen Horrors now try to strike first when you are in reach and can still walk at you afterwards, as in 1.09d. (#271)
- Reanimated Hordes (Defiled Warriors, Prowling Dead and the rest) now charge from three squares away and otherwise attack, walk up or step in at 1.09d's odds. (#272)
- Siege Beasts (Blood Bringers, Crush Biests, Deamon Steeds and the rest) now stomp with their arm swing, walk up when their first swing misses, and look for partners 25 squares around, as in 1.09d. (#272)
- Barricade Towers (siege towers) now look for siege partners 25 squares around, as in 1.09d. (#272)
- Imps fight as in 1.09d: they teleport out when hurt up close, back off when you get near, and shoot fire from further away. (#285)
- Imps board siege towers again and fire from them. (#285)
- Overseers (Lashers, Over Lords, Blood Bosses, Hell Whips) fight as in 1.09d: they often stand and cast instead of moving all the time, heal any hurt minion near them instead of only those under half life, whip minions farther away, and use their two melee attacks equally often. (#300)
- Succubi curse as in 1.09d: Blood Mana on a character with more mana than life, Defense Curse on others. Succubus witches (Stygian Furies, Blood Witches, Hell Witches) use Amplify Damage on a healthy target and Weaken when hurt, and stand and shoot instead of backing away. (#301)
- Succubus witches, Imps, Catapults, the axe-throwing Ancient and the Council Members and Venom Lords of Baal's waves fire 1.09d's own missiles again; the import had given them the wrong ones. (#301)
- Abyss Knights and Oblivion Knights throw their poison, fire, cold or unholy skulls again, Vampires their fire head and Zakarum Priests their lightning missile, with damage by monster level as in 1.09d: these casts showed no missile. Vampire and Oblivion Knight spells also use their casting animation again. (#337)
- The heads of River Stalkers, Stygian Watchers and Water Watchers sink back into the water instead of playing their attack when they submerge. (#354)
- With 2 to 7 players in the game, monsters give 1.09d's experience: 75, 150, 225, 275, 300 and 325% more instead of 50, 100, 150, 200, 250 and 300%. (#354)
- Monsters in Nightmare and Hell no longer hit harder and more often for each extra player in the game, as in 1.09d. (#354)
- Mosquitoes fly off for as long as in 1.09d after an attack, and gargoyle traps wait between shots again. (#354)
- Unique monsters have 8 times, champions 4 times and minions twice a normal monster's life on every difficulty, as in 1.09d. Champion and unique damage and attack rating follow 1.09d, and minions no longer get a damage bonus. (#354)
- Cold slows monsters again. (#354)
- Fire Enchanted monsters explode for about 1.09d's damage. (#354)
- Gloams, the Afflicted, Baal and some others no longer have the second element D2R gave them. (#354)
- The Crypts, the Durance of Hate and other maze levels are the same size on every difficulty. (#354)
- Mana Burn uniques drain about four times as much mana as before: 4 times the hit's physical damage, as in 1.09d. Nightmare and Hell lower that, but their resist penalty raises what a player loses, to about 5 times in Hell. (#354)
- Twister, Nova, Chain Lightning, Multiple Shot, Strafe and the other skills with a next-hit delay share one delay on each monster again, whoever cast them, as in 1.09d. Two casts, or two players, no longer hit twice as often. Skills without a next-hit delay hit as before. (#354)
- Nightmare areas have one more champion or unique pack and Hell areas two more. (#354)
- Champions can not be frozen and are rarely stunned. Ghostly champions are slow, Fanatic ones very fast, and neither they nor Possessed ones hit as hard as a plain champion. (#354)
- Extra Fast uniques run a little slower but attack at twice the speed. Aura Enchanted uniques have much stronger auras. (#354)
- Poisonous monsters' hits do a quarter of the poison damage, over a longer time. (#354)
- Foul Crow Nests are back in the Stony Field, the Black Marsh and the Far Oasis. (#354)
- Unique and super unique monsters lead their own kind, as in 1.09d: Bishibosh has Fallen Shamans around him, Ancient Kaa Unravelers, Lord De Seis his own Doom Knights. (#354)
- Their followers no longer get 3 extra levels and 5 times the experience. The leader and champions keep theirs, and followers keep their double life. (#354)
- Many monsters cast their skills again. Andariel's poison bolts, Diablo's lightning, cold, fire and fire wall, Nihlathak's whip, corpse explosion and minions, the Baal throne's Decrepify, Succubi and others had lost these casts. (#362)
- Monsters, revived monsters, traps, mercenaries and the Assassin's shadows hit as often as in 1.09d, and the character sheet shows that chance. Their attack rating counted once instead of four times (twice instead of five times for monster missiles), so they missed far too much. Champions and uniques keep D2R's own bonus on top, so uniques with an elemental, mana burn or spectral hit bonus still hit somewhat less often than in 1.09d. (#367)
- Every Act 5 area and 22 superuniques (Pindleskin, Shenk, Eldritch, the Ancients, Nihlathak, Baal's last three waves and more) hold their own monsters again; the import had filled them with monsters of other acts. (#376)
- Threash Socket stands in the Frigid Highlands and Sharptooth Slayer at the Crystalline Passage entrance, as in 1.09d; they had swapped places. (#376)
- Fetish Shamans and their kin bring 2 to 4 followers, not up to 7. (#376)
- Duriel, Mephisto, Diablo, Izual and Baal have all their life in Hell, and Izual in Nightmare. Some died to the first hit, and Diablo and Baal had only a small part of it.
- Strong monsters give all their experience. In Hell, 80 kinds of monster, from siege beasts and frozen horrors to Diablo and Baal, gave far too little, many of them 1. Some bosses in Nightmare and Normal did too.

#### Characters
- The experience you gain is halved from level 76, and is a third from 81, a quarter from 86 and a fifth from 91. (#354)
- The Experience Shrine works: 50% more experience. (#354)
- A new Sorceress's staff has +1 to Fire Bolt and a new Necromancer's wand +1 to Raise Skeleton. The Druid's and Assassin's first weapons have no skill bonus. (#354)
- Hell's Hellforge gives a Sol to an Um. (#354)
- Recharging an item costs twice as much. (#354)
- The mod now plays Expansion characters only, because 1.09d is Lord of Destruction. New characters are always Expansion characters. Your Classic and Reign of the Warlock characters stay in the list and their files are not touched, but the game refuses to play them and says why. No character can be converted to Reign of the Warlock any more, because it could not be played afterwards. (#389)

#### Mercenaries
- Mercenaries gain half the experience from a kill, and never more than 1/64 of a level. Reviving one costs twice as much. (#354)

#### Interface

- The mod has a loot filter, and the pause menu has a Loot Filter button that opens its settings, the same page as in PD2 Resurrected: the profile, minimap icons, light beams, light glows, drop sounds, 3D drop audio, labels at game start, Ctrl for hidden items, and auto-reload. The default filter hides nothing; it writes runes in orange and gems and skulls in violet. "LoD Highlights" also marks high runes, unique and set items and perfect gems with light beams, minimap icons and a sound. "LoD Less Clutter" also hides the weakest potions and low quality equipment. You can add your own filters. Drops are not changed, and D2R's own loot filter stays off. (#128)

#### Skills

- The Charged Bolt Sentry fires its bolts again, and Charged Bolt keeps gaining bolts past level 22 as in 1.09d.
- Assassin Blade Sentinel creepers no longer vanish at once. (#269)
- The Druid's Carrion Vine eats corpses and heals you again, and the Solar Creeper eats corpses and restores your mana. Skeleton Mages attack in their attack animation again, and Spirit Wolves cast their teleport in its own animation.
- The Assassin's Shadow Master now uses 1.09d's own decisions instead of D2R's skill scoring: on its first think it learns 1.09d's fifteen Assassin skills at 1.09d's levels, lays traps and self-buffs when it has no target, and picks charge-up and finisher moves by its charges, as in 1.09d (its decision rules are unit-tested). Checked in game with a summoned Shadow Master: it learns its skills, lays traps and buffs itself with no enemy near, fights a pack, and the game keeps running across the Assassin's death and a new summon.
- The Assassin's Shadow Warrior fights as in 1.09d: it uses its owner's two active skills at 1.09d's levels, 1.09d's attack chance, mana, fatigue and cooldown rules, and drops ranged skills in melee (#270).
- Assassin charge-ups last 9 seconds and add attack rating; Claws of Thunder releases its bolts and Blades of Ice freezes.
- Barbarian weapon masteries give attack rating and damage.
- Holy Shock adds lightning damage to attacks, Slow Missiles slows at every level, and Weaken and Defense Curse lower instead of raise.
- Chain Lightning jumps, Fire Ball and Fire Blast splash, Corpse Explosion does half fire damage, Battle Command adds its skill point, and Fist of the Heavens' bolts heal.
- Psychic Hammer and Dragon Talon always knock back, Golem Mastery grows golem life every level, revived monsters and the Oak Sage and Wolverine spirits get their bonuses, and Grim Ward no longer makes monsters take far more damage.
- Maul no longer adds attack speed.
- Several monster skills (Diablo, Baal, fetish shamans, traps, imps) have their normal timing and missile counts.
- The Druid spirits gain life with your character level, and the Inferno Sentry's flame has its normal reach.
- Energy Shield, Bone Armor and Cyclone Armor absorb damage after your resists and damage reduction, as in 1.09d. Before, they absorbed the full hit: with 75% resist, Energy Shield cost four times as much mana. Energy Shield still lowers what absorb items (Raven Frost, Dwarf Star) heal by the share it takes. (#354)
- The Shadow Warrior and the Shadow Master use 1.09d's movement and hits for Dragon Flight, not those of Dragon Claw. (#354)
- Enchant adds a third of its fire damage to arrows, bolts and thrown weapons, as in 1.09d. Before, they got all of it. Fire damage from items is not changed. (#354)
- Druid Ravens attack 12 times at skill level 1, and once more per level after that, before they leave, as in 1.09d. They left after 3 attacks. (#354)
- The Sorceress's Hydra and the Council Members' hydras fire again. Before, the heads appeared but never shot.
- Fire Ball deals damage again, and so do Immolation Arrow's explosion and Glacial Spike, which freezes. (#354)
- Lightning Bolt deals its lightning damage again and keeps the javelin's damage physical. (#354)
- Fire Arrow turns half of its physical damage into fire; Magic Arrow and Cold Arrow convert none, and their tooltips no longer say so. (#354)
- Exploding Arrow deals the skill's fire damage once, not twice, to the monster it strikes, and its explosion reaches 3 squares instead of 5. (#354)
- Blessed Hammer deals 50% more damage to undead; Holy Bolt and Fist of the Heavens' bolts no longer hurt demons, and stop at the first undead they hurt or ally they heal. (#354)
- The Necromancer's golems and the Druid's wolves and spirits have only their own defense again, as in 1.09d, so monsters hit them far more often. Before, they also got the defense of a monster of their level: a level 20 Clay Golem in Hell had about 1,590 defense instead of 23. Their level and attack rating are not changed. (#354)
- Assassin: the four lightning bolts of Royal Strike's second charge jump to up to six more targets each, as in 1.09d. (#354)
- Amazon: Impale deals weapon damage again and no longer always hits, slows or swings faster than 1.09d's. Plague Javelin leaves its poison trail, and both poison javelins' trails last longer with level. The Decoy has your full life and no resistances. Strafe fires one arrow at a lone monster. Power Strike gives no attack rating.
- Sorceress: Enchant's damage on allies is no longer raised twice by Fire Mastery.
- Necromancer: the Clay Golem does not regenerate. The Blood Golem has less life (Golem Mastery still raises it) and shares its damage and your potions with you. The Iron Golem's thorns start at skill level 2 and it gets no defense per level. The Fire Golem deals its skill damage, and fire heals it.
- Paladin: Sacrifice deals weapon damage again and costs 8% of it. Blessed Aim gives attack rating only while it is on. Fist of the Heavens sends a bolt at every monster in range.
- Barbarian: Double Swing attacks at 1.09d's speed.
- Druid: Carrion Vine and Solar Creeper give 4 to 10% life and 2 to 6% mana a corpse at levels 1 to 20. The spirits' auras stop growing at level 20. Armageddon's rocks have a larger blast.
- Assassin: Venom, Burst of Speed and Fade cancel each other. Fade shortens curses less at high levels and gives no physical resistance. The charge-up skills give no attack rating of their own.
- Tooltips: the casting delay shown for eight skills and Strafe's number of targets now match play.
- The Necromancer's Terror lasts as long in Nightmare and Hell as in Normal, as in 1.09d: 8 seconds at level 1. It lasted half as long in Nightmare and a quarter in Hell. (#354)
- More skills broken by the 1.09d conversion work again: Inner Sight lowers defense, Prayer heals, the Iron Golem and Spirit of Barbs return damage, Stun, Mind Blast and Ice Blast hold their targets, Frozen Orb sprays all round, Grim Ward frightens monsters, and Guided Arrow and Bone Spirit seek new targets. Cleansing and Meditation heal nothing, and the skills you can put on the left mouse button are 1.09d's again (Attack, Jab, Fire Bolt and others are back). Static Field, Corpse Explosion, Dragon Tail and Berserk have their element back.
- Paladin auras pulse every 3 seconds, the resist auras no longer raise maximum resists, and Sanctuary's damage is the same at any distance.
- Every finisher and normal attack spends all martial arts charges, the kicks and claws can miss while charged, Dragon Talon stops at 3 kicks, Dragon Claw has no damage bonus, and boots add no kick damage.
- Claws of Thunder releases only its bolts at three charges, and Cloak of Shadows no longer raises your own defense.
- The Spirit Wolf, Dire Wolves, Grizzly, Shadow Warrior and Shadow Master have 1.09d's bonuses.
- Rabies and Blade Fury lose their extra attack rating, and Arctic Blast and Blade Fury need less mana to start.
- Missiles that reached farther with level in 1.09d do again.
- Amazon: Multiple Shot has no 24-arrow cap and every arrow can trigger on-hit item effects. Slow Missiles no longer cuts missile damage.
- Sorceress: Meteor's impact deals its fire damage again (monster meteors and Armageddon too).
- Necromancer: one Skeleton and one Skeletal Mage per skill level, skeletons walk at 1.09d's speed, and Skeletal Mages attack again. Teeth has no 24 cap. Iron Maiden returns less from players and hirelings, Life Tap heals only on melee hits, and Decrepify no longer slows attacks.
- Barbarian: Howl reaches as far as in 1.09d, Taunt lowers attack rating by a flat number, and Grim Ward no longer slows monsters or takes their physical resistance.
- Skills already cast (Fire Wall, Meteor, Blizzard, Blessed Hammer, Volcano and other missile skills, and Hydra and sentry shots) keep dealing damage after you go to town, as in 1.09d (#49).

#### Items

- The mod's tables are now built from Diablo II Resurrected 3.4 (build 95032) instead of 3.3. None of 3.4's item changes reach players: unique items, set items and runewords stay as in 1.09d. (#329)
- Scrolls and Tomes of Town Portal and Identify work again: they open a portal and give the identify cursor, and a tome uses 1 charge (#338).
- Life potions heal 30, 50, 80, 120 and 200 and mana potions 20, 40, 60, 80 and 100 before the class bonus. Antidote and thawing potions cure without adding resistance. (#354)
- Gambling gives exceptional and elite items at 1.09d's odds, fewer than before. (#354)
- Hratli can sell magic versions of all the weapons and armor he stocks. (#354)

#### Mercenaries

- Mercenaries fight as in 1.09d again: the Rogue shoots her plain arrows, the Desert Mercenary and the Barbarian walk up to monsters, and a mercenary's plain attack no longer plays its death.

