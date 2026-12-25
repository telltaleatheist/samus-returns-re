# Models and their animations: the files

`src/game/resource/model_file.h` reads a model (MMDL, `.bcmdl`) and a model's animation (MANM, `.bcskla`). How they come to be loaded is
in [resources.md](resources.md). There are 4,085 models and 1,930 animations in the game's packs; "every file" below means all of those.
All names here are ours. What a field is for was read from the code where an address is given, else guessed from its values.

The original turns every offset in the file into an address when it is loaded (0x54EA68; 0x55095C) and back into an offset when it goes
(the same function; 0x550838). Ours reads the file into structures and leaves it alone. Each offset is checked: a file that leads outside itself,
or whose lists go in circles, is refused (FIX (A)). Texts, vertices, indices and a material's keys are used where they lie, so the file
must outlive what was read from it.

## A model

Version 0x270001 in every file. The header is 0x30 bytes: the letters, the version, then the heads of the lists. An entry of a list is two words, the
offset of a thing and the offset of the next entry.

| at | list of | what is in one |
|---|---|---|
| +0x08 | vertices | flags, bytes, count, the data, and for each attribute its use, offset and numbers. In every file the attributes lie one behind the other, not mixed |
| +0x0C | indices | 16 bits each, for triangles |
| +0x10 | meshes | the matrix that puts its middle and its box in place, the box's size, its vertices, a list of parts, and a shift that every joint's place gets, turned as the joint is (0x554280, 0x1943A4). A part has indices and the numbers of the joints that move it |
| +0x14 | materials | a name, the name of its shader, settings, up to three textures with settings, the name of a lookup table |
| +0x18 | nodes | what is drawn: a mesh in a material, and which id it goes by |
| +0x1C | mesh ids | a name, and 0 or 1 |
| +0x20 | transforms | place, angles in radians, scale, and room for the matrix that the loading makes of them |
| +0x24 | joints, by way of two words | a transform, a name, the parent's name |
| +0x28 | names | empty in every file |
| +0x2C | materials' animations | a material, a text, a kind, and curves: 2, 1 and 2 of them for kind 0, 4 for kind 1 |

## An animation

Version 0x60001 in every file. At +0x08 what happens past its end (0: it stays there, 1: it starts again, 2: it goes back), +0x0C its length in frames, +0x10 how many joints, and from +0x14 on 0x28 bytes for
each: the hash of the joint's name and nine offsets, for place, angles and scale along three axes. Each leads to a track: how many keys,
the number 2, then the keys of 16 bytes (a frame, a value, and the slopes before and after it), or with no keys one value at +0x08.
A track that isn't there is the constant 0, or 1 for a scale (0x7C7E6C, 0x7C7E78, 0x7C7E84).

Counted over all 1,930: 1,537 stay at their end, 393 start again, none goes back. Each lasts whole frames, and each of the 87,258 tracks with keys has at least two, from frame 0 to the last.

## What is made of a model when it is loaded (0x54F248)

`src/game/resource/model.h`. The original puts what it makes into the file, ours into lists beside it.

1. **Vertices and indices** get the renderer's own objects, which read the numbers where they lie in the file.
2. **A folder is pushed for its textures**: the model's name up to the last slash, and `/textures/`. It is there until the materials are done.
3. **Each material** (0x57A5D4) loads the shader it names, from `system/shd/`, or `error` for one that isn't there, and puts it in the list of shaders
   by its bare name. Then its textures: each that has a name and settings is loaded, and where that fails
   `system/engine/textures/debug.bctex`.
4. **Each transform** becomes a matrix: scaled, then turned about x, y and z, then moved (0x1E49E4). The turn's sines come from a table of
   256 rows with straight lines between them (0x6CA3AC); ours works out the same rows, bit for bit.
5. **The animation of the same name**: the model's name up to its last dot, and `bcskla`. A model without one has none.

The model's resource holds the shaders, textures and animation, so they are given back when its own last use is. Then the vertices and indices are freed, and
each material's shader has one use less in the list (0x54F6F8). An animation is only read, nothing else is made of it.

## In the files, not read at play yet

- **A few of a material's settings** (+0x08, +0x88 to +0x90, +0xAC, +0xD8 to +0xE4, +0x104) and six words of a texture's (+0x24 on) are kept as words. What reads
  them wasn't looked for.
- **A material's +0x108**: a list of an id from 1000 on, a count and as many floats. 0x54EA68 leaves its offsets as they are. Ours doesn't read
  it. What does, if anything: not checked.
- **The second word beside the joints' list**: 0 or a small number. Not kept; what reads it wasn't looked for.
- **A joint's +0x10**, a list, and the header's +0x28: empty in every file, not read by ours. The original would go through them.
- A node's +0x0C (0 or 1) and +0x10 (0 to 3), and a mesh id's flag, are kept; what they do wasn't checked.

## Joints and meshes at play

`src/game/graphics/skeleton.h` and `object_mesh.h`: what a model's object has beside its materials. Each object has its own; the model's file stays as it is.

**Joints** (0x5550F4, 0x55310C). Each has its place in its parent, which is the file's until something moves it. Settling one (0x1E601C) gives its place in the model: the parent's times its own.

- **A parent counts only when it comes before its child.** In one of the 4,085 models a joint's parent doesn't, and that joint hangs from nothing.
- **A joint that vertices are bent with** (the file's +0x0C is 1) also gets the way back from where it was when first settled, and from then on how far it has moved: its place times the way back. When
  its matrix has no inverse, the matrix itself is taken for the way back.
- A joint with +0x70 set keeps its place when it is settled. What sets it: not looked for.

**Meshes** (0x554280, joined in 0x553400). Each part says how it takes its joints; the numbers are parts in the game's files:

| +0x04 | parts | what it takes |
|---|---|---|
| 0 | 5,729 | one joint, which places it all |
| 1 | 177 | the places of as many as it names, 110 of them just one |
| 2 | 323 | how far each has moved: these bend it |

- **A mesh's shift** goes to each of its joints' rows, turned as the joint is (0x1943A4, and 0x1E6404 after the joints have moved). One below 0.001 along each axis counts as none.
- **Its box** (0x55405C): the middle, half the size, eight corners and a radius of half the size's length, placed by the first joint of the first part. It is made once, and only 0x553400 calls it, so it
  doesn't follow the joints.
- The first use that the vertices have is kept as a bit (+0x04). What reads it: not looked for.

## Animations at play

`src/game/graphics/animation.h`. A model's player (0x1D5B68, made by 0x1B9328) has one animation that can pass over into the next (0x1B9790), and may have more. All of them step, but only the first in its list poses
the joints. They work in a pose (0x1D3A48): one matrix for each joint, in its parent, which the joints then take their places from (0x1D3AA4).

**A step** (0x1D5504, of the thing whose model it is):

1. The frame goes on by the speed, 30 frames a second at the start, times the step (0x58F1DC). Past an end it is brought back as the file says (0x1B5364).
2. If anything changed, the pose is worked out: for each joint that the animation moves, nine numbers and from them its matrix (0x21BDAC). The others stay as they were. An animation can also be held to some of the
   joints (0x58ED7C), or to one and all that hang from it (0x58EE84).
3. The joints are settled, then the meshes (0x1E687C).

**Between two keys** (0x21EDF0) a number follows a cubic curve through both values with their slopes. Past the last key the curve would go on. Before the first, or with one key only, the original has no two
keys to go between and gives something that is no number. No file gets there.

**Passing over** (0x58E874, 0x58F028, 0x58E8C8): the pose that was last given is kept, and for the time asked every joint goes from there to where the new animation has it. The places and sizes go in a straight line.
The turns go as quaternions, along the shorter way, made one long again after (0x521CB0). The quaternion is taken from the matrix with its scale still in it, so a joint that is scaled turns a little off while it
passes over; ours does the same.

**A flag at +0x2E** takes what the animation's first joint hangs from out of its turn, so that joint turns by the animation alone, however its parent is turned. `CAnimatedNode` and `CSkeletalMultiAnimation` set it
as they start an animation (0x2A372C, 0x3BBF7C), when the request's flags have 0x20. A request (0x1A6178, 0x2A398C) comes from 0x1E1FF8, which plays an animation by its name, or from 0x1BA2F8. Who asks with 0x20: none of
their direct callers was seen to have it as a constant, so whether anything does isn't certain.

**Which joints an animation is held to** comes with it, as its properties "Bone" and "BoneHierarchy" (0x2A3430).

**After the animation** the controls of an animation tree can bend joints (the player's +0x74, [animation-trees.md](animation-trees.md)). **Not ported:** what belongs to nodes that no tree uses (0x58E354, 0x6BCDA4, 0x6BD058, 0x6BCFF0, 0x58E15C, 0x58E64C), and the table of joints that jump instead of passing over (+0x44).
**What fills that table: not found.** 0x58E220 reads it, and the player's constructor makes it empty. A search of the whole code for a use of it by way of the player (from the thing at +0xAC, from 0x2E4294, or from an
animation's +0x04) found only the reading, so it may always be empty. A use that gets there another way would have been missed.

`tests/graphics/animations.py` steps drawn animations and some of the player's in the original and in ours, and compares the frame, the pose and the settled joints and meshes bit by bit.

## Materials and nodes at play

`src/game/graphics/material.h` and `model_object.h`. The object (0x1D3C08, 0x53C bytes) is given a loaded resource (0x1B52FC) and fills itself from it (0x553F9C, 0x553400): its joints, meshes, materials,
materials' animations, ids and nodes, in that order. It takes no use of the resource, so whoever makes one must hold it. It also counts its triangles, and apart from that those of parts that are bent.

**Materials** (0x57A890, 0x1E7A68). Each object has its own of each, with its shader found by name and the file's settings copied. Whatever may move is a pointer to the file's until something moves it:

| in the file | what | in the object |
|---|---|---|
| +0x0C | which side of a triangle is left out | +0x0C |
| +0x10, +0x1C, +0x28, +0x38, +0x48 | five colors for the lights | pointers from +0x10, bytes from +0x30 |
| +0x58, +0x68, +0x78 | three colors for the combiner | pointers from +0x24, bytes from +0x3F |
| +0x98, +0xA0, +0xA8 | how each texture is used: which texture place, scale, angle, offset, and how it goes on past its edges | pointers from +0x4C |
| +0xB0 to +0xB4 | switches: light, alpha test, depth test, depth writing, stencil | +0xB8 to +0xBC |
| +0xB8, +0xBC | how alpha and depth are compared | +0x68, +0x6C |
| +0xC0 | the strength of light, made negative and held to -10 | +0x70 |
| +0xC4 | bits; the object has those of all its materials together at +0x80 | +0x74 |
| +0xC8, +0xCC | blending: whether, the equation, the two factors | +0x78, pointer at +0x7C |
| +0xE8, +0xF4 | the stencil's operations, its compare, reference and mask | +0x88, +0x94 |

- What a setting is comes from the setters that take it (0x58B8DC, 0x5DFBC0, 0x5DFCA8). "Light" at +0xB0 is a guess: the vertex program's switches for light follow it.
- **Colors** above 1 wrap around when they become bytes; 20 of the game's 5,773 materials have one that isn't between 0 and 1. A color's bytes are worked out again whenever its pointer isn't the file's.
- A texture's place in the vertices is held to 0 to 2 (0x57A83C). The files also have -2, for textures that take their place some other way.

**Materials' animations.** One moves either how a texture is used (kind 0, 0x552534: offset, angle, scale) or one color (kind 1, 0x5521F4: of the combiner's by number, or the fourth or fifth light color for -1
and -2, which no file of the game's has). It has its own copy of what it moves, and the material's pointer leads there from then on. Without a curve a number stays as the file has it. One that
has no texture to move is left out; the game has 8 of these.

They move on once in a step of the game, after the joints are settled, and only when more than a thousandth of a second has gone by (0x1D3B78). The time counts in frames, 30 a second (0x55201C). Past the end:

| +0x04 | in the game | what happens |
|---|---|---|
| 0 | 23 | it stays there |
| 1 | 766 | it starts again |
| 2 | none | it waits there as long as it lasted, then starts again: the time runs to twice the length, but the curve stays at its last key |

A number's curve (0x1DCD5C) is the joints' cubic one, but its keys lie another way (a frame, the slopes before and after it, a value), and before the first key and after the last it keeps that key's value. Two keys at one
frame make it jump. 540 of the 4,085 models have 789 of these animations, all of whole lengths above 0. Of their 1,071 curves with keys 897 go from 0 to the end. Of the others some begin before 0 or go on past the end, and that part
never shows; some begin late or end early.

One that doesn't run (+0x18 is 0) goes to the time at +0x14, if that isn't below 0. A texture then moves there. A color stays as it was, and with -1 there all four of its numbers become 0 (0x552128).

**Nodes** are a mesh, a material and an id. The file's word at +0x10 comes to +0x0C and the one at +0x0C to +0x10. An id is found by its name's hash, the last one with it; no model has two alike.

The object has room for 22 materials' three combiner colors (+0x11C), which 0x1F73BC sets at play. The game's models have up to 19 materials.

`tests/graphics/model_object.py` compares all of this section and the one before with the original's, on drawn models and on some of the player's: when the object is made, once its joints have moved, and that
nothing of the original's is left when it goes.

## What a creature needs beside its model

Three creatures looked wrong in the first pictures (MSR-96). None of it was the model's file or how it is read.

**Textures from other folders** (the Gamma's checker). Its electricity asks for `clipray` and `glow3`, which are not in its own `textures/` but in `system/fx/textures/`. The original finds them because the component that loads a creature's model
(`CModelUpdaterComponent`, 0x3AB2AC and 0x3A95E0) first pushes four folders (0x3A9434), and takes them away afterwards (0x3A9330):

1. `textures/` beside its first name;
2. `textures/` beside its second name;
3. `system/fx/textures/`;
4. `system/engine/models/textures/`.

The last one pushed is tried first, and the model's own folder is pushed after all of them (0x54F248). Without them the texture is `debug.bctex`, the checker.
Then the maker of the model (0x57CEA8) pushes the second name itself, file name and all, as if it were a folder. A path made with it leads nowhere.

Counted by name: of the 268 models whose own name is known, 49 (76 materials) have a texture that is in `system/fx/textures/` and not beside the model. 8 have one that is in none of these places: the four weapon tanks, the Arachnus ball,
a spawn point and two heads in cutscenes. They may get it from the second name's folder: not checked. Of the 3,817 others, 40 ask for one that is in the effects' folders and not in `maps/textures/`.
Effects push `system/fx/textures/` and `system/fx/textures/additional/` for themselves (0x17C6B0 and nine more like it).

**A constant color of the frame** (the black Zeta): [graphics.md](graphics.md), "The picture's colors".

**Light and the picture's color** (the Metroid's shell). The shell is a mesh of its own. `mp_transcubemtl00` takes its alpha from the first light color's alpha, which is what Fresnel's table gives (looked up by the normal and the eye:
0 where the shell faces the eye, more towards its rim), and at the end multiplies color and alpha by the red of the picture's color number 4. Before the game's first fade in that red is 0, and the shell can't be seen at all. After it the shell is there,
green at the rim and clear in the middle, even with no light in the world: the first light is always told, black, and the table works with it. A light adds its highlight and lights up the body. 25 materials have this shader, the shells of all the Metroids among them; 129 materials take the first light color's alpha.

**What a creature's code can change at play**, for the stories that port them:

- one of a material's own three colors: 0x1F73BC (object, material, which, color), through 0x5860A4 (by number), 0x586048 (by the material's name) and 0x585F64 (all of them). `CModelUpdaterComponent` (0x3A8B74), `CGammaAIComponent` (0x30FA4C,
  0x312074, 0x314EC8), `CBossAIComponent` (0x2E7284) and two script functions (0x236444, 0x24402C) use them. `CModelUpdaterComponent`'s is ported ([animation-trees.md](animation-trees.md), "What an action sets off"); of the others, when and with which values: not checked;
- which parts show: 0x3A82A4. At rest the file already hides some, like the Gamma's closed head and the Zeta's mouth target.

## What comes after

Traced only far enough to size it. The sizes are of original code that isn't ported, with what it calls four calls deep, so they
overlap and are rough.

| what | where | about |
|---|---|---|
| **Drawing it** | graphics.md, "The world's pass". 0x588ABC, 0x588E98, 0x585720 and 0x1B8E68 are the four that put a loaded thing in a scene's object at +0x44; the first and the last use the model's object | 12 KB, and 9 KB for lights |
