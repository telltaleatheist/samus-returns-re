# The sign for a Metroid nearby

Beside the number of Metroids that are left stands a small Metroid. It is how the game leads the player to the next one: it lights up, pulses and beeps as Samus comes near to where one of the level is, and is red once she has met it. The original calls it
a radar (`CMetroidRadar`, 0x18C bytes, vtable 0x6E4FEC, one of the menu's widgets, at +0x334). Code: `src/game/menus/metroid_radar.h`. On the lower screen it is where the 3DS has it; in our one view it is with the number under her energy.

## What the player sees and hears

- **Blue and still:** no Metroid of this level is within reach.
- **It pulses:** one is. The color goes from yellow, at the edge of its reach, over orange to red where the Metroid is. Each pulse begins with a beep, unless a message is on the screen. Nearer, the pulses follow each other faster and the beep is louder
  and a little higher: at the edge a pulse takes 1.3 seconds and the beep has a tenth of its volume; where the Metroid is, 0.27 seconds and all of it. The pitch only rises by a twentieth.
- **Red, glowing up and down, without a sound:** she has met one, and its fight is on. One last sound of another kind comes as it turns red. From then on the map shows this Metroid too.

Pulse by pulse (0x4A4138): with `n` for how near it is, from 0 to 1, the light goes from 1 down to 0.2 by `3 · (0.2 + 0.8 · n)` a second, and begins again. It goes out only at the end of a pulse; the red comes and goes at once.

## Which Metroids it knows of

- **All of the level that she is in, and no others.** As a level is loaded, every spawn group with a point that makes a Metroid is put on a list of the scenario (+0x290, 0x2A3CC4). So it doesn't matter whether the Metroid is there already, sleeps or hides: the first
  one of the surface only comes with its introduction, and the sign leads to it all the same. One behind an elevator or a teleporter isn't known until she is in its level.
- **Not the beaten ones:** a group whose dead are kept on the blackboard (`entity_..._deaths`, [blackboards.md](blackboards.md)) is passed over.
- **One that flees from cave to cave** ([arenas.md](arenas.md)) counts only in the cave where it is now. As it changes the cave, the sign looks again, so it leads her after it.
- **Some are kept secret:** in Area 7 the Omega, and in the last level the Queen and the Metroids themselves, until a script of the level has noted that she knows of them (`OmegaDiscovered`, `QueenDiscovered`, `MetroidDiscovered`).
- Metroids that follow her as larvae (a number of the game, +0x148) have it red whatever else is near. No larva is ported yet, so ours never counts any.

## How near

By the straight way, across and up added together, never by the way that she would have to go: walls don't matter. It goes to the edge of the place that the Metroid's fight has, the shape of its spawn point, and is 0 inside.

The nearest is found by where Samus stands. How near that one is goes by the middle of **her square on the map**, so it changes from square to square and not within one. Without a square, as while no map is shown, it goes by where she stands. Its reach is 2,400 units,
24 meters: three squares of 800, as the settings have it (`CTunableMetroidRadar`). How near it is, is `1 - distance / 2,400`.

She has met one when its fight's camera is there, she is inside the group's place, and she and the Metroid are both inside the shape of the fight. With the camera of a scene or of a melee counter, any of these groups will do; with the fight's own, only the Metroid that it watches.

## When it looks

Not at each step (0x1F4978). It looks as she comes to another square of the map (0x507B7C), as the HUD comes back (0x49EDD0), in each step of a cutscene (0x44CEA0), when a boss's fight begins or ends and its camera comes or goes (0x2E7B3C, 0x2E7FCC, 0x2E87CC), when a Metroid
changes its cave (0x1E359C) and when one dies (0x4A3A7C).

## When it is off or silent

- **By scripts.** `Game.MetroidRadarForceStateOnBegin` (0x243CF8) says which of the three states it has, how near it is to be, whether that is heard, and whether it only counts from when a fight is at hand; `MetroidRadarForceStateOnEnd` (0x240D48) ends that. Scripts of five levels use it, around the first larva's scene and before the
  first Gamma among others. What is asked counts from the next look on, which in a cutscene is the next step. `EnableMetroidRadarSound` (0x23DA24) takes only the sound away.
- While the HUD is away or changes, its step isn't run, so it neither shows nor beeps. While a message window is open it pulses in silence.

## The scream that answers a Scan Pulse

When the [Scan Pulse](abilities.md) goes off (0x4A48E0) and a Metroid of the level is within 36 meters of her square's middle, to each side as well as up and down, one is heard to scream after 0.5, 0.75 or 1 second, one of three recordings by chance. It counts by the points where Metroids come from, not by the
Metroids. How far it is and on which side can't be heard: it sounds at Samus's own place. It isn't heard when the blocks that the pulse shows are gone before, and the same secrets are kept, but here by the names of the two groups, and not for a Metroid that goes from cave to cave. Each group that is near draws a random number, and the last one's counts.

## Missing in ours

- **An amiibo's mark:** in the pause menu an amiibo has the map show the next Metroid (0x4E7034, 0x16C32C). The mark for that, and that the sign takes it away again as the Metroid is beaten or flees (0x1F58B0, 0x204CD4), aren't ported.
- The camera of the Queen's grapple (0x791B28), in which she has met the Queen too, comes with the Queen.
- The larvae of the last level (0x36A338, 0x369788), which make it red as they come after her, come with them.

## Tests

`metroid_radar`: which one is near, how near, each step's colors and sounds, a Metroid's death and the scream, against the original's, with drawn groups, places, maps, cameras and random numbers. `abilities` has when the scream comes. `metroid_radar_in_play`: the game itself, far from the first Metroid, nearer, near,
in its fight and with it dead, by a script's orders, and near and with the first Gamma of Area 2.
