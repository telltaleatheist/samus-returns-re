# Where a level's creatures come from

The enemies of a level aren't in its list of actors. The list has **spawn points**, each of which makes one kind of creature, and **spawn groups**, which say when. On the
cartridge there are 1,785 points and 799 groups; the first level has 86 and 37. Addresses are code.bin's, USA version 0.

| | The original | Ours |
|---|---|---|
| A group: `CSpawnGroupComponent`, the part "SPAWNGROUP" | vtable 0x6D5304, made at 0x389598 | `src/game/world/spawn_group.h` |
| A point: `CSpawnPointComponent`, the part "SPAWNPOINT" | vtable 0x6D538C, made at 0x38B738 | `src/game/world/spawn_point.h` |

## A group

It has an **area**, a shape of the level's list or a box around its entity (0x387700), and its points, which find it by its name as the level is read (0x38A608, 0x3872A8). Every step
it asks whether Samus's collider touches the area (0x388BC0, 0x1F3480). When she comes in (0x3881E0), and it has **begun**, its points make their creatures. 567 of
the cartridge's groups begin on their own in their first step (0x387514). 49 are kept on the blackboard, and 28 of those begin the first time (0x387FE0). The other 183 wait until something
begins them, as "EnableSpawnGroup" does for scripts; which script begins which: not looked into. In the first level that is why visiting their areas brings no gullugg of SpawnGroup028, 031 and
035 and no hornoad of SpawnGroup025. Its 11 points for hornoads are in 7 groups.

There are two kinds, by the byte at +0x79:

- **All at once** (0x1F35C8): each point that may makes one, in the order of the list. 699 of the cartridge's groups are like this, and none has a limit that counts.
- **One after the other** (0x2041A0), for as long as she is there: from a random point on, each is asked in turn, and the first that may makes one. Then the group waits for its pause
  (+0x9C). It counts the pause only while it has fewer than it may have at once (+0xB0). As she comes in it makes the first few (+0xA4) without waiting, and without a pause as many as it
  may have. 100 groups are like this, all with one creature at a time: the first level's falling icicles, for example.

Limits are how many it may have at once (+0xB0) and make in all (+0xAC); 0 is no limit, and +0x7A switches both off.

## A point

**It may make one** (0x389D90) when it is enabled and its entity is on; so many seconds after its group began (+0x6C, 0 on the cartridge); fewer than its own most (+0x70), in a group that
makes one after the other; when the store of entities ([entities.md](entities.md)) has one of its kind left, if it keeps that kind at all; and, for 49 points of the cartridge, when nothing
that can be hit is where it would stand (+0x69): a box of the size that the actor file says.

So **the store is the real limit**. For the first level it has 5 hornoads, 6 gulluggs, 6 moheeks of the walls and 6 icicles. Points that come too late make nothing.

**It makes one** (0x204514): takes it from the store, or makes it new; puts it where the point is, turned as the point is, or on the ground under it (+0x68, 0x1F923C); tells its movement
how deep it stands ("LastValidZDepth"); adds it to the level; starts the point's action (+0x3C) or, without one, the creature's own for this ("spawn action"), and puts its joints there at
once. The creature keeps the point's name (+0xE0), and the group and the point note it (0x20F708, 0x216BC4).

A point's actor file is in use while the point's sub-area is; its group sees to that (0x387FA8, 0x3885B4).

## Going away, coming back and dying

**When she leaves the area** (0x3881E0, 0x387E98) its creatures are deleted, or go back in the store. The living don't count as made any more, neither by the group (+0xA8) nor by their
points (+0x94), so they are there again the moment she returns. Everything looks at the area only when the group's part steps, every quarter of a second or so. When its sub-area is left before that, or it is turned off, she counts as gone at once (0x3881D8, told by 0x1B9D10).

**One that dies** (0x38A35C, 0x386C7C) isn't there any more (+0xB4), but still counts as made. In a group that makes all at once its point has a mark (+0x90) and makes no other
until the group's pause has passed **since Samus last left the area** (+0xA0), 10 seconds for the first level's hornoads. Leaving again starts it anew. In a group that makes one after the other
the next comes as always, but some (+0xB8) wait until everything that their creatures [dropped](drops.md) is taken or gone (+0xBC). A group without a pause has its dead back as soon as she returns.

The dead stay where they lie, in the level and out of the store, until the action of their death takes them away ([animation-trees.md](animation-trees.md), "What an action sets off").

**A kept group** (+0x7B, 49 on the cartridge) has two values on the blackboard, in the level's section: `entity_<name>_enabled`, whether it has begun, and `entity_<name>_deaths`, how many
of its creatures died. As the level begins it reads them (0x388D04, 0x387FE0): it begins if the first says so, or without one if it begins by itself, and it counts so many as made, at most its limit
(+0xAC); without a limit that is 0. With the last of its creatures dead it ends (0x1F337C), and it is noted that it doesn't begin again.

## What scripts do

- `EnableSpawnGroup` (0x38747C) begins a group; `DisableSpawnGroup` (0x3875CC) ends it, and what is there stays. `Activate` and `Deactivate` (0x38B2CC, 0x389D00) turn a point on and off, and note
  it on the blackboard for a kept point.
- 1,511 points name a function of the level's script (+0x54), for example `CurrentScenario.OnGravittBuried_Generated`. It is called with the point and the new creature (0x20F708).
- By name (0x388D64) a group is asked for or given `IsGenerator` (+0x79), `MaxToGenerate` (+0xAC) and `NumGenerated` (+0xA8), only asked for `IsAutoenabled` (+0x7C) and `IsAutomanaged`
  (+0x7B), and only given `IsInfinite` (+0x7A), `MaxSimultaneous` (+0xB0) and `GenerateEvery` (+0x9C). `Enable`, `Disable` and `Reset` are known, and do nothing.
- A point (0x38B35C) is asked for or given `MaxToGenerate` (+0x70) and `NumGenerated` (+0x94), and only given `CharClass` (+0x30), `StartAnimation` (+0x3C), `SpawnOnFloor` (+0x68),
  `OnEntityGenerated` (+0x54) and `OnBeforeGenerate` (+0x40). `GenerateEntity` has it make one at once, whether it may or not.

## Not ported yet

- What else belongs to a group's creatures, the list at +0x60, is kept and goes when she leaves the area (0x386B64, 0x387E58, 0x3885EC). A death in it (in 0x386C7C) is not looked at.
- The first of a point's two shapes for its creature (0x38A128). The second stops it ([enemy-movement.md](enemy-movement.md)).
- What its AI's settings and script do once a point has made it (0x25C400). One with an AI part that isn't ported tells its point of its death as if it had none ([ai.md](ai.md)).
- The Metroids' groups and arenas: 0x59DB00, 0x59DBEC, 0x2A4590, the last death in an arena (0x2A417C), and what a Metroid's point notes on the blackboard (in 0x38A35C). The scenario's list of points that
  have something to make (its +0x2BC).
- That a point counts as having made none, not one less, when a creature is taken away while the byte +0x154 of the game object is set (in 0x387E98).
- The fleech swarm's points, 4 on the cartridge (0x430C14, 0x430D90): they make nothing.
- Nothing on the cartridge's lists uses these: a function that is asked before a creature is made (0x20F41C, 0x216E68), and nine functions that a group can call (0x203D84), which
  `OnEnable` and eight more names give it. Who else hears of a group (0x213FA4, 0x272C50, `AddTriggeredAction`): not looked into.

## Tests

`spawns`: groups and points with drawn settings, steps, beginnings and ends, comings in and goings out, deaths, what is kept, and the calls by name, against the original's. `spawns_in_play`: the first
level, with Samus put into two groups' areas: what is made, where it stands, a point that needs room, the function of the script; then she leaves and returns, with all alive, with one dead, and after the pause.
