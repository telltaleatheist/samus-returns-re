# What the Ice Beam freezes

A creature that can freeze has a part for it, `CFrozenComponent` (0x78F2FC, vtable 0x6CF3C4, 0xA0 bytes; `frozen_component.h`), at the entity's +0x1B4. Its settings are `CCharClassFrozenComponent` (0x78F264). It is frozen in
every state but the first.

## A hit (0x2F3530)

The creature's life asks this part before it loses any energy ([life.md](life.md)), after its AI was asked about the hit; with the game's +0x155 before that. Nothing found sets that one.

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

A hornoad and a gullugg: 10 and 1.5 by the code; the game's own tunables say 10 and 0.75. A Metroid's last part always takes 1.5 seconds (0x2F3114), whatever its tunable says.

After a charged shot it is in state 3 or 6 for the difference between the two times, then goes on as after a plain one. Another plain shot begins the time anew, but not while a charged one's difference lasts.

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
- A frozen creature doesn't hurt Samus who touches it (in 0x384C94), and doesn't cry when it is hit (in 0x3648F8). Her aim doesn't stay locked on it ([movement.md](movement.md)).
- Nodes of [behavior trees](ai.md) ask for it: `CIsFrozen`, and those that wait for an action's end wait for this too.

## Left out

- **Its look:** the models of ice (0x2EF6D8, 0x2F0148), its colors (in 0x2F083C, 0x2F0C88, 0x2F0EC4, 0x2F2DAC, 0x2F3114, with 0x57D2A8), the material that some have over them (0x2F0504, 0x2F0AE8, 0x2F0A9C, 0x2EF5EC), the flash when a frozen one is hit (0x2F019C, 0x2EFEDC), what
  is gathered for it from the settings (0x3D2DC8) and put away (0x2EFB20); its effects "Frozen" and that of ice that bursts (0x748D50, 0x748D54), and the sounds (0x593378).
- **The pieces** that it goes to (0x26D768), and what it drops then (0x2B6278).
- **Those that differ:** what a Metroid (0x36A5F0) and a moheek (0x3374F0) do as they thaw (their AI's vtable +0x138); the glowfly's part (0x785F6C), which doesn't freeze while its AI's +0x8E0 is set (0x3B7590); the nodes `CSetAnimationForImpact` (0x28D038,
  0x28D204) and `CGammaIsFrozenCondition`.
- **Others with it:** that she stands on one (0x35EE08, and "Freeze In Frame" in 0x35F810), and her melee against one ([melee.md](melee.md)).

## Tests

`frozen`: drawn hits, steps and calls against the original's, and the three nodes. `enemy_life`: when the life asks the part, and the cry. `player_life`: that one doesn't hurt her. `gullugg_dive`: the dive's end. `frozen_in_play`: in the first
level a hornoad and a gullugg are frozen by her shots, plain and charged, thaw after their time and go on, and die frozen.
