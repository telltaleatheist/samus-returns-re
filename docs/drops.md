# What enemies drop

Energy, missiles, Super Missiles, power bombs and Aeion fly out of a creature that dies, and Samus takes them. A drop is no entity but one of 40 places in one object (`*0x76F2AC`, made at 0x1377A0), each a few small flat pictures.

What falls is ported (`src/game/world/drop_component.h`), and that it gets a place and starts to fly (`fly_out.cpp`, `flying_drops.h`). That it moves, is seen and is taken isn't: so far it stays in its place until the level goes.

## The part

`CDropComponent` (0x78F048, vtable 0x6CD5A8, 0xB4 bytes) is the part "DROP" of a creature or a thing. Its settings are `CCharClassDropComponent` (0x78EF30), from the actor file. They say how much each kind weighs, how many fall, how far and to which side, and are copied to the part (0x2B5F84)
as `Drops`, 0x78 bytes. An action or another caller changes a copy of those.

What sets it off:

| What | Where |
|---|---|
| kind 87 of an action: a creature's end | 0x2B4BF4 |
| a creature that goes to pieces of ice | 0x2EFBB0 |
| a thing that a hit breaks, by seven switches of its settings: whether melee, electric melee or anything else did it | 0x2B6628 |

A creature that the Energy Shield killed (`ENERGY_SHIELD`, 0x200) drops nothing (0x2B36F0).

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

**Missiles before the first statue:** while `FirstTimeDNAStatuePlayed` of the first level's section isn't set, none fall for a player who has more than nine. It is read (0x2B67E4) as she goes back to a checkpoint and as a save is loaded.

## Where to (0x2B3B84)

There are eight directions, 45 degrees apart. One is drawn; if it is shut, or was used more often than another, the next one that is better is taken. In it the angle is drawn within 45 degrees, and the depth between `-m_fMaxZDisp` and `m_fMaxZDisp`. The distance is drawn between `m_fMinDistance` and `m_fMaxDistance`,
and half of the creature's smaller side is added (0x2B6700; 50 for one without a creature's movement).

## It flies out (0x546D20)

**From where:**

1. The place of the creature, as deep in the scene as the one it is after.
2. With a joint in the settings: from there, and `m_vADNOffset` turns with it. Without one, from the middle of its collider, with `m_vADNOffset` as it is. If the model lacks the joint, or there is none, the offset doesn't count.
3. What an action adds, not turned. It is also where the drop will aim, from the middle of Samus.
4. `m_vDropOffset`, turned as the creature or the joint is.

**The place it gets** (0x3C8EEC, 0x59CDBC) is the first of the 40 that is free; if none is, nothing falls. It begins a tenth of its way out and 1 nearer to the camera, with nine tenths to go and a third of its size. What it gives is the kind's number in the balance file, read at the
start of the program (in 0x12355C).

**Its creature's group** (0x5468AC, by the spawn point that made it) counts it, at +0xBC. Some groups send no other creature while something that fell from theirs isn't taken (`m_waits_for_others`, [spawning.md](spawning.md)). As nothing is taken yet, such a group sends no more once one of its creatures has dropped something.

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

## Left out

- **Which directions are shut** (0x2B3FB4): by the ground (`m_bRestrictFloorSectors`) and by the side that the settings ask for. In ours all are open.
- **The other kinds of an action:** 29, 241 and 248 (in 0x2B4BF4).
- **The drop in play:** its step (0x1255F8, 0x136B58), how it is taken (0x157158, 0x16888C, 0x14DD78, 0x141D24, 0x3C80B0), its pictures (0x12355C, 0x1374B4, 0x1375C8, 0x1376A0, 0x3C812C, 0x123264), with the random numbers that they draw, and its sounds (0x14DADC,
  0x14DBCC, 0x14DC4C).
- **DNA**, which is an actor of its own (0x5469C8, 0x546590).
- Drops from a place that is given (0x2B3D84, called only from 0x3E30C0), and what a swarm's part "CONTROLLER" (0x78E144) says of who killed it.
- `m_fSpringBallProbability` and `m_fProbabilityMultiplierForSEWhenDieInCrazy` are read from the file; nothing found uses them.

## Tests

`drops`: drawn settings, hits, amounts and random numbers against the original's: what is asked to fly out, and what is kept. A player with an Aeion ability isn't covered, as ours has none. `actor_files_real`: the settings of the player's own files.

`flying_drops`: drawn places, turns, joints and colliders against the original's, until all 40 places are used: what each keeps, and how many the group counts. Not covered: NaN in an offset that is turned and in a joint's matrix.
