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
than once: a node has many a "Bone". What they do is not ported yet.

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

"Ported" is here: made, and put in its place in the tree. What each does in a step is the next piece of work.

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
| `CNodeFilterNode` | two halves (0x2DC8E8), of which each poses in turn (0x58E80C; ours isn't compared yet) |

A class that isn't ported, or is no node, is left out with what hangs on it, and named in the log once ([fixes.md](fixes.md)).

## Not ported yet

- The step of the nodes and controls, and the pose that comes of it. The arguments are read but not used.
- The animation part of a creature (0x352508), which has the tree and tells it what to play, and its call "LoadAnimTree".

## Tests

- `animation_trees`: drawn trees of every ported class, in cartridges with files of one name and files that are missing, through 0x1C69A4. The file as read, each node, control and part of the player
  with its numbers, what hangs on what and the names are compared. Damaged files are given to ours alone.
- `animation_trees_real`: every tree of the player's copy.
