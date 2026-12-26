# Triggers

A trigger is a place in a level that notices who comes in, stays and goes out, and sets something off: a script function, harm, the sound of water. It is a part of an entity, `CTriggerComponent`
(record 0x79A580, table 0x6D0EDC, abstract); the one that is made is `CColliderTriggerComponent` (record 0x78E9CC, table 0x6DA2AC, 0x1C4 bytes), which has a shape. Ours is
`src/game/world/trigger_component.h`. The areas with music and with a sound of their own (`CAreaMusicComponent`, `CAreaSoundComponent`) derive from it.

17 of the cartridge's levels have triggers, 916 in all: 780 with a box and 136 with one of the level's shapes.

## What a level says of one

`SetScenarioParams` (0x3D633C) and `SetAABBTriggerScenarioParams` (0x3D6A6C) begin alike (0x321E4C). The call goes to the part's `call` by name.

| argument | kept at | in the levels |
|---|---|---|
| on from the start | +0x18 | 36 are off |
| functions for `OnEnable`, `OnDisable` | +0x148, +0x15C | none |
| functions for `OnEnter`, `OnExit`, `OnAllExit` | a condition each, "_Default" with that name after it | 409 and 180 have the first and the second, none the third |
| `OnEnable`, `OnDisable` each time, not once | +0x170, +0x171 | 32 |
| the three others each time | the condition's +0x31 | often |
| for everyone, not only the player | +0x176 | none |
| is water, is what the suit protects from (?) | +0x174, +0x175 | 117 have both |
| keeps in the blackboard what was done | +0x1BC | 92 |
| "water", "lava", "none": how it sounds in there | +0x30, +0x34, +0x39, from `CTunableTriggerComponent` | 97, 20 |
| the shape's name, or three sizes | the shape | |

All after the third group is optional, one by one, in the original. A trigger in water or in what +0x175 is steps each time, whatever interval its class has.

The shape: a box of that size around the entity's place, as wide as the first number and as high as the third, the second is its depth and unused (0x3D6830); or the level's shape of that name, which stays the level's (0x1AD040, 0x59DA4C). The box is in the
collider's shape and not in its place, which stays 0, 0, so a trigger that moves would leave its shape behind. The collider is the trigger's own, on no layer, and in no space. An empty name takes the shape away; a name
that the level doesn't have changes nothing.

## Who is in it, and when

In the trigger's step (0x3238C0, 0x322578), if it is on, in play and its interval is over:

1. It is asked who touches it now (table +0x90, 0x3D63E4): the one who plays, if their body's collider touches the shape (table +0x94, 0x5C0690). First the two boxes, then the shapes (0x1FBB34), of which the first contact
   says where. Going by a name, the same function asks for another of the player's colliders. If the trigger harms, the body is what Samus's movement says at its table +0x15C (0x5AA458).
2. Each that was in it (+0x40: a count and room for 16, each a handle and a place): one who is gone is dropped; one who no longer touches it leaves; one who still does gets the new place, and "stays" (table +0x98).
3. Each that is left over comes in (0x323B34).

Coming in: the player's name is noted at +0x144, for `IsPlayerInside`; the trigger's entity goes into the entity's chain at +0x08; the edges are switched (below); then "comes in" (table +0x88). Going out: the name is empty again, the last takes the place in the list,
then "goes out" (table +0x8C), the chain, the edges, and, when nobody is left, "all are out" (table +0x9C).

All leave at once when it is turned off (0x3213AC), when its entity leaves the scenario (0x322AA8) and when it is deleted (0x324724), the last who came first (0x322AF0). An entity that leaves the scenario leaves its triggers
before anything else, in the order of its chain (0x1B9D10, 0x1C85CC).

The place given on going out is what the list has there after the last took it: for the last their own, where they last touched it. Leaving with the scenario gives none. As only the player counts, there is never more than one.

**For everyone, for no one.** The original has a way for a trigger to notice whoever is in the level's space, on the layers of +0x1BE. For each collider it asks whether the one it belongs to is an entity. But an entity's collider belongs to its
collision part, so nobody is found. No level asks for it. And the player's colliders are looked for by layer when the trigger's own has layers, which it never has (both callers give 0). Neither is in ours.

The step ends with the player's place noted at +0x198, for the conditions. When the player is put at a start point, each trigger of the scenario forgets it (+0x194, in 0x12F9F0).

The scenario keeps its triggers in a list (+0x1A8), and in another (+0x1F0) those with +0x177, a byte that only the constructor writes with its offset, and there a 0.

## Conditions, and what they set off

A condition (0x114 bytes, 0x3234FC, `AddActivationCondition` in 0x323EB0) has a name, when it counts (enter, exit, all out, stay), the class of the entity it is for, on which of the four sides one must be, whether it is on, whether it counts each time or once
(+0x110, kept in the blackboard as "..._Done"), how often it counts while one stays, and what is done (+0x3C: a triggered action of 0xD4 bytes). When something happens, all that fit are gone through (0x322EF8): the script function with
the entity's name and whether it came from the inside (?), then the triggered action (0x202CF0): it calls another entity's function, turns a group on, loads another scenario or harms. Last, when the trigger's entity has a script and
+0x2D is set, that script's own function `OnEnter`, `OnExit`, `OnAllExit` or `OnStay`.

All 961 conditions of the levels are named for damage: by spikes (645), brambles (242), lava (40), poison (26) and heat (8). They count on entering (484) or while one stays (477).

A trigger that harms (+0x18C, from a condition's damage, with the kinds at +0x190) switches the edges off for Samus while she is in it, and so whether she can hang on one (0x1F2A60, the game's +0x12E): but not in water, nor for three of the kinds
(0x20000, 0x40000, 0x200000).

## The pieces

| piece | functions | KB |
|---|---|---|
| the part, its shape, who is in it | 0x3245DC, 0x324724, 0x321E4C, 0x3224C4, 0x322AA8, 0x322AF0, 0x3238C0, 0x322578, 0x323B34, 0x1C85CC; 0x3D6AC4, 0x3D62F8, 0x3D6830, 0x3D6A6C, 0x3D633C, 0x3D63E4, 0x5C0690 | 7.1 |
| conditions, the edges, and the script functions they call | 0x3234FC, 0x323458, 0x322A0C, 0x323EB0, 0x1F2A60, 0x322EF8, 0x32244C, 0x5C08B8, 0x5C063C, 0x323D84, 0x3213AC | 4.9 |
| what the triggered action does: harm, groups, another scenario | 0x27321C, 0x272C50, 0x2732E4, 0x202CF0, 0x5AA458 | 2.8 |
| water, lava and heat, and how they sound | 0x3239B0, 0x323674, 0x32376C, 0x3217C8, 0x323D30, with the game's +0x100: 0x252EDC, 0x15C97C, 0x1445DC | 2.5 |
| what is kept in the blackboard, and scripts asking | 0x3214DC, 0x5AF2E0, 0x3218BC, 0x321A80, 0x321C44, 0x22B8C8, 0x22C580, 0x23A8D8, 0x23E554, 0x5BE634 | 2.5 |
| areas with music or a sound of their own | 0x355CD0, 0x355BC4, 0x3557F4, 0x355780 | 1.0 |

The Morph Ball's change hands a trigger from one player to the other without anyone leaving (0x1F2918, called by 0x1E09B8 and 0x1E0E34): that goes with the ball.

The first is ported, but for these: the conditions made from a level's own functions, the edge switch, the function for `OnDisable`, the scenario's lists of water and heat (+0x1C0, +0x1D8) and the look of water (0x1445DC). The log
names each call to a trigger that does nothing yet, once. Not ported either: a trigger's settings kept in the blackboard, which `EnableTrigger` and `DisableTrigger` write.

## Tests

- `triggers`: three triggers with boxes and shapes of the level's, and two players, against the original's code: 600 runs in which players move, take each other's place, leave the level and are deleted, and triggers are told new
  settings, moved, turned on and off, and leave the level. What is set off is only said, with who and where; all that is kept is compared after each request. The tests of shapes against each other are [collision.md](collision.md)'s.
  Then the original alone is asked for a trigger for everyone: it touches the player's collider and still finds nobody.
