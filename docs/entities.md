# Entities and their parts

Every creature, door and item is an *entity* (class `CEntity`, 0x1C8 bytes, 0x1E9910). It does nothing by itself: what it does is in its *parts*,
each an object of a class derived from `CComponent` (0x30 bytes, 0x24982C). Its actor file ([actor-files.md](actor-files.md)) names the parts and what each is told.
Ours is `src/game/world/entity.h`, `component.h` `entity_lists.h` for the lists and the step, and `scenario_entities.h`. *Metroid: Samus Returns*, USA v0; addresses are in the decompressed `code.bin`.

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
| 0x02 | goes in the game object's lists, before it gets its parts (0x1A4C24) |
| 0x04 | step 6 is done |
| 0x08 | of an actor file that is [stored](#the-store) one is taken from there. When all are in use, none is made |
| 0x10 | kept at +0x118; what it is for: not checked |
| 0x20 | kept at +0x120: it isn't in play until a group of the scenario turns it on, which is then at +0x60 |
| 0x40 | goes in the scenario (0x1D7F6C) |
| 0x80 | stays turned off |

**In play or not.** An entity that is turned on, but waits for its group, tells its parts nothing. A part is in effect when it is itself enabled (+0x18), its entity is turned on
(+0x1C4), and that entity is in play (0x5E3C98). Turning the entity, or enabling a part of one that is on and in play, calls +0x58 or +0x5C of the part.

## Where it stands

`put_at` (0x1D73E0) and `face` (0x1D7200) change it at once, whatever the difference. A new entity is put at 0, 0, 0 and faces 0, 0, 0 as its last step, so its parts are told that too.
`put_at` can be asked to let the movement part correct the place first (its table's +0x9C); what it chooses by: not checked. If only the matrix was known, `face` takes the scale from it
before the matrix is dropped (0x1ECA0C).

The original then writes into the parts at hand from outside, in this order. Ours tells each part (`placed`, `turned`), and what it does then belongs to that part when it is ported:

| part | placed | turned |
|---|---|---|
| movement (ported) | its table's +0xB0 is called | the angles at +0x74; at +0x48 the way it faces: 1, 0, 0 when the angle around y is above 0, else -1, 0, 0 |
| AI's navigation | | gets an event of kind 5 with the same 1 or -1 (0x1E2360) |
| interpolation | the place at +0x30 | the angles at +0x3C |
| the player's interpolation | | the angles at +0x3C |
| model updater | its object at +0x30 is moved (0x1733B0) | and turned (0x173384) |
| collision (ported) | 0x14B368, with 1 | |
| animation | | 0 at +0xAC, then 0x163DE0 |

When it is the player who is placed, the creatures that may attack choose anew (0x15CF18; [attacks.md](attacks.md), "Taking turns").

## The lists

The game object holds them; ours are `EntityLists`, its `m_entities`, which it only points to: a test of the game object needs no entities then.

| offset | what |
|---|---|
| +0x018 | those that take steps, each with the name it had when it was added |
| +0x034 | who steps the enemies: a list of them at +0x3C, four more at +0x58. They are in the one above too, but their +0xE9 keeps them out of its step |
| +0x0D4 | those whose actor file says so (its +0xE4): never stepped, but for one step of 0 seconds for the model part when they come |
| +0x0F0, +0x0F4, +0x0F8 | the first, the second and the third player, as handles ([The players](#the-players)) |
| +0x0FC | the one that plays now, as a handle |
| +0x194 | those to be deleted (0x18002C) |
| +0x1D4 | those that leave, as handles |
| +0x214 | those that come. This and the one at +0x194 have room for 512 (0x10E024, 0x10E114), which ours don't count: a level has 453 at most |
| +0x318 | the scenario, which has lists of its own (below) |
| +0x410 | the entity with a camera, as a handle. When it is null, 0x144CE8 looks in the first list, then among those that come, and takes the last that has a camera part |

**Once a step** (0x116338) the scenario's own lists are settled, those to be deleted are (0x14428C), those that leave are taken out (0x12F50C), and those that come are put in (0x1300D4), where each new one's parts are told `BeginPlay`. So an entity is in play from the next step on.
In a table the last one takes the place of the one taken out, and with it its turn in the step.

**A name of its own** (0x1E10B8). While something has the name, it is cut at its last `_` and gets the next number: a second `door` becomes `door_1`, and a second `door_left` becomes `door_1` too.

**Found by name** (0x1C5E0C): among the first and the third list, unless one of that name leaves. Flag 0x04 looks among those that come too, 0x08 finds those that leave too, 0x02 looks among the scenario's actors when nothing else is found (0x1BB540).
The scripts' functions and the menus look with 0x06, which they all read from one place (0x705100, `kAsScripts`). So a script that runs while the level loads finds actors that aren't in play yet. The file has 0 there: the game writes the 6 as it
starts (seen in the emulator; what writes it: not found).
A table is searched by the name an entity came with, so one that a script renamed is found by its old name, and isn't taken out when it leaves. Whether a script of the game renames one: not checked. When such a one is deleted, the original keeps pointing
at it; ours takes it out (fixes.md).

A handle is null once its entity is gone (+0x124, 0x1EEBD4): `src/game/base/handle.h`, which colliders use too.

**Deleted** (0x18002C): it is marked (+0x40) and listed, and stays where it is until the lists are settled. Nobody steps it anymore; the step that it is in goes on.

## The players

Three entities are the player: Samus, the ball, and one that the game calls `samuszero`. `src/game/world/players.h`. All three are made each time a player is made (0x130444):

| | Actor file | Name | |
|---|---|---|---|
| first | `samus` | `Samus` | 23 parts. She plays |
| second | `morphball` | `morphball` | 9 parts. Turned to the right, and off |
| third | `samuszerolow` | `samuszero` | 5 parts. Off. On only in the end after Samus's death, in her place (0x24FD90, [checkpoints.md](checkpoints.md)) |

Each comes from its own file with the flags 0x2E: listed, told `BeginPlay`, waiting for a group, and out of the [store](#the-store), where none of the three is. 0x62D000 sets that number as the program starts (0x706AF4); in the file it is 0.
So none is in play before the level has them (0x1D7F6C). Samus and the ball step with the enemies (+0xE9), which keeps them out of the list's step.

**In order:**

1. The difficulty is read from what the game keeps: `SETTINGS`, `Difficulty`. 2 is Fusion Mode, 1 is hard (+0x1859, +0x185B); two bytes next to them force it (+0x185A, +0x185C).
2. The three before are deleted, and their files let go (0x130668). A file that is gone lets go those that it needs (0x24932C).
3. The packs: the suits' four for Fusion Mode or for the others (0x143EB8), and one that is there only while the three are made, `samus_discardables` (0x12F7F4). The pack `samus` stays from the program's start.
4. Samus is made and plays (0x14469C, 0x1E1470), then the ball (0x1449EC) and the third (0x144154).
5. The scripts are told (`OnNewPlayerCreated`), and the player is set back (0x144938): each part of the one who plays, then of the other of the first two.

**Who plays** (0x1E1470). The parts of the one before are told that it ends. Eleven parts then go over to the next one: `DAMAGE`, `INVENTORY`, `INPUT`, `FACTION`, `CALLBACKS`, `LIFE`, `SPECIALENERGY`, `ABILITY`, `FLEECHSWARMEFFECTS`, `AUDIO`
and `PHASEDISPLACEMENT` (0x705314). So there is one life and one inventory, whoever plays. Both sort their parts, all of the next one's are prepared again, and each is told that it begins. By default that sets back its order and interval
(0x2498D0); a movement also stops (0x3445B8).

**When a level is read,** the parts of the one who plays are told (0x156BB8): the input part goes off and on (0x17F580), the movement is turned on and stops (0x2DD950). **When everything is unloaded** (0x10D144) the three and their packs go.

## The step

0x26DBD4, once per step of the game: in INGAME unless it is paused, and in MAINMENU, but in neither while a cutscene plays (a third caller, 0x26DAA8: not read). An entity takes steps when it isn't to be deleted, and is on and in play, or has a time
to live (+0xF4 of 0 or more). In this order:

1. The player. The byte +0x1858 of the game object is 1 meanwhile.
2. The entity with the camera.
3. Without a player that is all, but in the main menu.
4. The list at +0x18, in its order, without those that have +0xE9 set: the enemies, and Samus and the ball, who had their step. Nothing leaves out the camera's entity here.
5. The enemies (0x3D7A0C).

The lists change only between steps: one that a part adds, takes out or deletes in the middle of a step is added or gone when the lists are settled. But a deleted one, one turned off
or one taken out of its group is passed over from then on, so whether it still steps this time depends on the order.

Phase Drift slows all but the player and the camera's: their time goes by the entity's own factor (+0x11C) or, when that is below 0, by the one at 0x70EBF8 (0x5E315C). While that is 1, time is as it was.

**One entity** (0x19B850): its time to live runs down, and at the end it is deleted. The steps since it was last in view are counted (+0x1C0). One that sleeps (+0x1C5) does nothing until it is in view.
Then its parts, in their order, those that are enabled. A part with an interval (+0x10) gets a step once that has passed, as long as the whole intervals in it; one with an interval below 0 gets none.

**The enemies.** Those in view step each time. One that has been out of view for more than 5 steps goes to the smallest of four groups. Each step one group has its turn, and its enemies step by all the time
that passed since their last (+0xEC), at most 4/30 of a second; the rest wait. One that comes in view is back among the others at once. So an enemy out of view steps once in four. A moto that turns round there does so in a few jumps.
+0x1C7 keeps one out of the groups. The numbers 4 and 1/30: 0x10DF68, 0x125844, 0x1408F0.

## The scenario's

The scenario object (`*(game object + 0x318)`) is in [scenario.md](scenario.md); what it has of entities is its base, `ScenarioEntities`. An entity is of the scenario when its +0x60 is set, and one that waits for its group is
in play only then. Going in or out (0x1B9D10) each part is told: +0x48 when it leaves, +0x44 when it comes, and with that that it is on or off, if it waited for its group.

| offset | what |
|---|---|
| +0x070 | the queue of changes, with the next at +0x88 |
| +0x08C | the queue is empty: another group can be asked for |
| +0x0E8 | those of the scenario, 256 at most ([scenario.md](scenario.md)) |
| +0x128 | those that come at the next settling (0x140630): what is taken out of the store (0x1EB3F0) |
| +0x168 | those that go then (0x19D528, 0x1581D0) |
| +0x384 | the groups: a name, and handles |
| +0x514 | handles of the actors in the level's list |

**A group turned on** (0x1789EC): each of its entities, the last first, goes in the scenario and in the game object's lists, unless it is there. Turned off (0x178C28) it leaves both, but isn't deleted.
Once there is a player, what comes in is queued, unless it has a trigger part; what goes out isn't. The function is called step after step until it says that it is done, and each call takes a quarter of the queue,
at least 64, less one (0x19D878). While that lasts it goes on with the queue whatever group it is asked for.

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

## What a script can do with it

A script gets an entity as its own (`self`) or by `Game.GetEntity` and the like. By a name it reaches one of the parts first (0x592F00), then what the class itself has (0x592AB0). Ours: `src/game/world/entity_for_scripts.cpp`. The last column counts the
scripts among the cartridge's 244 (two of them are there twice) that use it on an entity; 84 use at least one.

| | what it does | scripts |
|---|---|---:|
| `sName` | its name, only read | 75 |
| `vPos` | where it stands; set, it is put there at once and its parts are told (0x1D73E0) | 5 |
| `vAng` | its angles in radians; set, the parts are *not* told (0x5E867C), unlike in 0x1D7200 | 0 |
| `bIsInFrustum` | whether its place is on the screen, and its model isn't out of view (0x1BE718); only read | 0 |
| `PlayEntityLoop` | a file, the volume, the nearest and the farthest distance, the pitch, and whether it stops with the action: a sound that goes on, at the entity's place, in the group "DEFAULT" (0x592854) | 5 |
| `StopEntityLoop` | all that it plays of that file stops (0x592948) | 1 |
| `StopEntityLoopWithFade` | the same, within so many seconds (0x592F50) | 4 |
| `DelMe` | it is deleted before the next step (0x593024) | 5 |
| `DelMeIn` | in so many seconds, unless that is under way (0x59313C) | 0 |
| `Enable`, `Disable` | on and off, as "The step" has it (0x593044, 0x59319C) | 4, 11 |
| `SetVisible` | each part is told (0x5926A0) | 5 |

The sounds go to the entity's audio part ([audio.md](audio.md), "An entity's sounds").

## The parts at hand

From +0x128 on an entity keeps 37 pointers to its parts, so that nobody has to look for, say, its movement (0x1D6A00). Each is for a part of one name, and is set only when that part is of one
class or derived from it: the part `MOVEMENT` can be three of them at once, as a `CMovementComponent`, a `CPlayerMovement` and a `CSamusMovement`. The list is in `entity.cpp`. A later part of the same name
takes the pointer, or empties it.

## The model

`CModelUpdaterComponent` (`model_component.h`; vtable 0x6D7314, 0x2E4 bytes) owns what is seen of an entity: a held model (`HeldModel`, 0x1B4 bytes) at +0x30, a thing of the scene's world ([scene.md](scene.md)).

- **Loaded** by the call `LoadModel` (0x3AB674, 0x3AB2AC), with one file name or two. The second only says where else textures may lie ([models.md](models.md)). One that is there already goes first, but while the
  entity's +0xE4 is set, it stays and nothing is loaded. The new one gets the scale of the entity along x for all three, goes in its pass (+0x34, 0 for less than that) if the part is on, and is hidden if +0x41 says so. A joint
  "DC_Floor", where the file has it at rest, gives +0x38, turned around: how far the floor is below.
- **Where it stands:** as the entity is moved and turned, the model is at once (the table above). In the part's step (0x3AAE4C) it gets both again with what is added to them: the settings' `m_vInitPosWorldOffset` and `m_vInitAngWorldOffset`,
  which the functions `SetPosWorldOffset` and `SetAngWorldOffset` change; half a turn less around y while +0x6C is set; and a **shake** (0x3A8388), which each 0.1 s moves it for one step by a random number along x and y.
- **It can hang on another's joint** (`LinkTo`, 0x3AAC48, 0x3AA630; `Unlink`, 0x3AADE8). Then it goes and turns with that joint, with a place and angles of its own from there, and keeps its own size. While it hangs, where its entity stands doesn't
  count (0x1733B0, 0x173384), nor in the part's step. In the game Ridley's hand holds the Baby so ([ridley.md](ridley.md)). `hung_model` compares it with the original.
- **It steps in the scene.** Its joints also step with the entity, before that (0x1D42CC), so that what asks for a joint gets this step's, when any of these is so (0x3AB160 to 0x3AB1D0):
  - `SetSynchronousUpdate` was called for it (+0x2E0);
  - something hangs on it (the held model's +0xF8; [effects.md](effects.md), "What hangs on a model")
  - the grab part has hold of something (+0x184, 0x5A991C)
  - **a cutscene plays or is made ready:** the drawer's +0xCEB0, for the whole scene. 0x1B972C sets it, for: the start of a cutscene (0x162A1C, 0x1BA3F4), its loading (0x1761BC, off again at the end), and its end
    (0x13FFB4, 0x2ED96C: off). The script function `SetCinematicMode` (0x2301D4) does too, but none of the cartridge's 1,143 script files names it. Ours sets it for one that is played.
  - the **animation part** says so (+0x15C, 0x3532D8): one of its tree's animated nodes (the tree's +0xB4) plays an action with flag 0x20 (its +0x1C). `CAnimationComponent::steps_joints_at_once`.

  A model that is hidden is passed over, unless the animation part's 0x353C24 says otherwise: an action with flag 0x80, found the same way. That is 0x1D42CC's second argument, for whichever of the five it was. `CAnimationComponent::steps_hidden`.
- **In view** (+0x40): what the camera saw in the frame before. With it goes the time it was last seen (+0x3C). An actor whose file has +0xE4 set is never stepped, so its own stays as it was at first.
- **Turned off** it leaves its pass, and comes back when it is turned on.
- **Its other calls:** `SetSceneIdx` the pass, `SetVisible`, `SetCullingSphere` a sphere by which the camera looks for it, `ShowRandomNode` one of the parts name1, name2 and so on, `SetModelRootNodeName` a name (+0x50). `SetShadowsFlags`
  reads two flags and does nothing, and so does `SetScenarioParams`, which 658 models of the levels are told a number by (0x3A8878). `LoadModelByFusion` loads the second of two files in fusion mode.

**When the model changes, nobody tells the animation tree.** A tree is given the model once, as `LoadAnimTree` is called (0x3542C4 and 0x1A9420, the two callers of 0x1D784C, which goes to 0x1F8118): its player then has the model's address (+0x3C),
and the new model's item knows nothing of the tree. None of the three that load a model (0x3AB674, 0x3A839C, 0x5133E0) does anything about it, so the original's player would keep the address of a model that is gone. No actor file does that: each
of the 127 actors with both calls has one `LoadModel`, before its `LoadAnimTree`. Ours takes the address from the player as the model goes, and a player without a model moves nothing (docs/fixes.md). The new model stands still until the tree is
given it (`AnimationTree::belong_to`), as in the original.

**An action's "Material Property Transition"** (0x3A9DF8) moves the first color of up to three materials ("Name1" to "Name3", "ColorR1" to "Alpha3") in "In" seconds as the tag comes, and back to what it was in "Out" seconds when an action without it
plays. An action that follows with the tag as well isn't read. What "back" means is what the color was as the tag came, even if it was still on its way: then it stays there. Four files name it: both Omegas' ([omega.md](omega.md)) and both Zetas'
([zeta.md](zeta.md)). They also name "Constant0Color" for each material, which nothing found reads.

**Left out of the step,** as no file or script of the cartridge names it: "Look At Target" and "Invert Model Rotation" of an action (0x3A9714), and joints that the script function `ProceduralNodeMove` pulls (0x3A88B4, 0x3A9B9C). Also what is marked
above. **Not ported:** tints and blinking (0x3A8B74).

### Samus's model

`samus_model.h`: two classes derive from the model part. `CMultiModelUpdaterComponent` (0x791340, vtable 0x6DC768, 0x318 bytes) has several models, each by an alias, and shows one. `CSamusModelUpdaterComponent` (0x7913CC, vtable
0x6DC880, 0x320 bytes) is that of Samus and of the ball, and chooses by the suit.

- **All three suits are loaded as she is made** (0x404068): "Default", "Varia" and "Gravity", each a file of its own. Which files: whether "samus" is in the actor's name, else the ball's, and others in Fusion Mode.
- **Which one she has** (0x404CAC): Gravity with more than 0 of `ITEM_GRAVITY_SUIT`, else Varia with `ITEM_VARIA_SUIT`, else Default. Her own inventory is asked, else that of whoever plays, the first player's, the second's (0x27109C). It is asked
  as she is made and whenever the player is set back (0x404E98). After the call `SelectModel` it is asked no more.
- **A change** (0x402D68, 0x402E1C) keeps the thing in the scene and gives it the other file's model (0x57D294). So the animation tree goes on moving it, unlike after a second `LoadModel`. Its place is unset until the part's next step. When
  Samus's changes, the ball's does too (0x404894).
- **The points that light corners** don't fall on her, unlike on every other model, until `SetVertexLightsEnabled` says so (0x40292C, 0x586150). It holds over a change of suit.
- `AddModel` adds one by alias, file and second file, unless the alias is there (0x402980). `LoadModel` does nothing here (0x4030A4). Each model has one use of its file, which the one shown gives back itself.
- **The arm cannon's color** (0x404EB4) is that of the gun that `SetGunColor` names, as the actor files of some cutscenes do, or of the primary one in use. It is set again with every change of model, and by the gun itself as it is chosen ([shots.md](shots.md), "At the muzzle").
- **Not ported:** the colors of eight of the suit's materials for the fade between two suits and
  for effects (0x40480C; those of a hit, 0x404920, are in [life.md](life.md)); what dresses the Samus of the reward pictures (0x260AC4) and 0x260F18, which wasn't read in full.

### What Samus has

`inventory_component.h`: `CInventoryComponent` (0x79AD90, vtable 0x6D3E2C, 0x64 bytes) has an amount of each item, by the item's name. Suits, boots, beams, tanks and her life are all items there; to have one is to have more than 0 of it.
Of the actors that play only Samus's has this part, and it moves to the ball with the others. One actor of the cockpit's level has it too, for the same section. The Samuses of the cutscenes have none, and ask whoever plays.

- **It follows a section of the blackboard**, which Samus's file names (`BindToGameBlackboard`, 0x368E58). A change is written there too, as a number (0x187008), unless the value is there to within 2^-23. The rest comes from there: when
  the part is tied to it and whenever the player is set back (0x186FB8, 0x1AA924), all amounts are dropped and read again; texts, and yes or no, are skipped.
- **Who gives a new game's items:** the game's own script `Init.InitGameBlackboard` fills that section from its table. Nothing of it is in our source.
- **Asking can add:** 0x186F58, the amount rounded to a whole number, first gives an item that isn't there an amount of 0, on the blackboard too. The jump boots' question is this one, so they are in the section from the first jump on.
  The amount itself (0x1C895C) and the scripts' questions don't add.
- **The scripts** have `Game.GetItemAmount`, `SetItemAmount`, `HasItem`, `SetItem` and `ReinitPlayerFromBlackboard`, and the part's own `HasItem` and `GetItemAmount` (0x368F34). A suit given by a script shows only once the player is set back.
- **Who wants to hear of a change** to what the player has is told each time, but not when the part reads the blackboard anew ([game-object.md](game-object.md), "Who listens"). The HUD is one of them.
- **Checked:** `script_items`: drawn calls of all of these against the original's, with names that aren't there and odd amounts, and after each the amounts in their order and all the section holds. `samus_in_play`: what she has in the first
  level is what the blackboard has, and the Gravity Suit changes her model.

## Components that aren't ported

They are empty parts (`UnportedComponent`): they take their settings and every call, and do nothing. The log names each kind once, and each function that a file calls on one. None is of any class but `CComponent`, so an empty part is
never one of those at hand, and code for a ported component can't take it for one. The entity's number and order of parts are the original's all the same.

## The store

Bombs, the things that bosses throw and many creatures are made ahead, as many as their actor file says, and used again. `src/game/world/entity_store.h`; the original's is at `*0x76F270`. 99 of the cartridge's 400 actor files are stored, 1 to 16 of each.

- **What it has** (0x184CE4): for an actor file with +0x114 set, +0x10C entities. They are called `pool#<file>@<file><n>`, are off, wait for a group, and have been told all but the calls that the file marks as "not yet" (+0x09).
  A level makes those of each file that is there (0x14A814), after the players; a sub-area those of its own list, with those that they need (0x163998).
- **Taken** (0x1C86C4) by the maker, with flag 0x08: the first one that is at rest. Its parts are prepared, it is told its calls, turned on, each part enabled and shown, and it goes in the game object's list and, at the next settling, in the scenario.
  Of the flags only 0x10, 0x20, 0x40 and 0x80 matter then, and it keeps its own name.
- **Its calls** (0x19B3C4): the first time, those marked "not yet". Any later time its counts, its marks and its class's numbers are set back, each part is told that it is used again (+0x34), and it is told all its calls but those marked as lasting (+0x08).
- **Put back** (0x163814) in place of being deleted, by 0x14428C, and as a level is left also those that wait to come in (0x1447DC): it is turned off, each part is told (+0x38), and its handles have nothing from then on, as if it were deleted. Its place, its parts' switches and
  what it last did stay until it is taken again; the place even then, until who takes it puts it somewhere.
- **It goes** with its actor file: a sub-area that goes first deletes those in use of its files (0x185390), then forgets them (0x184980), which deletes those at rest at once and the others later. As a level goes, each file that only the stored ones still use is forgotten, until none is left (0x185488).
  Each entity is a use of its file, so the file goes with the last of them (0x184500).

**Handles to a part** (its +0x04) are emptied too (0x19B77C to 0x19B7F0), before the entity's own. Ours has no such handles. Two of the original's are bare pointers in ours, and neither can keep hold of a stored entity's part: the animation part's to who hears
of its actions (+0xB0), which is a part of the same entity and is looked for again each time one is taken; and a camera controller's to the camera part (+0x8C), which isn't stored. Whoever ports something that holds a part for longer, such as
a sound or an effect, has to see to it that `CEntity::put_away` empties it.

The scenario's lists hold bare pointers, which stay when one is put back, unlike handles. Ours has a second kind of handle for them, `EntityPointer`, which only a deletion empties.

## There only once

`CPersistenceComponent` ([persistence_component.h](../src/game/world/persistence_component.h), part `PERSISTENCE`) keeps a thing off that was there before. Its settings name a truth value, a count or a number of the blackboard, and the section; without one it is the level's.

- **As play begins, and as Samus goes back to what was kept** (0x39BD14, 0x39B560): if any of the three is there with its own kind and is set or above 0, the entity goes off. It is never turned on here.
- **Event 156 of the entity's action** (0x39B538, 0x39B7E8) writes the first of them that has a name: the truth value says that the thing isn't there, the count and the number that it is.
- **In the first level only the Scan Pulse's item has it**, with the number that says whether she has the ability. So it doesn't lie there again.

`statues` compares both with the original, with the statue of [smart-objects.md](smart-objects.md).

## `CComponent`'s table

At 0x6CBB28. Ours has those that ported code calls: +0x14 to +0x5C, +0x6C and +0x70. Some of them, and the others:

| | |
|---|---|
| +0x34 | its entity is used again: takes the order and the interval from the settings (0x2498D0). `CComponent`'s +0x3C calls it. The animation part's own (0x35173C) also starts its first action again, and its +0x3C does nothing (0x35181C). The inventory's own (0x368CEC) reads its section again; nothing that is stored has one, so ours doesn't have it |
| +0x38 | its entity goes back in the store; nothing in `CComponent` (0x249914). The model's (0x3A8358) gives its materials the file's colors, and ends those that are changing. The collision's (0x35F2C8) does what it does when it is turned off |
| +0x3C, +0x40 | its entity begins to be the player (0x2498F0), or no longer is (0x249990) |
| +0x4C, +0x50 | the player is set back (0x2499A0), or another level is read (0x2499A4) |
| +0x70 | given what the script's `SetVisible` was (0x5926A0), and 1 as it is taken out of the store (0x1D6480); nothing in `CComponent` itself. The players get 1 as a level starts (0x12FEEC) |
| +0x60, +0x64 | her input part hears nothing more, or hears again (0x2D7FC8, 0x2D8144); nothing in `CComponent`. 0x1B9C24 calls +0x60 of each part |
| +0x68, +0x74 | nothing in `CComponent`; what they are for: not checked |

## Not ported yet

- **Of the players:** what a Gravity Suit in the inventory changes in the thing the game has at +0x100 (0x15CB78); a factor that slows the player's time (0x203D18); what the minimap's screen
  shows of the weapons (0x1F452C); and what the parts that aren't ported do as they begin to play, stop, or are set back. The log names those parts.
- **Of the store:** the time at which one is taken, which nothing found reads. A boss that is taken (its AI is a `CBossAIComponent`, 0x78101C, or one of the ten that derive from it) is noted at +0x90 of the object at `*0x76F228` (0x1A8290); ours keeps that in the lists, and knows them by their names, as none is ported.
- **Left out of the step:** entities without an actor file dropped when
  the byte +0x139C asks for it (0x26E0E8), and whether a sleeping entity without a model is in view (0x1BE718, 1,256 bytes): it wakes at once.
- **Left out of deleting one:** the object at `*0x76F320` forgets it (0x162928).
- An actor file with +0x116 set gives its entities to the object at `*0x76F320` as they come (0x183958).
- **The sounds that the actor file lists**, which are loaded after the calls (0x1B1A7C).

**Triggers.** An entity keeps those it is in (+0x08), and leaves them all when it leaves the scenario, before its parts are told: [triggers.md](triggers.md).

## Tests

- `model_component`: the model part on both sides, whole, with drawn models: loaded, told all its calls, moved, turned, shaken, stepped, on and off, in and out of view, with the scene's own steps in between. Compared are its fields, the thing in the pass,
  the joints, the files opened and their uses. `model_component_real` does it with six of the player's own.
- `samus_model`: Samus's and the ball's model parts side by side, the same way, with a drawn model for each suit and one or two inventories, whose suits come and go; some files aren't there. Compared are also the alias, what the part follows, and the uses of
  every suit's file. The original's inventory is answered for by the test (its own: `script_items`), and Samus's gun is a part at rest.
- `samus_in_play`: the game itself, without a window, in the first level: the loading puts Samus at the start point on the ship and into the sub-area there; Samus stands, jumps with the button and lands where she stood, runs down from it to the right with the stick, stands again, gets the Gravity Suit's model, which goes on moving, and crouches and stands up. Then Samus runs on to the right by the stick and the jump button alone, past where the rock pile `LE_Queen_Door` would stand (the level's script takes it away with `DisableEntity`), through two blocks that Samus shoots, up to a block at x 700 that only a missile breaks. She breaks it with one and runs on to a cliff at x 2200. There she shoots the block on its edge, hangs, climbs up, and goes on by the stick and the buttons alone, over the top and by two more edges, down to a door at x 3050, which she shoots open. Later she fires another, along a way that is free for as far as it flies, and three at a hornoad. Later she is put above a block that looks like the floor and breaks under her. With `MSR_PICTURES`: pictures of it.
- `actors_in_scene`: the first level's actors, made from its list. Each whose file names a model has it where it stands, one behind a block is not seen, the camera finds those before it, and none is left when their groups are off. The camera is the game's own, told by the test where to go. With `MSR_PICTURES`: three pictures.
- `entities`: drawn actor files, through 0x18451C and 0x1A8290. Each component is a double on both sides: it has the class, the parent and the functions of the original's, says what it is
  asked, and does what `CComponent` does. Compared are what is asked of whom, in order and with the arguments; the parts, the pointers and the numbers; then the same as the entity
  and its parts are turned on and off, asked, put somewhere, turned there, and dropped. The same files are then made without the doubles: each part is an empty one.
- `entity_lists`: entities of drawn files and names, made, added, taken out, renamed, deleted and looked for, and the lists settled now and then. The original's lists are its own.
- `entity_steps`: a player, a camera, enemies, a scenario with groups, and many steps in all states. In their steps parts have entities added, taken out, deleted, put in and out of the scenario, turned
  on and off, and other parts enabled. Compared are who steps after whom, by how much, and all lists and counts. `entity_steps_real`: the same with the cartridge's actor files.
- `entity_store`: drawn actor files that need each other, some stored: made ahead one by one, by list and all, taken, put back, deleted, forgotten, and the files let go. Between two uses an entity is made dirty: put and turned somewhere, parts turned off, its counts and marks
  changed, with calls and groups under way. Compared are what each part is told, the entity as the next one gets it, the lists, the store in its order, and who uses each file; also what a spawn point does to the uses as it comes and goes (0x38AE3C, 0x38AF34). `entity_store_real`: the cartridge's 99 files that are stored.
- What the parts do of their own as an entity is put back or used again: `model_component`, `callbacks` (the colors) and `actions` (`renew`).
- `players`: the three made, with drawn files; let go, made again with other settings; who plays changed, set back, told of a level. Compared are the entities, their parts and marks, what each part is told and in which order, who uses the files, and
  the packs. `players_real`: the same with the player's own three, and their real colliders. `player_in_play`: the first level loaded with a player: the three are there, in the level, and only Samus steps; unloaded, they are gone.
- `entity_scripts`: 100 runs of made-up scripts that use all of "What a script can do with it" on an entity of three parts. Compared are what they print, what the parts and the sounds are told, and its place, angles and marks.
- `entities_real`: the same as the first with the cartridge's 400 files, 2,784 parts.

What the single components do, and their own fields, isn't in them.
