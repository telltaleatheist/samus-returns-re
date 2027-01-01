# The animation trees

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Ours: `src/game/graphics/animation_tree_file.h`, `animation_tree.h`,
`animation_nodes.h`. Names are ours unless they begin with a C or are quoted. The animations themselves: [models.md](models.md).

A creature's animation tree says what moves its joints: usually one animation for the whole body, for Samus one for the legs and one for the rest, and on top of that a joint or two that are turned
by themselves, as a head that follows Samus. An actor file names its tree with the call "LoadAnimTree" ([actor-files.md](actor-files.md)), which goes to 0x3542C4.

## The file (`.bmsat`, 0x1F15C0)

8 bytes that nothing looks at (`MSAT` and a version), then:

1. **The nodes:** a count, and for each its name, its class and its arguments.
2. **The controls,** which bend joints: the same.
3. **What hangs on what:** a count, and for each the name of a node and of the one it is a part of.
4. **The name of the node** that all others hang on.

Counts have 4 bytes, a text ends with a 0.

**The arguments** (0x2030F0) are a count, and for each a name, a letter for the kind and the value: `f` float, `i` int, `b` byte, `s` text, `c` a size and that many bytes. A name can be there more
than once: a node has many a "Bone".

**Keeping them** (the table at `*0x76F24C`, 0x1E1B40): a file is read at its first use and kept by its name without folder and ending, so two of one name are the same. A use is counted; nothing that
was looked at takes one away.

**On the cartridge** there are 9 trees, 6 of them different. Most creatures use the one called "base". They use four classes of nodes and two of controls:

| class | what it is | ported |
|---|---|---|
| `CSkeletalAnimationNode` | an animation that passes over into the next | yes |
| `CSimpleSkeletalAnimationNode` | one that jumps to the next | yes |
| `CSamusBaseAnimationNode` | as the first, with more of its own | yes |
| `CNodeFilterNode` | two animations, each for its own joints | yes |
| `CBoneControl` | bends one joint | yes |
| `CLookAtPosControl` | turns one joint to a place | yes |
| `CSkeletalMultiAnimation` | what `CSamusBaseAnimationNode` derives from | yes, no file uses it itself |
| `CBlendNode`, `CBoneFilterNode`, `CPoseNode`, `CSwitchNode`, `CAnimationPlayerNode`, `CLookAtEntityControl` | in the code, in no file | no |

## Putting one together (0x1EA0BC)

Each thing gets a tree of its own (0x14C bytes, 0x1C69A4). It is itself a node, on which the root hangs.

1. **The nodes** are made by the names of their classes. Each is told its part of the file (table +0x48) and then makes its share (table +0x4C) in the tree's animation player (+0x50). It is the same
   kind of player as a model has, but begins without an animation and without a model (0x1D5B68).
2. **The controls** the same way. What a control bends a joint with (0x58E088) goes into the player's list at +0x74.
3. **What hangs on what** (0x1F2178). A node's share in the whole begins as 0. If both have a part in the pose, the one is added to the other's (table +0x7C, then +0x1C).
4. **The root** is hung on the tree with a share of 1, and its part becomes the player's (0x1F9E40).
5. **The names** by which animations are asked for (0x1F9F5C): each node with an animation goes by its own. If none is called "FullBody" but there are a "Bottom" and a "Top", those two together are.

| class | its share in the player |
|---|---|
| `CSkeletalAnimationNode` and what derives from it | one that mixes (0x1B9790), made at 0x3B085C |
| `CSimpleSkeletalAnimationNode` | one that doesn't (0x1D5DC4), made at 0x41B06C |
| `CNodeFilterNode` | two halves (0x2DC8E8), of which each poses in turn (0x58E80C) |

A class that isn't ported, or is no node, is left out with what hangs on it, and named in the log once ([fixes.md](fixes.md)).

## What the file tells them

When the tree begins to move a model (0x1D784C, for an entity whose model part has one), each node takes its arguments in the file's order, then those that hang on it (0x1E1898, 0x2A2A4C); after them
the controls. Names it doesn't know do nothing.

| who | argument | what it does |
|---|---|---|
| a node with an animation (0x2A3430, 0x2A355C, 0x2A3630) | "Bone" | the animation moves this joint, and only those named so |
| | "BoneHierarchy" | the same for the joint and all that hang from it |
| | "RootMotion" (+0x56) | whether its action may move the whole creature |
| | "Events" (+0x55), "EventsWeightThreshold" (+0x50) | whether its action's events count, and from which share on |
| a control (0x25D134, 0x25D2B0) | "Bone" | the joint it bends |
| | "Space" | "WORLD" (1): it says where the joint is in the world. "LOCAL" (2), "MODEL" (3), "ALL" (0xFFFF) and any other text (0) all mean: in what it hangs from |
| | "Translation" | off: the joint keeps its place and only turns |
| | "Add" | on top of how the animation has the joint |
| one that looks (0x3160C0) | "LookAxis", "UpAxis" | which of the joint's axes points at the place, and which up: "X", "Y", "Z", "NEG_X", "NEG_Y", "NEG_Z" |

The cartridge's trees use "Bone", "BoneHierarchy", "RootMotion" (off for Samus's upper body) and "Space", none of the others.

## A step (0x59C15C)

**The nodes** (0x2A2B00), from the root down: one that runs steps its part of the player. Then each node under it gets its share, the node's own times the one it has for it (+0x30). Going from none to some
starts it (table +0x54), from some to none stops it (table +0x58). Both halves of a filter have all of it (0x2DCCC4); any other node gives all to its first.

**Giving an animation** (table +0x8C: 0x2A372C, 0x3BBF7C): the action's "Default" goes to the node's part of the player (0x57DA0C), with the time to pass over in, and the player starts over from the joints
at rest. With flag 0x20 its first joint turns by itself ([models.md](models.md)).

**The controls** (0x25D518, 0x2E40EC) are off until someone turns them on (table +0x60; off again: +0x64). One comes in over the seconds at +0x28 and goes out over those at +0x2C, its share at +0x04 of what
it bends with. With +0x18 on, it turns itself off once the seconds at +0x1C are over.

**One that looks at a place** (0x31643C): the place it looks at follows the one it is told (+0x40) by ten times the way in a second (+0x78; 0: at once), and jumps when it is less than 1 away. With limits (+0x6C
below +0x70) it looks no farther up or down than these angles, as seen from the way the creature faces; +0x68 turns it on top of that. Either way it then looks at least 800 away. From the joint's place, that one
and the two axes it makes the joint's matrix (0x521EC0).

**The pose** (0x58E478), in the model's own step: the root's part, for Samus the lower half and then the upper (0x58E80C); then each control whose share is above 0 bends its joint in the player's list
(0x58DC14), by its share between how the animation has it and its own (0x521CB0).

## An action's clock (`action_clock.cpp`)

A node that plays animations plays an action of an actor file ([actor-files.md](actor-files.md)) and knows how far it is (+0x5C). Numbers in a file's action that this gives a meaning:

| in the action | what it does | where |
|---|---|---|
| flag 1, 2 | it goes round; it stays at its end and nothing follows | 0x2D0620, 0x351244 |
| flag 4, 8 | it may move the whole creature, or turn it | 0x2A3818 |
| flag 0x10 | what is started after it doesn't pass over | 0x2A398C |
| flag 0x20, 0x80 | its model's joints step at once; its model steps though hidden. Both are asked by the model part's step, of every node | 0x3532D8, 0x353C24 |
| +0x08 | its priority: another with a smaller one doesn't take its place | 0x180C80 |
| +0x14, +0x18 | the seconds to pass over to it in, and into the one that follows | 0x2A398C, 0x351244 |
| +0x24 | the action that follows; empty: the part's default, "relax" at first | 0x351244 |
| notes 0, 1, 2 | told when it starts, is cut short, ends | 0x2D0488, 0x1A6618, 0x1F2420 |

- A step (0x2D0620) goes on by the seconds that the action's own call "Anim Speed" makes of them (0x5E1498): in pieces of at most `g_clock`'s step, each times the "Speed Multiplier" of the span that its first
  frame is in. The group's calls don't count for that, nor whether a span is as long as the action.
- Going round in one step, 0x5E1498 takes off only what it went before the first end, however often it goes round. So an action that is shorter than a step, with a speed of its own that isn't slower, never lets it come
  back: [fixes.md](fixes.md).
- One that is slower than its own time can stop it too, when it goes round in a step longer than `g_clock`'s. All the actor files' actions that go round and are slower were tried on the original, from 2,000 drawn
  places and 8,000 steps in a row: two stop it, at four steps in one and at six. Only creatures out of view get more than one step at once, up to four (0x3D7A0C), and neither of the two is a creature, so it isn't expected in play.
- An action that goes round is never at its end: its time is taken back before it gets there. So whoever waits for the end of one waits for ever, in the original too, and 0x5B37F8 (is it over?) says no for as long as it plays.
  The one place found that asks whether the time and the step together are more than the length is the picture after the credits (0x25EA80), which even steps never fulfill: [fixes.md](fixes.md). None of the other 17 places that
  call 0x1D8414 (how far in is it?) asks that, nor does anything else ported that reads an action's time.
- Time can go back (the part's +0xB8, 0x2D0560). The speed is then still that of the frames ahead.
- An action may begin as far along as the last one was (flag 4 of the call), as many seconds in (8), or as far from its end (0x10 with one of them). In seconds from the end of a shorter action that is below 0. No curve has a
  number there, and the original's sine then never comes back. Whether the game ever does that: not checked.

While the player is slowed, 0x5B3584 multiplies those seconds by the player's own time ([movement.md](movement.md), "Slowed").

**Sounds** that are to end with an action ("Stop On Change Anim") end as the next begins (0x2D0488, 0x3514F4, 0x2D10BC), after what hears of its start was told.

## The animation part (`src/game/world/animation_component.h`, `CAnimationComponent`)

It has the tree (+0x30) and starts actions by name.

- **Starting one** (0x1E1FF8): in the nodes named "FullBody", or in the lower and upper half when there is none, each that may take it (0x180C80) looks for the action in its own set. With +0x128 it is first looked for with
  "left", "right" or "water" before its name (0x1FAD18). A node takes it when it has none or doesn't run; else by priority, which the call "Tweak Animation Priority" of the action at play can change; or because it is
  what follows. The same action again needs flag 2. `ActionFlag` has the flags.
- **What follows** (0x351244): the tree keeps what ended in a step in its list at +0x54, and starts the next after its nodes and before its controls.
- **Tags** (0x1ED38C, 0x1ED304, 0x5B33F8, 0x1D849C): a call of the action at play, or of its group, whose span has the frame. The first node that has it answers. `action_has` asks for it by the entity.
- **How it moves the creature** (0x5B3938, 0x5B4078): the way of the joint "DC_RootMotion" from one time to another, as seen from the first, in hundredths of a frame, and on into the action that follows. "Tweak Displacement"
  and "Tweak Compute Delta" change its place. The tree's +0x144 says which node's action does it (0x2A3818): one that the file marks with "RootMotion"; for the place, "DC_Root Controlled" of the call "Anim Control" can say no.
  Without that joint, or with time going back, nothing moves.
- **When the model changes**, nobody tells the tree, and no actor file does it: [entities.md](entities.md), "The model". Ours keeps no model in the tree, but asks the entity's part for it each time. The other way round, a tree
  that goes before its model is forgotten by it ([fixes.md](fixes.md)).

## What an action sets off (`src/game/world/callbacks_component.h`, `CCallbacksComponent`)

The entity's callbacks part (class record 0x79ABD4, the animation part's +0xB0) hears of each event and note (0x357854). It goes by the kind, a number, through a table of 249 at 0x357878. In the cartridge's 400
different actor files there are 2,584 actions with 12,017 events and 817 notes, of 119 kinds. The most frequent:

| kind | events and notes | files | what it does | ours |
|---|---|---|---|---|
| 0 | 6,724 | 188 | plays one of up to eight sounds (0x358150, 0x35AA00) | up to the audio part |
| 128, 130, 114 | 1,051, 741, 482 | 89, 78, 84 | handed on to the effects part (+0x194), its vtable +0x74 ([effects.md](effects.md), "What an action sets off") | all three, but for effects that are models; and 86, 115, 116 and 132 |
| 45 | 670 | 71 | plays a sound (0x358504, 0x35AE84) | up to the audio part |
| 163, 162 | 548, 223 | 39, 32 | a color of a material changes in so many seconds, or at once | yes |
| 55 | 353 | 57 | ends a sound by its name (0x35875C) | yes |
| 153 | 247 | 24 | shakes the camera (0x359804) | yes |
| 224 | 198 | 25 | whether the model can be out of view | yes |
| 77, 78 | 173, 125 | 23, 13 | hides or shows a part of the model | yes |

Kind 20 has it play another action (0x352508): "Action", from "Frame", with "Force" over one that would not give way, by its attack part with "Is Attack", and with a "Probability" below 1 only by chance. So a Gamma that leaves its lair goes on from one to the next. The kinds 204 to 217 ask for something first, such as whether it is in the air. Of those the actor files have 214 alone, a Gamma's camera by where it holds her (0x358F44).

Kind 153 shakes the camera by one of its presets, "Preset", from "DirX", "DirY" and "DirZ" ([game-object.md](game-object.md), "The camera's presets"). Without a preset, or with one that isn't there, nothing happens; the game's own script has all 46 that the files name.

Kind 167 ends such a shake (0x3598BC). Kind 124 turns the entity off (0x3597EC), as a thing that flew by does at the end. Kinds 117, 100 and 214 play a camera's file ([scene.md](scene.md), "A file that moves the camera"), and 93 ends the charge of her gun ([movement.md](movement.md)).

Kind 88 is for the part that holds another creature (0x3587DC; [smart-objects.md](smart-objects.md)). Kind 229 slows the game, or lets it go on as usual (0x358924): "Slomo" is the speed, "Time" the seconds in which it gets there, "Function" the curve.

Kind 60 has the entity itself go (0x358998): after "Time To Delete" seconds, or at once for 0. The dead go this way, by the action of their death; one that already goes isn't put off or hurried (0x593180).

Kind 234 calls a script (0x359328): the function "LUA Function" with the text "Param1", or with a yes when that has "true" in it, so also for "untrue". The seal in the first level is found by it. Kind 235 (0x3593F4) gives the function two of them, "Param1" and "Param2", each always a yes or a no; Samus's buttons come back by it ([larva.md](larva.md)).

Mostly in cutscenes: 56 has the picture go to a color, "R", "G" and "B", in "Time" seconds, and 57 brings it back from one, a tenth of a second later (0x358804, 0x358894; the first screen fade). 79 calls the script's function "LUA Function" (0x3592F0).
80 shows and 81 hides (0x359504, 0x359648): the actor of the take that plays that has "Actor Name Like" in its name before the first `_`, the main one looked at last (0x59C930), or without such a text the entity itself. 85 shows or hides the entity's own model, by "Visible" (0x3A8B74). With "Reset Material Animation"
the animations of its materials begin again too (0x1F823C). The takes that say yes to it are the first Gamma's and Ridley's.

242 runs its "LUA Function" as lines of a script (0x3594D0, 0x220300). 246 turns a thing of the level's scenery on or off, by "Item Name" and "Enable", on without the latter (0x35924C, 0x1B7A8C).
247 has a light of the level, "Light", be as strong from then on as a color, "Constant" of 0 to 2, of the material "Material" of the entity's own model is opaque (0x35A7E4, 0x59173C, 0x5820CC); without a material or a model the light goes by nothing again (0x581F2C).

66 has the entity look the way that its movement does (0x351C7C); without a movement nothing happens. "Raw" tells all its parts of it at once, as with 147. Samus's action `waiting` has it: she stands at her ship looking at us, and by it takes a side, the left one, so the camera looks ahead of her to there.

47 waits for a button of the player's and calls a script then (0x357E5C): [cutscenes.md](cutscenes.md), "It waits for the player's blow".

239 gives the surroundings the level's look "Preset" (0x35A3D8), 238 gives them that of the sub-area again (0x35A304), and 236 ends a piece of music that plays by itself (0x35A0C4): [cutscenes.md](cutscenes.md), "The arrival".

Of Samus's own, 182 lowers her gun ([movement.md](movement.md), "She aims freely"), and 161 and 169 count only while she hangs ("Samus hangs from an edge" there).

These twelve are 11,535 of the 12,834. The figures are counted from what `actor_files_real` compares with the original line by line. For 43 of the 249 the original does nothing. Each other kind that isn't ported is
named in the log once, by its number.

**The sounds.** Both kinds first ask whether a cutscene is being skipped (+0xC44 of the object at `*0x76F320`, which 0x2ECAD4 sets): if so nothing happens, and nothing is drawn. Then, with 0x103580, the one sequence of random numbers
that the whole game shares:

- Kind 0 draws which sound, also when there is only one: the remainder by how many there are. The k-th alternative is taken when the remainder is at most k, so the first alternative comes for 0 and for 1, and the
  sound that is named first only without alternatives, or when those that are there don't start with the first.
- Kind 0 draws the pitch when "PitchMax" is above "Pitch"; kind 45 also when they are equal. "PitchMax" is -1 when it isn't said, so without it neither does.
- A drawn sound called "[empty]" is none at all (0x16EDEC): the file's way to stay silent now and then. Kind 45 doesn't look for it.
- Only then is the entity's audio part (+0x1AC) looked for (0x593220, 0x5929B8, 0x5933E0). So the sequence goes on alike whether there is one or not.

With the type "C" it is heard at the joint "Node" of the model, else at the entity. The entity's audio part takes it from there ([audio.md](audio.md), "An entity's sounds"). "Managed", which kind 45 reads, goes to 0x5929B8,
and that doesn't look at it. No file says it.

**The model part's kinds** (0x3A8B74). A material is found by its name, the last with it (0x19E400), and "PropertyName" is which of its three colors. A change (0x586214, 0x586308) starts from the color that is there; up to nine run in a model
(+0xE0 of the thing in the scene, their order at +0x290), and each step of the thing moves them on (0x1E9328), also while it is hidden. A color set at once ends the change of the same color. One that an animation of the
model's file moves is kept but not seen (0x1F73BC). A change of 0 seconds ends with the color it began with; no file has one. Below 0 a number of kind 163's color counts as 1. Nothing here touches the lights: the three colors are the
combiner's ([models.md](models.md)). Kinds 59, 85 and 218 go to the model part too and aren't ported; the files have 85 alone, 17 times.

**Which of its animations Samus takes** (0x3BA7A8): the one for where she aims, or for the recoil when her gun fires ([movement.md](movement.md), "Where she aims"); an action with a single animation asks nothing.

## Not ported yet

- Those who ask to be told that an action ended (0x353330), and the part's conditions (0x352508). A model gets a player of its own where the tree that its file names isn't there (0x1B9328); all nine that the files name are.

## Tests

- `animation_trees`: drawn trees of every ported class, in cartridges with files of one name and files that are missing, through 0x1C69A4. The file as read, each node, control and part of the player
  with its numbers, what hangs on what and the names are compared. Damaged files are given to ours alone.
- `animation_trees_real`: every tree of the player's copy.
- `tree_steps`: a drawn tree with all of the arguments on a drawn model, for 24 steps: animations that pass over into others, controls that come in, bend and go out, a half that loses its share. After each
  step every node, control and joint is compared bit by bit.
- `tree_steps_real`: the same with each of the 6 trees and real animations, on the model with most of the joints that the tree names. The model isn't always that of a creature that uses the tree: which one does isn't
  looked up. Samus's tree has all 9 of its joints there, with different animations for the legs and the rest.
- `actions`: drawn actor files on drawn trees and models. Actions are started by name with drawn flags, stepped, taken back, changed by place, share and default; after each command every node's clock, the part, the tree, the
  tags and the way of the root are compared bit by bit. The actions have events and notes: what is told, in which order and by which node is compared too, and whoever hears of it
  sometimes starts another action from inside or makes the node wait. An action's animation is found by the test in both, since the reading of the files is `actor_files`' part.
- `actions_real`: the same with the actions of 127 of the player's actor files, all those whose tree has a model that fits it in `tree_steps_real`; of 400 files 286 have actions. The lengths, calls and names are theirs, the
  animations aren't.
- `callbacks`: drawn events of these kinds, but for those of the effects, on an entity with a drawn model, with an audio part that plays, one that doesn't, and none. After each, what the audio part is asked for, the next random number, the materials'
  colors and those that change are compared, and again after steps. Skipping a cutscene isn't: nothing in ours can say so yet.
- `callbacks_real`: every different event and note of these kinds in the player's actor files. The sounds go to an entity without a model, the others to the first model that their own file names.
- Not compared, only read: the part's calls by name ("SetAction", "LoadAnimTree" and the others), its start in play (0x351470) and 0x3515D8.
