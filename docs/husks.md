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
| +0x989, +0x98A | the seal has shown it; the seal has chosen it. Both belong to what is left out |

## What happens to them

- **A Metroid's fight begins** (0x2E7488, with 0x3355D8 in it): the first husk with that Metroid's group, in this level or another part of the same area, is marked as met. If it was the one that shone, it goes dark, and
  none is current. Parts of one area (0x33523C): `s020`, `s025` and `s028`; `s030`, `s033` and `s036`; `s040` and `s050`; `s060`, `s065` and `s067`.
- **It shines** by an effect of its entity, `husk` (0x179E9C). Nothing happens while the level hasn't got the entity.

## In a save

In the section `GAME` ([checkpoints.md](checkpoints.md)): a yes under the name of each husk whose Metroid was met, and `CurrentHusk`, the name of the one that shines or nothing. 0x1A89C8 writes them with every
checkpoint. 0x14A93C reads them as a level is loaded, before the level's entities are there; so 0x130790 lights the husk once more as they are (0x163D3C, 0x179E9C).

## Left out

- **The seal's choice** (0x335BF4, from 0x3F4028, and 0x335B40, from 0x3F488C): [seal.md](seal.md). So in ours no husk begins to shine.
- **What the lower screen's map is told** as one goes dark (0x50FF9C) or shines (0x499B74).

**Tests:** `take_husks_back_0014A93C`, `keep_husks_001A89C8`, `meet_metroid_003355D8`; `boss_fight` has that a fight tells it. Not checked: an entity's effect in play, as nothing chooses a husk yet.
