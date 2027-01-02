# The Zeta Metroid

The third form of a Metroid. The first one, `Zeta_001`, is in `s050_area5`, and Area 4 can't be finished without its DNA ([area4.md](area4.md)). `src/game/world/zeta_ai.h` and `zeta_movement.h`, over what all Metroids share ([alpha.md](alpha.md)). Its tree's nodes are in `src/game/behavior/zeta_behaviors.h`, its attacks in `src/game/world/zeta_attacks.h`. Tests: `zeta_ai`, `zeta_behaviors` and `zeta_attacks` compare them with the original by drawn requests, `zeta_in_play`, `zeta_climbs_in_play` and `zeta_attacks_in_play` are the game itself.

So far it comes out of its Gamma's skin, goes after Samus over the floor, the walls and the ceiling, bites, leaps over her, spits fire in five ways, can be struck back, pulled down with the Grapple Beam, hurt and killed, and leaves its DNA. That is all of it but for the few things at the end.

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

## How it goes there

These are nodes of its tree. The tree asks what it is on and what it was on before (0x298ED8), how many attacks it made there (0x29C444), and for how long it made none (0x29C844). After four seconds on the floor without an attack it leaves too.

- **To a wall and onto it** (0x28E678). It runs away from Samus, to the wall on that side. The place where it leaves the floor is reckoned from how far its action "runground2wall" will carry it, so that it ends 101 from the wall. If it looked the other way, was not to attack on the way, and has at least 300 to go, it plays "turn2run" first. From the ceiling the same leads down onto a wall ("runceiling2wall").
- **Off the wall** (0x291F38): with its head up to the ceiling, with its head down to the floor. A small push in the first fifth of a second evens out what the action alone would miss by.
- **It turns on the wall** (0x28C46C) if its head is on the wrong side for where it means to go, and is pushed at the same time to the height from which the next action ends right.
- **No going back:** while one of the actions on a wall plays, the tree can't take it away from it (0x28E08C, 0x291E68, 0x28C894).
- **When she isn't in its arena** it comes down and waits at the end that is farther from her, 600 from the wall, and looks into the arena (0x292D18).
- **Along the ceiling** (0x29B7A4) it goes to a place by chance: not nearer to the ends than 600, and not within 200 of itself.

## Its bite and its leap

What it chose on the floor and can't begin it gives up after three seconds. Then only the bite or "CLOSEFIRE" has it choose again ([attacks.md](attacks.md#when-it-waits-too-long-for-its-attack-0x256930-0x259b00)).

Each attack says on which surfaces it may begin, and whether it counts among those after which it leaves the surface (0x5A00B0, 0x2FBB8C). These two are for the floor, and need Samus on the ground, not hanging.

**She is within its reach** (0x5A0280) when what she stands on is less than 500 above the arena's floor, or when she is in the air for less than three seconds and neither in a Space Jump's spin nor hanging. Only the bite asks for that.

**The bite,** "BITE", with her up to 400 away. It warns with one of three actions: "attackbiteinit", a longer and a shorter one, but never the same as the last time (0x5BF2C0), as a Gamma does with its sting. Then "attackbite" takes 160 of her energy (tried).

**She can strike it back** as it comes (tried): it goes into "attacksynchrofail", and a shot of hers then begins the hold "grabsamuszeta", in which she fires at it. Only a shot at its core does (0x5ACC54). An event of that action takes both to the middle of the arena, so that the scene has room ([smart-objects.md](smart-objects.md)). At its end the Zeta means to go to the ceiling.

**The leap,** "JUMP", with her 600 to 700 away (0x5AB528). It begins only if

- she doesn't move away from it,
- it has more than 1,400 before it in its arena,
- on its own side of her the arena goes on for 700 and half its width more.

It harms her only by its touch, and doesn't count among its attacks there. As it comes down (0x2E38D4) it either turns to her ("jumpturn") or runs on and leaves the floor ("jump2run"). It runs on when she is still more than 100 before it, and by an even chance if it already made an attack on that surface. Both ways tried, the second with her put ahead of it as it leaps.

## Its fire

Five attacks (`src/game/world/zeta_fire.h`), all seen in the game. All of them count among the attacks after which it leaves a surface.

| where | which | when |
|---|---|---|
| the floor | "CLOSEFIRE" | she is 300 to 600 away and within its reach, and it has 700 of free way before it from where it would stand for it (0x5B9328) |
| the floor | "GROUNDFIREBURST" | not twice within half a second, nor a third time before it leaves the floor, unless she keeps out of its reach (0x5C376C) |
| a wall and the ceiling | "FIREBURST" | |
| the ceiling | "FIREARC", "BOUNCINGFIRE" | one of the two for each time that it is up there, and in turn at first (0x5B32C0, 0x5BD824) |

She keeps out of its reach when she is in a Space Jump's spin for more than a second, holds on to what is above her as a Spider Ball for more than two, or hangs (0x5ACB14).

**Close by** it breathes a flame, which is a collider of its own at its mouth. It took 120 of her energy (tried).

**The burst** (0x42D3E0 to 0x42DBF8, 0x5C7D14) is three balls, one after the other. From the floor it may jump back before it. It charges, except on the floor while she is in a Space Jump's spin. Each ball goes to where she will be, by how she moved in the last 20 steps:

- The newest steps count by far the most, her speed to the side counts for a quarter, and that up or down for half.
- It looks ahead for as long as the ball flies, at most a second. The longer she is in the air the less it looks ahead: from half a second on, and after one and a half not at all. So too when she hangs, or stands on something high.
- The place is never under the ground below her nor nearer than 50 to the arena's edge.

It holds its head up, straight or down by where the ball is to go, with actions of their own for each on the floor, a wall and the ceiling. If she is behind it on the floor before a ball leaves, the burst is over.

**The arc** (0x34F25C, 0x34F6F4) is seven balls side by side from the ceiling, 25 degrees apart, from one side to the other. Which side is first is drawn. Before the first it works out where its mouth will be at each of the seven, and turns them all by as much as it takes for the one that would pass nearest to her to go right at her.

**The balls that bounce** (0x3BDBB4) are six, all over half a circle and slow. Then it hangs there exhausted for ten seconds, which is when the Grapple Beam takes hold of it. As that ends, or as she has pulled it down, the balls go out within 0.6 seconds.

**A ball** (0x3A0CC4 to 0x3A0FCC) is an entity of its own. One of the first two kinds is over at whatever it meets. One that bounces is thrown back by walls as light by a mirror; if it would then go nearly level or nearly upright, its way is turned toward the diagonal. It flies on through Samus and can hurt her again.

- **Her shots go through it** (0x2C12F4), but for those of the Beam Burst.
- A hit that does meet it takes of its life, which its file gives it (0x3A0D90).

## When the Grapple Beam holds it

Its point for the beam is open only in some of its actions: "exhausted" after its fire, and those of the hold itself. Four states (0x2FDB04):

1. **Free.**
2. **She has it** (0x2FCE20), for five seconds. Then it breaks away ("yankbreak"), unless she pulls just then.
   - **As she pulls** (0x2FC0C8) it is dragged. If she eases off after 0.2 seconds or more, it breaks away at once, unless it is still exhausted for another second or longer: then, and before those 0.2 seconds, it only hangs on again.
   - **If she lets go** (0x2FEA48) while it is exhausted for another second or longer, it is so again ("yank2exhausted"), and she can take hold of it once more. With less left it has rested. Were it not exhausted at all, it would go into "exhaustedfirearcinit" and spit fire for three seconds.
3. **It falls** (0x2FC894) once she pulled for long enough. The place that counts is 200 behind it: with Samus within 500 of that, it is pushed the other way by 200 a second.
4. **It lies stunned** (0x2FC048) from the end of "yankfallendleft" or "yankfallendright" for three seconds. Then it gets up: "attackrecovery", with the side, and with "back" if she is behind it (0x2FBC94).

That it broke away is said by its action's event 73 (0x2FC1C4).

## What hurts it

A hit counts by the kind of the collider that it touches (0x5C03C4, 0x2FF808): its core, the two places at the core for the Grapple Beam, and its mouth. Only ice, missiles and a boost of Samus's do anything there; a beam without ice and a bomb don't. Everywhere else it has armor. The harm is multiplied by the numbers of the balance file: a missile does less than its worth, ice does more, and a charged shot of it three times its worth. The Screw Attack touches it without harm, unless it comes with ice and touches one of those places.

**As it stands, its core is covered:** a missile from the front goes off its head, a tilted box that moves as it breathes. Some get past it into the open mouth, which takes harm too. One from between its legs hits the core (all tried).

**It dies** with a camera from afar or one from near by, which is the Omega's by the file's name (0x3D5018). Then as for an Alpha: the DNA comes out, it is counted, the door opens. Only from the DNA the place where it was made, its arena and the detector hear of its end, 112 steps after the last hit (its AI's +0x224 is off, 0x300224; [alpha.md](alpha.md)).

## Its glow

Eleven of its actions, those before the arc of seven balls among them, have the tag "Material Property Transition" ([entities.md](entities.md), "The model"): for seven of them the color of its body's material goes from a dark to a full red in half a second, and back as the arc begins. Its alpha stays 0, and hardly anything is seen of it: in ours at most 55 pixels of the 3DS's picture change, by 42 of 255 at most. What is seen is the red ball at its mouth. As it breathes fire from close its throat and forearms do glow, by another event of those actions, with the fire and not before it. The other four ask for a material `mp_fxmodelmtl02_00`, in small letters. Its model has it as `MP_FXModelMtl02_00`, so those do nothing, in the original as in ours. The evolved Zeta's file says the same.

## What is missing

- The test of the hold in the game starts "exhausted" itself rather than wait for the balls that bounce.
- Tried only in the test beside the original, not in the game: the jump back.
