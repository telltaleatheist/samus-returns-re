# What creatures do: the AI part

A creature's AI is a part of it, a `CAIComponent` (`ai_component.h`, vtable 0x6CC11C). It knows how things are around the creature, and has a state that says what it does. Most creatures' state goes
through a behavior tree. Ported is the frame: the part's life, its step, the states and what scripts give it. The trees, the attacks and the movement aren't, so a creature with an AI does nothing by it.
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

## Electrified

Samus's lightning armor electrifies who touches it for some seconds (0x2592F8). When they are over, an action with the tag "Electrified" gives way to the one that `m_sElectrifiedPushEndAnim` names. Going
into the store ends it as well (0x256BD8). Nothing that is ported electrifies anyone.

## What scripts give it

`AddBlackboardParam` (0x2571C4) puts a value where the behavior tree reads it, in the section `Params` of a blackboard of its own ([blackboards.md](blackboards.md)). The first letter of its name says of
what kind it is: `i`, `f`, `b`, `s`. `AddLandmark` (0x255A14) names a place, and `SetNavPathPolyGenerationType` (0x259D98) says how paths are made.

## Its life and its death

Its settings name the creature's life ([life.md](life.md)). One whose AI says so (+0x224, on unless a class turns it off) tells its spawn point of its death; else nobody is told (0x2C1CA0).

## Not ported yet

- **The tree** of `BEHAVIORTREE`: 0x371AE4, 0x371B68, 0x371BEC, 0x371DB8, and what 0x371DEC, 0x371E10 and 0x371E48 do with it.
- **Attacks:** 0x5BABF4, 0x256930, the settings' +0x30, the gullugg's 0x412364 and 0x4125C0; which comes next (0x258794); and the object at `*0x76F228` where those wait who want to attack (0x15D4F0, 0x15CF18,
  0x180B24, 0x274AB8).
- **Paths:** the level's (0x59D734), which `AddPresetLogicPath` (0x257A54, 0x257AFC) and `AddIdleLogicPath` (0x256898) name; whether a target can be reached by one (0x2590FC, 0x38D43C, 0x38D180); a path
  along the ground, for those who walk (0x25A344).
- **Orders to its navigation:** 0x1E2360, and that `IDLE` looks at the target (0x25CB30).
- **What it hears of hits** (0x258084, 0x5A2448), and that it is one of four lists' members (0x5414F4, 0x5415B0, 0x54166C, 0x541724).
- **Effects:** of the crazy (0x255EFC, 0x2657FC), the electrified, and an electric area (0x24A3CC, 0x24A70C, 0x5A3060).
- **Its script's functions:** `PreBeginPlay`, `ConfigureEnemyDef`, `BeginPlay` (0x203D84, 0x25C1AC), and the one when a spawn point made it (0x25C400, 0x5C9614).
- A vector by `AddBlackboardParam`; a target that its own part for it names (+0x198 of the entity); a boss that is a placeholder (0x5A079C), and a placeholder's look (0x553F20); whether one without a model is
  in view (0x1BE718), which ours takes to be; whether the gullugg goes up or down (+0x920, 0x3685A4).

## Tests

`ai`: a gullugg's part with plain settings and with those of a tree, in drawn surroundings, with drawn clocks and with drawn states that follow. After each step or call all that ours keeps, its values and
its states are compared with the original's, bit by bit. What is stood in for is named in the test's head.
