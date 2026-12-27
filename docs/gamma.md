# The Gamma Metroid

The first one, `Gamma_001`, is in `s025_area2b`. `src/game/world/gamma_ai.h`, `gamma_movement.h` and `src/game/behavior/gamma_behaviors.h`, over what all Metroids share ([alpha.md](alpha.md)). Tests: `gamma_ai` compares with the original, `gamma_in_play` is the fight in the game.

So far it is there, flies, and can be killed. It doesn't attack, never lands, and ice does nothing to it but the damage.

## The fight

The level's script gives it two doors (`Door010`, `Door018`), a camera, three paths for each third of its life and a path for when it is alone. The introduction, `introgamma01`, is passed over, as every cutscene of that kind; the scripts at its start and its end do run.

**It flies** as fast as its action moves it (0x5AE75C), along the paths of its preset. At each step it looks 2000 straight down for the level's ground, and when that is another edge than before it finds its way along it (0x313A94). In the air that ground is what counts as the one it stands on (0x5AE7A8).

**Before its body moves its front does** (0x2BD584), two colliders named `CharacterFront002` and `CharacterFront001`. What they meet takes its speed away, but not what is flat under them, with a normal of 0.95 or more upward. If it meets a wall as it falls it plays another action, one for steep walls and one for others (0x2BD204).

## What hurts it

A hit counts by the kind of the collider that it touches (0x3141A8):

| where | |
|---|---|
| `core` | hurts it. Not for a moment after it was frozen, except by a boost of Samus's |
| `mouth`, `neck`, `chin` | hurts it, unless its action has "Gamma FX Mouth": then there is lightning on it. In twenty seconds of flight it always had that |
| elsewhere | nothing |

There, a missile, ice or a boost of Samus's counts, a plain beam doesn't. A bomb does only where its action has "Gamma Bomb Vulnerable" (which ones have it wasn't looked up), and that isn't ported. The damage is multiplied by the numbers in the balance file, of their own for an Evolved one and for while Samus holds it (0x312728).

This one has 2000 of life: twenty missiles at its core.

**It dies** with one of two cameras, in the air or on the ground (0x5C2008), and is thrown away from her at 800 (0x3138FC). Then as for an Alpha: the DNA comes out, it is counted, the doors open.

## Turning round

On the ground its action for that is "turn180" once Samus has the High Jump Boots, and "turn180back" before (0x5C1DF4), with "frozen" before each when it is frozen. In the air it has none.

## Left out

- **On the ground:** landing and taking off (0x311AC4, 0x313794), the chase (0x28F168 over 0x281FE8), climbing (0x31111C), staggers (0x314004).
- **Ice:** freezing and thawing (0x3107FC, 0x30FCD0, 0x310578), fleeing (0x27DCDC), its actions then (0x2BD458).
- **All its attacks** (0x3E90C4), and with them the lightning on its mouth and its shell (0x311EC4, 0x312074).
- **What a Super Missile does** (in 0x3141A8), and that it dodges one. She has none before a later area.
- **Valves** (0x312E3C, 0x313FC8), from Area 3 on.
- **What its settings don't ask for:** effects of plasma, and that a hit has it go faster for a time (0x313468).
- Its cries before Samus comes (in 0x313A94).
