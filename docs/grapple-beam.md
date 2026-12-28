# The Grapple Beam

What of it is in the program: the points that it can take hold of, that her aim finds them, and that its gun comes into her hand by itself. The beam itself doesn't fly yet, so the fire button does nothing while its gun is in her hand; R held fires missiles as ever.

## What it takes hold of

An actor with the part "GRAPPLEPOINT" (`CGrapplePointComponent`, 0x78F710; `src/game/world/grapple_point.cpp`). Its settings (`CCharClassGrapplePointComponent`, 0x78F594) name one of five kinds:

| kind | what it is for | where a line from her takes hold (0x3982C0) |
|---|---|---|
| Swing | she swings from it | from below: the normal there points down by more than 0.5 |
| Hang | she is drawn to it and hangs at it | nearly level: at least 0.96 of the line's direction is to the side |
| Movable | a block that she pulls along | as level, and only at the collider of the side that she stands on, "CollisionHitLeft" or "CollisionHitRight" |
| PullOff | a block that she pulls off | more level still, 0.98, and only at its collider "Hit" |
| AI | a part of a creature | only at its collider "GrapplePoint" |

- **It must be near enough:** from her muzzle ("DC_FXMuzzle") no farther than the tunable "m_fMaxLength" of `CTunableGrappleBeamComponent` (0x398430).
- **The light at a point is there from the start,** with or without the beam: the effect "glow" of its actor file, unless `m_bAutoEnableGlow` says no.
- **The model of one to hang from stays upright,** however its actor is turned in the level (0x3A6AC8). How it is turned says where she can take hold.

Left out: who holds it, how far it was moved, and what the save remembers of a block that was moved or pulled off.

## The aim finds one

In each step of the aim's line (0x29F608, [movement.md](movement.md), "The laser"), once she has the beam and the line ends at a point that the beam takes hold of and reaches:

- The gun "grapplebeam" is chosen by itself, and as the line leaves the point it is chosen no more.
- **The line takes that gun's colors,** which are in the tunables `CTunableAim`: one pair while it ends at such a point, one for when that gun is in her hand and it doesn't. "lockon" is lit at her muzzle, but the sound of a creature that was found isn't played.
- When she locks on to someone, or no longer aims freely, that is over (+0x251 of the aim).

This is all that the original shows of it, and ours adds nothing.

## A gun that comes by itself

`CGunComponent::choose` (0x2A8A58), for the aim (1) and for a lock (2, only the queen's fight asks for it; not ported).

- **It comes at once** if she isn't charging (less than 0.01 seconds) and the gun in her hand fired more than 0.2 seconds ago (0x5CC14C). Else it waits (+0xBC), and is looked at again in each step (0x34CE40).
- The gun of before is kept (+0xB8). **It comes back** (0x2A8DC8) from the Grapple Beam's own step (0x2D68B4), once nobody is locked on, the aim is at no point, and no shot of that gun waits to leave.
- A gun that she chooses by a button, and a reset of the player, forget both.
- **Her script hears of each change** ("OnBeamWeaponChanged", "OnMissileWeaponChanged"), and makes the sound of it. It is told when a beam came by itself, or while a level is read: then there is no sound.

With the button `grapple_beam` ([config.md](config.md)) she takes the beam in her hand herself, and it stays.

## Tests

- `aim_laser` compares the line with points of every kind drawn before her: what is chosen, by whom, the colors and the effect.
- `guns` compares how guns are chosen, wait, and go back, among all that it did before, and what her script is told.
- `grapple_in_play` aims at the block in Area 1: without the beam, with it, with R held, off the block, and with L let go.
