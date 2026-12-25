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

Version 0x60001 in every file. At +0x08 whether it goes round, +0x0C its length in frames, +0x10 how many joints, and from +0x14 on 0x28 bytes for
each: the hash of the joint's name and nine offsets, for place, angles and scale along three axes. Each leads to a track: how many keys,
the number 2, then the keys of 16 bytes (a frame, a value and two more numbers, the slopes by their look), or with no keys one value at +0x08.
A track that isn't there is the constant 0, or 1 for a scale (0x7C7E6C, 0x7C7E78, 0x7C7E84).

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

- **A material's settings** (+0x08 to +0x93, +0xAC to +0xFF) and a texture's (14 words) are kept as words. What each does shows where a material is
  made for play (0x57A890).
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

`tests/graphics/model_object.py` compares all of it with the original's, on drawn models and on some of the player's, when they are made and once the joints have moved.

## What comes after

Traced only far enough to size it. The sizes are of original code that isn't ported, with what it calls four calls deep, so they
overlap and are rough.

| what | where | about |
|---|---|---|
| **The rest of the model as an object at play**: its materials and nodes, and the object itself (its joints and meshes are done) | 0x1D3C08 makes it (1,008 bytes), 0x553F9C fills it from a resource of type 0, by way of 0x553400 (2,716). Its parts: materials 0x57A890 and 0x57A83C, materials' animations 0x552534 and 0x5521F4. Gone: 0x556D48 | 8 KB |
| **A model in the scene** | 0x1B8E68 gives a scene's object its model: the size of the sphere around it, and the animation of the same name if there is one. Called from 0x1992F4, 0x57E26C, 0x57FA68 | 9.2 KB, with the first row's 1 KB |
| **An animation as an object at play** | 0x1B51E0 makes it, 0x5520F8 fills it from a resource of type 2, 0x1F82F4 gives it to a player (+0x44, its speed at +0x4C, its length in seconds at +0x50) | 0.6 KB |
| **The joints moved** | 0x58E8C8 (vtable 0x6E8B50) works out all joints for one frame; 0x58F0D8 goes through the animation's tracks and 0x21BDAC sets one joint's matrix from them; 0x58E220 mixes two animations | 5.8 KB |
| **A material that moves** | 0x552128 and 0x552468 set colors and a texture's place from curves (0x1DCD5C, a value between two keys) | 0.8 KB |
| **Drawing it** | not traced. 0x588ABC, 0x588E98, 0x585720 and 0x1B8E68 are the four that put a loaded thing in a scene's object at +0x44; the first and the last use the model's object | |
