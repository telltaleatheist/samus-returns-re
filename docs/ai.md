# What creatures do: the AI part

A creature's AI is a part of it, a `CAIComponent` (`ai_component.h`, vtable 0x6CC11C). It knows how things are around the creature, and has a state that says what it does. Most creatures' state goes
through a behavior tree. Ported are the part's life, its step, the states, what scripts give it, and the tree with the nodes that the gullugg's has. The choice of an attack isn't, so a creature
goes through its tree and is told to stand, where to look and to follow a path, but not to attack. How it moves when it is told: [enemy-movement.md](enemy-movement.md). How it hurts who touches it: [attacks.md](attacks.md).
Of the 3DS's classes with an AI of their own, ours has the gullugg's (`CGulluggAIComponent`), a flying creature.

## A step (0x25B630)

It does nothing unless the part, its entity and the level are on. Then, in this order:

1. The clocks go on. There are two kinds: seconds left, which end at 0, and seconds since something, which are below 0 while it hasn't happened. How long it has been on the screen, and how long off it.
2. Is it ignored? Its action has the tag "Ignore AI", or it was told so for some seconds (+0x21E, +0x220).
3. Is there a target (0x259580)? It is whoever is the player (0x19E80C). Without a path to keep to, a target that is there can always be reached.
4. The state steps.
5. The values `bImpacted`, `bDamaged` and `bEntityImpacted` are off again: what happened to it holds for one step.
6. **A creature that was made out of view falls asleep** (0x5927A4), once, at its first step after the entity's second, unless `m_bSuspendIfNotInFrustum` is off. The entity's own rules wake it
   ([entities.md](entities.md)).

## The states (0x2CFC80)

A machine has states of different classes, and one of them is on. It begins with `INITIAL`, whose only purpose is to be followed by the other at once: `IDLE`, or for one with a tree `BEHAVIORTREE`.
In a step the state steps and then says what follows; that one steps too, with all of the step's time, and so on, at most ten in a step.

A state may be followed by another when the AI is ignored, when the target is dead or when the creature is dead; of these the last that holds counts. No settings that are ported name such a state.
When a creature comes out of the store its machine begins again with `INITIAL` (0x256560).

## The behavior tree

The settings name a file (`m_sBehaviorTreePath`, "BTRE"; 0x289588). It has the values that the tree works with, which a creature gets when a spawn point makes it (0x5C9614), and then the nodes: each its
class, its fields by name, and its children. It is read once for all creatures of a kind, and each gets a copy of its own (0x5A5000, 0x275974). `behavior_tree.h`, `composites.h`, `behaviors.h`.

**A step** (0x27B414) goes through a queue of the nodes that are on, each with how it is with it: new, running, aborting, or waiting for its children. A node runs once and answers. One that is over tells
its parent, which goes to the front of the queue, and so does each child that begins: so all that follows from the end of a node happens in the same step. What goes on comes back at the next. When more than
401 nodes have had their turn, the rest waits for the next step.

| Node | What it does |
|---|---|
| `CSequence` | its children one after the other, until one fails |
| `CSelector` | the same, until one succeeds |
| `CParallel` | all side by side; the first that ends decides, and the others are aborted |
| `CRepeat` | its child again and again; with `m_bWait` from the next step on |
| `CBaseCondition` | asks, and answers yes and no with the statuses that it is given; "Running" asks again. `CIsDead`, `CIsElectrified`, `CIsAIIgnored`, `CHasTrackAtCondition` (a tag of its action) |
| `CWaitAction` | waits some seconds, given as a number or as the name of a value or a setting |
| `CSetCrazyEndAnimAction` | once its action has the tag "Allow Crazy End", starts the one that ends being crazy |
| `CIdleAction` | goes on until it is aborted; in each step it orders the creature to stand where it is, and to look at its target, or with `m_bUpdateViewDirection` off to where it was last told to look |

`CCanAttackCondition` and `CAttackAction` have their fields only: the first says no, the second fails. `CFollowPathAction`: "Along a path" below.

## Where it goes

The part `CAINavigationComponent` (`ai_navigation.h`, vtable 0x6D6A5C) is between the AI and [the movement](enemy-movement.md). The AI gives it orders (0x1E2360): of what kind, where to look, how much of its speed to
use, to which place. An order takes the place of the one before, or changes only what it says. From its first order on it tells the movement in each step (0x3A1C68) the way to the place, in the plane, the look and
how much.

There is one mode for each kind of order. Ported are the second, [along a path](#along-a-path), and the first, to stand: it goes to the place and stays there. Only those whose AI goes by the settings' speed (the gullugg's does) slow down for the last bit, so that
they get there exactly (0x3FC430). In a step that would take it past the place it ends there (0x3FC2E0).

It stands while it is dead or its action has the tag "Ignore AI Navigation". That tag can name a joint ("SpeedSampleNode"): when the action lets the creature go, how fast the joint went on average is told to the
mode (0x3A1C68), and one that follows a path goes on that fast. Orders to stand come from `CIdleAction`, from the state `IDLE` (0x25CB30), and when the creature is turned off (0x255894). One that is turned
round by someone else is told to look to that side (in 0x1D7200).

## Electrified

Samus's lightning armor electrifies who touches it for some seconds (0x2592F8). When they are over, an action with the tag "Electrified" gives way to the one that `m_sElectrifiedPushEndAnim` names. Going
into the store ends it as well (0x256BD8). Nothing that is ported electrifies anyone.

## What scripts give it

`AddBlackboardParam` (0x2571C4) puts a value where the behavior tree reads it, in the section `Params` of a blackboard of its own ([blackboards.md](blackboards.md)). The first letter of its name says of
what kind it is: `i`, `f`, `b`, `s`. `AddLandmark` (0x255A14) names a place, and `SetNavPathPolyGenerationType` (0x259D98) says how paths are made.

## Paths

The level's list has paths, by name ([scenario.md](scenario.md)). The level's script gives them to its creatures. `AddPresetLogicPath` (0x257A54) names one for one of the attack's presets, by number. The
gulluggs have one preset, 0, and fly along its paths while they don't attack. `AddIdleLogicPath` (0x256898) names one for creatures whose tree has a `CFollowIdlePathAction`, which isn't
ported. A path that the level doesn't have, or a preset that the creature doesn't have, is passed over. Taking a creature into use anew forgets them all.

**Which one it takes** (0x5A22F8, 0x5A1AFC). Those of its preset are gone through once, beginning at a random one. A path with one line whose left and right ends its target is between comes first; of several, the
one whose middle is nearest to the target. If there is none, it is the one whose middle is nearest among the others; and if no path has one line, or there is no target, any.

## Along a path

The navigation's mode 2 (`ai_path_following.h`, vtable 0x6DCA84) follows the first line of a path. The node `CFollowPathAction` of the creature's tree gives that order.

- **The node takes a path** (0x27F570) as it begins, the one that [Paths](#paths) says. If an action has just had the creature move, and that path is behind it, it goes on to the nearest one that is in front of it (0x5A51CC), until
  the one that it would choose is in front of it too. The first direction is the one that it looks to, or toward its target if the file says so.
- **It speeds up** (0x27ED9C): the share of its speed that it asks for grows by 1 a second, from 0. The tag "Ignore Follow Path Action Speed Interpolation" has it ask for all at once.
- **It changes paths** when another is the better one now, and it has been on its own for as many seconds as the file says, or its target is no longer over or under it (0x5A0424).
- **When it ends** (0x27F3E8) the creature is told to stand where it is.

Then the navigation:

- **It begins** (0x406184) at the nearest place on the side that it looks to, or to which the order says (0x5C4300), and goes the way whose next place lies more to that side (0x5C4768). On a path of the type "Once" it
  always goes toward the last place.
- **It goes to a point that runs ahead** (0x406858), at least as far off as its settings say (60 for a gullugg, 120 if the file says nothing), and so cuts the corners. At the end of the line "PingPong" turns round and "Loop" goes on at the other end. Any other path ends
  there: once the creature is within 25 of the last place, or past it, it forgets its order and stands (0x5C49F4, 0x407458).
- **How fast** is a share of its speed. It comes to the share that it is told by 1 a second, or as the order says, and four times as fast after an action let it go faster than its own speed; that lasts until it is no longer
  faster than 1 / 0.97 of what it is told (in 0x25B630). The tag "Ignore Follow Path Speed Interpolation" has it change at once, and with "Ignore Follow Path" it stays.
- **It looks** to the side that the point is on, and up or down with it if its settings or the order say so.
- **Through walls** it goes if the order says so, between two places of the path and while it is less than 20 from the line through them.

**Left out:** the search for a way through the level's polygons (0x2DC8B4, 0x6BF6F0). In the original a creature that begins on a path goes there by such a way if it is far enough from the place: if the square of the
distance is greater than half the greatest size of its collider, so already a few units away. It goes that way, and looks to the path or to where it goes as the order says. Ours goes straight there, as the original does when it finds no way, and can so be stopped by a wall. The node's `fRadiusOffset` and `bLookToInitialPathNode` belong to that search.

For a gullugg that is every time that it takes a path: its collider is 120 by 120, so the search begins beyond 7.75. Its spawn point is farther from its path than that: of the first level's gulluggs, the 23 that were made in a visit to each spawn point
all take a path, and begin 59 to 562 away from it. All 23 get there straight, without a wall in their way. After a dive, or after it was pushed, it would search too.

## Its life and its death

Its settings name the creature's life ([life.md](life.md)). One whose AI says so (+0x224, on unless a class turns it off) tells its spawn point of its death; else nobody is told (0x2C1CA0).

## Not ported yet

- **Of the tree:** that a creature may wait for its attack (0x371BEC, and in 0x371E48) and what nodes hear of events (0x371DB8). `CCanAttackCondition` (0x283610), `CAttackAction` (0x27AA68, 0x27A83C,
  0x27A8E8), `CTargetDistanceCondition` (0x2919D8). An action that waits for its own end, or begins where the last one was (in 0x280D88). A
  vector among a file's values. A node that a script adds (0x27AC1C). The classes of nodes that only other creatures' trees have.
- **Attacks:** 0x5BABF4, 0x256930, the settings' +0x30, the gullugg's 0x412364 and 0x4125C0; which comes next (0x258794); and the object at `*0x76F228` where those wait who want to attack (0x15D4F0, 0x15CF18,
  0x180B24, 0x274AB8).
- **Paths:** whether a target can be reached by one (0x2590FC, 0x38D43C, 0x38D180); a path
  along the ground, for those who walk (0x25A344).
- **Of its navigation:** the modes 3 and 4 (0x42C048, 0x4461B8); a function to call once it stands or is at a path's end (an order's +0x1C); and the search for a way to a path (0x2DC8B4, 0x6BF6F0). What the part hears of its movement and its collision (0x3A1BC0, 0x3A1840) goes to the modes, and these four do nothing with it.
- **What it hears of hits** (0x258084, 0x5A2448), and that it is one of four lists' members (0x5414F4, 0x5415B0, 0x54166C, 0x541724).
- **Effects:** of the crazy (0x255EFC, 0x2657FC), the electrified, and an electric area (0x24A3CC, 0x24A70C, 0x5A3060).
- **Its script's functions:** `PreBeginPlay`, `ConfigureEnemyDef`, `BeginPlay` (0x203D84, 0x25C1AC), and the one when a spawn point made it (0x25C400).
- A vector by `AddBlackboardParam`; a target that its own part for it names (+0x198 of the entity); a boss that is a placeholder (0x5A079C), and a placeholder's look (0x553F20); whether one without a model is
  in view (0x1BE718), which ours takes to be; whether the gullugg goes up or down (+0x920, 0x3685A4).

## Tests

`ai`: a gullugg's part with plain settings and with those of a tree, in drawn surroundings, with drawn clocks and with drawn states that follow. After each step or call all that ours keeps, its values and
its states are compared with the original's, bit by bit; and with a drawn file its tree: which nodes are on, and what each node keeps. Paths of several places are without a NaN, as the original never ends with one. What is stood in for is named in the test's head.
