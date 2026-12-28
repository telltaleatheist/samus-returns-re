# The fleech swarm

A mist of leeches in a narrow passage. It has no model and no actions: what is seen of it is one effect, which its actor keeps as "swarm". The cartridge has four of them, two in Area 2: in the tunnel of `s028_area2c` and behind `Door016` of `s025_area2b`.

`fleech_swarm.h` has its parts and Samus's, `swarm_behaviors.h` the nodes of its tree. `CIsMarkedToDelete`, `CIsPlayerInWater`, `CIsEntityInFrustum` and `CParticleEnableEmission` there are for any creature.

## What it does

1. **It hangs at its nest** while Samus is out of the area that its spawn point has for it, or in water. If she leaves the area on its way to her, it goes back.
2. **It comes:** it goes straight at her, through whatever is there, until it is within 50 of her.
3. **It goes over to her** (`CFleechSwarmDamageAction`, 0x290E68): no more leeches are born in its own mist, it hangs on her until the last of them is gone (0x290D00), and then it dies and is deleted (0x290DF8). From then on the leeches are a part of Samus.

**Nothing hurts it:** every hit comes back as one that can't hurt (0x3B73FC), and its settings ignore all (0x5C8D68).

**How it moves** (`CFleechSwarmMovement`): it has a share of its greatest speed, which grows or falls evenly to what is asked for (0x3814A0). It is told the place that it goes to as well (0x381460), and never goes past it. Its way (`CFleechSwarmNavigationComponent`, 0x4306D8) asks for less near that place, just what gets it there in one step. When Samus becomes the ball while it hangs on her, it goes over to the ball (0x3815D8).

**What is heard of it:** one loop while it hangs, another while she is in its area and out of water (0x3B7188).

## The leeches at her

`CFleechSwarmEffectsComponent`, "FLEECHSWARMEFFECTS", is one of the parts that go over to the ball and back. It is off until a swarm begins it (0x414E88), and has three states (0x415638):

| state | what |
|---|---|
| none | off |
| they suck | the mist "swarm" of Samus and the ball is on. Each `fDamageFleechSwarmRate` seconds, half a second in the game's balance file, they do `fDamageFleechSwarmDefault`, 20 (0x414EA8). The hit counts also while nothing can hurt her, and she plays no action for it. It goes on wherever she goes |
| they die | in water, or when she is dead: no more are born, and `swarmdeath.bcptl` goes along with her until its last particle is gone (0x41491C) |

A level that she comes into ends them at once (0x415104). As she becomes the ball, the ball's mist starts anew (0x4150C0).

- **The Gravity Suit:** the hits do nothing ([life.md](life.md)).
- **The Lightning Armor** keeps them off, for Aeion, and crackles for as long as they are there: it takes a hit as one that goes on when this part isn't in the first state (0x372AD4; [abilities.md](abilities.md)).

**Its sounds:** a tearing, which stays where it began; the swarm's own loop, which follows her; the alarm that Samus has for harm that goes on, only while they really hurt her; and one of two as they die, by a random number.

## The nest

`CFleechSwarmSpawnPointComponent` (0x430C14) is asked before it makes one:

- With the Gravity Suit it goes off, and shows its other mesh, an empty nest. Without it, the other way round.
- While leeches are at Samus it makes none, and then not before its group's pause is over, counted from when they were gone (0x414E50).

## Left out

- A byte of its AI (+0x8E9) that would keep it silent: nothing was found that sets it.
- `m_fDamage` and `m_fDamageEvery` of `CFleechSwarmDamageAction` are read from the tree's file, and nothing uses them.

## Tests

`fleech_swarm` compares all of this with the original but for how the nest looks. `lightning_armor` has the crackle, and `fleech_swarm_in_play` the whole course in the game, with pictures.
