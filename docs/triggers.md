# Triggers

A trigger is a place in a level that notices who comes in, stays and goes out, and sets something off: a script function, harm, the sound of water. It is a part of an entity, `CTriggerComponent`
(record 0x79A580, table 0x6D0EDC, abstract); the one that is made is `CColliderTriggerComponent` (record 0x78E9CC, table 0x6DA2AC, 0x1C4 bytes), which has a shape. Ours is
`src/game/world/trigger_component.h`. The areas with music and with a sound of their own (`CAreaMusicComponent`, `CAreaSoundComponent`) derive from it (`src/game/world/area_components.h`).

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
| is water, slows | +0x174, +0x175 | 117 have both |
| keeps in the blackboard what was done | +0x1BC | 92 |
| "water", "lava", "none": how it sounds in there | +0x30, +0x34, +0x39, from `CTunableTriggerComponent` | 97, 20 |
| the shape's name, or three sizes | the shape | |

All after the third group is optional, one by one, in the original. A trigger that is water or slows steps each time, whatever interval its class has.

The shape: a box of that size around the entity's place, as wide as the first number and as high as the third, the second is its depth and unused (0x3D6830); or the level's shape of that name, which stays the level's (0x1AD040, 0x59DA4C). The box is in the
collider's shape and not in its place, which stays 0, 0, so a trigger that moves would leave its shape behind. The collider is the trigger's own, on no layer, and in no space. An empty name takes the shape away; a name
that the level doesn't have changes nothing.

## Who is in it, and when

In the trigger's step (0x3238C0, 0x322578), if it is on, in play and its interval is over:

1. It is asked who touches it now (table +0x90, 0x3D63E4): the one who plays, if their body's collider touches the shape (table +0x94, 0x5C0690). First the two boxes, then the shapes (0x1FBB34), of which the first contact
   says where. Going by a name, the same function asks for another of the player's colliders. If the trigger harms, the body is what Samus's movement says at its table +0x15C (0x5AA458).
2. Each that was in it (+0x40: a count and room for 16, each a handle and a place): one who is gone is dropped; one who no longer touches it leaves; one who still does gets the new place, and "stays" (table +0x98).
3. Each that is left over comes in (0x323B34).

Coming in: the player's name is noted at +0x144, for `IsPlayerInside`; the trigger's entity goes into the entity's chain at +0x08; whether edges hold her is looked at (below); then "comes in" (table +0x88). Going out: the name is empty again, the last takes the place in the list,
then "goes out" (table +0x8C), the chain, the edges, and, when nobody is left, "all are out" (table +0x9C).

All leave at once when it is turned off (0x3213AC), when its entity leaves the scenario (0x322AA8) and when it is deleted (0x324724), the last who came first (0x322AF0). An entity that leaves the scenario leaves its triggers
before anything else, in the order of its chain (0x1B9D10, 0x1C85CC).

The place given on going out is what the list has there after the last took it: for the last their own, where they last touched it. Leaving with the scenario gives none. As only the player counts, there is never more than one.

**For everyone, for no one.** The original has a way for a trigger to notice whoever is in the level's space, on the layers of +0x1BE. For each collider it asks whether the one it belongs to is an entity. But an entity's collider belongs to its
collision part, so nobody is found. No level asks for it. And the player's colliders are looked for by layer when the trigger's own has layers, which it never has (both callers give 0). Neither is in ours.

The step ends with the player's place noted at +0x198, for the conditions. When the player is put at a start point, each trigger of the scenario forgets it (+0x194, in 0x12F9F0).

The scenario keeps its triggers in a list (+0x1A8), and in another (+0x1F0) those with +0x177, a byte that only the constructor writes with its offset, and there a 0.

## Conditions, and what they set off

A condition (0x114 bytes, `Condition` in `trigger_component.h`) has a name; when it counts: coming in, going out, all being out, staying; the class of the entity it is for, or any; four sides; whether it is on; whether it counts each time or
once; how often it counts while one stays; and what is done, a `TriggeredAction` (0xD4 bytes, `triggered_action.h`). A level's file gives them with `AddActivationCondition` (0x323EB0, 0x272C50). The functions for `OnEnter` and the like are
conditions, too, "_DefaultOnEnter" and so on (0x3234FC).

When something happens (0x322EF8), all conditions are gone through in their order, and each that fits

1. calls its function of a script, if the entity that came has a script itself, with the trigger's name, that entity's name and the way it went in this step, as long as 1 (0x32244C);
2. does its action (0x202CF0): it calls a function of another entity, turns a group on, loads another scenario or harms.

**The sides.** With all four on, anywhere will do. Else the middle of the entity's box must be at or past one of the sides that are on, seen from the middle of the trigger's shape; or the player's place at the end of the step before was (0x5927BC,
0x5C08B8, 0x5C063C). In the levels all four are on.

**The interval.** While one stays, a condition with an interval of 0 or more counts when more than that has gone by since the last time. That is one time for all who stay, noted at the end of the trigger's step, whether anyone was in it or not.

**Its own script** ([lua.md](lua.md), "The scripts of things"). With +0x2D set, the function `OnEnter`, `OnExit`, `OnAllExit` or `OnStay` of the trigger's own script is called last (0x20F0F0), with the entity's name, the way it went and whether any condition was up for it. Once one isn't there or fails, it is not called again (+0x3A). `OnEnable` and `OnDisable` are called before the level's. No level sets it.

**On and off.** Turned on and turned off, a trigger calls the functions it has for that, each once unless it is told each time (0x323D84, 0x3213AC). Their names are looked for in the level's own script. Turned off, all go out first.

All 961 conditions that the levels give are named for damage: by spikes (645), brambles (242), lava (40), poison (26) and heat (8). They count on coming in (484) or while one stays (477).

**What a condition does** (0x202CF0), after the level's function, in this order: another entity's function, a camera, another scenario, harm.

- **The camera** (0x1FA944) is one of the level's, found by its name and shown ([scene.md](scene.md)). 322 of the 961 conditions name one, and none of them is one: the levels have 28 cameras, all named "CAM_...", and the names given are of paths ("PATH_Gamma001_A_003"), of spawn groups ("Group" and a number), of a trigger
  ("TG_LS_Spikes_0010") and of an elevator ("LE_Elevator_FromArea02_down"); some are of nothing in their level. So nothing comes of any. Scripts can make cameras too: whether one ever has such a name isn't checked.
- **Harm** comes to who has a life part, when the damage is above 0.00000012 (2 to the -23rd). It is a hit by the trigger, of the condition's kinds ([life.md](life.md), "Samus"). With the impact "None" the hit has no reaction and she doesn't turn.
  717 conditions, all but 244 of the spikes', are marked to hurt also while nothing else can (+0xAA). So who stays in such spikes loses the whole again at each interval, 0.1 to 0.5 seconds. Samus is thrown back at each hit of "Low" impact, which gets her out ([life.md](life.md)); with "None" she isn't.
- **Harm that grows** goes from a first amount to the whole in as many seconds as the condition says, from the first time it hurts, and begins anew once someone went out. The poison of the first level grows from 1 to 14 in 5 seconds.
- **One that kills** ends the life part without a hit. Marked at +0xA9, who dies goes on as fast as before, without an action for it.

**A trigger that harms** (+0x18C) is one with a condition whose damage is above 0, and +0x190 has the kinds of the last of those. It changes two things besides:

- **Edges** (0x1F2A60, the game's +0x12E): Samus can't take hold of one while she is in such a trigger, unless it is water, brambles, heat or lava. It is looked at each time the player goes into a trigger or out of one.
- **Her body** (0x5AA458): while the Grapple Beam draws her to a point to hang from she counts as not in it, until her animation plays the action "grapplehang" ([grapple-beam.md](grapple-beam.md), "She hangs"). Hanging from an edge she counts, and so does the ball always.

## Water, and what slows

Lava is "water" here too: both flags are set for each, and only the sound differs. What lava and heat do to her is a condition's harm of that kind ([life.md](life.md), "Her suits").

- **Into water** (0x252EDC): the game counts the waters that the player is in (+0x124). By the first, Samus and the ball both get the actions whose names begin with "water" (the 4 in the animation part's +0x128), and what plays is started again from where it is; not with the Gravity Suit. And it
  splashes at the surface ("watersplash"), from 0.6 to 1 times its size, by how fast she goes up or down, from 20 to 900; for the ball up to 0.9 and at most 0.8 wide. No splash in the middle of a crossing between sub-areas.
- **Out of it** (0x15C97C): by the last, the actions are the usual ones again, and it splashes ("waterexit"), its size by a speed from 200 to 900. When the scenario is left there is none.
- **What slows** (+0x175) counts at +0x128, for a player without the Gravity Suit. While that is above 0 the player is slowed ([movement.md](movement.md), "Slowed"). As the player is reset with the suit it is 0 (0x15CB78).
- **How deep:** as long as the player stays, the trigger asks whether it touches the collider "Chest Collider" (+0x12C), and if so "Listener", the ears (+0x12D). Neither is set back as the player goes out: who is put elsewhere at once, and doesn't walk out, keeps it until the next water.
- **How it sounds** (0x3217C8): while the ears are under, and always as the ball, the trigger asks for its reverb and its low-pass filter, reached in 0.2 seconds; else for the usual ones. All 97 waters on the cartridge ask for 1,550 hertz and all 20 lavas for 1,900, by one word in the level's list,
  and none for a reverb. What is behind the filter: [audio.md](audio.md), "Under water". It goes by the last who asked: who leaves one of two waters that overlap hears all as on land, though they are still in the other.

## Areas with music or a sound

Two more kinds of trigger notice the player in the same way, and do nothing else: no condition, no water, no harm. No actor file and no script makes one; a level's `.bmsnd` does ([placed-sounds.md](placed-sounds.md)), which gives each a name, a place, a shape and the numbers below.
What they ask for is kept in `src/game/world/sound_there.h`, as is the filter. The music plays ([audio.md](audio.md)).

- **Music** (`CAreaMusicComponent`, record 0x78D93C, table 0x6D2E30, 0x1F0 bytes). On the way in (0x3557F4) it asks for its preset (+0x1DC) with priority 4 and with its kind of change (+0x1D4: 1 the default, 2 a cross-fade); nothing without a preset. On the way out (0x355780)
  all music of priority 4 is taken off the list of those that wait (0x1B5B3C), and if one of that priority plays, the last of the list takes its place (0x172A80): the level's own, as long as nothing else was asked for. So who leaves one of two areas that overlap hears the level's, though they are still in the other. The fades' four lengths (+0x1C4 to +0x1D0) and the change on the
  way out (+0x1D8) aren't used by either; nothing was found that reads them.
- **Sound** (`CAreaSoundComponent`, record 0x79B974, table 0x6D2ED8, 0x1E8 bytes). On the way in (0x355CD0) one sound (+0x1D8) is heard once where the player is, whole up to 500 away and gone at 2000. Another (+0x1D4) repeats for as long as they are in it: from the area's own
  place, faded in (+0x1CC), and whole and gone at the same distance, the larger of the area's width and height. On the way out (0x355BC4) a third (+0x1DC) is heard once, like the first, and the one that repeats is faded out (+0x1D0). Volume (+0x1C4) and pitch (+0x1C8) are all three's.

An area that is about to be deleted asks for nothing.

## In the first level

The test `samus_in_play` walks through its first rooms. These triggers go off there:

| trigger | as she comes in | as she goes out |
|---|---|---|
| `TG_Tutorial_Missile` | `TutorialMissile.OnEnter` (1) | `TutorialMissile.OnExit` (1) |
| `TG_Tutorial_Aiming` | `TutorialAiming.OnEnter` (1) | `TutorialAiming.OnExit` (1) |
| `TG_Tutorial_Shoot` | `TutorialMissileAiming.OnEnter` (1) | `TutorialMissileAiming.OnExit` (1) |
| `TG_MeleeTutoCutscene` | `CurrentScenario.OnEnter_EnableFade` | `CurrentScenario.OnExit_DisableFade` |
| `TG_StartMeleeReminderTuto` | `CurrentScenario.OnStartMeleeReminderTutoTrigger` | nothing |

(1) The function is in a script that another actor of the level brings along, `tutorialmissile` for the first, and asks that actor's part of the tutorial for the function of the same name: [tutorials.md](tutorials.md).

The level has 29 triggers. The test's way passes these five.

## What a trigger keeps

One with +0x1BC set writes into the level's section of the blackboard, and reads it back before play begins (0x3214DC). So a condition that counts once stays done when the level is loaded again.

| name | what | written |
|---|---|---|
| the entity's name, the settings' and the condition's, with `_` between, and `_Done` | the condition was done | as something happens (0x322EF8), for every condition, whether it waits for that or not. Only one that waits for its next time of staying is passed over |
| the entity's name and the settings', and `_Enabled` | it is on | when a script or another trigger turns it on or off (0x321A80, 0x3218BC; `Game.EnableTrigger` 0x22B8C8, `Game.DisableTrigger` 0x22C580) |

## Who is in it, for scripts

`Game.IsEntityInsideTrigger(trigger, name)` (0x23A8D8) says whether someone of that name is in it, `Game.GetEntitiesInsideTrigger(trigger)` (0x23E554) gives a table of the class of each by their names. For an entity that isn't there or is no trigger, the
script gets the last argument back. No script of the game asks either.

## Not ported

- **Of what a condition does:** another entity's function (0x20F0F0) and another scenario (0x203D84). No level's condition names either; the log says so if one does.
- **Lists of water:** the scenario's of water (+0x1C0) and of what slows (+0x1D8), and "WATER" in the game's list of texts (+0x7BC, 0x1445DC). Nothing was found that reads any of the three.
- **Who else asks about water:** two enemies' code (0x3B7188, 0x414EA8), and the effects of the rolling ball (0x33AE60, 0x3432AC).

## Tests

- `triggers`: three triggers with boxes and shapes of the level's, and two players, against the original's code: 400 runs in which players move, take each other's place, become the other in the triggers they are in (0x1F2918), leave the level and are deleted, and triggers are told new
  settings, moved, turned on and off, and leave the level. They are given conditions of every kind, with sides, intervals, classes and damage, while time goes on, Samus hangs or doesn't, and players have
  a script or not. Compared are who comes, stays and goes and where, each script's function that is called with what it is given, each action that would be done, and after each request all that is kept, with whether edges hold.
  Stood in for: the scripts' own calls (0x203D84, 0x20F0F0), the action (0x202CF0, which `player_life` has), the sound itself, the blackboard (0x1DB19C, 0x1C5428), whose values are compared, and whether an animation plays "grapplehang" (never). The tests of shapes against each other are [collision.md](collision.md)'s.
  Some triggers are water or slow; the players have a Gravity Suit or not, speeds, a chest and ears. Compared are the counts, whose actions are for water, the splashes and what sound is asked for. A player leaving water while nobody plays is kept out: the original reads through null there.
  Then the original alone is asked for a trigger for everyone: it touches the player's collider and still finds nobody.
- `scripts_in_play`: in the first level Samus goes through the three tutorials (1): [tutorials.md](tutorials.md), "Tests".
- `areas`: 300 such runs in which some of the three are areas of music or of a sound, with drawn names and numbers. Compared is also each sound that begins or ends and with what, whose music there is, and which sounds repeat. Stood in for: the music and the sounds themselves
  (0x1B5CB0, 0x172CA4, 0x1B1CA8, 0x1E490C); each sound that is asked for begins, so one that couldn't, or that ended by itself, isn't compared.
- `water_in_play` in the game's second level: from the start point `ST_Teleporter_01_01` Samus runs into the pool beside it (`Water_Trigger_010`), with 0.6 of her speed and her actions for water, and out of it nothing slows her; with the Gravity Suit she runs as on land. Then
  she is held in the heat of `TG_Heat_001`, which harms her unless she has the Varia Suit, and in `Lava_Trigger_001`, which harms her unless she has the Gravity Suit.
