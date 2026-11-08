# Deviation list

Every deviation from 1.09d gameplay, and why (see [GLOSSARY.md](../GLOSSARY.md)). The table-diff gate checks the
merged tables against this list. No table or engine deviation is listed yet.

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
