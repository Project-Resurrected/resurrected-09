# Hiding the Warlock on the character create screen

The question: how to take the Warlock off the HD (Resurrected graphics) character create screen, even with
Reign of the Warlock picked in the game-version dropdown.

Sources: D2R 3.3 build 93847 layouts from the toolkit's extract (`d2r-data/93847/data/global/ui/layouts/`), and the
memory dump `D2RLoader_6ab3782c_dump.exe`, queried read-only. Addresses are RVAs.
Nothing here has been tried in the game yet.

## What the engine does

### The class list is in the code, not in the data

A static initializer, `0x6fd90`, builds a `std::map` keyed by class name at `0x3bbed18`. Each class gets one entry:
the title and description string ids, the class id, the select and deselect cursor sounds, and a **minimum game
version** byte (map node `+0x50`):

| Class | id | min version |
|---|---|---|
| Amazon, Sorceress, Necromancer, Paladin, Barbarian | 0-4 | 1 (Classic) |
| Druid, Assassin | 5, 6 | 2 (Lord of Destruction) |
| Warlock | 7 | 3 (Reign of the Warlock) |

No table or layout field feeds this map. `playerclass.txt`, `charstats.txt` and the layouts can't change which
classes the panel offers. Taking the Warlock rows out of the tables would break the RotW table set and still leave
the class on the screen.

### Functions that read the map (`D2Launch\src\Widgets\CharacterCreatePanel.cpp`)

| RVA | What it does |
|---|---|
| `0x154f780` | `IsClassAvailable(name, version)`: true if min version != 0 and min version <= version |
| `0x154f5b0` | the class needs the expansion (id 5 or 6) |
| `0x154f6a0` | the class is the Warlock (id 7) |
| `0x154ee60` | the class id of the selected class (8 if none) |
| `0x0be200` | the player owns the `rotw-dlc` entitlement |
| `0x15568a0` | fills the version dropdown: Classic only if the class needs neither the expansion nor RotW, Expansion unless it is the Warlock, RotW if `rotw-dlc` is owned |
| `0x1554f20` | on a version change, deselects the selected class if `IsClassAvailable` is now false |
| `0x154d5f0` | Create: refuses with `strCreateCharacterFailed` if `IsClassAvailable` is false |
| `0x154f390` | panel init: asserts every `<class>Names` list in the layout has at least one name, then picks RotW as the default version if `rotw-dlc` is owned, Expansion if not |

Choosing a class limits the version dropdown, not the other way round. Picking the Warlock forces RotW. Nothing in
this code hides the Warlock **widget**. In Classic the engine deselects the Warlock and won't create one, and those
are the only checks. The widget itself stays in place.

## Layouts

| File | Warlock widget | Used by |
|---|---|---|
| `charactercreatepanelhd.json` | `HDCharacterSelectorWidget` `Warlock`: `rect` x 715, `player/position` [1059.3, 0.1, 110.25] | PC, HD graphics |
| `controller/charactercreatepanelhd.json` | same, plus navigation: Sorceress `right` -> Warlock, Druid `left` -> Warlock, Warlock `left`/`right` | PC with a controller, HD |
| `charactercreatepanel.json`, `controller/charactercreatepanel.json` | `CharacterCreateWidget` `Warlock` (legacy graphics) | Legacy graphics only, out of scope |
| `controller/console/charactercreatepanelhd.json` | consoles | not used on PC |

The toolkit's rule (`knowledge/ui-layouts.md`): panels look widgets up **by name**. Patch D2R's file and keep the
widget instead of deleting it. `0x2d3320` sends `Select` to the widget named after the class (case 7 is
`"Warlock"`), so a missing widget is a lookup that fails. Whether that is harmless hasn't been tested.

## Options

### A. Layout only (recommended first step)

In `charactercreatepanelhd.json`:

1. Keep the `Warlock` widget and `warlockNames` (the init assert needs at least one name).
2. Move its click and hover box off screen, e.g. `"rect": { "x": -5000, "y": -5000, "width": 0, "height": 0 }`, so it
   can't be hovered or picked.
3. Move the 3D model out of the camera's view. The camera's `frustumBoundsMin`/`Max` is x 1015-1080, z 60-150, so
   for example `"player/position": [ 900.0, 0.1, 110.25 ]`. The model draws at its world position whatever the
   `rect` says.
4. Leave `gameVersionNames` alone. RotW stays in the dropdown.

In `controller/charactercreatepanelhd.json`, point Sorceress `right` at `Druid` and Druid `left` at `Sorceress` so
controller focus skips the Warlock.

Check in the game: the gap between Sorceress and Druid looks right (shift Druid's `rect` and position if not), and
mouse, keyboard and controller can't reach the Warlock.

### B. 09-rules plugin (backstop)

Once the static initializer has run (after the game reaches the front end), find the `"Warlock"` node in the map at
`0x3bbed18` and set its min-version byte (`+0x50`) to 0. `IsClassAvailable` then returns false for every version.
Changing the version deselects the Warlock, and Create refuses one. This doesn't hide the widget, so it backs up A
and doesn't replace it. It is a data write with no code patch, but it's still the map layout of build 93847: check
the node's name and class id (`+0x38` == 7) before writing.

### Not viable

- Removing the Warlock from `playerclass.txt`, `charstats.txt` or other tables: the panel doesn't read them, and the
  RotW table set needs the rows.
- Removing `@RotWLong` from `gameVersionNames`: it takes away RotW characters for every class.

## Disabling entries in the game-version dropdown

### How the dropdown is filled

`gameVersionNames` in the layout fills a fixed array in the panel. Each slot is 0x28 bytes, starting at panel
`+0x27d0`: [0] Classic, [1] Expansion, [2] RotW. Every time the selected class changes, `0x15568a0` rebuilds the
list from that array:

```
0x1556927  CALL IsExpansionClass   ; 0x154f5b0
0x155692e  JNZ  0x155694a          ; skip Classic
0x1556930  CALL IsWarlock          ; 0x154f6a0
0x1556937  JNZ  0x155694a          ; skip Classic
0x1556939..0x1556945  add names[0] (Classic)
0x155694a  CALL IsWarlock
0x1556951  JNZ  0x1556964          ; skip Expansion
0x1556953..0x155695f  add names[1] (Expansion)
0x1556964  CALL OwnsRotW           ; 0x0be200, entitlement "rotw-dlc"
0x155696b  JZ   0x155697e          ; skip RotW
0x155696d..0x1556979  add names[2] (RotW)
```

The list is plain strings. The generic setter (`0x8efdd0`) copies them and nothing else, and the widget's
`disabledFrame` greys out the whole dropdown, not one entry. So there is no per-entry "disabled" state: an entry is
either in the list or left out.

The selected version (`0x1429f6450`) comes from the entry's text: `0x154ec90` compares the selected string with
`names[0..3]` and takes 1 + the index of the **last** match. If nothing matches, it falls back to 3 if `rotw-dlc`
is owned, 2 if not. Panel init (`0x154f390`) uses the same rule for the default.

### Layout only: no clean removal

- **Empty entry** (`""`): it still gets added, as a blank row, and picking it still matches index 0, so it is still
  Classic.
- **Duplicate entry**, e.g. `[ "@Expansion", "@Expansion", "@RotWLong" ]`: Classic is gone in effect (both rows
  match last at index 1, which is Lord of Destruction), but the dropdown shows "Expansion" twice. Hiding RotW this
  way doesn't work, because it would make Lord of Destruction pick version 3.
- Hiding the whole `GameVersionContainer` doesn't help. The code shows it again (`0x1555bb0`), and the version still
  defaults to RotW.

### 09-rules plugin: flip a branch (recommended)

Each entry has a 2-byte short jump in front of it. Making that jump unconditional (`EB`) leaves the entry out:

| Leave out | Address | Bytes (expected -> patched) |
|---|---|---|
| Classic | `0x155692e` | `75 1A` -> `EB 1A` |
| Expansion | `0x1556951` | `75 11` -> `EB 11` |
| RotW | `0x155696b` | `74 11` -> `EB 11` |

The bytes are worked out from the disassembly (short jumps, offsets from the targets). Check them at run time before
writing, as the toolkit does for every hook (`engine-re.md` section 6), and check that D2RLoader doesn't already
patch this function.

**Leaving out Classic** is enough on its own. The default (2 or 3) is never Classic, and the version only becomes 1
when a Classic entry is picked.

**Leaving out RotW** needs more than the list. With `rotw-dlc` owned, the default and the no-match fallback are both
still 3. The dropdown would show Expansion while a RotW character gets made. Also patch the three
`OwnsRotW() + 2` sites to give 2:

- the default in `0x154f390`
- the fallback in `0x154ec90`
- the Warlock -> 3 branch in `0x1552e00`, which is moot if the Warlock can't be selected

Or check the version again on Create (`0x154d5f0`). Making `0x0be200` return false would do all of this at once, but
other code calls it too: character select, conversion, the entitlement checks. Leave it alone unless the goal is to
switch RotW off everywhere.

Leaving out **Expansion** isn't needed for this mod, which is Lord of Destruction gameplay.

## Open questions

- Is a deleted `Warlock` widget safe, or does the `Select` lookup crash? Not needed for option A.
- Does `HDCharacterSelectorWidget` read a visibility field? Not found. Option A doesn't depend on it.
- Does the panel remember the last class played and select it on open? If it can, B keeps it from carrying a Warlock
  through.
