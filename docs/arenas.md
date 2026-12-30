# Fights that go from cave to cave

Some Metroids don't fight in one place. When such a one has lost enough, it crawls into a valve in the wall and waits in another cave, as hurt as it was. In Area 3 those are the Gammas `Gamma_004` and `Gamma_005`, with three caves each, and `Gamma_007`, with two.

The original calls all caves of one fight an arena. The scenario has a list of them (+0x54). Code: `src/game/world/arenas.h`; what the Gamma does for it, [gamma.md](gamma.md), "Fleeing through valves".

## What an arena is

- **Each cave has a spawn group** ([spawning.md](spawning.md)) whose place in the level's list names the arena. The first point of a Metroid that a group gets (0x3872A8 with 0x59DB00) adds the group to it, once (0x2A3D44).
- **A group has two points here:** one in the open, and one with "Intro" in its name, in the wall. Only one of them is on.
- **A trigger** belongs to each cave, with the group's name but for "TG" in place of "SG". The levels' files have all of them off.

## Which cave is next

0x1A5AAC. When it isn't in any cave yet, it is the one that the level's script names (`SetArenaDefaultSpawnGroup` 0x23F610), or else any of them.

Afterwards never the one that it is in:

- **Of two** always the other.
- **Of three or more**, by a chance of its own (`m_fSelectPreviousArenaProbability` of the tunables "ArenaManager", a quarter), the one before; else any of the rest.
- **The first change** has no cave before, so there it is any other.

Scripts can name the cave too (`SetArenaSelectedSpawnGroup` 0x2401E0) or ask for the next (`SetArenaNewRandomSelectedSpawnGroup` 0x245144).

## What the change does

0x1C60E0:

1. The old cave's group ends, and the map forgets where the Metroid was (0x1E359C), so it has to be found again.
2. All triggers of the arena go off, and so do the new group's points.
3. **The first cave of all:** its point in the open goes on, and the group begins at once.
4. **Every later one:** its point in the wall goes on and its trigger, and only that trigger begins the group. So nothing comes until Samus is there.

## What is kept

On the blackboard, in the level's section, so a save has it. All begin with "Arena_" and the arena's name:

| | |
|---|---|
| `_SG`, `_PREV_SG` | the groups of the cave that it is in and of the one before |
| `_UseIntro` | it comes out of the wall |
| `_AllDead` | the fight is over (0x2A417C) |
| `_Life`, `_ValveUsed`, `_IgnoreTargetLife` | the Gamma's: its life, how often it has fled, and that it did for the time |

As the level starts (0x15D704) each arena that isn't over goes back to the cave that is kept. One without any chooses its first. So leaving the level in the middle of a fight, or a save and Continue, changes nothing: the same cave, the same life. After Samus's death all is as it was at the place she comes back to.

## When it doesn't come

**Read from the code, and seen in ours; not tried on a 3DS.** The start point before `Gamma_005`'s fight lies inside the area of the third cave's group, though the sub-area there hasn't loaded the Gamma's files. If the fight is in that cave when Samus comes back there, the group begins, takes her as being inside (+0xC4) and can make nothing. When she then walks into the cave, nothing changes for the group, and no Gamma comes. She has to leave that sub-area once and come back: that turns the group off and on (0x3881D8, 0x3881E0). Ours does the same. By its place, the start point before `Gamma_004` can do it too.

## Left out

- That the mark which an amiibo puts on the map for the Metroid goes as a cave changes (0x1F58B0): ours has no such marks. The sign for a Metroid nearby looks again then ([radar.md](radar.md)).

## Tests

`arenas`: made-up arenas of one to four groups, what the blackboard has, chance, deaths and scripts' calls, against the original. `gamma_004_flees`, `gamma_005_flees`, `gamma_007_flees`: the three fights in the game itself, from the first cave to the end, with a save and Continue, with Samus's death, and with the level left in the middle.
