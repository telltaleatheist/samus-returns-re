# Doors

A door is an entity with a life part of its own, `CDoorLifeComponent` (0x790B34, vtable 0x6D1700, 0x244 bytes; `door_life.h`). It never loses life: a shot that may open it does so, and any other leaves it shut. What a hit goes through before that is in [life.md](life.md).

## What a door is told

- **By its level's list** (0x32D684): how many seconds it stays open at least, beyond which distance from her it closes (never less than 200), whether it is overcharged, and the entity that is its shield. Two numbers more say what glow stands before each side: left out. A door that isn't told
  has 3 seconds and 400 from its class (0x32D404); the code's own defaults, 5 and 2,000, never stay.
- **By its actor file**, `SetInteractionParams` (0x32DFF0): four lists of weapons with "|" between them (`damage_source.h`): what opens it from the left, from the right, and both again for later, once it was opened.
- **By the blackboard**, "entity_*name*_open" in the level's section: whether it was opened before (0x32DE38).

## What opens it (0x32F580, 0x5AFE54)

- **Only a hit on its left or right side**: the normal's x must be -1 or 1 within 0.1. A slanted hit, or one from above or below, does nothing. Each side has its own list.
- A power bomb has no side. It counts as left or right by where it stands, and does nothing within the door's width.
- The charged melee kind (0x100) opens it only when she has "ITEM_WEAPON_CHARGE_BEAM".
- While its shield is there, nothing does. Once the shield is about to go, all that may open the door do, but for a power bomb.

The hit answers 8 when it opens, 2 when it stays shut, and 9 when it stays shut but this weapon would open it later. **Once opened, a side that asked for the Charge Beam takes its list for later** (0x32C998), so a charged shot is needed once only. That is kept with the level.

## Open and shut

Its states are a machine of the game's own (0x6A6DBC, 0x6A6EB0), four in all, and what is seen is its action.

| state | its beginning | its step |
|---|---|---|
| open (1) | the action "open", or "openBroken" for an overcharged one (0x32C998). A door that is closing opens from as far as it is | after its seconds, and once she is as far away as it was told to the side, or up or down, it closes (0x32D110). An overcharged one never does |
| closed (2) | the action "close" (0x32C73C) | none |
| locked (3) | left out | left out |

"open" leads to "opened" and "close" to "closed" by the actions themselves. **The way is free, or not, by the action's tag "Modify Collider State"**, which takes the door's collider off the players' layer ([collision.md](collision.md)): in "open" from frame 20 on, so well before it is seen wide open.
"close" has no such span for the players, so the door is solid at once.

When its sub-area is turned off, an open door that she is far enough from closes (0x32EC6C); when it is turned on again, one that was closing is closed at once (0x32DDA8). Scripts have `CloseDoor` (0x32FA10) and `CanBeClosedSafely` (0x32D3DC with 0x5B01F8), which says whether she is clear of it.

## What isn't ported

- **Its colors and glow** (0x32DB00, 0x32E0B0, and their parts of 0x32D110, 0x32F204 and 0x32F580), and an overcharged one's particles (0x2657FC, 0x266208, 0x17C6B0). So doors for different weapons look alike.
- **Its sounds**: opening and closing (0x593378, 0x32EDA0, 0x32C204, 0x32C3EC with 0x20EEBC) and that of a shot that doesn't open it (0x1B1CA8).
- **The lock**: `LockDoor` (0x32F3C4, 0x32F480) and the state (0x32C7DC, 0x32CF6C, 0x32C26C). A script that locks a door is only logged.
- **The map**: that it shows a door as opened, and "entity_*name*_dead" on the blackboard (0x1AE614, 0x1CEE98, 0x1F5AEC, 0x51030C, 0x4EBD54, 0x1E472C, 0x508B60).
- **The game object's byte +0xC61**, with which no door opens (0x5A9960). Nothing ported sets it.
- **Shields** (`CDoorShieldLifeComponent`) and the Spazer Beam's door, which are classes of their own. A shield stands there and never goes, so its door stays shut.

## How it is checked

`doors`: 700 doors with drawn lists, distances and shields, each through a row of hits, steps, resets and turnings on and off; after each all that the part keeps, its answer and the actions it starts are compared. Stood in for: whether an action plays and its start (0x19E888, 0x1E1FF8, 0x1D846C, 0x351C10),
who plays and with what collider (0x1A5654, 0x1EB9FC), the blackboard (0x1C5428, 0x1DB19C), the look-up of the shield (0x1C5E0C) and where it was made (0x2C1144). What an overcharged door counts for its color isn't compared.

`samus_in_play` in the first level: Samus is put before doors, as she can't get there on foot (a missile's block is in the way). From the left and from the right one shot of the Power Beam opens Door001, she runs through, and far behind her it is shut again; while she stands near it stays open. Door004, which asks for a charged
shot, stays shut from the left, and she runs against it.
