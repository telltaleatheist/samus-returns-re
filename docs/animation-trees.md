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

## Not ported yet

- **An action's clock** (0x2D0764, 0x2D0620, backward 0x2D0560), its events, and whether it moves the whole creature (0x5E12A4, 0x2A3818). A node of ours never has an action, for which the original does
  just what ours does.
- **Which of its animations Samus takes** by where Samus aims and whether the gun fires (0x3BA7A8). Ours takes "Default", as the original does for someone without a gun or for an action with one animation; and it
  isn't chosen again while the action goes on (0x3BBDAC).
- **The tree's list at +0x54**, which a step empties: each of its rows asks the animation part for the action that follows (0x351244). Nothing ported fills it.
- **Asking for an action by its name** (0x2A398C, 0x1E1FF8), and the animation part of a creature (0x352508), which has the tree and tells it what to play, with its call "LoadAnimTree".

## Tests

- `animation_trees`: drawn trees of every ported class, in cartridges with files of one name and files that are missing, through 0x1C69A4. The file as read, each node, control and part of the player
  with its numbers, what hangs on what and the names are compared. Damaged files are given to ours alone.
- `animation_trees_real`: every tree of the player's copy.
- `tree_steps`: a drawn tree with all of the arguments on a drawn model, for 24 steps: animations that pass over into others, controls that come in, bend and go out, a half that loses its share. After each
  step every node, control and joint is compared bit by bit.
- `tree_steps_real`: the same with each of the 6 trees and real animations, on the model with most of the joints that the tree names. The model isn't always that of a creature that uses the tree: which one does isn't
  looked up. Samus's tree has all 9 of its joints there, with different animations for the legs and the rest.
