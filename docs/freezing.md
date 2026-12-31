# What the Ice Beam freezes

A creature that can freeze has a part for it, `CFrozenComponent` (0x78F2FC, vtable 0x6CF3C4, 0xA0 bytes; `frozen_component.h`), at the entity's +0x1B4. Its settings are `CCharClassFrozenComponent` (0x78F264). It is frozen in
every state but the first.

## A hit (0x2F3530)

The creature's life asks this part before it loses any energy ([life.md](life.md)), after its AI was asked about the hit; with the game's +0x155 before that (`m_bIgnoreShellWithIceBeam` of `CPlayerInfo`, which is made off, 0x115B40). A script could set it; none of the cartridge's levels does.

1. An action with the tag "Ignore Freeze" keeps the whole hit off (answer 7).
2. One that is frozen already takes the damage times a factor (0x2F2BB4), and neither turns nor reels. The factors are tunables of `CTunableFrozenComponent`, one to a weapon; with the Beam Burst (0x80) three of the beams have their own. Of a hit of
   several kinds the first counts: ice, Grapple Beam, plasma, Spazer, wave, power, missile, Super Missile, Spider Boost, bomb. With `m_bIgnoreFrozenDamageMult` the factor is 1. By the code all are 1; what the game's own file makes of them wasn't looked at.
3. The Ice Beam (0x2) freezes it (0x2F0000), but not the hit of a spin attack (0x1000000), nor one that nobody made. **When it wasn't frozen, or has `m_bAbsorbIceImpact`, the answer is 1, and the life takes nothing off.** So the first
   ice shot only freezes, and those after it hurt.

## How long

| Creature | Seconds |
|---|---|
| each by its name, of 24 (0x2EED24) | two tunables: after a charged shot, and after any other |
| any other | 10 and 6 |

A hornoad and a gullugg: 10 and 1.5 by the code; the game's own tunables say 10 and 0.75. A Metroid's last part always takes 1.5 seconds (0x2F083C), whatever its tunable says.

After a charged shot it is in state 3 or 6 for the difference between the two times, then goes on as after a plain one. Another plain shot begins the time anew, but not while a charged one's difference lasts.

**A ramulken in its rush** (0x36DAA8) has "frozenball" and "unfreezeball" in place of "frozen" and "unfreeze"; the part keeps both names (+0x30, +0x34), and the rush puts them back when it ends (0x36D718). It ends a few steps into "unfreezeball", whose tag "Attack" ends there. The part asks whether the action of its present name still plays, so the ramulken moves again at once.

## The states (+0x44)

| State | What happens | What follows |
|---|---|---|
| 0 | it isn't frozen | |
| 1 | it thaws: action "unfreeze" | 0, when that is over |
| 2 | action "frozen" | 1, so long before the time is over as "unfreeze" takes |
| 3 | the same, charged | 2 |
| 4 | it goes to pieces and is gone at once | |
| 5 | it stands still in the middle of its action, which has the tag "Freeze In Frame" | 0 |
| 6 | the same, charged | 5 |
| 7 | action "frozen", when its settings have no `m_bShouldPlayUnfreeze` | 0 |

- **Its movement is off** from the first of these to the last, so it stands still at once, also in the air and in the middle of an attack. A gullugg that dives ends its dive without any speed (0x33079C).
- Which way it looks: a creature that flies or walks seen from the side is turned to the right (0x34E0F8), unless it walks along walls. Others keep their way, and with `m_bRelocateOnFrozen` stand upright (0x2BC654).
- **In the middle of an action** (5) its model trembles for the last third of a second (`m_fFrozenInFrameShakeTime`, `m_fFrozenInFrameShakeDistance`). It thaws only in a step in which the model trembles already, so a hit that
  makes it tremble anew can put that off. With the tag "Fall After Frozen" it then falls.
- With `m_bRestoreAnimationAfterFrozen` it goes on in the action that it was in, at the same time in it (0x2EF960).
- **When it dies frozen** it goes to pieces, without `m_bShouldDeadAsCasquery` it thaws and dies by its action.
- A frozen creature doesn't hurt Samus who touches it (in 0x384C94), and doesn't cry when it is hit (in 0x3648F8). Her aim stays locked on it for as long, once it is locked ([movement.md](movement.md)).
- Nodes of [behavior trees](ai.md) ask for it: `CIsFrozen`, and those that wait for an action's end wait for this too.

## Its look

`frozen_look.cpp`.

| State | Models of ice | Its colors | The effect "Frozen" |
|---|---|---|---|
| 3, 6: after a charged shot | both, the second shrinks from its size to a quarter | from the charged ones to the frozen ones | on |
| 2, 5: frozen | the first, which shrinks to `m_fNormalIceModelMinScale` of its size | from the frozen ones to the thawing ones | on |
| 7 | the same | the same | not begun |
| 1: it thaws | the first, at its whole size again | stay | ends |
| 4: in pieces | none | stay | stays |
| 0 | none | the usual ones | ends |

- **The ice** (0x2F0148) is one model or two that the settings name, held apart from the creature's own. Each step puts them where the creature's joint "DC_Ice" is, or without one where it is itself (0x2F0AE8). Only the joint's turn as seen from the side counts.
- **The colors** go into the second mix color of all of the creature's materials (0x57D2A8). They are the same for all creatures, from `CTunableFrozenComponent`. Some name one more material, `m_sExtraFrozenMaterial`, with colors of its own in their
  settings; those go into its third mix color, and how much of it is seen into the fourth number of the second (0x2F0504). As the creature begins to play it keeps what that material has (0x2EED24).
- **The effect** goes along with "DC_Ice" (0x2EF5EC). When it ends its last particles still fly. One that was frozen in the middle of an action bursts when it thaws ("explosion_ice", in 0x2F0EC4). The burst of the others belongs to their action "unfreeze".
- **A hit** makes the extra material alone flash (0x2F019C), for as long as the creature's own flash takes, and the colors stand still meanwhile. The end puts back what they would be (0x2EFEDC).

## Samus and a frozen one

- **She stands on it and is stopped by it.** While it is frozen, its action's tag "Freeze In Frame" says what its colliders are, and without that one "Modify Collider State" does (0x35F810, [collision.md](collision.md)). A frozen hornoad's "body" and "feet" are on the
  layer `CHARACTER_FROZEN` then, which is in the way of her as a floor or a wall is.
- **A blow kills it at once.** What the AI's settings say of a blow is for a frozen one always their +0xC0 (3, a hit, from the constructor 0x393670), and the tag "Ignore Melee Hit" doesn't help it (0x302DFC). The hit takes as much as the life that it has
  just then (0x3041C8).

## The pieces

- **It goes to five of them** as it dies frozen (0x2EFBB0): each is an entity of the actor "ice_casquery" out of the store (0x26D768), put where the creature is, or at the joint "DC_Ice" of the piece's own model if it has one. The model has four shapes, "OB_TrozoCarne01", "03",
  "05" and "06", of which chance shows one. `fly_off_in_pieces` in `src/game/world/flying_pieces.h`.
- **They are almost white,** unlike the blue ice that was on the creature: the model's one material shows its texture as it is, without light and without a color of its own, and that texture, beside the model, is nearly white. A blue one of the same name lies in `system/fx/textures`; it
  isn't used, as the model's own folder is looked in first. 0x26D768 sets no color.
- **What it leaves behind** is chosen then, too ([drops.md](drops.md)).
- **Each flies off** with a speed by chance: -1200 to 1200 to the sides, -100 to 1200 up, -100 to 3000 toward the viewer. It turns by 5 radians in a second about two axes, and is gone after two seconds.
- **How they move** is `CFakePhysicsMovement` (0x799D60, `src/game/world/fake_physics_movement.h`), in each step (0x38079C): the forces of the step, of which its weight (1500 down for each of its mass, 50) is the only one seen, change its speed, and that its place. No collider is
  asked for: whether it meets something is for a class that derives from it to say (vtable +0xFC). Its own (0x381008) says no, and only finds the angles along its way. So what it would do then never runs in the game: it is thrown back with a share of its speed, comes to rest after so many
  meetings with a floor, and lies down with angles of its own. That is ported and compared all the same.
- **Who else uses it:** the Alpha's and the Gamma's AI go to such pieces too as they thaw (0x309F34, 0x30FCD0), by the same function. No other actor file names the movement, and no class derives from it.

## Left out

- The node `CGammaIsFrozenCondition`.

The game asks a Metroid's AI as it thaws (its vtable +0x138), but the answer is an empty function (0x36A5F0), as for most creatures.

## Tests

`pieces`: how they move, and what a creature goes to. `frozen`: drawn hits, steps and calls against the original's, and the three nodes; with the colors, and where the ice is and how large. `enemy_life`: when the life asks the part, the cry, and that the ice flashes. `samus_locks`: that she stays locked on a frozen one. `player_life`: that one doesn't hurt her. `gullugg_dive`: the dive's end. `frozen_in_play`: in the first
level a hornoad and a gullugg are frozen by her shots, plain and charged, thaw after their time and go on, and die frozen, and five pieces of ice fly off, fall and are gone after their time; that the ice and the effect are there, and the ice melts; she stands on a frozen hornoad, is stopped by it, and kills it with one blow. `melee_hits`: the blow. `colliders_by_action`: the tags.
