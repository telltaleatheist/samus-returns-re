# What enemies drop

Energy, missiles, Super Missiles, power bombs and Aeion fly out of a creature that dies, and Samus takes them. A drop is no entity but one of 40 places in one object (`*0x76F2AC`, made at 0x1377A0), each a few small flat pictures.

What falls is ported (`src/game/world/drop_component.h`), how it gets a place and starts to fly (`fly_out.cpp`, `flying_drops.h`), how it flies and is taken (`drops_in_play.cpp`), and what is seen of it (`drop_looks.cpp`).

## The part

`CDropComponent` (0x78F048, vtable 0x6CD5A8, 0xB4 bytes) is the part "DROP" of a creature or a thing. Its settings are `CCharClassDropComponent` (0x78EF30), from the actor file. They say how much each kind weighs, how many fall, how far and to which side, and are copied to the part (0x2B5F84)
as `Drops`, 0x78 bytes. An action or another caller changes a copy of those.

What sets it off:

| What | Where |
|---|---|
| an action, by four kinds of what it sets off (below) | 0x2B4BF4 |
| a creature that goes to pieces of ice | 0x2EFBB0 |
| a thing that a hit breaks, by seven switches of its settings: whether melee, electric melee or anything else did it | 0x2B6628 |

A creature that the Energy Shield killed (`ENERGY_SHIELD`, 0x200) drops nothing (0x2B36F0).

| Kind | What falls |
|---|---|
| 87 | a creature's end: what the settings say |
| 29 | Aeion alone, as a blow in time throws the creature back (the AI's +0x8D0 is 1, the plain blow; not the electric one). Once until it is used anew; with `Force` always. How much the action says, or else the balance file (`iCrazy...`). It is out sooner than others |
| 241 | what the settings say, except where the action says otherwise: from which joint, to which side, how far, how many, how much Aeion, and whether it comes to her at once. Nothing if the attack was countered by a blow that the action rules out |
| 248 | the same, but first by chance nothing (`Nothing Probability`), and the action may give the kinds' weights and limits too |

`Direction` may be `Player`: then it is one of the sides, by where she is from the creature (in 0x2B4BF4): ahead within 22.5 degrees is `Front`, more than 112.5 degrees off is `Back`, and between those it is up or down, with `Front` for as long as she isn't 67.5 degrees off. `BackUp` and `BackDown` never come out of it.

## What falls (0x2B6278)

1. **At most so many of a kind** (0x2B4740): four numbers are drawn, for big energy, missiles, Super Missiles and power bombs, each between `m_iMaxItemTypeMin` and `m_iMaxItemTypeMax`. Super Missiles may have two of their own.
2. **`m_iNumOfDroppedItems` times a kind is chosen** (0x2B6178):
   - DNA, if the creature is dead and may drop it; once.
   - Else each kind gets its weight if Samus is short of it and its most isn't reached (0x2B3754). A kind that she isn't short of weighs nothing.
   - If then nothing weighs anything, each kind that she can hold at all gets its weight, energy among them.
   - A power bomb's number isn't a weight but its share of all.
   - By chance (`m_fNothingProbability`) nothing falls after all. Not so for one that died as it charged, by melee or by the Beam Burst (`CEnemyLifeComponent` +0xD4), or whose action has the tag "Crazy".
   - Small energy has no limit. When it's chosen because nothing else could be, it falls whatever its weight is.
3. **Aeion comes on top** (0x2B486C), with the chance `m_fSpecialEnergyProbability`: so many big ones, then so many small ones, drawn between two numbers each. Only for a player who has an Aeion ability, or if the balance file's `iDropSpecialEnergyWhenNoAbilitiesMode` is 2, as it is by the code. For one without an ability they may fade.

Killed by the Beam Burst (0x80) as it charged, a creature gives other numbers of Aeion (`m_iCrazyWeaponBoost...`), or without those all of it as big ones.

**Missiles before the first statue:** while `FirstTimeDNAStatuePlayed` of the first level's section isn't set, none fall for a player who has more than nine. It is read (0x2B67E4) as she goes back to a checkpoint and as a save is loaded. The script of the statue's own scene says it at once too (`Game.ActivateTotalMissileDrop`, 0x23DFB0).

## Where to (0x2B3B84)

There are eight directions, 45 degrees apart. One is drawn; if it is shut, or was used more often than another, the next one that is better is taken. In it the angle is drawn within 45 degrees, and the depth between `-m_fMaxZDisp` and `m_fMaxZDisp`. The distance is drawn between `m_fMinDistance` and `m_fMaxDistance`,
and half of the creature's smaller side is added (0x2B6700; 50 for one without a creature's movement).

**Shut** (0x2B3FB4, `drop_directions.cpp`) is a direction

- within 45 degrees of the way into the ground, unless `m_bRestrictFloorSectors` is off: for a creature that walks along the ground against the normal of its line, for another toward what it touched last;
- that leads away from the side that is asked for, as the creature stands: all more than 84 degrees off, or with `m_bStrictDir` all more than 37. A door's shield has its front along another axis (x, not z).

When all are shut, the one that was drawn is taken.

## It flies out (0x546D20)

**From where:**

1. The place of the creature, as deep in the scene as the one it is after.
2. With a joint in the settings: from there, and `m_vADNOffset` turns with it. Without one, from the middle of its collider, with `m_vADNOffset` as it is. If the model lacks the joint, or there is none, the offset doesn't count.
3. What an action adds, not turned. It is also where the drop will aim, from the middle of Samus.
4. `m_vDropOffset`, turned as the creature or the joint is.

**The place it gets** (0x3C8EEC, 0x59CDBC) is the first of the 40 that is free; if none is, nothing falls. It begins a tenth of its way out and 1 nearer to the camera, with nine tenths to go and a third of its size. What it gives is the kind's number in the balance file, read at the
start of the program (in 0x12355C).

**Its creature's group** (0x5468AC, by the spawn point that made it) counts it, at +0xBC. Some groups send no other creature while something that fell from theirs isn't taken (`m_waits_for_others`, [spawning.md](spawning.md)). Once one is taken or gone it counts one less (0x165F2C); at none, such a group begins its pause anew.

As the level goes, all go (0x14DF28).

0x546738 and 0x54654C do the same from a place that is given. They hand on "it fades" as "it is taken at once". So Aeion that should fade, for a player without an ability, doesn't if it falls from a given place (in 0x2B486C). Who gives one (0x2B3D84, 0x2B4B50) isn't looked at.

| of a place, 0xB0 bytes | |
|---|---|
| +0x08 | the function that gives it to Samus |
| +0x10, +0x4C | its pictures, 15 at most, and how many |
| +0x50 to +0x64 | whether it still flies out; where to, how far still, for how long |
| +0x68, +0x6C, +0x70, +0x7C | its age; how fast and which way it last flew to Samus; whether it is in the rock |
| +0x7D, +0x7E | used; shown |
| +0x80, +0x84, +0x90 | how much it gives; where it is; where it aims |
| +0x9C, +0x9D, +0xA8 | it comes at once; it fades; it is taken at once |
| +0xA0, +0xA4 | how clear and how large it is |
| +0xAC | its creature's group |

## In play (0x1255F8, 0x136B58)

Each step, for each place that is used:

1. It grows to its full size, ten times that in a second, and gets older. Past `m_fMaxTimeAlive` it goes; before that it blinks from `m_fTimeToStartBlinking` on.
2. **Less than 50 from the middle of Samus it is taken**, unless it fades. (It aims beside her middle if the action that made it said so, until it is within 200.)
3. **It comes to her** from less than 800 away; from anywhere if it is taken at once; always if it was made to come. Scripts can change the 800, or turn that off: then it is 400. One that still flies out comes only after `m_fTimeToBeCollectible`, and from more than 141 away
   only after its time to fly out, which is longer the nearer she is, by half at most.
4. **Her charging beam pulls it** from as far as the square root of `m_fMaxSqrDistanceToAbsorb`, faster with more charge. Not while she aims locked, nor in an action with the tag "Melee Camera Allowed".
5. One that comes or is pulled is young again and shown. One that fades doesn't move: it gets clearer instead until it is gone.
6. Else it flies out further, or drifts on as it last flew, slower by 15 % each step.

It flies through walls. Whether it is in the rock is turned over at each wall it crosses, and only matters for the drift: in the rock it doesn't get slower.

**What it gives** (0x157158): energy (0x141D24, 0x145114), if she lacks any; missiles, Super Missiles or power bombs up to the most (0x14DD78), and the menus are told. At most three effects of taking begin at once, one more each step (0x16888C).

**In slow motion** they are as slow as the rest, but while +0x3310 is off they go by the time without it. Only the camera of Ridley's stages turns that off ([ridley.md](ridley.md), "The stages"); it also asks what is around all of them (0x5BF6C8), with 100 at each side of each. Around a single one that box is inside out: the original has the two corners changed over.

## What is seen of it (0x12355C, 0x3C812C)

At the program's start two groups are made in the [pool of pictures](pictures.md): 60 pictures of `droppables00`, and 300 of `droppables01`, whose light is added. Both stay off until something falls.

Each kind has two to four pictures that lie on top of each other, in this order. They are flat and always face the camera. The color is multiplied with the texture's: violet for energy, orange for Aeion, none for the rest.

| Kind | Pictures, by the names of their strips |
|---|---|
| energy | `Life2`, `Life1` (added), `Life0` |
| big energy | `LifeBig0`; `LifeBig1`, `LifeBig2`, `LifeBig3` (added) |
| missiles | `Missile1` at half strength, `Missile0` |
| Super Missiles | `SuperMissile1` at half strength, `SuperMissile0` |
| power bombs | `Powerbomb1` at half strength, `PowerBomb0` |
| Aeion | `SpecialEnergy2`, `SpecialEnergy1` (added), `SpecialEnergy0` |
| big Aeion | `SpecialEnergyBig0`; `SpecialEnergyBig1`, `SpecialEnergyBig4`, `SpecialEnergyBig6` (added) |
| DNA | none |

Each strip is a single picture of the texture. What moves is the size, by one of two movements that repeat: `Scl` swells by a tenth and back in a third of a second; `SpinScl` grows from 0.75 to 1.73, turns by half and fades away, in 50 steps. The missiles and bombs themselves have none.

**As it falls**, each of its pictures takes the first of its group that isn't in use; when all are, the drop has one less. Random numbers are drawn for each: one for its turn if that is by chance (`LifeBig2`, `SpecialEnergy0`, `SpecialEnergyBig4`), one for the strip's first frame though there is only one, and one more, just as idle, if the movement's start is by chance.
From then on they do as the drop does: its place, its size, shown or not as it blinks, and how clear it is.

**The random numbers begin anew with 0** when all that is set up (0x1098FC, `run_game.cpp`), so what the start drew changes nothing that comes later.

**DNA** is an actor of its own (0x5469C8, 0x546590): [alpha.md](alpha.md), "Its DNA". While it is there, the drops don't get older (+0x00 of theirs).

## Left out

- `m_fSpringBallProbability` and `m_fProbabilityMultiplierForSEWhenDieInCrazy` are read from the file; nothing found uses them.

## Tests

`drops`: drawn settings, hits, arguments of an action, amounts and random numbers against the original's: what is asked to fly out, and what is kept. A player with an Aeion ability isn't covered there; taking Aeion is in `drops_taken`. `actor_files_real`: the settings of the player's own files.

`drop_directions`: drawn creatures against the original's: which directions are shut. Not covered: NaN in its angles, with which the original never ends.

`flying_drops`: drawn places, turns, joints and colliders against the original's, until all 40 places are used: what each keeps, and how many the group counts. Not covered: NaN in a joint's matrix.

`drop_looks`: the groups, strips and movements of the program's start against the original's, with the random numbers; then drops of every kind that begin, blink, grow, fade, move and go, until no picture is left, step by step. Not covered: how the two textures look.

`drops_taken`: drawn places, numbers of the balance file, walls and players against the original's, step by step: what each place keeps, what she has, and that the group waits no longer. `drops_in_play` has her take one of Aeion in the game: one that doesn't fade, which the test itself lets fly, as she has no ability.

`special_energy`: her Aeion part, below.

`drops_in_play`: in the first level a hornoad that is shot drops energy or missiles; it stays while she is far away, comes when she is near, and she has more by what it gives.

## Aeion: what Samus has

`CSpecialEnergyComponent` (0x7921A8, vtable 0x6D8AF0, 0x3C bytes) is her part "SPECIALENERGY" (`src/game/world/special_energy_component.h`): the most she can have (+0x30), what she has (+0x34) and whether it is locked (+0x38).

- **It takes both from her items** (0x3BC14C) as the level begins, as she becomes who plays and as the game is reset: `ITEM_MAX_SPECIAL_ENERGY`, 1000 at least, and `ITEM_CURRENT_SPECIAL_ENERGY`, or all of it if she has no such item.
- **Set** (0x168724) it stays between none and all, and less than a half is none. A change of 0.00001 or less is no change. Else the item is set, her abilities are told (0x1A7AF0), and then those who listen (the game's group +0x16FC, [game-object.md](game-object.md)).
- **A drop adds to it** (0x141E80, 0x168714).
- **Used up** (0x3BC088): she needs only to have some; what costs more than she has takes the rest. While it is locked nothing is used up, and an ability gets the answer no.
- **Filled** by the script function `Fill` (0x3BC3F8) and by the ship (0x2FAD44, 0x3BC410).

**Her Reserve Tank of Aeion** fills it once in the very call that would leave her none, so nobody hears of a moment without any ([gift-bags.md](gift-bags.md), "The Reserve Tanks").

**Left out:** what scripts can ask (`Game.GetPlayerSpecialEnergyStatus`, 0x242F34; no script on the cartridge was found that does).
