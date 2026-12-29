# The Zeta Metroid

The third form of a Metroid. The first one, `Zeta_001`, is in `s050_area5`, and Area 4 can't be finished without its DNA ([area4.md](area4.md)). `src/game/world/zeta_ai.h` and `zeta_movement.h`, over what all Metroids share ([alpha.md](alpha.md)). Tests: `zeta_ai` compares both with the original by drawn requests, `zeta_in_play` is the game itself.

So far it comes out of its Gamma's skin, stands, can be hurt and killed, and leaves its DNA. It doesn't go anywhere and doesn't attack: its behavior tree, bite, leap and fire aren't ported.

## How it comes

As Samus comes through `Door009`, the level's script plays the scene `introzeta` once ([cutscenes.md](cutscenes.md)). Then the door is locked, the fight's camera is on, and both stand where the scene leaves them. It has one way to fight until it dies (0x3D46F4).

Its **arena** is a shape of the level that the script names (0x2FFAF8), from the floor to the ceiling. The camera keeps all of its height in view, not only the Zeta (0x5C0480).

## What it is on

**Floor, wall or ceiling** (0x5A8AFC): its action says so with the tag "Zeta Surface Type", and once the action is over, what it goes over to counts. An action without a word of it is taken by where its feet are, up or down. On a wall it stands upright or upside down (0x5A8AB4).

From that come:

- **what pulls it** (0x5A8A7C): down on the floor, up on the ceiling, nothing on a wall. An action may say how strongly ("Tweak Gravity", 0x2B25E8);
- **how it walks and turns:** on the ceiling it has actions of its own for it (0x5BBD28, 0x5C0370), and on a wall none;
- **how it looks** (0x2B2930): it turns round with its feet staying where they are;
- **where it stands:** an action may put it at once on its arena's floor or ceiling, its middle 101 away from it (0x2B23FC).

It counts for how long it is off the floor (0x2B2848), and on each surface its attacks and the seconds since the last one (0x2FBF44).

## Where it means to go

Its AI writes numbers into its blackboard, by which its tree is to choose (0x2FE554): how likely it goes from the floor to the ceiling and back, and over a wall to the ceiling. Usually those are 0.5, 0.75, 0.8 and 0.2. After 30 seconds off the floor it means to come down, until it is there. When the Grapple Beam's hold on it ends it means to go to the ceiling for 20 seconds (0x2FFFE8).

It also writes how many attacks it makes at least and at most before it leaves a surface, and how likely it is to stay for one more: two or three on the floor, one on a wall, one or two on the ceiling (0x2FCF5C).

**When she stays out of its reach** (in 0x2FF088) it jumps back from her, if it is on the floor, looks at her, and has at least as much room behind it as before it. That is so when she has been in a Space Jump's spin for more than a second and it had to turn round for her twice, or when she holds on to the ceiling as a Spider Ball for more than two seconds. Its action for that is "abusejumpback".

## What hurts it

A hit counts by the kind of the collider that it touches (0x5C03C4, 0x2FF808): its core, the two places at the core for the Grapple Beam, and its mouth. Only ice, missiles and a boost of Samus's do anything there; a beam without ice and a bomb don't. Everywhere else it has armor. The harm is multiplied by the numbers of the balance file: a missile does less than its worth, ice does more, and a charged shot of it three times its worth. The Screw Attack touches it without harm, unless it comes with ice and touches one of those places.

**As it stands, its core is covered:** a missile from the front goes off its head. One from between its legs hits the core (tried).

**It dies** with a camera from afar or one from near by, which is the Omega's by the file's name (0x3D5018). Then as for an Alpha: the DNA comes out, it is counted, the door opens.

## What is missing

- Its tree, with climbing, turning, chasing and the Grapple Beam's hold on it; its bite and leap; its fire. In that order in [area4.md](area4.md).
- With the hold: the four states of its AI for it (0x2FDB04), and what it does with its balls of fire (0x2FC0C8, 0x2FE2DC, 0x2FEA48).
- Tried only in the test beside the original, not in the game: walls, the ceiling, the jump back. Without its tree it never gets there.
