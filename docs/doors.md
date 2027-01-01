# Doors

A door is an entity with a life part of its own, `CDoorLifeComponent` (0x790B34, vtable 0x6D1700, 0x244 bytes; `door_life.h`). It never loses life: a shot that may open it does so, and any other leaves it shut. What a hit goes through before that is in [life.md](life.md).

## What a door is told

- **By its level's list** (0x32D684): how many seconds it stays open at least, beyond which distance from her it closes (never less than 200), whether it is overcharged, and the entity that is its shield. Two numbers more say on which side it is hot ("Its light" below). A door that isn't told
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
| locked (3) | "close", if it isn't playing or done (0x32C7E0) | 0.6 seconds after it is unlocked it is closed (0x32CF70) |

"open" leads to "opened" and "close" to "closed" by the actions themselves. **The way is free, or not, by the action's tag "Modify Collider State"**, which takes the door's collider off the players' layer ([collision.md](collision.md)): in "open" from frame 20 on, so well before it is seen wide open.
"close" has no such span for the players, so the door is solid at once.

When its sub-area is turned off, an open door that she is far enough from closes (0x32EC6C); when it is turned on again, one that was closing is closed at once (0x32DDA8). Scripts have `CloseDoor` (0x32FA10) and `CanBeClosedSafely` (0x32D3DC with 0x5B01F8), which says whether she is clear of it.

## Its light

A door's lamps are one material, `MP_FlowAdditiveAlphaClipMtl00_01`, and its three colors are all that changes. The first color's alpha is the light: how far the lit bands reach from the lens over the frame.

| the door | light | colors |
|---|---|---|
| shut, any shot may open it | 0.5, the short bands by the lens | yellow |
| shut, asks for the Charge Beam from either side | 0, dark | |
| opening and open | 1, the whole frame | yellow, a third brighter |
| locked | 1 | red |

- **On its way** (0x32DB00) the light takes the square of (how far it goes, times 0.65) in seconds: a tenth of a second from 0.5 to 1. From then on it is looked at in every step (0x32E0B0): once it is there and the door plays "closed", it goes back to how the door rests.
  The original means to wait between two looks, but it writes the step's own seconds over the time that is left, so it doesn't.
- **A plain shot at a door that wants a charged one** lights it to 0.5 for a moment, from a side that such a shot would open later.
- **Locked** it turns red in 0.15 seconds (0x32C7E0), or at once if a cutscene plays (0x32CF70). A hit has it flash, red and dark in turns, for 0.6 seconds (0x32F580, 0x32F204). **Unlocked** it goes white in 0.21 seconds (0x32C0A4), and from 0.378 seconds before its end back to yellow.
- **An overcharged one** loses its light 0.3 seconds after it was seen open (0x32D110); the particles of its breaking belong to its action. Its level makes them ahead (0x32D684).
- **Hot on one side:** with one of the level's two numbers set, 0x32D684 makes two hazes, `areafx` for the shut door and `areaopenfx` for the open one, and mirrors one of them. The door's actions switch them. With a 1 a fire is heard too. A haze that emits draws random numbers in each step, more while it is in view, so in a level with a hot door the luck of all others, an enemy's choices too, hangs on it, as in the original.

## Locked

A boss's fight locks its doors (0x32F480, [alpha.md](alpha.md)), and a script can (`LockDoor`, 0x32F3C4). No shot opens a locked door.

- **An open one** is locked as soon as she is clear of it (+0x1CC), and doesn't close before for being far away. A script's is locked at once.
- **Unlocked** (0x32C0A4) it is a closed door 0.6 seconds later (+0x184), and opens for a shot. Locked again within that time, it stays so.

## Shields

What covers a door is an entity of its own in front of it, with a life part that comes from a thing's: `CDoorShieldLifeComponent` (0x790CB8, vtable 0x6D9360, 0x10C bytes; `door_shield_life.h`). The door behind it lets nothing open it while the shield is there. What may hurt a shield is in its actor
file (`AddDamageSource`, [life.md](life.md)).

- **A hit** (0x3C6E08). Of another kind than those: nothing happens, and the answer is 2, no harm. Of the right kind: it loses the life that the hit takes, and nothing of the settings' factors counts, as it would for any other thing. A power bomb takes all of it. A shield whose most life is none or less breaks at
  the first right hit: so do the missile's two in the first level, whose file says -1.
- **It is hurt** (0x3C6098): the action "impacta", or "impactb" if that doesn't play. For `m_fDamageFXTime` seconds, 0.15 if nothing else is said, a red glow lies on it ([effects.md](effects.md), 62). The missile's shields write no depth, so the glow is hardly to be seen on them; on the Spazer Beam's door it is plain.
- **It breaks:** its colliders are off at once and the action "death" plays. After `m_fTimeToStartDisolve` seconds, or at once, it fades (0x3C5FA0): with `m_bDisolveByMaterial` the first color of each of its materials goes to an alpha of 0, else it dissolves as a creature does. That takes half a second, or a whole one
  if it began at once and there is a "death" to play. A tenth of a second later the entity goes. For the missile's shields it is 0.2 seconds, and then half a second by the materials.
- **What is kept:** "entity_*name*_dead" in the level's section. A shield asks for it as it begins to play and at each reset of the player, and goes if it is there (0x3C6588). Those in a sub-area that is far off begin only when she comes near.
- **Its color** (`m_eColor`: RED, GREEN or YELLOW) is put on its first material as it is made ready (0x3C5E04).
- **What flies through** (0x3C6354): the shield of an actor "doorwave" isn't met by the Wave, Spazer and Plasma Beams at its collider of the kind "shield", nor that of a "doorcreature" by the Plasma Beam at "body". At all else of a shield every shot ends.

**The Spazer Beam's door** (`CDoorSpazerBeamLifeComponent`, 0x790D44, vtable 0x6DD09C, 0x118 bytes) has three eyes, each a collider of the kind "eye1" to "eye3" and a lid in its model.

- A hit on an eye shuts it for 0.15 seconds (0x413FD4), then it opens again (0x413EDC). Any weapon that its file lets through does that, the Power Beam too.
- Only while all three are shut does it lose life, and only to a hit whose kinds have the Spazer Beam or the power bomb in them. The Spazer Beam fires three shots side by side (0x2CEB10), so it meets all three eyes at once. A power bomb shuts all three by itself.
- The rest is as for a shield. In the first level it has 150 life. It counts none of the times that every life part has, nor those of a shield (`m_fTimeToStartDisolve` would never come).

## What isn't ported

**The game object's byte +0xC61**, with which no door opens (0x5A9960). It is set as a cutscene is asked for (0x162B08) and goes as that begins (0x182768), a step or so later. Left out.

## How it is checked

`doors`: 700 doors with drawn lists, distances and shields, each through a row of hits, steps, resets, locks and turnings on and off; after each all that the part keeps, its answer and the actions it starts are compared. Stood in for: whether an action plays and its start (0x19E888, 0x1E1FF8, 0x1D846C, 0x351C10),
who plays and with what collider (0x1A5654, 0x1EB9FC), the blackboard (0x1C5428, 0x1DB19C), the look-up of the shield (0x1C5E0C) and where it was made (0x2C1144). Its light is compared too: the colors, what they change to and in what time, all that it counts for them, and the hazes and particles that it asks for. The model's material and the effects themselves are stood in for.
Beside the emulator's pictures three shut doors of Area 6 look the same. So does the haze of Area 2's hot door, from both of its rooms, and in the original's memory that effect is on and emits as in ours. A locked one and one that opens were seen in ours only.

`door_shields`: 1,400 shields and Spazer doors, each with drawn life, settings, colliders and model, through hits of all kinds on all colliders, steps, resets and questions what flies through, with no numbers among them. After each all that the part keeps, the colors of the model and what they change to, its lids, its
answer, the actions it starts and what goes on the blackboard are compared. The test's head names what is stood in for. Of what its effects part makes of a hit and an end only the seconds are compared; the rest is `fx_component`'s.

`door_shields_in_play` in the first level: before Door002 a plain shot leaves the shield as it is, a missile breaks it, and then a plain shot opens the door. At Door012 a plain shot shuts one eye and does no harm. Then the Spazer Beam is given to her: each time she fires, all three eyes shut, it is lit up and loses life, and with the third it breaks and dissolves. As the level
is entered again both are gone.

`samus_in_play` in the first level: Samus is put before doors, as she can't get there on foot (a missile's block is in the way). From the left and from the right one shot of the Power Beam opens Door001, she runs through, and far behind her it is shut again; while she stands near it stays open. Door004, which asks for a charged
shot, stays shut from the left, and she runs against it.
