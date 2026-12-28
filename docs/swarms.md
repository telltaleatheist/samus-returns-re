# Swarms: many small creatures that are one actor

A swarm is one actor without a model. It is seen as groups of small flat pictures, each picture a creature with a life of its own. The parabites of Area 2 are the ones that are ported: ten groups of five. The bees use the same parts, with a controller of their own (`CBeeSwarmControllerComponent`, 0x78DA54), which isn't ported. The fleech swarm is none of these: [fleech-swarm.md](fleech-swarm.md).

| part | what it does | ours |
|---|---|---|
| "BILLBOARD", `CBillboardComponent` | makes the groups and their pictures, and sounds for the whole | `billboard_component.h` |
| "COLLISION", `CBillboardCollisionComponent` | a round collider for each group | `billboard_parts.h` |
| "LIFE", `CBillboardLifeComponent` | hands each hit to the group that is met | `billboard_parts.h` |
| "CONTROLLER", `CSwarmControllerComponent`, `CFlockingSwarmControllerComponent` | where the groups go, who of them a hit reaches, how each and the whole end | `swarm_controller.h` |
| "ATTACK", `CSwarmAttackComponent` | its harm | `swarm_attack.h` |

## What is seen

The pictures come from the pool that the electric mines use too (`picture_pool.h`): one group of the pool for the whole swarm, shared out among its own groups as it is turned on (0x357130). A picture has a **strip**, the frames that it shows, and a **movement**, a path around its place; a group has a movement as well. The actor's file has the strips and movements themselves, and they go into the pool's banks as it is read (0x4100B4).

- As it begins (0x356D34), each group starts its movement at a frame by chance. Its pictures get the strips and movements of the lists in turn, the first by chance.
- Colors may differ a little from picture to picture, by chance; a parabite's don't.
- **Turned on twice**, a group has some pictures twice: the original adds to the list without emptying it. Ours does too.

## Who is hit

What touches a group's collider asks the life part, which asks the group's controller (0x3E336C). For shots each group counts as met by itself, so one that goes on goes through several (0x5B4FA0). Who of the group is reached goes by the kind of hit:

| hit | whom |
|---|---|
| a beam | the first on its line, of that group. It loses the damage; a parabite has 1 life |
| a charged beam, a missile, a Super Missile | the first on its line, and all around that one, of every group. The distance is a tunable number of its kind |
| a bomb | all of the group within the blast |
| a Power Bomb, the Screw Attack | all of the group |
| a plain blow of her melee | nobody |
| an electric blow | all within its circle, of every group that is before her (0x3E143C) |
| her Lightning Armor, touched | the first on the line and all around that one (0x3E2E40) |

A creature on the line counts wherever it is in depth. The Plasma Beam goes on, all others end at who they reach; one that reaches nobody flies on through the group.

**How one ends** (0x3E1CFC, 0x3E30BC): it shows the strip "death" where it is and no longer moves; at the end of that it is gone, and may leave a thing. One that lives on shows "impact" and "impact2". With a group's last one its collider goes; with the last of all the swarm dies and is deleted.

**What they leave** (0x2B3D84): the settings say how many things a whole swarm leaves, or that each creature may leave one, as the parabites do; then its actor's usual chances count, [drops.md](drops.md). The number of things of one drop is counted twice over, so three would be nine; a parabite's is one.

## Where it is

At first each group is around the first place of its path, by chance, within 0.8 of the reach that its settings have, and its creatures are around its middle (0x43A85C, 0x5C9F48). The level's script gives a parabite one path for its rest, and two shapes with a path each.

## How they flock

**The target** (0x6A8270) goes along a path, at the groups' own speed, from one place to the next and round again; without a path it stays at home. In the mode `Loop` that is the path that the swarm lives on (0x439778), in the others the one for its rest (0x439300). 

**A hit sends them** (0x43AD9C), in the modes `StaticAttack` and `StaticAttackLoop`, when they rest: along the path of the first shape that who has hit them stands in, or else along the path that they live on, if they have one. In `StaticAttack`, the parabites' mode, they go through it once and then back to rest; in the other round and round. So they don't look for her: they fly along the path on her side, whether she is still there or not, and nothing but a hit that does something sends them.

**Where a group wants to go** (0x5C9854) is a sum of directions, each 1 long times a factor of the settings:

- to the target;
- away from the groups that are too near, seen from their middle. How near that is swells and shrinks with time, as a sine;
- to the middle of all others, only when none is too near;
- back, when it is farther out than the settings' reach: at rest from the target, along a path from the line that the target goes along.

How deep they are in the picture hardly counts. Only groups that are seen are asked.

**How it gets there** (0x439CFC): it always flies at the same speed, and turns only so far in a step. With the settings' sharp turns on, one that flies away from the target turns nine times as fast. So they never stand still, and swirl about the target.

**The pictures turn** with it (0x439A64), by one number for a group, of 255 for a whole turn. By the kind `Inclinate` they lean a little as they fly to the left or right, one step at a time, and with `Raw` they look where they fly.

## What a touch does

Each group touches by itself, with its round collider, and hurts as often as it has creatures left: their damage times that number, up to the most that the settings allow (0x3A0BC4). A full group of parabites hurts five times as much as the last of one, and just comes to that most. The rest is as with any creature, [attacks.md](attacks.md): Samus is thrown back and can't be hurt for a while, so a second group doesn't count at once.

**Her Lightning Armor** keeps it off for a part of the plain price. It strikes back along the line of the touch, from where she was met: a creature of that group on the line dies, with all around it. When none is on the line, nobody dies, and the touch costs all the same.

## What is heard

One loop while more than a share of all is left, another while fewer are; and a sound for each hit, out of four files by chance. The number is drawn from 0 to 3, but the files have 1 to 4: every fourth hit asks for a file that isn't there, and the last file is never heard.

## What an electric blow costs

It asks the attack part for the name of its damage, which has its own price ([abilities.md](abilities.md)): for parabites a small part of the plain one, and it counts once, however many of them die.

## Checked

- `swarm_controller`: a made-up swarm, beside the original's own parts, from its making to its end: pictures, colliders, lives, sounds, the falls that it asks for, the damage of a touch and the random numbers. More than half of the swarms flock, about a target at rest or along a path. Stood in for: for the others, what other kinds of controllers have of their own (speed, target); and the effect.
- `drops`: what a creature leaves. `melee_hits`: whom a blow strikes. `lightning_armor`: that a swarm that is kept off is told.
- `parabites_in_play`: Area 2's first swarm, which flies about its rest, with her beams, her blows, a missile, their harm and her armor, until none is left; that her first hit sends them over her and back to rest.
- Not compared by themselves: the lists of who a shot has met.
