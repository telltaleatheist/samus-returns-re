# The Gamma Metroid

The first one, `Gamma_001`, is in `s025_area2b`. `src/game/world/gamma_ai.h`, `gamma_attacks.h`, `gamma_lightning.h`, `gamma_electric_pulse.h`, `gamma_climb.cpp`, `gamma_movement.h` and `src/game/behavior/gamma_behaviors.h`, over what all Metroids share ([alpha.md](alpha.md)). Tests: `gamma_ai`, `gamma_attacks`, `gamma_climb`, `gamma_state`, `gamma_lands`, `gamma_goes`, `gamma_chase` and `gamma_lightning` compare with the original, `gamma_in_play`, `gamma_attacks_in_play` and `gamma_lightning_in_play` are the fight in the game.

So far it is there, flies, lands, chases Samus along the ground and over walls, takes off again, can be frozen and can be killed. It has all of its attacks: it rams, stings, makes the floor electric, strikes with lightning, sends out pulses and leaves mines.

## The fight

The level's script gives it two doors (`Door010`, `Door018`), a camera, three paths for each third of its life and a path for when it is alone. Before it the cutscene `introgamma01` plays ([cutscenes.md](cutscenes.md)), and both stand where it leaves them.

**It flies** as fast as its action moves it (0x5AE75C), along the paths of its preset. At each step it looks 2000 straight down for the level's ground, and when that is another edge than before it finds its way along it (0x313A94). In the air that ground is what counts as the one it stands on (0x5AE7A8).

**Before its body moves its front does** (0x2BD584), two colliders named `CharacterFront002` and `CharacterFront001`. What they meet takes its speed away, but not what is flat under them, with a normal of 0.95 or more upward. If it meets a wall as it falls it plays another action, one for steep walls and one for others (0x2BD204).

## What hurts it

A hit counts by the kind of the collider that it touches (0x3141A8):

| where | |
|---|---|
| `core` | hurts it. Not for a moment after it was frozen, except by a boost of Samus's |
| `mouth`, `neck`, `chin` | hurts it, unless its action has "Gamma FX Mouth": then there is lightning on it. In ten seconds of flight it had that but for a step between two ways to move |
| elsewhere | nothing |

**Its lightning is seen to keep a hit off** (the end of 0x3141A8): while its core is protected, at the mouth with lightning on it, and at the `back` while its shell has some. Sparks fly from where it was hit
(`m_sPlasmaProtectionFX`), along with its body, at most every 0.3 seconds, and lightning runs about a missile that hits it (`m_sMissilePlasmaProtectionFX`, an effect of the missile's own). A hit elsewhere shows nothing.

There, a missile, ice or a boost of Samus's counts, a plain beam doesn't. A bomb does only at its core, where its action has "Gamma Bomb Vulnerable" (which ones have it wasn't looked up): then it is thrown into the air and thaws. The damage is multiplied by the numbers in the balance file, of their own for an Evolved one and for while Samus holds it (0x312728).

This one has 2000 of life: twenty missiles at its core.

**It dies** with one of two cameras, in the air or on the ground (0x5C2008), and is thrown away from her at 800 (0x3138FC). Then as for an Alpha: the DNA comes out, it is counted, the doors open.

## Between air and ground

Landing, taking off and one kind of climbing are attacks of its own, `LANDING`, `TAKEOFF` and `CLIMB`, which are chosen as its others are. The first two come before all others (0x312BE8). Seconds from this Gamma's file:

| it | wants to when | and can where |
|---|---|---|
| lands | it has flown for 12 to 15 (0x311AC4) | it looks to a side, nothing is in its way, and the edge under the place it would come to reaches half its width to both sides (0x5B5E5C) |
| takes off | it was on the ground for 12 to 15 and made an attack there, else 5 to 10 later without one (0x313794); at once when Samus lets go of it (0x315800) | anywhere on the ground |

**A pulse in the air has the time until it lands begin anew.** Its action, `attackelectricpulseair`, names none to follow. For one step it is then in the usual `relax`, which doesn't have the tag "Flying", and what isn't flying has neither a wish to land nor a time until then (0x313A94). In the next it is in `airrelax`, and draws another 12 to 15 seconds. The ones after its other attacks in the air all fly.

**While it touches her the ice doesn't thaw** (0x310578): that time stands still.

**On the ground it chases her** (0x281FE8). It goes until its target is between 350 and 500 away, or as far as the attack wants that comes next, a little farther in than it must so that it doesn't start and stop, and stands there. Where it can't get to her it goes under or over her. If she jumps over it, it waits. While she hangs from something it counts her as within its reach 45 higher than others do (0x3EB270, 0x259580).
Any block that breaks or comes back in the level, if it closes a part of the creatures' ways, has it find its path anew ([enemy-movement.md](enemy-movement.md)).

**A wall on its way** (0x5ADA64) counts if it is 200, 300 or 400 high, to within 20, and upright; a drop at the end of its path the same way. It climbs up from 300 before the wall and down from 125 before the edge, to within 5, and goes there first (0x313124). `CLIMB` is for a wall that it can't climb, with Samus hanging on it.
A wall may be divided in several edges. What lies at its end then is asked of the first edge after the one that it met, also if that is steep too, and not of the one where the wall ends (at 0x5AE1A0). So such a
wall is sometimes taken for one that it can't climb, or the way down to its feet doesn't count. The Gamma goes by that, and ours does. Test: `gamma_climb`.

**It staggers** on the ground after 300 of damage, at most every 8 seconds, if its action allows that (0x314004).

## Samus holds it

**The camera** goes around it for as long, near and to the side, by the file `grabsamusgamma.bccam`. Event 214 of the hold's action asks for it (0x358F44). There the Gamma looks for a wall ahead as when it climbs: if there is one that it can't climb, less than 200 from where it would stop, the event's other file is played, `grabsamusgammacorner.bccam`.
The question is the same as that of its walk (0x313124), so a wall that it can climb and stands right for would have it climb there and then. Tests: `callbacks`, and in the game itself `gamma_grip_in_play`.

## A Super Missile

One that hits it in the air throws it (in 0x3141A8), as [an Alpha](alpha.md): with room along its path by "airstagger", and it is faster for a time; without by "airstaggercorner", and none throws it again for a time. On the ground, held, or with the tag "Gamma Ignore Super Missile Reaction", it only takes the damage. Tests: `metroid_reacts`, and in the game itself `gamma_reacts_in_play`.

## It may dodge

An Evolved Gamma dodges one in three of the hits that hurt it in the air (the end of 0x3141A8), at its core or its mouth: a missile, a Super Missile that didn't throw it, or ice. "m_fImpactSpeedModifierProbability" of its file is the chance, 0.33; that of a Gamma is 0. It must fly along a path that goes on to the same side for long enough, and not be faster already. Then it plays "airdodge", or what the action at play says instead by the tag "Gamma Tweak Dodge Action", and is faster for a time. It does the same once it is in the air after its ice, by no chance (0x312470). An [Alpha](alpha.md) has the same, in another function. Tests: `metroid_reacts`, and in the game itself `gamma_reacts_in_play`, where a Gamma is given the chance.

## Ice

A charged ice beam at its core, not in the Screw Attack, freezes it (0x3107FC). It falls to the ground if it flew, is colored, and has other actions for walking. An attack that it has begun on the ground goes on under the ice, unless its action names another for that ("Gamma Tweak Frozen Action", 0x310A08): so the electric floor still hurts Samus. If that kills her, its ice stands still with everything else, half a second later ([checkpoints.md](checkpoints.md), "After her death"). The time of 20 seconds starts anew with each such shot. It thaws (0x310578):

- when that time is over, or at once after Samus has hung from the Grapple Beam for longer than 5 seconds: 1 second later;
- in one of four cases where it would flee (0x3135B0): 0.1 seconds later. In the others it flees and thaws where that ends, 3 seconds later. It would after 500 of damage in ice, when Samus is near by with no floor of the level's list under her for 2 seconds, when both have been over the same floor for 2 seconds and it couldn't get to her, or after 3 to 5 seconds and an attack.

**It flees** (0x27D4F8) away from her until it has climbed one wall and is far from any end, is 2500 from where it began and sees her, or can go no farther.

When it has thawed it flies off or stays on the ground, one as often as the other, but always stays where it was to thaw at once. For a moment its core is protected: 1 second on the ground, in the air 1.5 from when it is on its path (0x312470). **It begins no attack while its core is protected** (0x311020).

**The floors** are a list at the end of the level's `.bmsnav`, by the name of the group that a creature is of.

## Turning round

On the ground its action for that is "turn180" once Samus has the High Jump Boots, and "turn180back" before (0x5C1DF4), with "frozen" before each when it is frozen. In the air it has none.

## Its body and the floor

Each takes 90 of her energy, as the balance file has it. All four play one action as a warning first.

| attack | when | what it does |
|---|---|---|
| `AERIALRAMMING` | in the air, with free way to her | an Alpha's ram ([alpha.md](alpha.md)) at 4500 a second. Where a wall stops it the camera shakes, with "GAMMA_WALL_COLLISON", and the Spider Ball lets go for a second, wherever Samus is (0x257D00) |
| `STING` | on the ground, to within 320, looking at her, with her over the same floor; frozen too; not until 50 seconds after she held it | strikes with its tail. She can counter it |
| `STINGUNBLOCKABLE` | the same, but not frozen, and without the 50 seconds | the same movement by other actions. She can't counter it |
| `ELECTRIFY` | from 4 seconds after it came to the ground, with her where the lightning would be | the floor around it is electric for as long as its file says, 0.7 seconds |

None begins while it is about to land, to take off or to thaw. In its file one action alone has the tag "Attack Fail Action", the sting's, so that is the only one of these four that a counter ends ([melee.md](melee.md)).

**The sting warns in three ways,** for different times: usual, longer, shorter. It never takes the same twice running: it draws between the other two, evenly (0x5C2074). At first it takes each for a third.

**Which comes next** (0x5A1DA8): see [attacks.md](attacks.md), "One that varies". The electric floor comes first already when it isn't among the last 3, the others when they aren't among the last 4.

## Its lightning

In play a discharge took 105 of her energy and a pulse 90; each has its own number in the balance file.

| attack | when | what it does |
|---|---|---|
| `DISCHARGE` | on the ground, within 780 of her, looking at her | lightning straight ahead for as long as its file says |
| `DISCHARGEAIR` | in the air, with her standing still exactly where it would strike: in a box in front of and under it, 40 larger than the lightning (0x5C8F78) | lightning down to the side |
| `DISCHARGETARGETED`, `D_AIR_TARGETED` | with her over one of the level's floors, within 1200, once she has kept up Space Jumps for 5 seconds; the one on the ground also when she hangs from the Grapple Beam more than 800 away (0x5CAE74) | its neck turns to where she was when it began, a little ahead of her in a Space Jump, and then the lightning goes there |
| `PULSE`, `PULSEAIR` | with her within 800, and not in a jump, but for a Space Jump; none while one is still out (0x5C0B18). The one on the ground not where she could be climbed to | a ring goes out from it in half a second, slowly at first, and hurts once |
| `MINES` | in the air on one of its three paths, with her over one of the level's floors (0x5C09D4) | the Alpha's mines ([alpha.md](alpha.md)), as it flies along. In play it left three |
| `GIANTMINE` | in the air, with her over the same of the level's floors as it, or where the ground would be electric; not while she keeps up Space Jumps (0x5C6110). Only an evolved one | the giant mine of the Evolved Alphas ([alpha.md](alpha.md)), 80 below it, from an action of its own and without flying about first |

The aimed ones come before every other attack but landing and taking off (0x312BE8). Samus has neither the Space Jump nor the Grapple Beam here, so in this arena neither ever comes; the test sets the 5 seconds to 0 to see them.

No evolved Gamma is in this arena: the test tells this one to use the giant mine.

**The lightning is a turned box** that goes along with its mouth; what it touches is in [collision.md](collision.md).

**The pulse** is an actor of its own, `CGammaElectricPulse`. Its size goes as 2t⁴ / (t⁴ + 1), and at each step it hurts the first of Samus's colliders within it that takes any harm. Its particles end at four fifths of its way, and its model fades to a fifth.

**On its mouth** (0x311EC4) four effects are on for as long as its action has "Gamma FX Mouth", the scripts `OnFXMouthStart` and `OnFXMouthEnd` with them. **On its shell** (0x312074) a part of its model is shown while its action has "Gamma FX Shell", and comes and goes in half a second. In the attacks above no action had that one, so it was only compared with the original, never seen.

**An action may protect its core** for a time that it names (0x311DBC, the action's event 27); the longer of two counts.

## In its lair

Two of Area 3 wait behind a valve, `Gamma_003` and `Gamma_006`, in an action with the tag "Gamma In Lair". The level's script tells each the place of a block and a function of the level.

- **It can be heard**: a cry of its script's choice at once, then after every 4 to 8 seconds, drawn (in 0x313A94).
- **It comes out when that block is uncovered or breaks.** The game tells the last boss that came out of the store of each such block (0x180FC4), which only a Gamma heeds (0x311068): within 0.1 of its place the fight counts as found (0x2E7488), and the function is called. That opens the valve and has it leave. Its last action there has another begin at its end (number 20, 0x352508), so it flies out by itself. One block goes by a bomb from below, the other by one laid on top of it.
- **After that it is no longer in there.** The function turns off the point that made it and turns on another in the open, which the save keeps: come back later, and it fights at once.
- **`Gamma_003` spares her in the passage below its cave.** Two triggers of the level ask for the last boss (`Game.GetBoss` 0x22283C) and tell it whether to attack.

Test in the game itself: `gamma_in_lava_lair` and `gamma_in_its_lair`.

## Fleeing through valves

`Gamma_004`, `Gamma_005` and `Gamma_007` of Area 3 fight in several caves, one after the other. Which cave comes next is told in [arenas.md](arenas.md). Code: `src/game/world/gamma_valve.h`, and `CGammaGotoValveAction` in `src/game/behavior/gamma_behaviors.h`.

- **When it wants to** (0x312E3C): it has lost enough, by a share of its life that the level's script sets anew for each cave (first at 60 percent, then at 30); or the fight in that cave has lasted a set time, and Samus's energy is low enough. In the air it has to land first, and frozen it has to have attacked once on the ground. The time is no reason twice in a row.
- **To which valve** (0x310CCC, 0x5AD9A4): the nearest that Samus doesn't stand in front of. If she is between it and every valve, it goes on fighting. If she steps in between later, it lets go of its plan for a while.
- **Into it** (0x28ADD4, 0x311130): it walks to a set distance from the valve and crawls in, by "usevalve", or "frozenusevalve" under ice. **While nobody sees it, it waits halfway in** (the action's event 24), for good by its file, until Samus looks.
- **What the next one comes with** (in 0x311130, 0x5E5814): the life it has then, but at least the share at which it flees, and at least three tenths. So hits while it flees gain nothing below that. It recovers up to there and no more (0x3118F4).
- **Out of it again:** the valve in the next cave plays "delay" once it is on the screen (0x381898), and the Gamma breaks out there. A hit in that moment can bring its life to nothing, but it dies only after its entrance, as that action has the tag "Ignore Death".

Tests: `gamma_valves`, all of this with drawn places, lives, times and settings, against the original; in the game itself `gamma_004_flees`, `gamma_005_flees` and `gamma_007_flees`.
