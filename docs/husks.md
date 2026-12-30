# Husks

The skins that Metroids left behind. Each lies near the Metroid that left it, and a DNA seal that wants more lights one up to show where the next Metroid is. Read from the USA v0 `code.bin` with Ghidra and by
disassembly on 2026-12-27. Ours: `src/game/world/husks.h`.

## The list

`husks.lua` fills it at the start (`Game.AddHusk`, 0x222750, 0x335D80). It is at *0x76F278, with room for 38 of 0x40 bytes: the level, the spawn group of the Metroid, the entity's name, and at +0x3C whether that
Metroid was met. Behind them:

| At | What it is |
|---|---|
| +0x984 | the husk that shines, or null |
| +0x988 | something changed since the last save; ours doesn't keep it |
| +0x989, +0x98A | the map shows it now; a seal has chosen it, and waits until it was shown |

## What happens to them

- **A seal that wants more DNA chooses one** (0x335BF4), as it has taken what she had: the first of the list in this level or another part of the same area whose Metroid wasn't met. If there is none, nothing of what follows happens.
- **It is shown** (0x335B40) 2.3 seconds after she has let go (0x3F488C): it is kept as `CurrentHusk`, it begins to shine, and the HUD tells of it (0x499B74). For that the panels are locked but for the map ([menus.md](menus.md), "The lock of the panels"), the map goes to the square
  that has its sign, a green ring flashes about it, and the map comes back ([minimap.md](minimap.md), "How it goes to a square and back"). After those seven seconds the seal is told (0x335D70) and a checkpoint is kept, `DNAUsed`. Until then the seal holds her, with a camera of its own around her.
- **A Metroid's fight begins** (0x2E7488, with 0x3355D8 in it): the first husk with that Metroid's group, in this level or another part of the same area, is marked as met. If it was the one that shone, it goes dark, and
  none is current, and the ring on the map ends (0x50FF9C). Parts of one area (0x33523C): `s020`, `s025` and `s028`; `s030`, `s033` and `s036`; `s040` and `s050`; `s060`, `s065` and `s067`.
- **It shines** by an effect of its entity, `husk` (0x179E9C). Nothing happens while the level hasn't got the entity.

## In a save

In the section `GAME` ([checkpoints.md](checkpoints.md)): a yes under the name of each husk whose Metroid was met, and `CurrentHusk`, the name of the one that shines or nothing. 0x1A89C8 writes them with every
checkpoint. 0x14A93C reads them as a level is loaded, before the level's entities are there; so 0x130790 lights the husk once more as they are (0x163D3C, 0x179E9C).

The mark that an amiibo puts on the map for the next Metroid (0x4E7034, 0x16C32C, 0x1F58B0, 0x204CD4) is something else, though it looks much the same; ours has no amiibo.

**Tests:** `take_husks_back_0014A93C`, `keep_husks_001A89C8`, `meet_metroid_003355D8`, `choose_husk_00335BF4`, `light_chosen_husk_00335B40`; `boss_fight` has that a fight tells it, `seal` when a seal chooses and shows one, `hud_of_the_dump` what the HUD does, and `minimap_drawing` the map. `husk_in_play` has all of it at the seal of Area 1: she gives two DNA of four, the husk is shown and shines as she stands by it, the ring stays on the map, also after a save, and both are gone as she meets that Metroid.
