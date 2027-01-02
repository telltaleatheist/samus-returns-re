# Effects: their files, and who moves them on

An effect is a file of particles (MPSY, `.bcptl`): sparks, smoke, blasts, dust. There are 521 in the game's packs; "every file" below means those.
`src/game/resource/particle_file.h` reads one, `src/game/graphics/particle_system.h` is one at play. All names here are ours. What a field is
for was read from the code where an address is given, else guessed from its values.

**Ported:** the reader, what is made of a file when an effect starts, its steps with the birth and death of particles, all the ways of rules, the corners, and the
drawing among the world's things, its object in the scene, and firing one once: a hard hit on Samus and a bomb that goes off show theirs. What holds one, and those that go along with something, are ported too (below).

## Who moves an effect on

**The game's step does, not the picture.** 0x581774 is slot +0x10 of an effect's object in the scene (table 0x6E86C4). The list of a drawing pass's things that step
calls it, once in each step of the game and before anything is drawn: `Scene::step`, called from `prepare_drawing`. While the game is paused the step is
0 seconds long, and the list isn't gone through at all.

**An effect that isn't seen goes on, but does less.** 0x194B1C, which moves a system on, asks whether it was seen (+0xE6), which 0x581774 takes from
its object (+0xCD, or +0xD2 for one that must go on all the same):

| | seen | not seen |
|---|---|---|
| the time since the last step | as many whole periods as it is longer than; the rest waits | in one piece |
| emitters | run, 0x1B56B4 | run, 0x1B55D0, and draw as many random numbers of their own |
| new particles | are born, and their rules draw random numbers | none |
| particles | move by their rules, age and die | age and die, 0x1B5458 |

So whether an effect is in view decides how many random numbers it draws, and the game shares those (0x103580). "In view" is the answer of the last step's
view test (0x5827F4, slot +0x30 of the object, 0x58124C), the one that puts creatures to sleep, too. **What this asks of other frame rates**
is therefore nothing new: one view test in each step of the game, by the original's camera and screen shape ([timing.md](timing.md), "The view test belongs to the
logic step"). Pictures between steps move no effect.

The effects in the pool of small things (0x1757D0) are the exception: they are moved on inside the drawing, by 0 seconds. All this was read in the code, not
watched while it ran.

## The file

Version 0x120001 in every file. The header is 0x28 bytes: the letters, the version, the period in seconds (1/30 in every file), a 0, then the heads of six lists. An entry
of a list is two words, the offset of a thing and the offset of the next entry. The original turns the offsets into addresses (0x550EEC, 0x550E0C) and back when the file goes (0x551450);
ours leaves the file alone.

| at | list of | what is in one |
|---|---|---|
| +0x10 | sets of particles | whether they stay in the world when the effect moves; how many there can be, never more than 1,000 (0x764854); how they face; the pivot; what a new particle starts with; a list of rules for its birth and one for each step |
| +0x14 | materials | as in a model ([models.md](models.md)); textures are looked for in the folders of the moment, none of the effect's own |
| +0x18 | what is drawn | a set by its number, a material, and a word like that of a model's nodes |
| +0x1C | emitters | life (below 0: for good), start, how many each time and how often, each with how far it may differ; a shape, a place, angles, a size; its set |
| +0x20 | rules | those of all the sets again; the original finds their offsets by it |
| +0x24 | parameters | a name and a number |

**The parameters** are asked for by name. Nine names are in the files: MinPeriod, BlockRotate, Preload, BSphereRadius, UpdateCulled, TimeStepRestricted, DynamicFollow, Amplitude,
MinParticleLength. Two are read as the effect is made: MinPeriod takes the place of the period, and with TimeStepRestricted, unless it is above a half, the rest doesn't wait.
"AutoOrient" is asked for in the code and in none of the files.

### Rules

A rule works on one of the eleven numbers of a particle: life, place, axis, size, a second size, speed, color, alpha, the texture's shift, turn, the texture's scale. Which way it does so is a second number:

| way | what it does | for | made by | data |
|---|---|---|---|---|
| 0 | gives a value | all | | the value |
| 1 | gives a random one between two | all | | the two, and whether all components get one random number |
| 2, 3 | adds what the rule inside it gives, or multiplies by it | all | | a rule |
| 4 | follows a curve, by a clock | all | 0x579838, 0x578F58, 0x5794F0 | the clock, the length, a curve for each component |
| 5 | goes straight from one value to another, stays there, and goes on to a third at the end of the particle's life (0x6BB464, 0x6BB620) | all | | the two moments, as parts of the life, and three values |
| 6 | picks one of the pictures in a texture, by a clock | those of two components | 0x57A394 | as 4, but the length says how many pictures; then columns, rows, the pictures' numbers. In two files there are none |
| 8 | moves on, away from its emitter | those of three | 0x57A1F0 | how far each time; whether the particle's height counts as 0 there |
| 9 | turns about an axis through 0 | those of three | 0x578BE8 | the axis and the angle |
| 10 | takes the angles at which another of its values points | those of three | 0x579DBC | which: 1 to 6, or 11 for how far it moved |
| 11 | moves by its speed | those of three | 0x579FC0 | |
| 12 | puts place, axis and speed where the effect is | those of three | 0x579A9C | |
| 13 | does the rule inside it once in so many seconds of the particle's age | all | 0x6BC2D0, 0x6BC168, 0x6BC000 | the seconds, a rule |

**The clocks** (0x5773E8) give a share from 0 to 1:

| clock | what it gives | in |
|---|---|---|
| 0 | the particle's own share, the same for all its life: made of when it was born, its number, and noise | 0x578A68 |
| 1 | how much of its life is over | 0x578AD8 |
| 2 | how much of so many seconds is over, again and again; from its birth, or each particle from elsewhere, by the same noise | 0x5789D0 |

**The noise is the set's address in memory**, a millionth of it. So two effects of a kind don't move in step, and no random number is drawn for it. Ours has no such address: each set gets the
next place in a row of its own (`next_place`, [fixes.md](fixes.md)), so the same play gives the same picture.

What moves by 9 and 11 also notes how far it moved (+0x10C). Neither these two nor 8 ask how long the step is: they go by steps. 13 asks whether its time came round in the last thirtieth of a second, whatever the
step. The period of 1/30 in every file is what makes that right. A number that no rule works on is kept once for the whole set, not for each particle; so a rule that is made also makes room.

### Birth and death

An emitter runs from its start until its life is over. Each time its period has gone by it adds its rate to what it has left over, and as many whole particles as that makes are born (0x1E779C), as far as
there is room; the rest it keeps. Rate and period differ each time by up to the part of them that the file gives, for one random number each, or none when that part is 0 or over 1 (0x1D40C4).

**Where one is born** (0x1F74BC): 0 a point, without a random number. Else four are drawn: three for a direction, one for how far out. The direction is brought to the wall of a round pipe
about y (1), a ball (2) or a box (3), or left as it is (any other). How far out begins at the emitter's +0x1C and favors the outside. Then come its size, its scale and its place.

A particle begins with the set's own numbers, then the birth rules go over it, and its speed is turned as the emitter is. Its second size alone isn't set: it is what the last
particle in that place left behind. **One dies** when it is as old as its life says; the last of the living takes its place in the order (0x1B54FC). So a set's step ages all, takes out the dead, and lets each rule
go over all that are left, one rule after the other. That order decides who gets which random number.

### An effect at play

0x5781B0 makes an empty one, 0x576C90 fills it: a set (0x576264) and an emitter (0x578678) for each of the file's, a material as a model's, and a node for each thing that is drawn. A set's mesh has
no vertices until it is drawn after its first step in view. Its joint is the effect's own place, or none for a set in the world.

### Corners

An effect's particles are flat pictures. Each time the world is drawn, an effect that is alive and in view gets their corners made anew (0x576BA8, 0x5574B4; ours `particle_corners`), in the buffers that sprites use too
(0x764834, `quad_buffers`): four for each particle, two triangles, room for 1,024 in a picture. A set that hasn't gone a step in view yet has none.

A particle is as wide and as high as its size by its second size, or plus it when a rule adds to that (+0x244), each times the set's +0x270. How it stands (0x557740) goes by the set's kind:

| kind | its up | its right |
|---|---|---|
| 0 | y, turned by its axis: three angles, about z, then x, then y | x, turned the same way: it lies in the world as it is |
| 1 | as 0 | across its up and where the camera looks: it turns about its up toward the camera |
| 2 | turned about where the camera looks, by the axis's z | across the two: it always faces the camera |

For kind 2, when the camera looks against z by more than 0.8, up is turned about z itself. On its picture a particle is turned about the middle, then moved, then scaled.

The original has 96 functions for this, 120 KB: one for each choice of which numbers every particle has for itself (0x5579C4 picks it). They do the same, but add in different orders. Ours is one.

**In the world's pass** each thing that an effect draws is an entry of its own (0x5893F8, 0x58DB8C), sorted with the see-through things: first by a number in the file, then by the
material's group, and only then farthest first, by where the set is, in steps of a thousand. That number is 0 for 1,991 of the 2,002 things that the game's effects draw, a shot's pictures have 1, and the level's own things 0 or 2 where
the first level begins. So most effects are drawn before a shot's pictures, and those over them, though the effect is nearer. Its flags are those of all the effect's
materials together, so one solid material puts all of them among the solid things too; what a material isn't for isn't drawn there. Fog doesn't fall on particles.

### In the scene

What stands in a pass is `EffectInPass` (0x1E8B30), with an item for the drawer (`EffectItem`, 0x1F86D0), and `HeldEffect` (0x1D42E8) is who holds both, and the file, until the effect is taken away. 0x1C3164 makes one
of a file's name; it also keeps a table of all effects by number, which isn't ported.

**A step** (0x581774) tells the effect whether it is in view: as the last look by the camera found, or yes if it was moved since. The time goes by the scene's speed, or by the effect's own least speed. Then it takes a new place, counts down
its time to live, fades, and goes on. One that is over isn't stepped any more, but keeps its place in the pass, unless it is told to be switched off at its end. **In view** is only what the camera's sides leave in: an effect
behind a wall goes on in full, and is drawn; the wall hides it by its depth. When it comes into view it takes its place at once (0x58124C), not with the next step.

**The sphere** that the camera looks for is around the emitters, not around the particles (0x588E90), and grows with each further emitter by a rule that isn't the sphere around both (0x591870).
It stands where the effect is, wherever the emitters are.

**Parameters** that a file may give, by name:

| name | files | what it does |
|---|---|---|
| `BlockRotate` | 17 | above 0: turning the object doesn't turn the effect |
| `AutoOrient` | none | above 0: when it is moved it turns to where it goes |
| `BSphereRadius` | 12 | the sphere's radius |
| `Preload` | 13 | seconds, and how long a step is. As many steps as that makes are taken as the effect is made, but each is 0 seconds long, and out of view. So nothing comes of it but random numbers that emitters draw |
| `MinPeriod`, `TimeStepRestricted` | 31, 4 | how its time goes, above |
| `UpdateCulled`, `DynamicFollow`, `Amplitude`, `MinParticleLength` | 5, 3, 1, 1 | nothing: the game's code doesn't have these names |

**Fading** (+0xE0 to +0xF9) sets the alpha of each material's first color. All materials share one place for it, which belongs to the effect (+0x84), so each passes on what the one before it left there.

**Textures** are looked for in `system/fx/textures/additional/`, then `system/fx/textures/`. Who makes an effect names these folders before and takes them away after (0x17C6B0, 0x1A058C, 0x3DA0D4). Without them
the checkered stand-in shows. It means to name `textures/` beside the effect's file too, but that text comes out empty: as it is cut short, its room is freed and given out again (0x16E6A4), so its first letter is wiped before it is copied. Ours names an empty
folder too. Nothing shows of it: all 2,002 things that the game's effects draw have their texture in one of the two folders, and none has one beside its file.

**A blocky patch of smoke is the file's own.** The texture `soft`, 32 by 32, holds sixteen pictures of 8 by 8 points that aren't clear at their edges, and `doorchargecharge_heatopenfx` draws one some 60 points wide. Blend, wrap, filter and the turn of the
texture were compared with what the original sets. Seven parts of other effects cut their texture across without a turn; those weren't looked at.

**A breaking block's flash looks square in a passage** that is one block high. The flash is a round star, two blocks wide and more, 100 in front of the middle of things. All four materials of `breakable_block_undefined/fx/explosion.bcptl` ask for a depth test ("less") and write no depth,
so the ceiling, the floor and the next block, whose fronts are nearer, cut it off, and only the opening is filled with white. Drawn without that test it is round. Read from the file and seen in ours; no picture of the original was taken.

**Tests of this:** `effect_in_pass` (200 made-up files, 10,671 things done with them) and `effect_in_pass_real` (every file) move, turn, switch, fade and step ours and the original's alike. `effect_in_level` fires the level's own effect in the
first level: in the order among a shot's pictures, another effect and the level, behind her ship's hull, out of view and back. Then the game fires a hard hit's, and those of a hundred bombs, which leave nothing behind. With `MSR_PICTURES` it also counts the points of the picture that are the effect's.

### Fired once

`SharedEffects` (`src/game/graphics/shared_effects.h`, 0x1A3BEC, at `*0x76F218`) has the effects that are fired and forgotten. **Some are made ahead** when a level is loaded (0x142D10): fifteen files, one to five of each, such as four explosions of
bombs, as many as she can lay. Each is off until it is taken, and taken from its beginning (0x1D7510). When all of a file's are taken, or for any other file, one more is made on the spot (0x1A058C). **An effect that is over** is found at the end of the
game's step (0x11483C): one made ahead is switched off and is free again, any other is deleted.

It gets a place, angles, a scale, and a speed that it goes by when the scene's changes: what Phase Drift leaves of the speed of the one who left it. Samus's own is 1. Sub-areas that change end all that fly (0x14322C).

**Who fires what:**

| Who | Which effect | How |
|---|---|---|
| Samus, hit hard (0x38493C) | her life part's `m_sHardImpactFX` | where she was hit |
| A bomb (0x2A48C4), a power bomb (0x347718) | their own | where they lie; a power bomb's is as large as its wave goes far, 1 for 1,000, and goes on whether in view or not |
| A missile that does harm, or meets a wall or a block (0x36AD98) | `m_sCollisionFX` | 20 in front of where it hit, turned to who was hit or along the wall, by its file's `m_fFXScl` and `m_fFXAngZOffset`, with a sphere of 200 around it |
| A missile that does none (0x36AC98) | `m_sNoDamageFX` | there too, and it goes on whether in view or not. Neither of the two for a creature that dies of the hit, unless a missile did it |
| A shot that hits (0x2A77BC): a charged one, and one of the Beam Burst of the power beam or the ice beam | `explosioncharge` or `chargeexplosion` of its beam, `weaponimpact` | where it hit, turned as the hits' small pictures are ([shots.md](shots.md), "Where a shot hits") |
| A block (0x180FC4) | `rupture` as it is uncovered, `explosion` as it breaks, `respawn` as it comes back | in its middle, 0.4 as fast; the last two in the color of its kind (table 0x7C46A0) |
| A thing that is shot to pieces (0x334ED8) | its life part's own | where it stands |
| A creature that nothing hurts just now (0x3648F8) | `system/fx/generic/block.bcptl` | only if its action's tag "Invulnerability" says so ("Launch Block FX"); where it stands, or toward its target |
| A creature that dies (0x266F50) | `system/fx/generic/enemydeath.bcptl`, or one that its actor file names | an action's event 86: where it stands, not turned |
| An action's event 114 (0x267B7C), such as Samus's landing | the event's `Path` | by its entity, its model, a joint, or on the floor below ([below](#what-an-action-sets-off)) |
| A creature that is hurt and bleeds (0x363230) | `system/fx/generic/blood.bcptl` | where it was hit |

**Colored** (0x1B1694): each material's first mix color goes toward the color given, as far as the fourth number of its third mix color says. All materials of an effect share the color that is set, and no other effect has it.

### Electrified ground

The same object has the sparks over ground that a creature electrifies ([attacks.md](attacks.md), "The moheek's electricity"; `src/game/graphics/electric_ground.h`, its +0x160). There is one set, so one creature has them at a time.

- **Made** as the first creature with such an attack comes, and let go with the last (0x24A3CC, 0x24A70C): small pictures for up to 400 places, `clipray.bctex` with its 8 pictures, and over them the same places once more with `glow.bctex`, as faint light.
- **Where** (0x24A778): at each corner of the ground's line and every 35 units between.
- **Each** has a size of its own, up to three times the smallest, and is turned by chance (0x24A210). With each step it takes the next of its pictures (0x11483C).

### What an action sets off

An entity's effects part (`CFXComponent`, record 0x79AEA8; `src/game/world/fx_component.h`) gets twenty kinds of events from its actions (0x267B7C). Eight are ported: these three, and five for effects that are [kept by name](#kept-by-name).

**86, the death.** A creature that dies dissolves within the event's `Time`, mostly 0.25 seconds, and an effect goes off where it stands (0x266F50). Only while it is shown, has a model that is shown, and isn't on its way out; and only when its actor file has called `InitDisolveFX`, which makes the
[material](#a-material-over-other-models) it dissolves in: its first text's file, or `disolve.bcmdl`, and by its second text one more that fades with it, such as the glow of `disolve_color.bcmdl`. The third text names another effect, and an empty one none: a missile has it so. While it dissolves, and
once it is gone, a second event does nothing. That ends, and the model is as before, as it is turned off, hidden or put away (0x266EB8). What takes the creature away is another event of the same action, 60: a hornoad goes 0.6 seconds after it.

**62, lit up.** For `Time` seconds a glow lies on the model, `damage.bcmdl`, which all share (0x2666E8). Not while it dissolves, is dead, or has a life part that isn't in play. **No actor file has this event:** in code the shields of doors set it off as they are hit (0x3C6098, [doors.md](doors.md)), an
Omega's stalactite that a hit doesn't break ([omega.md](omega.md), 0x37064C) and some bosses. Creatures such as the hornoad flash by themselves, without it ([life.md](life.md), "The enemies"). `InitDamageFX` in an actor file names the meshes that it lies on, such as "C01_Body_Ch" of the shield
`doorwave`; without it it lies on all. The names stay with the one material that all share (0x588C4C), so of an actor that names some it also lies on those that others named before.

**114, once.** It takes one of the effects made ahead, or a new one, puts it somewhere and, unless `Name` names it, forgets it. With `LinkType` 0 the event's place and angles are as they are said; with 1 they are seen from the entity, with 2 from its model, with 3 from the joint that `Additional` names
(0x2648FC). `Target` names another entity for that, `_player_` the player. An effect whose entity, model or joint isn't there stays where it was before. `Scale` is its size.

With `DropToFloor` it goes onto the floor (0x269F7C): from 5 above the entity, the model or the joint a line goes down for 500, on the layers 1 and 8, and the effect gets the height of the nearest contact. The line is under what the effect is linked to, not under the effect
itself, so dust that is put 25 to her side lies as high as the ground below her, whatever is beside her. `Target` doesn't count here.

The cartridge's 400 different actor files have 482 events of the kind 114, all of which are shown by what is ported, and 84 of 86. In the packs of the first level and of the players it's 59 of 62, and 18. Samus lands (`fallend`, `spinfallend`: `groundlanding.bcptl` at the joint `DC_Floor`, twice) and runs on or turns (`groundlandingrun.bcptl`) with dust.

With `LinkType` 5 the effect hangs on the entity's model and with 6 on one of its joints, and goes along with it ([below](#what-hangs-on-a-model)). So does one on the floor whose joint isn't there. Without a model, or with 6 when `Additional` isn't said, it stays where it is.

### Kept by name

The part keeps effects by a name, to switch them later: a missile's ignition, glowing eyes, the bursts at her gun's muzzle. An actor file makes them as an entity is made, with the call `FXCreateAndLink` (0x26A5E8): the name, the file, `Target` and `Additional` as above, the kind, the `LinkType`, then the
place, the angles, whether it is on, whether particles are born, and the size; what is missing at the end is 0, 0, on, born and 1. An event 114 with a name does so too. A second effect of the same name takes the place of the first, which is given back (0x266208).

**On and off** (0x1C5C40) counts only while the entity is in play. Otherwise the effect is off and gets it as the entity is turned on (0x26A49C). When it's turned off, each effect is off and keeps what it was (0x2651D8). `FXDisableOnStart` leaves one off whenever the entity is turned on. Hidden with their entity they are
shown again as they were (0x265544).

**In the store.** What a call with "lasts" made stays with an entity that goes in the store of entities, as one of its own and not one of those made ahead. It begins anew as the call says when the entity is taken out (0x265604). All others are given back as it goes (0x26B72C).

| Event | What it does to the effect `Name` |
|---|---|
| 115 | It fades to `IntensityDst` in `Time` seconds, from `IntensitySrc`, or below 0 from where it is; `EnableBefore` switches it on, `DisableAfter` off at the end |
| 116 | It is given back |
| 128 | `Enable`: on or off; `Reset`: from its beginning |
| 130 | `Active`: whether particles are born; `DisableOnEmpty`: off after the last |
| 132 | It flies on and is given back once it is over |

Further calls: `FXLink` puts one elsewhere, `FXSetScale` sizes it, `FXEnableCulling` says whether it rests out of view. Scripts have `SetEffectEnabled` (on and off), `SetEffectActive` (particles, and on with them) and `SetAllEffectsActive`.

A missile (0x2F437C, 0x2F41CC, 0x2F43F0) switches `trail`, `ignition` and `burstmodel` on as it is taken out of the store, `ignition` also as its drive starts after 0.2 seconds, and all off as it bounces. No missile has a `trail`. `burstmodel`, the flame, is a model: half as large as its file's at first, and 1.1 times as large once the drive has started.

The cartridge's actor files have 757 calls `FXCreateAndLink`, 1,051 events 128, 741 of 130, 51 of 115, 2 each of 116 and 132, and none of the other kinds.

### By the action

An action can have the tag "FX Control": `Enabled` and `Active` name effects, with "," between them. In its step (0x2691B4) the part looks whether the tag is another one than before.

- **As it begins,** those in `Enabled` are switched on, and those in `Active` let particles out, and are on.
- **As it ends,** the first are switched off. The others let no more out, and are off after their last particle, unless the tag had any in `Enabled` to switch off.
- **What both tags name** goes on.
- **Turned off,** the part ends the tag first (0x2651D8).

31 actor files have it:

- **Metroids:** lightning around an Alpha's head in its three rams in a row, a Gamma's trail and the bolt of its discharges, and what glows or burns at a Zeta, an Omega, the Queen, a Metroid that drains, and the hatchling as it eats.
- **Other bosses:** fire in Arachnus's throat, and the trail of his ball; dust and a light at the Diggernaut; Ridley's fire.
- **Creatures and machines:** the smoke and flame of all wallfires, the electric gullugg, and the gullugg of one cutscene. The moto and the moheeks have the tag, but it names nothing.
- **Samus:** a light at her cannon at a seal.
- **Three kinds of doors:** they name effects that are in no file, so nothing is seen.

Events of the actions (above) switch some of these too, so an effect can be on without the tag: a Gamma's `trail` in its stings, Arachnus's `throatflames` before his fire.

### Along by themselves

With `LinkType` 4, 7, 8 or 9 an effect doesn't hang on anything. The part itself puts it in its place, in each step after its entity's own (0x2691B4), as long as it is on, shown and alive, and at once when it is switched on (0x24A9A8, 0x1E0858). The effect keeps its own size then, whatever the model's is.

| `LinkType` | Where it goes | How it is turned | Step |
|---|---|---|---|
| 4 | the entity's place and its own beside it | the entity's angles and its own, number by number | 0x365E5C |
| 7 | the same | by its own angles, once | 0x401C30 |
| 8 | the joint's place and its own beside it | the same; also when it's no longer alive | 0x42D010 |
| 9 | the joint's place and its own beside that, turned with the joint | the same | 0x42D010 |

Without that joint it goes by 0, 0, 0. It ends as the effect is given back, or with the part (0x24A07C). A bomb's pulse goes by 4, until 0.14 seconds after the bomb went off (0x2A4ECC).

**A material of its own** (`FXCreateCustomMaterial`, at 0x26B3A4) is asked for by the actor file: a name, the material's file, the meshes that it is for, and whether it is on at first. It lies on those meshes of the creature's model, or on all of it without any, and is then switched on and off by its name like any other. So the Diggernaut's head and the Omega's ribs flash as they are hit, and an Omega goes to pieces as it dies.

**The flash of what was struck** (0x26694C) is a third material that all share, `immune.bcmdl`. It lies on all of a creature's model for so many seconds, at once or only after some. Struck again it goes on, and begins anew when more than half of the time had passed. One that is dead, out of play or going to pieces doesn't flash. As it takes its place in a scene the flash ends (0x202BA0). Who does: [life.md](life.md).

**Of other kinds than these nothing is made** (0x2657FC), in ours as in the original. One file asks for one: a Gamma's has three bolts of lightning at its fangs, of kind 5 (`lightning_c2l`, `lightning_c2r`, `lightning_r2l`). The game has no code for them, so nobody sees them. Nor does it know the call `InitVulnerableFX`, which Ridley's file has.

**Left out** of the part, each but `FXForcePool` named in the log once when it comes up: the kinds of events that no actor file has: 49, 54, 74, 84, 120, 121, 127, 129, 131, 192, 228 and 231. The call `FXForcePool`, which has the blast of the Queen's Power Bomb made ahead, and those that no file has.
The other materials that all share (0x1A3BEC): what lies on what is selected (`selected_hi.bcmdl`, `selected_lo.bcmdl`, 0x267A40).

`fx_component` compares both kinds with the original's code from the event down: 2,400 events on drawn entities among drawn shapes, and what hangs again as its model or joint goes elsewhere, twice, and after it has let go. Then 3,840 steps with effects that are kept or go along by themselves: calls, events, scripts, actions with the tag, the part's own step, and what becomes of the entity.
Models and materials are among them, on the original's own objects; how a creature dissolves and is lit up is compared after each step, by what the materials are told and what they lie on.
`effect_in_level` has Samus land, a hornoad charge, flash, die and dissolve, a missile fly with its flame and its ignition, and a bomb pulse, in the first level.

### What hangs on a model

A held model and a held effect each have an end for it (0x1B6314, 0xC0 bytes; `src/game/graphics/attachment.h`). An effect hangs on a model as a whole or on one of its joints, by the joint's number, with a place and angles of its own from there (0x57DAA4). An effect that hangs on something can't be put elsewhere.

It is brought along (0x1734CC) whenever the model is switched on, shown, moved, turned or scaled, and once its joints have stepped. In its step the model's part keeps that back until all of it is done (0x57DA28). The joints of a model on which something hangs step together with its
entity and not later with the scene, so the effect is at this step's joint. An effect that is off or hidden isn't brought along (0x194FC4).

It gets the joint's matrix with the model's own scale in it, by its own place, and then its own size again: it isn't as large as what it hangs on. The first time it is as large as its file says, since `Scale` only counts from the next step on.

It lets go when it is over (0x1956E4), once more at its place. When the model goes first, it stays where it is (0x173560).

A model as an effect takes the angles and the size that are known of what it hangs on along with the matrix, where particles get them back out of the matrix.

### Models as effects

Kind 3 of an effect (0x2657FC), 64 calls in the actor files: lasers, an Alpha Metroid's ice, a missile's flame. It is held as one of particles is (0x57D564) and stands in the pass with a table of functions of its own (0x580354, 0x6E8508; `src/game/graphics/model_effect_in_pass.h`).
It fades by the fourth number of each material's first color, and begins with what its first material has there. It has no beginning to go back to and no particles to stop, and it is never over by itself. A file can name a `LifeTime`; none of the 4,080 models does. The original moves it in each step from the first on, moved or not.

`model_effect_in_pass` compares it with the original's code: 400 models, 20,135 things done with them.

### A material over other models

What a dying creature dissolves in: a file with a model of which only the first material counts (`src/game/graphics/cover_in_pass.h`; the original's object is made by 0x1B6EA4, its functions are at 0x6E8668). It is laid on models that are there already, whole or only on the meshes
of some names (0x212C44, 0x21C1C4), and taken off again (0x209B04), or off all as it is switched off. It has no place and no particles, and fades by the fourth number of its first color.

- **How it is drawn** (`src/game/graphics/model_cover.h`, 0x58DA7C): each mesh of its models once more, where the model stands, in the one material. One that writes no depth comes before everything else that is solid, or before all that is see-through, by what the material is. With
  less than 0.001 in all four numbers of its first color it isn't drawn (0x5893F8). A model that is gone is taken off then.
- **How a creature dissolves:** a material that writes depth, as `disolve.bcmdl` does, has its models' own materials changed as long as it lies on them: they write no depth and are drawn only where the depth is just what is there. The material leaves depth where its texture's alpha
  is enough, more or less of it as it fades, and the model shows there alone. At 1 the model is whole, at 0 it is gone.
  Such a material is drawn before everything else and without its color (0x58F8CC, 0x58F59C; [graphics.md](graphics.md), "The world's pass"). Where a part of the model is cut out by its own texture, or see-through, the color that the screen was cleared to shows as long as it dissolves, as what is
  behind it is farther away than that depth. In Area 1 that is the fog's bright purple, at the edges of a gullugg's wings. Of the 51 models whose actor files let them dissolve, 4 have parts that are cut out and 6 have see-through ones.
- **One that writes no depth**, such as `sedisolve.bcmdl`, is itself drawn only where the depth is just the model's: a glow over it.
- **On a graphics card of today** the depth is just the same both times when both vertex programs work it out alike. Ours are marked so that they have to (docs/renderer.md, "The same place in every program"), and in the test's picture on a Mac every point agrees. Pictures on Windows and Linux: not checked.

`cover_in_pass` compares the object and what it does to the models with the original's code: 400 materials, 25,265 things done. `draw_cover_0058DA7C` compares the draws, `draw_world_0058F59C` its order among the rest. How its file is loaded isn't compared. `effect_in_level` lays the
dissolving material on Samus in the first level, which the game never does, and compares pictures of her whole, half gone and gone; and has a hornoad die as the game does.

**Who has one:** every creature that dissolves, for its death. And kind 4 of an effect (0x2657FC), 8 calls in the actor files and 4 events: on Samus and the Morph Ball (`ShieldImmuneFX`), as she becomes the ball, and in cutscenes. Such a one is laid on its entity's own model as it is switched on (0x1E0858),
wherever its `LinkType` would put it, and taken off as it is switched off or its entity is turned off. It isn't hidden with its entity.

**A model** can hang on another as well: [entities.md](entities.md), "The model". **Not ported:** lights that hang on a model.

**Not ported:** what waits for an effect to end, the damage numbers that the same object has, a second part of a creature that blocks (the end of 0x3648F8), and blood of a creature's own (its effects part's +0x5C; no actor file names one, and the usual blood has no file on the cartridge).

`shared_effects` makes, fires, ends colors and drops effects of made-up files, 2,304 things done, with the original's code for all of it from the holder up, and compares who is taken, who flies, the folders, and each effect as `effect_in_pass` does.
Who fires is compared by the arguments of 0x1A058C and by what is changed on the effect after it (`tests/world/effects_noted.py`): in `fired_effects` for blocks, missiles and things that break, in `shot_hits` for shots, in `bombs`, `player_life` and `enemy_life` for the rest.
`effect_in_level` has a hard hit, a missile, a block that breaks and comes back, a charged shot, and bombs in the first level.

**Tests of the corners:** `particle_corners` draws about 1,900 sets, each of the 96 functions 20 times, and compares places and colors to the bit and what lies on the picture within 5e-7 (at most 1.2e-7 was seen). Its numbers are
made up; it doesn't play a file. `draw_world_0058F59C` has effects among models and small pictures, `draw_particles_0058DB8C` one node.

**Tests of the rest:** `particle_files` (300 made-up files, and 600 damaged ones that only ours is given) and `particle_files_real` (every file). Both compare all that the original has made of a file when the effect
starts, each rule included. Not compared: the textures that a file holds.

`particle_steps` (200 made-up files) and `particle_steps_real` (every file, 60 steps each) let effects go on, seen and not seen, from the same random numbers, and compare after each step every number that is kept of
every particle, the order they are in and the next random number. For the noise ours is told where the original's sets lie.
