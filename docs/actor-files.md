# The actor files

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Ours: `src/game/world/actor_class.h`, `actor_class_parts.h` and
`actor_classes.h`. Names are ours unless quoted. How a level uses these files: [level-loading.md](level-loading.md), section 2.

An actor file (`.bmsad`) describes one kind of thing: a creature, a door, an item, Samus. It says which **parts** the thing is made of and what each part is told. The game reads it
into an object of its class `CCharClass` and makes every such thing from that object. The cartridge has 400 different ones.

## Finding and keeping them (0x18451C)

- The table at `*0x76F260` keeps each by its name. A use counts one user more (+0x50).
- One that isn't there is looked for in eight folders under `actors/`: weapons, characters, props, logic, items, spawnpoints, events, swarms, as `<folder>/<name>/charclasses/<name>.bmsad`. The game
  asks whether the file is there in the first seven. If in none, it tries the eighth without asking (0x1A7B38).
- A file names others that it needs, and these are read right after it (0x1A3A38). The new one is put into the table only then, so two files that need each other would go round forever.
  63 of the cartridge's files need others, and none in a circle.
- The table has room for 256 ([fixes.md](fixes.md)).

## The file (0x1C471C)

8 bytes that nothing looks at (`MSAD` and a version), then the parts below in this order. Counts have 4 bytes; a text ends with a 0 and has at most 255 characters.

1. **The thing itself:** its name; its model's; numbers that go to +0xE4 to +0x116 (+0xF4 is its size; the others go to the entity, 0x1D662C, and what they do there isn't checked); a text that is
   compared with "Enemies" (+0x118); one more byte (+0x11C).
2. **Two lists of names:** the actor files it needs (+0x84), and one that is empty in all 400 (+0x9C).
3. **The parts**, a count and that many.
4. **The groups of actions**, a count and that many. *Not ported.*
5. **Sounds**, when bytes are left: a count, and a name and a byte for each. *Not ported.*

**A part:**

| in the file | member | what it is |
|---|---|---|
| text | +0x08 | its name |
| text | +0x0C | the class of the component that is made from it |
| int | +0x14 | |
| float | +0x10 | how often: kept as 1 divided by it, but 0 and -1 stay (0x1E20A0) |
| list | +0x18 | its calls (0x1F3A84): the name of a function of the component; two bytes, of which the second says that the maker of the thing passes over it (0x1A8290); the arguments, as [named values](named-values.md) |
| list | | its settings (table +0x14, 0x35DBAC): a name, a word for the kind (float, int, bool, vec3, string) and the value. One that the class doesn't have is passed over; so is one of an unknown kind, without reading a value |
| | | what some classes read besides, below |

**The class of a part's settings** is found by the component's name: `CModelUpdaterComponent` has `CCharClassModelUpdaterComponent`. A component without one of its own takes that of the class it derives
from, and so on up; the last is `CCharClassComponent`, which has no settings.

**What seven classes read after the settings:**

| class | in the file | where |
|---|---|---|
| `CCharClassAnimationComponent` | a list of texts: trees | 0x40F260 |
| `CCharClassFXComponent` | a list: text, int, int (the kind of effect) | 0x39396C |
| `CCharClassCollisionComponent` | the shapes' file, two bytes | 0x411008 |
| `CCharClassSwarmControllerComponent` and the two that derive from it | three lists of texts | 0x441B5C |
| `CCharClassBillboardComponent` | text; a list of text, 3 ints, byte, 2 ints, float; text; a list of text, byte and a list of 3 ints | 0x4100B4 |
| `CCharClassGrabComponent` | a list of 3 texts, float, 4 bytes, and twice 8 floats and 2 bytes | 0x3B5FD4 |
| `CCharClassSceneModelAnimationComponent` | a list of a text and a list of two texts | 0x449040 |

## Parts whose class isn't ported

104 classes derive from `CCharClassComponent`, with 653 settings of their own, about 80 KB. Ported are five of them and the plain one. For a part of another class, ours gets past the settings as the
original does, keeps their bytes as they are in the file (`UnportedPart`), and names the component in the log, once. Nothing is made up for them.

Of the 2,784 parts in the 400 files:

- **2,285 are read into their class:** 1,270 plain ones and 1,015 of the five classes.
- **499 are kept as bytes.** Their name, component, calls and numbers are read like any other's; their settings aren't understood yet.

As few components are ported, the class for the others comes from a list in `actor_class_parts.cpp`. A ported component is looked up as the original does it.

## Not ported yet

- The groups, the actions and the sounds: points 4 and 5 above.
- **What a part does once it is read** (table +0x18): the animation part has its trees loaded (0x40F564), the thinking part and others load their behavior trees (0x438520, 0x3922D0), the frozen part has
  its own (0x3D2DC8). For most it does nothing (0x35DF88).
- **The effects are only named.** 0x39396C goes on to load each by its kind; so do the billboard's and the scene model's readers with their animations.
- Making a thing from the object (0x1A8290).

## Tests

- `actor_files`: drawn cartridges with files in drawn folders, through 0x18451C. The files opened, their order, and everything read are compared; damaged files are given to ours alone.
- `actor_files_real`: each of the cartridge's 400 files. Of the 499 parts above, the bytes ours keeps are compared with those the original goes through; that is no proof that their settings are
  understood.

In both the original stops before the groups, and the loading named under "Not ported yet" is left out.
