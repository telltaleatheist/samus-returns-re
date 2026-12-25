# Life, and what a hit takes from it

What can be hurt has a life part: creatures, Samus, doors, and things that some weapons break. The entity keeps it at +0x12C. A shot tells it of the hit, and it alone decides what comes of that.

## The classes

| class | made from | where it is |
|---|---|---|
| `CLifeComponent` | `CComponent` | `life_component.h` (0x79B0C8, vtable 0x6CDB08, 0xB4 bytes) |
| `CCharacterLifeComponent` | `CLifeComponent` | `life_component.h` (0x79AF34, vtable 0x6D80C0, 0xC0 bytes): creatures and players |
| `CItemLifeComponent` | `CLifeComponent` | `item_life.h` (0x790ED0, vtable 0x6D1F14, 0xC8 bytes): things |
| `CEnemyLifeComponent`, and from it `CBossLifeComponent` and `CLarvaMetroidLifeComponent`; `CPlayerLifeComponent` | `CCharacterLifeComponent` | not ported |
| `CDoorLifeComponent` | `CItemLifeComponent` | `door_life.h`: [doors.md](doors.md) |
| `CDoorShieldLifeComponent` and from that `CDoorSpazerBeamLifeComponent`, `CPowerUpLifeComponent` | `CItemLifeComponent` | not ported |
| `CBillboardLifeComponent` | `CLifeComponent` | not ported |

An entity whose life part isn't ported has none in ours: a shot ends at it, and nothing happens.

## What the part keeps

- **How much life it has and can have** (+0x38, +0x34), from its actor file, or from the inventory's "ITEM_CURRENT_LIFE" and "ITEM_MAX_LIFE" as it is made ready to play (0x2C1344) and when "InitFromInventory" is called (0x2C1348). It is always between none and all (0x2C1E80).
- **Its state** (+0x51): new, alive or dead. A creature without life dies in its next step (0x3B6A58), not at the hit, unless its action has the tag "Ignore Death". The dead who get life are alive again.
- **What keeps it from being hurt:** `SetInvulnerable` (+0x48), `SetInvulnerableFor` (+0x4C, seconds), `SetInvulnerableWithReaction` (+0x50), the seconds at +0x3C, and the tag "Ignore Damage" of its action. With `m_bCurrentLifeLocked` (+0x40) it keeps 1 of its life.
- **When it dies** its colliders leave the space, unless `m_bDisableCollidersOnDead` is off (0x2C1CA0).

## How a shot hurts

A shot that touches an entity goes through these (`shots.cpp`, `hit_entity` and `hurt`):

1. Whom it met before it flies through (0x5471A0).
2. The life part says whether the shot goes on behind it (its vtable +0x90): the Wave Beam, the Spazer Beam and the Plasma Beam go through a thing, only the Plasma Beam through a character (0x2C12F4, 0x3B6848). It may also say that it isn't hit at all.
3. Nothing is hurt that is dead or about to go. A thing that this kind of shot can't open takes no harm (0x547368).
4. The shot's damage is multiplied: by the tunable number `fWeaponBoostDamageMult_` with the name of who is hit for one of three shots at once (0x328900), else by the charge's factor for a charged one; and by one more factor for Metroids and the queen. **The product stays in the shot.** One that flies on is multiplied
   again at the next it hits.
5. The part is told of the hit (its vtable +0x8C) with a `Hit`: damage, who shot, where, and the kinds of weapon (`damage_source.h`). It may change the place, which the shot takes back.

What comes back: 0 nothing, 1 hurt, 2 no harm, 7 it can't be hurt now, 12 the shot flies on; of a door 8, it opens, and 9, it would later. The enemies' part has more.

**A thing** (0x334FFC) loses no life. The factors of its settings for each kind of weapon are multiplied into the damage. When one of the kinds is among those that open it (`AddDamageSource`), a rule that was given to it decides whether it goes. Nothing ported gives it one.

## What isn't ported

- What scripts and spawn points hear of an end ("OnDead", 0x20F0F0; 0x38A35C), what a thing drops (0x2B6628) and the effect of its end (0x334ED8).
- The Energy Shield (0x59F588, 0x5A4760), which gives back what was lost.
- That a movement of the class `CZetaFireBallMovement` lets shots through (0x122F58), and that an AI part can say that the file's life doesn't count (its +0x814).
- That each creature of a swarm counts as met by itself (0x5B4FA0).
- The picture of a hit, and what the gun hears of it (`show_hit_on`, 0x548ABC).

## How it is checked

`life`: a character's part and a thing's, with fields drawn among the borders that the code compares with: each function above and each call and event, and after each all that the part keeps. Stood in for: the action's tags (0x1ED38C), the inventory's amounts (0x368CD8, 0x1C895C), who plays
(0x1A5654), the colliders going in and out (0x35ECA0, 0x35EF70), where it was made (0x2C1148), a part's own calls (0x249A14), looking for a part by its name (0x1E9878), and an entity's end (0x1D71EC).

`shots_hurt`: shots of every beam, plain, charged and three at once, at four in a row with a character's part, a thing's or none, dead, about to go or not to be met. Compared: what each part is told, bit by bit, and what the shot keeps. Stood in for: the part's own answer to the hit, the look-up of the tunable
number (0x5A4CDC), the classes (0x1EB828), the picture of the hit (0x547920). There is no gun. Not in it: grapple points, swarms, and "None" without a life part met twice, where the original reads through null.
