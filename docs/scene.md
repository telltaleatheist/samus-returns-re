# The scene: two screens, five passes

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Names are ours. The code is in `src/game/graphics`:
`scene`, `scene_objects`, `scene_layers`, `flat_objects`, `picture_object`, `text_object`, `item_drawer`, `item_pools`, `frame_drawing`, `frame_settings` and `quad_buffers`. What draws a pass's items is in docs/graphics.md, "The flat pass" and "The world's pass".

## The passes

The scene (0x12AF00) has five passes. Each has a kind, which turns its objects into items and draws them, and shows one layer: a set of objects and a camera.

| pass | kind | screen | steps and draws | only what the camera sees | clears color | clears depth |
|---:|---|---|---|---|---|---|
| 0 | world | top | yes | yes | yes | yes |
| 1 | flat | touch | yes | no | yes | no |
| 2 | flat | top | yes | no | no | no |
| 3 | overlay | top | no | no | yes | yes |
| 4 | overlay | touch | no | no | yes | yes |

- **Drawn in this order:** the world, the flat things on the top screen, then the touch screen. Passes 3 and 4 aren't in that list. The loading screen (0x13DE88) draws them by itself.
- **The list's end is settled once.** The first draw of the program keeps the number of the last pass (0x70BFE8), and a list that changes later is still drawn that far.
- **A flat pass** asks every object for its item, in order. **The world** asks for those that the camera sees ("The camera" below), or for every one when the pass isn't limited to them.
- **The flat drawer draws nothing for fewer than two items**, not even its clear (0x58F2C4). A layer's camera is one of its things and gives an item (0x5E0654), of a kind that isn't drawn. So this
  means a pass with nothing to show but its camera, and one picture is enough to be drawn.
- **A step of less than 0.000001 s** steps nothing. It is compared as whole numbers, so a NaN without its sign counts as time.

## What a layer holds

- **Things** (`PassObject`): a camera, a picture, a text. Each is on or off, shown or not, and steps or not. A flat pass's layer (`FlatObjects`, 0x6E8864) keeps three lists of them: all, those shown
  and those that step, with 2,048, 1,024 and 1,024 places. The highest order is drawn first. They are put in order again at the end of a step, when something was shown or an order changed (0x583734).
- **The pass has a list of its own** (0x1554D8). Its things go into every new layer (0x19592C) and come out before the old one is deleted; what is only the layer's is deleted with it (0x173608).
  So a stage that is set up again keeps what others put on it.
- **By number:** the menus know a pass by its number only (`scene_layers.h`). What they hold a thing by has marks (+0x04): the kind in the top 8 bits, the pass in bits 12 to 15, 15 for none, and in bit 0
  whether it goes in a pass at all.
- **Nothing deleted goes at once** in the original: it leaves its pass, and is freed when the next frame begins (0x172EEC, 0x13D1D8). Ours frees it at once (docs/fixes.md).
- **A picture** (0x449964) is made from a texture's name, and that texture's file is held twice: by the object and by its item. It shows once its corners are filled (`fill_picture`).
- **A line of text** (0x449774) is made empty, and gets its font and text from the label that asked for it. Its corners are filled when it steps (0x57EEA0), and it only steps while it is on. When it
  enters a layer it learns how wide the pass is (0x57EEF4). It isn't filled anew then, so its size follows at the next change.
- **Where a thing stands** (`ObjectPlace`, +0x0C): one matrix, whose last column is the place, with the angles and the scale it was made from. A new place or angle that is within 0.001 of the
  old one in all three numbers is passed over (0x57F458, 0x57F2F4). The rest is noted, and goes to what is drawn in the thing's next step (0x57F51C): a picture's matrix is that one by a second
  one with its size, and its corners are filled again when its place or its part of the texture changed. Angles and scale can also be taken from a matrix that was given whole (0x1D9014, 0x1ECA0C).
- **A model** (`ModelInPass`, `DrawnModel`, 0x198718): a file gives it a model's object (0x57E26C, 0x1B8E68). A box around all its meshes' boxes makes its sphere: the middle, and half the way from corner to
  corner. It stands at that middle until it is placed. An animation of the file's own begins at once ([models.md](models.md), "Animations at play"). A new place goes to the model at once, angles with the next
  step, and a scale makes the sphere larger or smaller by its largest number. In each step (0x57E3D8, 0x1D5504) the animation goes on by the scene's speed, and only while the thing is shown: one that the camera
  doesn't see rests, unless it can't be unseen.
- **A held model** (`HeldModel`, 0x57CEA8) is such a thing with its file and marks, as entities own them ([entities.md](entities.md), "The model"). It can be stepped before its pass is (0x173928): by the game's time and not the scene's,
  and it still counts as moved, so its pass moves it once more.
- **Two more kinds of things show a model** and aren't ported: 0x57FA68 (vtable 0x6E8508), with colors by names in the file, and 0x588ABC, called from 0x580E84, without a sphere or an animation of its own.
- **"Down" and "SystemErrorMessageScene" share pass 1** (docs/menus.md), and each has a camera there. That makes two items, so the touch screen is cleared, and the sign that HOME isn't allowed drawn,
  even with no menu.

## A frame

| when | original | what |
|---|---|---|
| begin | 0x13EFC8 | each pass's objects begin the frame; what was put off is freed |
| prepare | 0x12BAB0 | the scene's speed, 0 while paused; what nothing holds is let go; the passes step |
| draw | 0x12BA84 | the top picture is cleared, and the settings a frame starts with (0x13F084): three constant colors, the light on everything, the fog. Then the small pool's view test, and the passes |
| present | 0x12BB0C | what was told goes to the graphics chip. Its wait is the main loop's (main-loop.md) |

**The fog's range** starts as 0 to 0. The original divides the two for its table, so until a scene sets a range, the table's values are NaN. Ours keeps that; `set_fog_table` makes 0 of them, as the
original's does.

## The screens

Both screens are drawn through the same target (0x77757C), one after the other: `choose_screen` (0x549DA8) says which screen it is, and leaves the size there. The sizes are the original's:
400x240 on top, 320x240 on the touch screen. They stand in `DrawTarget`, `PassView` and, for the pictures ours draws in, `SettingsRenderer`. How the two are shown in a window isn't the scene's affair: the
game draws two pictures, and nothing here knows of a window.

## The camera

A camera is a thing with a place (`SceneCamera`), and a view (`CameraView`) with the rest: where it looks, how wide, its matrices and the space it sees. `camera.cpp` has all of it.

- **The step** (0x57E82C) does something only after a change: the thing's angles are worked out from where the view looks, and the view gets the place and works itself out (0x586974).
- **It looks at a target**, at least 1 away. When its place changes, the target goes along, unless it is a camera that keeps its target (+0x1EC; who sets that: not looked at).
- **Up** is y, or z when it looks straight up or down (0x1996EC). After that it is rolled.
- **The field of view** is given across, in degrees; the one down follows from the pass's width by height (0x19997C). The projection takes the one down as if it were across, with the top screen's proportions
  squared.
- **A camera that something else carries** (+0x1EE) has its eye, target, roll and field by its carrier's place (+0xA8 to +0xD4). If it keeps its target too, the way there is taken from the eye without its
  carrier's place, as the original does. Who sets these: not looked at.
- **It sees less far when it looks aslant.** Where it looks less than 0.85 along z, the far end comes to 2000 (the drawer's +0x9008, 1 from the start, in 2000s). 0x19B320 changes that number:
  to -1, which is no shortening, while a cutscene plays, one creature holds another or Arachnus dies, and in the credits; scripts do it too (`Game.SetSafeFarPlaneFactor`, in Area 10). The projection keeps
  the full distance; only what is left out changes.
- **What it sees** is six planes (0x5865F0), in floats and in whole numbers cut toward zero: normals times 1,000 and distances times 10,000. A thing's sphere has its center times 10 and its radius times 10,000.
- **The world's things** are tried by the whole numbers (0x5827F4), beginning with the plane that hid the thing last. A thing without a size, or one that says so (+0xCF), is always seen. Each is told whether it is
  seen before its item is asked for.
- **The pools' things** are tried by a cone around the field, a degree wider, and only those across its edge by the planes (0x19E6F0).

## The game's own camera

A level is seen through the entity "MainCamera" (0x26C724), which INGAME and the main menu make when they are entered, unless there is one. It has no actor file: it gets a camera part (`CCameraComponent`)
and a script part, both told so by the code. The part makes a camera in the world's pass, 15,000 before the level and looking back, with a field of 45 degrees, from 100 to 15,000 (0x2EAA24; it sees from 10
on all the same), and has the pass seen through it. It is asked for its field, place and the rest again in every step, so what else is told to the camera doesn't last.

**Controllers move it.** All twelve are there from the start, each with where it stands now and where it wants to be: a place, a way to look, a field, a roll and a depth.

| controller | rank | looks for its place | ends when another takes over | speed of its own | |
|---|---|---|---|---|---|
| METROID | 1 | in every step | | | 0x33737C |
| PUREFOLLOW | 0 | in every step | | | 0x39C6BC |
| BOSS | 2 | in every step | | | 0x2D473C |
| ADN, SYNCRONIZEDBLOCK, MELEE | 3 | in every step | yes | 1,000 | 0x2B3524, 0x41BC20, 0x2F4010 |
| RIDLEYPRESETCHANGE | 3 | in every step | yes | 1; the game's speed doesn't touch it | 0x421EDC |
| MANICMINERBOTSTUN, QUEENGRAPPLE | 3 | in every step | yes | 20, 5 | 0x41A810, 0x3B9F70 |
| ANIMATED | 5 | each 0.15 seconds | | | 0x350F58 |
| FREECAMERA | 6 | each 0.15 seconds | | | 0x2D5B78 |
| death | 100 | each 0.15 seconds, and over as soon as the player lives ([checkpoints.md](checkpoints.md)) | | | 0x2EECB4 |

- **At play** are those that something played (0x1C6C0C), the highest rank first; of two with one rank the later. The first has the camera. One that isn't the first waits for its turn.
- **Who gets the camera** eases to where it wants to be, for 0.1 seconds at the speed 1 (0x134364), or is there at once.
- **A step** (0x2EB3B0) ends those that are over, takes the first, and moves it by the speed times the time, as a share of the way (0x24CD5C). The speed is the controller's own, else one set for some seconds,
  else the part's, and goes over to a new one at once or at a rate of its own (`m_fCurrentInterpChangeSpeed`). When all are over, the last still steps once.
- **A level's camera** (`CLogicCamera`, [scenario.md](scenario.md)) is shown by 0x162564: its controller is told the place, if it is a static one, the part the field and the speed, and the controller is played.
- **A level is left** (0x132594): each controller at play is told that it has the camera no more and that it goes (0x148C88), so none is at play. Once the level is gone the shaking stops and the region is forgotten (0x2EA524),
  and a script no longer says where the ear is (+0xC78 and +0xC79, which no script sets). A player would notice the shaking: with a restart from the pause menu while the Diggernaut throws rocks, it would go on for up to 100 seconds.
- **The loading** (0x116450) turns the part on again and has the camera look back with its first field.

### What keeps the camera in a region

`boundary_camera.cpp`, the class that METROID and others are of (0x6D3228). A **region** is one of the level's shapes for the camera (`.bmscc`, [collision.md](collision.md)).

- **What it wants** (0x35D220): to stand off the place it follows and look at it, each with an offset of the controller's own; then the view is put into the region.
- **The view** (0x35C260) is the rectangle that the camera sees at the depth of what it looks at, less 40 at each side and 24 above and below (0x746DA8): that much beyond a region may be seen.
- **The push** (0x35B0F8): along each side of the rectangle a line goes one way and the other, and where it leaves the region says how far that end is outside. Of two ends that are out very differently, by more
  than 0.65 of the height or half the width, the lesser counts; across, the other is looked for again at half height. When only one corner is out, it is pushed one way, not both.
- **Eased** (0x35CCD4, in 0x35C85C): while a file moves the camera, a share of the last push is in the next: a hundredth at first, half as much again in each step, and a half at most. So the view doesn't jump as it meets
  the region's edge. No other controller does that.
- **Higher than that** (0x35C85C): a controller may lift the view past the region's floor or ceiling, but not so far that the player leaves it: 35 under the feet and 20 over the head stay in sight. Then
  the view is pushed once more, up and down only.
- **Against shaking** (0x35D220): when the push changes by more than 2 and the camera would hardly move, 2 across and 4 up or down, it stays where it was.
- **Into another region** it goes slowly at first (0x35C85C): it stands still for a step, and for 0.3 seconds more, then goes at the speed 8, or is there at once for a controller that says so. Behind a fade
  it doesn't stand still first. A script can set the speed and the time for a pair of regions (`SetCollisionCameraTransitionOverride`, 0x2454BC, 0x2DFAE0, 0x5AB358); one in the cartridge does.
- **Which region it is** (0x35BB8C) is looked for in each step: the one it has stays while it holds the place that the camera wants to look at, before the controller's offset; else it is the last one in the
  camera's space that holds the followed place. In none, the last one stays, and the view doesn't go lower than it was. The sub-area that has the new region's shape is entered (0x2DFA04,
  [sub-areas.md](sub-areas.md)).
- **A script holds it in one region**, wherever Samus goes, until it lets go (`SetCollisionCameraLocked`, 0x23EC88, 0x2DF108, 0x2DF160). That one's sub-area is entered at once.
- **The region before** is remembered until the view, a hundredth smaller than it is, doesn't cross the new one's outline (0x35BF38, 0x35BE1C). A smooth crossing into the new sub-area ends then (0x2DFB98).

The camera is told (0x35BB8C's answer) when a smooth crossing is under way after it went into another region: [sub-areas.md](sub-areas.md), "Crossing".

### How it follows Samus

In play METROID has the camera (`metroid_camera.cpp`, class 0x7912B4). The game's script starts it: `Scenario.ActivateDefaultCamera`, which each level's start calls, asks for the camera "CAM_Default", makes it when the level has none
(`CreateLogicCamera`, 0x231E6C: METROID, 1,665.8 away) and shows it (0x2EA5F0). A camera that a script makes stays from level to level (0x26E4CC); the level's own of that name goes first (0x1801E8).

- **The followed place** is hers, 28 lower. It goes to where she is by the distance times the time, so it is there at once when she is more than 30 away, and lingers only at the end (0x336DF4).
- **Ahead of her** (0x336430): it looks 150 to the side that she faces, not while she turns round or aims straight up or down. When she runs, it is 450 at a real speed of 964, if that is more, and goes there the
  faster the farther it is off. While she hangs, it is 0, unless she shoots or aims ahead or up on a slant.
- **Up and down:** while she falls or jumps it looks up to 180 ahead of her that way, less far down than up at the same speed, and farther and more slowly the more often she jumps again in a spin. When she aims up or down it goes up to
  280 that way, 0.6 of it on a slant, 0.8 of that in the air; the region takes that away again as far as she stays in sight.
- **Its distance** is the camera's "MinExtraZDist". To another one it goes slowly at first and at last.
- **At once** (0x33715C): in its first step, when the region changes in its first two, and in the three steps after a level's start (0x14B090).
- **An action can say** that all this stays out ("Ignore Metroid Camera Offsets"), or that she counts as standing at depth 0 ("Force Camera Detph Entity Position Zero", 0x2E9D80).

- **The ball** (0x336A3C to 0x336C54): the followed place is its own, not 28 lower. It looks ahead by the ball's speed alone: across half as far as with a running Samus, up to 225; down while it falls, half as far as with her; never up.
- **The ball by the Spider Boost:** it looks ahead to all sides, 270 at a speed of 4,000, at once in the first step, and after that it goes there at 50 where it else goes at 3 across and 20 up; as the flight ends that is 0 at once. Meanwhile another region is there fast too (0x3370B4).
- **From Samus to the ball and back** the followed height goes slowly at first: a tenth of its speed after she became the ball, a twentieth after she stood up again.
**How far up or down she aims** is asked of her upper half's node, whose choice of an animation says it ([movement.md](movement.md), "Where she aims").

**Not ported:** what the other controllers do of their own, so all but METROID, BOSS, ADN, ANIMATED, SYNCRONIZEDBLOCK, MELEE, MANICMINERBOTSTUN ([diggernaut.md](diggernaut.md), "The ring's camera") and death move as the class they share does (0x6CBC30), and the log says so when one is
played; the calls by name (0x2EB9D8: `Init`, `ChangeCameraMode`, `StopCameraAnimation` and others);
"CompositeLights", which FREECAMERA sets in the renderer.

### How it follows a fight

BOSS (`boss_camera.cpp`, class 0x78E368) has the camera in a fight ([alpha.md](alpha.md)), from the locked doors until the fight is given up or its boss is dead and its action no longer has the tag "Ignore Boss Camera Finished" (0x2D2A84): for the first Metroid that is well before it is gone.

- **What it shows** (0x2D3884) is a box around Samus and the boss: 250 to each side of her, or up to the camera's next region, 200 above and 100 below; and what the boss's settings say of it, at least 100 around it (0x5BAA4C, 0x5C1C54, and 0x5C1EA4 for a Gamma). It looks at the middle of the box, but stays in its region as any does.
- **How far away:** as far as the box needs, between the level's camera's "MinExtraZDist" and "MaxExtraZDist". As far as it gets it is Samus's part of the box that stays in view, not the boss.
- **It goes there** by the square of the distance, slowly at first and then faster with each step (0x2D36A8).
- **She can land below the picture.** When the fight begins while she is high up in a jump, the camera has only just begun to go, and doesn't come after her as fast as she falls. In the cave of `Gamma_007` in Area 3 she fell some 580 and was out of the picture for 2 steps. The original does the same: it was given the places of 80 steps of that very jump, from a game that was played, and its camera went bit by bit as ours did. `boss_camera_fall` has a fall like it: 4 steps out of the picture, and wholly in it 26 steps after she lands, if she stays where she is.
- **When the boss dies** the preset "METROID_KNOCK_BACK" shakes the camera, and it goes up to the boss, slower and slower.

- **An arena can have a floor and a ceiling** for it, landmarks that the boss's script names (`AddBossCameraFloorLandmark` 0x2E8D20, `AddBossCameraCeilingLandmark` 0x2E8E60): the box reaches at least that far. Two Metroids of Area 1 have a floor.

**Not ported:** a boss that wants other room above and below her (its AI's vtable +0x170). An Evolved Alpha's giant mine has the box reach down to it ([alpha.md](alpha.md)).

### When a blow strikes back

A blow in time ([melee.md](melee.md)) gives the camera to MELEE (`melee_camera.cpp`, class 0x791118), if the creature wants it, "m_bWantsMeleeCamera" in its actor file (0x2A1370). When MELEE has the camera already, it ends and begins anew. It is SYNCRONIZEDBLOCK
(0x792340) with an end of its own; nothing ported plays that one.

- **Time nearly stands still:** it goes at 0.01, and is back at its own speed 0.33 seconds later, by the curve "diss" (0x41BA70).
- **What it shows** is Samus and the creature: a box around both, with 100 more to each side and 50 above and below, in the middle of the picture. The camera looks the way it looked when the blow struck (0x41B468).
- **How near:** as near as the box allows, but no nearer than "m_fMeleeCameraMinExtraZDist" of the creature, 1,400 for one that says nothing. In play METROID is 1,665.8 away, so for a small creature the camera comes 266 nearer and no more.
- **It goes there** as every one in a region does, and what it looks at goes by the distance times the time times 1,000, so it is there at once when time goes as usual (0x41B8AC).
- **It is over** (0x2F3EEC, 0x41B2DC) when
  - "m_fMeleeCameraTime" of the creature is up, which below 0 it never is,
  - Samus turned round and is farther back than where she struck,
  - she isn't locked on anyone ([movement.md](movement.md)) and her action doesn't have the tag "Melee Camera Allowed", or
  - she is locked on the creature, and the charge that the blow gave her is gone without a shot. After a shot (0x2F3FEC) it stays as long as the lock.
- **At its end** time goes at its own speed at once, and all creatures act again (0x41BB54, 0x26CDA8). It ends that way too when she dies, as "death" ranks higher, and when another level comes. Then METROID has the camera again and eases back.

Meanwhile the preset "MELEE" shakes the camera, and "MELEE_COUNTER" at the shot ([game-object.md](game-object.md), "The camera's presets").
The Grapple Beam doesn't shake it so. Left out: a switch of the gun that nothing turns on (its +0xD8).

Checked by `melee_camera` against the original, and in the first level by `melee_in_play`, `melee_camera_cut_by_death` and `melee_camera_cut_by_level`.

## A file that moves the camera

A script plays one with `PlayCameraAnimation` (0x235E30) and a table: the file's name, "AnimationPath", and options. ANIMATED gets it (0x2EA308, 0x185954) and is played (`animated_camera.cpp`).

- **The file** (`MCAN`, 0x551A44) has a list of cameras. Each has a length in frames of a 30th of a second, its numbers, and curves for those that change: place, target, roll and field. The length of the first
  counts, whichever is played.
- **In each step** the camera wants to be where the file has it at that time (0x350054). The place is turned and moved by what carries the camera. The file says how high it sees; ANIMATED makes it how wide, for
  a screen of 5 by 3 (0x5838A0).
- **It goes there** by easing until it is within 20 and has nearly the same direction, field and roll, or is there at once ("RawChange", or a time for "InitInterpTime" above 0) (0x350A9C).
- **Into and out of the file:** for "InitInterpTime" seconds it is between where it was and the file's place, and for the last "ExitInterpTime" seconds between that and where the next controller wants to be.
  Both shares go by one of six curves (0x350924).
- **It is over** at the end of the file, or after "Duration" seconds if that is less; not when it loops ("LoopAnim"). `cutscene.OnAnimatedCameraStarted` and `OnAnimatedCameraFinished` are called with the file's
  name, and the functions named by "StartCallback" and "EndCallback". The loading of a level stops it (0x1344BC).
- **An action can play one too:** event 117 of its file names it. The melee's hold on a Metroid does, and so does Samus's use of a recharge station: there the camera comes close to her for as long. Two creatures have an event of their own for theirs: a Gamma that she holds (214; [gamma.md](gamma.md)) and the Diggernaut's last stun (100; [diggernaut.md](diggernaut.md)).
- **Meanwhile the parts of the sub-area** that is entered stay as they are (0x1A6D74).

**Around somebody:** `PlayRelativeCameraAnimation` (0x240E04) gives the name of an entity before the table, "Entity" in the table names one too, so does the seal (0x2FA4A0, `camera_around.cpp`), and event 117 of an action has it played around whose action it is (0x358E9C, `camera_by_action.cpp`), with the same names for the options.

- **Which camera of the file:** the one that "AnimID" names; else "CameraLeft" when the entity looks to the left, and "CameraRight" when it looks to the right, or the other way round with "InvertSide". Without that camera in
  the file it is the first (0x1BE2F4).
- **How the file is turned:** a quarter to one side for "CameraRight" or a named one, to the other for "CameraLeft"; "InvertAng" turns that round. A file without that camera isn't turned, but with "InvertAng" it is.
- **From where:** the entity's joint "DC_Floor", as the action that it plays has it at that time. When it begins another action, the place stays as it is, and also under the tag "Camera Ignore DC_Floor Offset Update", or
  when the entity goes. One without an animation part: where its model has that joint now.
- **Its time** goes as fast as the entity's action does (the tag "Anim Speed"), and back when that goes back. With "UseRelativeAnimTime" it is that action's own.
- **It keeps to the region** of the camera that Samus is in, unless "UseBoundaries" is false (0x3509C0, 0x35C85C). A file played around nobody never does.

`camera_around` compares it with the original, with a drawn creature. `camera_around_in_play` has the first level's script show the seal, and Samus give it her DNA. `alpha_grip` has the one of an action, which isn't compared with the original.

**Not ported:** what the game's own code gives beside the table: functions to call (0x13FFB4, 0x1BA3F4). "SoundListener" says where the level is heard from meanwhile ([placed-sounds.md](placed-sounds.md)).

## The pools

Two pools are made at the start, one of 10,000 and one of 256 things with a place, a sphere around it and an owner. The camera's view test goes through them: the small one's for each frame, the large
one's for each layer that has things there.

**The large one has a level's scenery that stands in many places** (`large_items.cpp`): one model, and an item for each place. How it comes there is in [scenery.md](scenery.md).

- **Taking and giving back** (0x1D5E58, 0x1D5B54): the items stand in a list with those taken in front, and those that are on have a list too (0x1F86F4). In both, the last one takes the place of one that goes.
- **The test** (0x1B9958) holds each one that is on against the planes in whole numbers, as the world's things, but what only touches a side is unseen here and seen there (0x1D9B1C, 0x5827F4).
- **A model that moves** steps once for all its places, when one is seen, at most 20 models in a frame. It isn't shown itself.
- **Then they are sorted by model** (0x1D60A0), by where the models are in memory, the highest first. Ours has no such places to go by: it takes the model made last first, which is the same as long as memory
  is handed out upward. It decides only in what order things are drawn. Among those of one model the order is the original's.
- **Drawing them** is in docs/graphics.md, "The world's pass".

What the small one has wasn't identified.

## Left out

- The 3DS's own: the pictures in video memory (0x152CF4) with their half, quarter and eighth sizes, the first clear of both screens (0x153794), the right eye.
- For later stories: what steps and draws the two overlay passes while the game waits (0x13FBEC, 0x13FAE4, started with the scene in 0x12AAB4), the look (0x12B8B4), the quads and pictures of the effects, the list of what is drawn in the scene (+0x210, 0x12A2F8).
- The tables that find a layer's things by name (0x1B7B5C, 0x1D44D0), but for the scenery's.
- Of a thing with a model: colors that fade (0x1E9328), which of its materials' animations with a name run (0x1D58C0: ours leaves them all still), and a point in it (0x1E924C).
- What a frame calls that isn't ported is in `scene_steps.h`.

## Tests

`tests/graphics/test_scene.py` and `test_frame_drawing.py`. The scene is made on both sides and everything it leads to is compared. Passes and frames are compared by what they leave in memory and by the calls they
make, in order, with what is handed over: colors, depth, view, place, items.

`test_camera.py` holds the camera's functions against the original's bit by bit, with free, carried, rolled and straight-down cameras, and spheres inside, across and outside each plane.

`tests/world/camera.py` has the game's own camera on both sides: made, its controllers played, told and stepped, a level's camera shown. `metroid_camera.py` follows a drawn Samus on both sides, `boss_camera.py` her and a boss, and `samus_in_play` has the camera follow her in the first level. Its head says what stands in for the original's parts.
`tests/world/camera_files.py` does the same for ANIMATED, with drawn files and options, or with every file of the player's, and `tests/world/camera_around.py` for files played around somebody.

`scene_models.py` gives a thing two models and an animation in the original and in ours, and compares the sphere, the place, the frame, the joints and the uses of the files after each step, with drawn models and
some of the player's. `test_model_in_pass.py` has its places, its switches and the rest. `models_in_scene_test.cpp` puts models of the player's, solid and see-through, in the world's pass and compares what the
renderer is told with each model drawn by itself (needs `MSR_DUMP`; with `MSR_PICTURES` it saves a picture).

`test_scene_layers.py` and `test_picture_object.py` do the same for what a layer holds and for pictures. `pictures_on_stages_test.cpp` puts a texture of the game's on the menus' stages, draws whole frames
on the graphics card without a window, and looks which of the two screens is lit (needs `MSR_GPU_TESTS` and `MSR_DUMP`).
