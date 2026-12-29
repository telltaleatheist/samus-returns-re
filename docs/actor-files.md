# The actor files

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Ours: `src/game/world/actor_class.h`, `actor_class_parts.h`,
`actor_actions.h` and `actor_classes.h`. Names are ours unless quoted. How a level uses these files: [level-loading.md](level-loading.md), section 2.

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
4. **The groups of actions** (+0x54), a count and that many.
5. **Sounds** (+0x20), when bytes are left: a count, and for each its file (`.wav`) and a byte that isn't kept.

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
| `CCharClassAnimationComponent` | a list of texts: the animations (`.bcskla`) that this file brings for another's actions, below | 0x40F260 |
| `CCharClassFXComponent` | a list: text, int, int (the kind of effect) | 0x39396C |
| `CCharClassCollisionComponent` | the shapes' file, two bytes | 0x411008 |
| `CCharClassSwarmControllerComponent` and the two that derive from it | three lists of texts | 0x441B5C |
| `CCharClassBillboardComponent` | text; a list of text, 3 ints, byte, 2 ints, float; text; a list of text, byte and a list of 3 ints | 0x4100B4 |
| `CCharClassGrabComponent` | a list of 3 texts, float, 4 bytes, and twice 8 floats and 2 bytes | 0x3B5FD4 |
| `CCharClassSceneModelAnimationComponent` | a list of a text and a list of two texts | 0x449040 |

## The actions

A **group** has a name, calls and **sets**. A set has a name ("FullBody", "Top" or "Bottom") and actions. All but two of the 400 files have one group (one has none, one has two), none has a call for a
group, and they have 289 sets with 2,584 actions. A group or a set that is named twice is read into the one that is there.

**An action** begins with 8 bytes: how many frames it is long (2 bytes), and how many it has of calls, more animations, events, and the three kinds of notes. Then (0x1E84B4, 0x1F8800):

| in the file | member | what it is |
|---|---|---|
| text | +0x20 | its name |
| text | +0x44 | its animation (`.bcskla`), kept under the name "Default" |
| text | +0x24 | empty, or another action of the same group; that it is the one that follows isn't checked |
| int | +0x1C | flags. 1 and 2 also set +0x04. With 0x40 another actor's file brings the animations, below; 34 actions have it, all of Samus |
| int | +0x08 | |
| 2 floats | +0x14, +0x18 | |
| calls | +0x2C | how many spans, the name of a function, and for each span its first and last frame and its arguments (0x1F7DB0). A call without a span, or with one as long as the action, is marked (+0x1C) |
| events | +0x98 | a frame, a number for what happens, a byte, and arguments (0x20291C). They are kept by frame, in the file's order within one |
| notes | +0xB0, +0xC8, +0xE0 | a number and arguments (0x203C4C). What the three kinds are for: not checked |
| more animations | +0x44 | a name, as "frontup" or "recoil", and the file. A name that is there already stays as it is |

The length is kept in frames and in seconds, at 30 frames a second. Arguments are [named values](named-values.md) everywhere.

**One file isn't read to its end:** `ridleystorm` has 24 bytes after its sounds, which the original doesn't look at either.

## The animations of the actions

Ours: `src/game/world/shared_animations.h`, and `Action` in `actor_actions.h`.

Usually an action's animations are loaded while the action is read, and are its own (0x209DBC, 0x212B64). One that can't be loaded is null.

**With flag 0x40 another file brings them.** How Samus moves in a Metroid's grip is only needed where that Metroid is, so Samus's file says what the animation is called, and the Metroid's file has it
loaded. 13 actor files, nearly all of them Metroids, bring 38 animations this way. The table at `*0x76F288` puts the two together:

- **An action asks** (0x20F20C): the table notes the actor, the set, the action, the animation's name in it, and its file. Nothing is loaded. The note goes when the action does (0x34EC50).
- **The animation part of the other file**, once it is read (table +0x18, 0x40F564), has each file of its list loaded (0x21DB78). Every note there is of that file gets the animation. When the part goes
  (0x40F5E4), it gives them back, and the last one out frees the animation (0x34EF24).
- **The action finds it** when it is asked (0x2184F0, 0x21AEE4). If the note has no animation, its file is loaded then.
- **A quirk:** a note that is made after its file was loaded never gets the animation, as only the first load hands it out, and each time it is asked for the file has one use more. Ours does the same.
  Whether it ever happens in play: not checked.

The original tells whether it was the last by the uses of the resource: two are the animation's own, so below three it goes.

## Parts whose class isn't ported

104 classes derive from `CCharClassComponent`, with 653 settings of their own, about 80 KB. Ported are fourteen of them and the plain one. For a part of another class, ours gets past the settings as the
original does, keeps their bytes as they are in the file (`UnportedPart`), and names the component in the log, once. Nothing is made up for them.

Of the 2,784 parts in the 400 files:

- **2,394 are read into their class:** 1,270 plain ones and 1,124 of the others.
- **390 are kept as bytes.** Their name, component, calls and numbers are read like any other's; their settings aren't understood yet.

As few components are ported, the class for the others comes from a list in `actor_class_parts.cpp`. A ported component is looked up as the original does it.

## Not ported yet

- What the numbers of events and notes mean. How an action plays, and what its flags do: [animation-trees.md](animation-trees.md).
- **What a part does once it is read** (table +0x18): ported is only the animation part's (above). The thinking part and others load their behavior trees (0x438520, 0x3922D0), the frozen part has
  its own (0x3D2DC8). For most it does nothing (0x35DF88).
- **The effects are only named.** 0x39396C goes on to load each by its kind; so do the billboard's and the scene model's readers with their animations.
- Making a thing from the object (0x1A8290).

## Tests

- `shared_animations`: drawn actions, notes, files that come and go, and parts that bring them, through the addresses under "The animations of the actions". Every note, animation and the uses of
  every resource are compared.
- `actor_files`: drawn cartridges with files in drawn folders, through 0x18451C. The files opened, their order, and everything read are compared. First each settings class that is ported comes by itself, with every field that a file can set, no two numbers alike. Damaged files are given to ours alone.
- `actor_files_real`: each of the cartridge's 400 files. Of the 495 parts above, the bytes ours keeps are compared with those the original goes through; that is no proof that their settings are
  understood.

The last two go through the whole file, and leave out the loading of animations and what is named under "Not ported yet".
