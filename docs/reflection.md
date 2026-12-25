# How the game registers its classes

The game names 859 of its classes at start-up and says, for most of them, how to create one and which fields it has.
`tools/reflection.py` reads all of it from your own `code.bin` (US v0) and writes four tables.

    pip install unicorn
    MSR_CODE_BIN=path/to/code.bin python3 tools/reflection.py
    python3 tools/reflection.py path/to/code.bin --show CEntity

It takes a few seconds. It refuses any file whose SHA-1 is not
`5ec9eb9b2c37b8a0ddfe89d80d0894a5bfdaa890`. The tables go to `analysis-output/reflection/`. They are derived from the
game, so they stay out of git. The exit status is 0 when everything was read, 1 when `problems.tsv` has rows (it has
25 today, all explained below), and 2 when the tool can't run.

## Before you port a class

1. **The constructor's values are not the starting values.** A create function runs the constructor, then calls
   vtable slot 3 (+0x0C), which writes every registered default over them, inherited fields included. Example: the
   constructor in 0x0040352C sets +0x30 to 0.25 (0x0040358C), and the default registered at 0x00403D60 makes it 0.2.
2. **43 classes replace slot 3**, and their version can set more after the defaults: 0x003FC940 applies the defaults,
   then stores 1 at +0x54, +0x5C and +0x8C. Read the function in `defaults_fn` whenever it is not 0x001337E8.
3. **A tunable's default may not be the value in play.** At boot 0x00133C60 gives every tunable its defaults, then
   overwrites them from `system/tunables/tunables.bmtun`, matching class name, field name and type. Two values in
   three differ. `tools/reflection.py` reads only `code.bin`; for the value in play use `tools/tunables.py` (below).
4. **No range is registered.** A field record has no room for one and no registrar takes one. Some descriptions give
   a range or list the choices in words; nothing seen here enforces it.
5. **A setter can do more than store.** The note column says so, and the setter's address is there to read.

## The class record

One static initializer per source file (table at 0x006FDF18, 1,204 entries) calls the registrar 0x005497AC, once per
class. It fills a static record and links it into the list at 0x007075D8:

| Offset | Content |
|---|---|
| +0x00 | name |
| +0x04 | parent class's record |
| +0x08 | create function, 0 for the 33 abstract classes |
| +0x0C | field function |
| +0x10 | field table, built at boot |
| +0x14 | table of functions callable by name, built at boot |
| +0x18 | next record |
| +0x1C | byte, cleared here; its use was not checked |

0x0011E3E0 walks the list at boot and calls 0x0013CACC on each record. That runs the class's own field function, then
each ancestor's, all into the one record's tables. So a class's table holds its inherited fields too, its own first.
No name is registered twice along any ancestry (the tool checks).

**From name to class:** it also puts each record in a table by its name's hash, with 1,000 buckets (0x1A5820). A class is found there by a text (0x1E15D8), a
name (0x1C5FB4) or a hash (0x275908): that is how a level's file or a script makes an object from a class's name. Ours is `class_table()` in
`src/game/reflection/class_table.h`, which holds the ported classes only.

**From object to class:** slot 2 of a reflected class's vtable (+0x08) returns the class's record. That is how the
tool finds vtables: it looks for the getter that returns each record, then for the vtable naming that getter. No code
is run for this. The vtable a created object ends up with is only the cross-check.

## Registering a class

Ours are written by hand, when the class is ported: `src/game/reflection/declare.h`, with
`src/game/behavior/target_distance_condition.cpp` as the example and `src/game/tunables/enemy_shield.cpp` for a tunable.

- **The namespace** is `msr::game`. Only `base`, `math` and `reflection` are in `msr` itself.
- **In the header:** `static CClass s_class;   // @ 0x...` (the record), `static void declare(Declare<CThing>& d);` and
  `get_class()`, with the vtable's address above the class and each member's offset beside it. The offset is written
  there and nowhere else: a registration names the member.
- **In the source:** `constinit CClass CThing::s_class = a_class<CThing, CParent>("CThing");` (`an_abstract_class`
  without a create function, `a_tunable` for a tunable) and `declare`, one line a field, names as the original gives them.

| Line | For |
|---|---|
| `d.field<&C::member>("m_fName", 1.0f)` | kinds 1 and 5; the member's type decides which, and the letter |
| `d.property<&C::member>("fName", 1.0f)` | kind 2, when the getter and setter only load and store |
| `d.property<&C::get, &C::set>("fName", 1.0f)` | kind 2, and kind 3 when the getter returns a `Vector3` itself |
| `d.read_only<&C::get>("fName")` | kind 4 |
| `d.choice<&C::member, kNames>("m_eName", "NAME")` | an enum by name, with what an unknown name stores |
| `d.function<&C::call>("Name")` | a function; its letters come from its arguments |

- **A whole family of alike classes** can share a base class of ours that the original doesn't have: `MetroidFactors` in
  `src/game/tunables/metroid_tunables.h`.
- **In the list:** `src/game/reflection/classes.cpp`, in the order of the original's source files. It is one list by hand
  so that no linker can leave a class out or change the order.
- **A member's initializer is what the constructor writes; the default is what the registration passes.** Write an
  initializer only where the constructor stores that value.

The compiler refuses a default of another type, a parent that isn't a base, a class without its own `get_class` and the
names of another enum. The test `registrations` compares the rest with the original's registrations, run from `code.bin`:
parent, record, vtable, size, each field's name, order, kind, type, default and offset, the number each enum name stores,
functions, and a tunable's path and object. It fails when a class in `src/` isn't in the list or is out of order, and says
where a constructor leaves something other than the default. By hand, `--missing` names the classes nobody ported, and
what each one's create function holds that is work for that class (`create_kind` and `work` below):

    MSR_PROGRAM=build/registrations_probe python3 tests/reflection/registrations.py --missing

## Fields

A field function calls one registrar per field: r0 the record, r1 the name, r2 a description, r3 an offset or a
function. All 17 registrars go through 0x005490A8, which drops a leading `m_` from the name. The description is never
stored, so our registrations leave it out. The field record is 0x24 bytes:

| Offset | Content |
|---|---|
| +0x00 | kind, 1 to 5 |
| +0x04 | name as a string id, without `m_` |
| +0x08 | offset in the object (kinds 1 and 5) |
| +0x0C | type letter: `f` float, `i` int, `b` bool, `s` string, `v` three floats |
| +0x10 | setter |
| +0x14 | getter |
| +0x18 | default, up to 12 bytes |

| Kind | In the table | How it is reached | Fields |
|---|---|---|---:|
| 1 | member | directly at the offset | 1,904 |
| 2 | property | getter and setter | 415 |
| 3 | property-ref | getter and setter, `v` only; the getter returns the three floats, where kind 2's returns their address (0x005E3F28, 0x005E7214) | 5 |
| 4 | read-only | getter; the default writer skips it | 21 |
| 5 | string-id | a string id at the offset, through 0x00432474 and 0x0043248C | 284 |

| Type | Kind 1 | Kind 2 | Kind 3 | Kind 4 | Kind 5 |
|---|---|---|---|---|---|
| `f` | 0x00549410 | 0x005492FC | | 0x005491A4 | |
| `i` | 0x00549444 | 0x00549338 | | 0x005491D0 | |
| `b` | 0x005493E4 | 0x005492C0 | | 0x00549178 | |
| `s` | 0x005493B0 | 0x00549284 | | 0x0054914C | 0x00549478 |
| `v` | 0x00549374 | 0x00549240 | 0x005491FC | 0x00549120 | |

**A name registered twice.** Fields are always added at the end (0x005494C4) and the search takes the first match
(0x006B5450), so a class's own would win over an ancestor's. No field name repeats along any line of descent. Functions
differ: 0x00548D90 looks for the name first and leaves the table alone when it is there. One name repeats:
`SetDefaultLoop`, in CGlowflyAnimationComponent and in its ancestor CAnimationComponent, and the first is the one called.

**An enum property** takes a name and holds a number. There are 39, each with its own setter. A name it doesn't know
stores a fixed number in 35 of them (0 in most) and leaves the old one in 4. Null crashes 21, leaves the old number in 17
and stores 0 in one, CFollowPathAction `m_ePathType` (0x005E45D0). 38 setters were run with both; that one was read.

0x001590B0 writes a field's default into an object. 0x0059F2D0 reads a field through its record. 0x001337E8 is the
usual slot 3: it calls the writer for every entry of the class's table.

A kind 1 `s` is a string object, not a pointer. A string id is a pointer to a shared pool entry (the text's address
at +0, a reference count at +0x14), made by 0x001B2D94 and released by 0x001B3180.

**Tunables** are the 67 classes whose parent is CTunable. Their create function returns null. Each has one static
object. The field function adds that object and a `GROUP|Name` path to the list at 0x0076F244, once only. Their size
is not registered.

**Defaults are read as they stand after the static initializers**, as at boot. This matters where a field function
loads a default from a variable instead of a constant, as 0x0059B11C does.

**Functions callable by name:** 54 classes register 144, through 0x00548D90 and 0x0059F270. The record is 0x10 bytes:
a pointer to member function (+0x00, +0x04), the name's string id (+0x08) and a string of type letters (+0x0C). Bit 0
of the pointer's second word marks a virtual function, and the first word is then a vtable offset. What the letters'
order means was not checked. An actor file's calls don't always have the arguments that the letters say ([entities.md](entities.md)).

## Tunables: the value in play

`tools/tunables.py` sets each tunable's default against the value in your own dump's file:

    python3 tools/tunables.py "path/to/your dump.3ds" path/to/code.bin
    python3 tools/tunables.py "path/to/your dump.3ds" path/to/code.bin --show LifeQueen

It needs Unicorn, as `reflection.py` does. The list goes to `analysis-output/reflection/tunables.tsv` and stays out of
git. `result` says `same`, `rounded` (the default, written with six digits), `changed`, `not in the file`, or why the
game doesn't take a value. The exit status is 1 when there are such values (17 today, below), 2 when the tool can't run.

**What 0x00133C60 does**, once, at boot (called at 0x0010D75C):

1. For every tunable in the list, sets the count at +0x34 to 0, writes every default (0x001590B0) and sets the byte at
   +0x08.
2. Opens `system/tunables/tunables.bmtun` by name. It ships inside one pack.
3. Skips 8 bytes, the magic `MTUN` and the version, without looking at them. Then, all little-endian:

        int32 class count
          text path, int32 value count
            text field, char type, value

   A text ends with a zero. A value is 4 bytes for `i` and `f`, 12 for `v`, 1 for `b`, a text for `s`.
4. Stores each value that matches and adds one to the count at +0x34.

**What matches:**

- **The class by its whole path**, `GROUP|Name`, case included (0x00148994). Some paths have no group. The first in the
  list wins.
- **The field by its name's string id**, so without `m_`: the registrar drops that, the loader doesn't. All shipped
  names are already without it.
- **The type letter must be the same.** Nothing is converted.
- A property goes through its setter (0x00159554 and its neighbors). A read-only field would be ignored.
- A value given twice is stored twice, so the last one stays. The file has none.

**Traps in the original, for whoever ports it:**

- **A field name nobody registered isn't refused cleanly.** The search ends at the entry one past the table's last, and
  the code reads the type letter there. A finished table is trimmed to its size (0x0013CB9C), so what it finds is
  whatever follows in the heap. If that byte happened to match, the value would be stored through it. The shipped file
  has 17 such values, all in `Sound|Reverb`. **The original stores none of them** (below).
- An unknown type letter reads no value, and the rest of the file is then read out of step. None is shipped.
- A cut-off file isn't noticed. The reads stop at the end (0x00191854), and what they should have filled keeps its old
  bytes.

**Ours** is `src/game/tunables/balance_file.cpp`. It reads the whole file before it stores anything, and refuses a damaged one
(docs/fixes.md). The test `shipped_values` compares every tunable after loading your own file with the tool's list.

**In the original, right after the load** (the emulator, stopped at 0x0010D760, 2026-12-24): the counts at +0x34 are those the
tool expects for every tunable, 1,359 in all, and 0 for the reverb. All 1,343 numbers in the objects are the tool's; the 30
texts weren't compared. The byte after the reverb's table, which decides, was 0x10, no type letter.

**What the shipped file holds** (the tool's counts): 1,376 values for 64 classes. The 65 tunable classes that have
fields register 1,373: 458 ship as their default, 3 are only rounded, 898 are changed and 14 aren't in the file, so
their default is the value in play. Of those 14, 11 are the reverb's: the file still has the settings of another reverb,
the 17 above, and none of the 3DS one's. Two tunable classes have no fields.

**Checked by hand**, in the file's bytes and in the code that registers the default: one value of each of four types
(CTunableCharClassAIComponent `fLifeQueen`, CTunableMinimapScenario `iScanningPulseRadiusInTiles`,
CTunableCharClassQueenAIComponent `bLifeFeedbackByStages`, CTunableEnemyShield `sFunction`). For a `v`, CTunableAim
`vLaserUnlockedColor0`, only the file's side was. All agree with the list. The tool also refuses a file that is cut
off, has bytes left over or has an unknown type. Not checked: that the game uses each value it loads.

## The tables

- **classes.tsv**: `record`, `vtable`, `create`, `fields_fn` and `init` are the addresses above. `defaults_fn` is
  slot 3, `file` the source file's place in link order, `instance` and `tunable_path` a tunable's static object and
  path. `create_kind`, `constructor`, `base_constructor` and `work` are explained in the next section.
- **fields.tsv**: each class's own fields; `--show` adds the inherited ones. `default_bits` is the exact value: raw
  bits for numbers, the text's address for strings. `values` lists the names a string property accepts and the number
  each is held as. `offset` is empty when there isn't one offset to give.
- **functions.tsv**: `function` is an address; for a virtual one `offset` is its place in the vtable instead.
- **problems.tsv**: everything the tool could not read. Look here before trusting an empty cell.

A property's offset is not guessed from its getter's code. The tool runs the getter on a blank object, puts a known
value where the getter read, and accepts the offset only if the result follows. The names of an enum are found by
giving the setter each text in its code; a name counts only if the getter then returns it.

## What the create functions do

Of the 859 classes, 759 have a create function that makes an object, 67 have one that returns null, and 33 have none.

The common shape is: allocate the size (0x0019E928), construct, call slot 3, return the object. Where the constructor
lives varies, and that decides what has to be read by hand:

| `create_kind` | Classes | What it means |
|---|---:|---|
| `calls constructor` | 123 | the constructor is its own function, in `constructor`; the create function holds nothing else |
| `vtable only` | 142 | the constructor was inlined, and only calls the base constructor and sets the vtable |
| `constructor inlined` | 494 | a real constructor is inside the create function and must be ported from there |
| `returns null` | 67 | a tunable |
| (empty) | 33 | abstract, no create function |

`work` counts what the create function's own instructions do: places stored to in the object, and calls on the object
itself (often a clear, 0x002FFF94), on parts of it, and on anything else. The vtable stores, the constructor calls,
the allocation and slot 3 are left out. `(incomplete)` marks a function whose run stopped early, so its counts are
minimums; it applies to 6 classes. An empty base constructor can also mean the base was inlined.

The counts come from running each function once with the game's globals empty. A branch that needs the running game is
not counted.

A constructor can hold other reflected objects and apply their defaults itself: 0x003F25FC calls 0x001337E8 on each
part as it builds it.

## What could not be read

- **3 classes have no vtable of their own:** CGotoAction, IDataSet and CItemRenderer. The function that would return
  their record is named by no vtable, so nothing in the game is exactly one of these.
- **6 create functions don't finish**, because their constructor needs the running game: CAbilityScanningPulse,
  CPhaseDisplacementComponent, COmegaAIComponent, CQueenPlasmaArcComponent, CLowerScreenMenu and CMetroidRadar. Their
  size, vtable and fields are still right; only the constructor's work is cut short.
- **19 properties have no single offset.** Read the getter:

| Field | What the getter does |
|---|---|
| CEntity `vPos` | gathers +0x70, +0x80 and +0x90 |
| CEntity `vAng` | returns +0xA4 to +0xAC, recomputed first when bit 0 of +0xBC is clear |
| CEntity `bIsInFrustum` | computes it (0x001BE710) |
| CComponent `bEnabled` | +0x18, and also conditions on the entity at +0x08; the setter writes +0x18 |
| CCameraComponent `vCurrentPos`, `vCurrentDir` | +0x34 and +0x40 of an object reached through +0x44 |
| CGrapplePointComponent `m_eType` | +0x30 of the object at +0x28, as a name |
| CPlayerInfo `sInputPreset` | the text at +0x04 of the object at +0x20 |
| CSpawnPointComponent `sSpawnGroup` | a string id reached through +0x38 |
| CGrabComponent `bIsInGrab` | whether +0x38 leads to an object, else a test on +0x3C |
| CMovementComponent `bIsFlying` | asks another component of the entity at +0x08 |
| CAIComponent `bPlaceholder` | +0x2D, unless a class test at 0x001EB828 says no |
| CMorphBallMovement `bIsInQueenInsideMode` | whether +0x4A8 leads to an object |
| CMetroidDNAUsableComponent `bCanProceedWithUse`, `bShouldHintUseDNA` | call vtable +0x90 and +0xC8 |
| CSamusMovement and CMorphBallMovement `bIsSamus`, `bIsMorphBall` | constants, true or false by class |

## How far to trust it

- **Nothing was skipped.** Every call to a registrar in the text (859 classes, 2,629 fields, 144 functions) is found
  by a scan, and the tool reports any that did not run exactly once. All did.
- **Vtables:** for every object the tool could build, the vtable found through slot 2 is the one the object has.
- **Offsets:** 621 accessors that are a plain load or store were also decoded from their instructions alone. None
  disagreed with the table.
- **An earlier extraction**, by running the same code another way, agrees on every parent, size and function. It had
  two vtables wrong: CCharClassShipRechargeComponent (0x006DEB7C is right; it had the parent's) and CGotoAction (it
  has none).
- **Read by hand** against the disassembly, create function and fields: CTargetDistanceCondition,
  CCharClassShipRechargeComponent, CPhaseDisplacementComponent, CSkeletalMultiAnimation, CEnergyWaveQueenMovement
  (the deepest, 8 levels) and CTunableMusicVolume in full; CCharClassQueenAIComponent, CCharClassEnemyMovement,
  CEntity and Reverb for the create function and first fields; and CGotoAction's registration. They agree with the
  table.

Not checked: the fields nobody read by hand beyond the tests above, and what the game does with these tables after
boot apart from the functions named here.
