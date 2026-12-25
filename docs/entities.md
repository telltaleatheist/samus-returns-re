# Entities and their parts

Every creature, door, item and shot is an *entity* (class `CEntity`, 0x1C8 bytes, 0x1E9910). It does nothing by itself: what it does is in its *parts*,
each an object of a class derived from `CComponent` (0x30 bytes, 0x24982C). Its actor file ([actor-files.md](actor-files.md)) names the parts and what each is told.
Ours is `src/game/world/entity.h` and `component.h`. *Metroid: Samus Returns*, USA v0; addresses are in the decompressed `code.bin`.

## Making one

0x1A8290 takes a name, what was read from an actor file, and a byte of flags:

1. A new entity gets the name and two of the flags, one user more is counted for the file (0x1D64CC), and it takes the file's numbers (0x1D662C). For the bosses and the
   Metroids, by the file's name, how much Phase Drift slows them comes from the tunable `CTunableAbilityPhaseDisplacement` and not from the file.
2. **The parts**, in the file's order: the component's class is looked up by name, made, given its settings (table +0x14, 0x2499DC) and hung on the entity (0x1D6510). A name that
   is no class, or a class that is no component, is passed over.
3. **They are sorted** by the number that the file gives each, the greatest first (0x1D6808). Equal ones end up as the C++ library's sort leaves them ([lists.md](lists.md)).
4. Each is prepared (+0x1C), then each is started (+0x18): 0x1B9C68. The byte at 0x75AB38 is 1 while they are prepared; three other functions have its address (at 0x13779C, 0x2553C4 and
   0x59490C); not read.
5. **The calls** (0x1E9714), part by part in the file's order, but for those that the file says to pass over.
6. With a flag, `PreBeginPlay` for each part (+0x2C, 0x1B9AC0), the script last.
7. It is turned on (0x1B9B64), unless a flag says no, and put at 0, 0, 0.

| flag | |
|---|---|
| 0x02 | goes in the game object's list of entities at +0x214 (0x1A4C24) |
| 0x04 | step 6 is done |
| 0x08 | one that is ready in the store at `*0x76F270` is taken, if there is one |
| 0x10 | kept at +0x118; what it is for: not checked |
| 0x20 | kept at +0x120: it isn't in play until a group of the scenario turns it on, which is then at +0x60 |
| 0x40 | goes in the scenario (0x1D7F6C) |
| 0x80 | stays turned off |

**In play or not.** An entity that is turned on, but waits for its group, tells its parts nothing. A part is in effect when it is itself enabled (+0x18), its entity is turned on
(+0x1C4), and that entity is in play (0x5E3C98). Turning the entity, or enabling a part of one that is on and in play, calls +0x58 or +0x5C of the part.

## Calls by name

A call names a part and a function; without a part's name it goes to all of them. 0x1E9714 first looks for a function that the part's class registered
([reflection.md](reflection.md)), then calls the part's +0x6C. What `CComponent` knows there (0x249A14):

| name | |
|---|---|
| `SetParams`, `SetScenarioParams`, `SetAABBTriggerScenarioParams` | the part's +0x20, +0x24, +0x28 with the arguments |
| `PreBeginPlay`, `BeginPlay` | +0x2C, +0x30 |
| `SetEnabled` | a bool: turns the part on or off |
| `DrawDebug` | a bool, kept at +0x24. Asked rather than told, it writes it |
| `CharClass` | asked, it writes the name of the entity's actor file |
| `SetValue` | a field's name and its value |

**The registered letters aren't what a file gives.** `CreateCollider` is registered as `ssffff`, and all 55 calls of it in the cartridge's 400 files have five texts and four numbers or more.
Eight more functions have calls that don't fit. The function gets the arguments as bytes and reads them by itself, so ours have a second form for that (`Function::told`).

A call to all parts gives each what the one before left of the arguments, as nobody goes back to their start; the three for parameters and `DrawDebug` do. No shipped file has such a call.

## The parts at hand

From +0x128 on an entity keeps 37 pointers to its parts, so that nobody has to look for, say, its movement (0x1D6A00). Each is for a part of one name, and is set only when that part is of one
class or derived from it: the part `MOVEMENT` can be three of them at once, as a `CMovementComponent`, a `CPlayerMovement` and a `CSamusMovement`. The list is in `entity.cpp`. A later part of the same name
takes the pointer, or empties it.

## Components that aren't ported

They are empty parts (`UnportedComponent`): they take their settings and every call, and do nothing. The log names each kind once. None is of any class but `CComponent`, so an empty part is
never one of those at hand, and code for a ported component can't take it for one. The entity's number and order of parts are the original's all the same.

## `CComponent`'s table

At 0x6CBB28. Ours has those that ported code calls: +0x14 to +0x30, +0x58, +0x5C and +0x6C. The others:

| | |
|---|---|
| +0x34 | takes the order and the interval from the settings again (0x2498D0); +0x3C calls it |
| +0x54 | keeps the time given at +0x20 and clears +0x25 (0x2499C8) |
| +0x70 | given what the script's `SetVisible` was (0x5926A0); nothing in `CComponent` itself |
| +0x38, +0x40 to +0x50, +0x60 to +0x68, +0x74 | nothing in `CComponent`; what they are for: not checked |

## Not ported yet

- **Where it stands:** 0x1D73E0 and 0x1D7200, which tell the parts too. A new entity is at 0, 0, 0 without them; its parts aren't told.
- **Its name made one of its own** by a number after it (0x1E10B8), the lists it is in, and finding it by name.
- Flags 0x02, 0x08 and 0x40.
- **The sounds that the actor file lists**, which are loaded after the calls (0x1B1A7C).
- **What scripts see:** `CEntity` isn't in the class table. Its fields and functions need where it stands, the cameras and the game object's lists.
- Dropping an actor file that nobody uses anymore (0x184250).

## Tests

- `entities`: drawn actor files, through 0x18451C and 0x1A8290. Each component is a double on both sides: it has the class, the parent and the functions of the original's, says what it is
  asked, and does what `CComponent` does. Compared are what is asked of whom, in order and with the arguments; the parts, the pointers and the numbers; then the same as the entity
  and its parts are turned on and off, asked, and dropped. The same files are then made without the doubles: each part is an empty one.
- `entities_real`: the same with the cartridge's 400 files, 2,784 parts.

What the single components do, and their own fields, isn't in them.
