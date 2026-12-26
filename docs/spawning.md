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
begins them, as "EnableSpawnGroup" does for scripts; which script begins which: not looked into.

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

## Not ported yet

- **Going out of the area** (the other half of 0x3881E0, with 0x387E98 and 0x387E58), which takes the creatures away. In ours a group stays as if she were in it, and its creatures stay.
- What a creature's death changes (0x38A35C, 0x386C7C), so nothing sets a point's +0x90.
- What scripts do: 0x38747C ("EnableSpawnGroup") works, 0x3875CC ("DisableSpawnGroup") doesn't; what they ask of a group and a point by name (0x388D64, 0x38B35C, 0x38B2CC, 0x389D00);
  the function of the level's script that hears of a new creature (+0x54, in 0x20F708: 1,511 points name one).
- Groups that are kept on the blackboard (0x3871F4, 0x387FE0, 0x1F37B8, 0x388768): they don't begin by themselves. Whether a point is on is read from there, and nothing writes it.
- A point's two shapes for its creature (0x38A128, 0x38AC48).
- That the creature's AI hears it was made (its vtable +0x150), as no AI is ported.
- The Metroids' groups and arenas (0x59DB00, 0x59DBEC, 0x2A4590), and the scenario's list of points that have something to make (its +0x2BC).
- The fleech swarm's points, 4 on the cartridge (0x430C14, 0x430D90): they make nothing.
- Nothing on the cartridge uses these: a function that is asked before a creature is made (0x20F41C, 0x216E68), and nine functions that a group can call (0x203D84). Who else hears of
  a group (0x213FA4): not looked into.

## Tests

`spawns`: groups and points with drawn settings, steps, beginnings and comings in, against the original's. `spawns_in_play`: the first level, with Samus put into two groups' areas: what is made,
where it stands, and a point that needs room.
