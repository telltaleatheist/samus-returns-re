# Life, and what a hit takes from it

What can be hurt has a life part: creatures, Samus, doors, and things that some weapons break. The entity keeps it at +0x12C. A shot tells it of the hit, and it alone decides what comes of that.

## The classes

| class | made from | where it is |
|---|---|---|
| `CLifeComponent` | `CComponent` | `life_component.h` (0x79B0C8, vtable 0x6CDB08, 0xB4 bytes) |
| `CCharacterLifeComponent` | `CLifeComponent` | `life_component.h` (0x79AF34, vtable 0x6D80C0, 0xC0 bytes): creatures and players |
| `CItemLifeComponent` | `CLifeComponent` | `item_life.h` (0x790ED0, vtable 0x6D1F14, 0xC8 bytes): things |
| `CEnemyLifeComponent` | `CCharacterLifeComponent` | `enemy_life.h` (0x79AFC0, vtable 0x6D347C, 0xF4 bytes): the creatures that fight Samus |
| `CBossLifeComponent` | `CEnemyLifeComponent` | nothing goes through it ([alpha.md](alpha.md)) |
| `CLarvaMetroidLifeComponent` | `CEnemyLifeComponent` | `larva_ai.h` (vtable 0x6DB878, 0xFC bytes): [larva.md](larva.md) |
| `CPlayerLifeComponent` | `CCharacterLifeComponent` | `player_life.h` (0x79B154, vtable 0x6D4F98, 0xF8 bytes): Samus, and the same part goes along to the ball |
| `CDoorLifeComponent` | `CItemLifeComponent` | `door_life.h`: [doors.md](doors.md) |
| `CDoorShieldLifeComponent` and from that `CDoorSpazerBeamLifeComponent` | `CItemLifeComponent` | `door_shield_life.h`: [doors.md](doors.md), "Shields" |
| `CPowerUpLifeComponent` | `CItemLifeComponent` | not ported |
| `CBillboardLifeComponent` | `CLifeComponent` | each hit goes to one group of a swarm: [swarms.md](swarms.md) |

An entity whose life part isn't ported has none in ours: a shot ends at it, and nothing happens.

## What the part keeps

- **How much life it has and can have** (+0x38, +0x34), from its actor file, or from the inventory's "ITEM_CURRENT_LIFE" and "ITEM_MAX_LIFE" as it is made ready to play (0x2C1344) and when "InitFromInventory" is called (0x2C1348). It is always between none and all (0x2C1E80).
- **Its state** (+0x51): new, alive or dead. A creature without life dies in its next step (0x3B6A58), not at the hit, unless its action has the tag "Ignore Death". The dead who get life are alive again.
- **What keeps it from being hurt:** `SetInvulnerable` (+0x48), `SetInvulnerableFor` (+0x4C, seconds), `SetInvulnerableWithReaction` (+0x50), the seconds at +0x3C, and the tag "Ignore Damage" of its action. With `m_bCurrentLifeLocked` (+0x40) it keeps 1 of its life.
- **When it dies** its colliders leave the space, unless `m_bDisableCollidersOnDead` is off (0x2C1CA0), the spawn point that made it hears of it ([spawning.md](spawning.md)), and so does its own script, by `OnDead`. Only two of those do anything: the one of the Diggernaut of Area 7 begins its last scene ([diggernaut.md](diggernaut.md)), and the Zeta's has the camera go to it when it dies in a hold.

## How a shot hurts

A shot that touches an entity goes through these (`shots.cpp`, `hit_entity` and `hurt`):

1. Whom it met before it flies through (0x5471A0).
2. The life part says whether the shot goes on behind it (its vtable +0x90): the Wave Beam, the Spazer Beam and the Plasma Beam go through a thing, only the Plasma Beam through a character (0x2C12F4, 0x3B6848). It may also say that it isn't hit at all.
3. Nothing is hurt that is dead or about to go. A thing that this kind of shot can't open takes no harm (0x547368).
4. The shot's damage is multiplied: by the tunable number `fWeaponBoostDamageMult_` with the name of who is hit for one of the Beam Burst (0x328900), else by the charge's factor for a charged one; and by one more factor for Metroids and the queen. **The product stays in the shot.** One that flies on is multiplied
   again at the next it hits.
5. The part is told of the hit (its vtable +0x8C) with a `Hit`: damage, who shot, where, and the kinds of weapon (`damage_source.h`). It may change the place, which the shot takes back.

What comes back: 0 nothing, 1 hurt, 2 no harm, 7 it can't be hurt now, 12 the shot flies on; of a door 8, it opens, and 9, it would later.

**A thing** (0x334FFC) loses no life. The factors of its settings for each kind of weapon are multiplied into the damage. When one of the kinds is among those that open it (`AddDamageSource`), a rule that was given to it decides whether it goes. Nothing ported gives it one.

## The enemies

**How much life** an enemy has isn't in its life part. Its AI's settings have a name, `sLife`, for example `fLifeHornoad`; the tunable numbers of the group "Life" (`CTunableCharClassAIComponent`) have the life by that name, 0 for one that isn't there (0x5BABC8). It is taken as the enemy is made ready to play and each time it comes out of the store (0x363584, 0x36394C). For an AI whose class isn't ported ([ai.md](ai.md)) the name is read from its settings as the file has them.

**A hit** (0x3648F8):

1. Nothing happens to one that can't be hurt, whose action has the tag "Ignore Impact", or when Samus is dead.
2. The factors of its settings for all the kinds of the hit are multiplied into the damage (0x5C4CE0). A power bomb takes all its life, unless `bShouldDieWithPowerBomb` is off. So does a charged shot, unless it is of the Ice Beam, while its action has the tag "Crazy": the charge of the hornoad and its like.
3. The dead, and those with the tag "Invulnerability", lose nothing.
4. **It turns to who hit it** (0x363B04), at once, and stands looking there. It doesn't when both are of one side, when `bIgnoreRotateToInstigator` is on, when its action has the tag "Ignore Rotate To Instigator" or "Ignore Rotation", when the hit says not to (+0x0F), or when it is hit from behind and has an action "turn180". A creature of the class `CSideEnemyMovement` that doesn't follow the ground keeps its angles always, so a gullugg goes on as it flew. The hornoads of the first level have an action "turn180", so they leave it to their AI.
5. It loses the damage (0x2C1EE0). At none left it dies at once, unless its action has the tag "Ignore Death". Else it may play an action (0x3646FC): the hit's own, the one that the tag "Tweak Impact Animation" names, or, hit from behind and not turned by that, `m_sImpactBackAnim`. **Hit from the front it plays nothing**; `m_sImpactAnim` isn't asked for here. None is played with the tag "Ignore Reaction", or from behind by one that has an action "turn180".
6. **Its AI hears of it** ([ai.md](ai.md), "Hits"). A hit of the Spider Boost alone takes all its life, unless its AI's settings say otherwise (+0x98).
7. When it was hurt and the hit is of the kind "BLOOD", it bleeds (`system/fx/generic/blood.bcptl`), if it has an effects part. Its model flashes for `fDamageFXTime`, 0.15 seconds (0x363230): the fourth number of each material's first mix color goes to 0, and then to 1 (0x3635C4). Only one with an effects part flashes. With `m_bUseImmuneFX` on, as it is when a file says nothing, the material `immune.bcmdl` that all share lies on it for that time instead (0x26694C): so flash the larvae, the hatchling, Fleech swarms, Arachnus and the ball it makes of itself, and the Diggernaut. The other bosses show it by their colors, and every other creature by the plain flash. Despite its name the material says that something was hurt; what can't be hurt doesn't flash at all. The number for the next cry of pain is drawn from the game's random numbers, though the script that would cry isn't ported, so that later draws are the original's.

**Its death** (0x363F30): the colliders leave the space, it stops, and it plays an action: the one that the tag "Tweak Death Action" names, from the frame that it says; or in the air `m_sDeadAirBackAnim` from behind, else `m_sDeadAirAnim`; or `m_sDeadBackAnim` from behind, else `m_sDeadAnim`, with "left" or "right" before the name if it has such an action and isn't one that is seen from the side (`CSideEnemyMovement`). From then on Phase Drift slows it by a number of its own. The action itself takes it away: its event of kind 60 says in how many seconds the entity goes, or at once ([animation-trees.md](animation-trees.md), "What an action sets off").

## The shield

`CEnemyShieldComponent` (0x790DD0, `src/game/world/enemy_shield_component.h`), a part of its own beside an enemy's life. It keeps off every hit until it is hot through.

- **Who has it:** the black wallfires (7 in Area 2's `s025_area2b`, 7 in Area 9), the blocking plants (one in Area 2, more in 3 and 6), the [adamant gravitts](ai.md) from Area 3 on, the [blob throwers](ai.md#the-blob-thrower), and in later areas the black kinds of the wallfire with balls, the autoad and the autrack. None in Area 1.
- **A hit** (0x396A24) says how hot it can make the shield and how much of that it adds (its +0x6C, +0x70). The shield's own factor, `m_fFractionOfHeatMultiplier`, is multiplied in. Below 1 the hit does no harm. At 1 it is through: the hit counts, and so do those that follow while it stays that hot.
- **Only the Beam Burst and a Power Bomb** can make it that hot, so nothing else gets through. The Wave, Spazer and Plasma Beams warm it, but not to a third.
- **It cools** (0x396750) by 0.6 a second by the game's file, and by 3 once the enemy is dead. As it gets hot the model turns yellow, and then red, and hums.
- **Not every shield is heard to hum.** Every one asks for the sound once it is as hot as it gets, but only a creature's own actor file loads it, and the blob thrower's and the blocking plant's don't list it. Those of the adamant gravitt and of the black machines do. No level's list and no script loads it either, so a plant hums only while one of the others is there. Ours does the same, and says in the log that the sound isn't loaded.
- **Left out:** a sound without a name that scripts are asked for (`Sound.BlockSound`).

## Samus

Everything that hurts her comes in at one door: her part's `hit` (0x384C94) with a `Hit` that says how much, of which kinds, by whom and where.

1. **The game's mode.** In the Fusion mode the damage is multiplied by the tunable `m_fFusionDamageMult`, else in the hard mode by `m_fHardModeDamageMult`. In the cartridge's table they are 4 and 2 (in the code 2 and 1.5). What levels do is left as it is: spikes, brambles, heat, poison, lava and the fleech swarm.
2. **Her suits.** With the Gravity Suit nothing comes of heat, lava and the fleech swarm; with the Varia Suit alone, of heat. Other harm is multiplied by the suit's factor, only the Gravity Suit's when she has both. Poison is never made weaker.
3. **Nothing happens** while she can't be hurt, during an action with the tag "Ignore Impact", when she is dead, or when whoever hits her is dead. A hit may be marked to hurt her even so (+0x0D), as most of the levels' are, but not when she or who hits her is dead.
4. She loses the damage. For spikes a random number is drawn, for one of two sounds.
5. **From then on nothing hurts her** for `m_fImpactInvulnerableTime` (+0xC0), also when the hit took nothing. A hit without reaction (+0x0E) gives her no such time: the poison of the first level takes its share every half second.

**What a hit looks like and does to her** (0x38493C and what it calls):

- **She turns** to the side of who hit her (0x3B68D8), unless her action keeps her angles, has the tag "Ignore Rotate To Damage" or "Climbing", or the hit says not to (+0x0F).
- **She is thrown** away from there and up (0x383648, 0x2DEB50), with `m_fImpactImpulseX` and `m_fImpactImpulseY` of her movement, or `m_fImpactAirImpulseY` in the air. A hit says how hard (+0x74): these numbers, the `Hard` ones, halfway between, or one and a half of the hard ones. Every trigger's hit has the first.
  **By spikes whose place is higher than hers she is thrown down**, at 0.3 of the speed.
- **She plays** `m_sImpactAnim`, or after a hard hit `m_sImpactHardAnim`, or the action that the hit names; then she isn't thrown. What her gun was about to fire isn't fired.
- **She flashes** (0x382CF0) for as long as nothing hurts her: red for 0.3 seconds, then white for a tenth of a second and as usual for the next, and so on. A hit that took nothing makes her flash white from the start. One without reaction makes her red for 0.3 seconds. These are the two mix
  colors of eight materials of her suit (0x404920).

**Who is told of a hit that takes energy, in this order:** who listens to her energy, as it is set, the HUD's number among them; what 0x2C19B8 tells; then who listens to hits (0x385158, the list at the game's +0x174C), with whether she reacts to it; then come her flashing and her reaction, and her death, if none is left.
A Reserve Tank fills her up before who listens to hits is told. In ours only the HUD listens to hits (0x4F7808): [menus.md](menus.md), "The HUD".

This is the way out of spikes. In the test in the first level she drifts against the spikes on a shaft's wall, loses 7.5 with the Gravity Suit, is thrown off at 700 and is out of them two steps later, before they would hurt her again.

**Her life and her tanks** (0x3840C4, 0x382A84): a new amount within 0.00001 of the old one changes nothing. Else her inventory has it at once ("ITEM_CURRENT_LIFE", "ITEM_MAX_LIFE"), and the full tanks of 100 are counted; scripts ask for them with "CurrentTanks". Then those who listen are told, among them the HUD ([menus.md](menus.md), "The HUD").

**After a reset** (0x383424) nothing hurts her for a quarter of a second. She stands, still, in her usual action, and what was pressed and aimed at is forgotten. When her step ends that time, it also takes back a `SetInvulnerable` from elsewhere.

**Dead at once** (0x385CE0): a trigger or a script can end her without a hit.

**Her death** (0x383D14), at no energy or at once:

1. What every part does (0x2C1CA0). It turns her colliders off only for who is marked to leave the level's space (+0x84).
2. She stops flashing and plays `m_sDeadAnim`, unless the hit says not to (+0x1C).
3. Her movement gets a way of its own for the dead (0x2CC310; [movement.md](movement.md), "Samus hangs from an edge"), so no fall begins over that action. She goes on falling and landing.
4. The scripts' `OnPlayerDead` is called, with her name: that of `guicallbacks`, of `logiccallbacks` and of the level.
5. In the mode INGAME nothing hurts her from then on, and the end begins that leads back to the last checkpoint ([checkpoints.md](checkpoints.md), "After her death").

**A hit may turn her** as it likes: it names a function that finds the angles (its +0x14). Only the Diggernaut's drill does it, so that she looks the way it goes ([area4.md](area4.md)). `Hit::m_turns_to`.

**Alive again** (0x384094), by any life above 0: her movement goes back to the usual way.

**Her Reserve Tank of energy** (0x382A18, `lost_all`) helps within the hit that takes the last of it, before anybody asks whether she is dead: so nothing of her death comes, and what follows in that hit finds her alive. It doesn't help in a place of
hazard, nor where it is hot unless she has the Varia Suit ([gift-bags.md](gift-bags.md), "The Reserve Tanks"). `player_life` compares it.

**A hit on her way into a narrow gap** (the tag "Convert To Mb On Damage", 0x385B3C) makes her the ball at once (0x1F2074), in place of throwing her back: she couldn't stand there. One while she becomes the ball from a crouch ("crouch2mb", 0x3849D4) does so too, and throws her back.

**Not ported of her part**, by what it does:

- Of her death: an action that the hit names for it (its +0x5C; nothing ported
  sets it), the level's `OnPlayerDeadControl` while the game's +0x154 is set (nothing sets it: [checkpoints.md](checkpoints.md), "What isn't ported"), and two lists for other bosses that are emptied (0x3A3984, [checkpoints.md](checkpoints.md), "Before a boss").
- Who else is told of her life (the game's +0x16B0).

## What isn't ported

- **Of the enemies:** what its target part answers; the sparks of a hit by fire and its blood, neither of which has a file on the cartridge, and no actor file names another blood (its effects part's +0x5C).

- What the gun hears of a hit (`show_hit_on`, 0x548ABC).

## How it is checked

`life`: a character's part and a thing's, with fields drawn among the borders that the code compares with: each function above and each call and event, and after each all that the part keeps. Stood in for: the action's tags (0x1ED38C), the inventory's amounts (0x368CD8, 0x1C895C), who plays
(0x1A5654), the colliders going in and out (0x35ECA0, 0x35EF70), where it was made (0x2C1148), a part's own calls (0x249A14), looking for a part by its name (0x1E9878), and an entity's end (0x1D71EC).

`enemy_life`: an enemy's part, with settings, tags, actions, places and sides drawn: hits, deaths, steps, and its beginning, each with the colors of a model of two materials. Its head names what is stood in for and what is left out.

`player_life`: Samus's part, and the action of a trigger's condition that hits it: hits of every kind with suits, modes, tags, times and marks drawn, life and tanks set to amounts near the old one, resets, steps, and harm that grows; where she looks, how she is thrown, which action begins and the colors of her suit. NaNs are drawn too, where a compare decides. Its head names what is stood in for.

`samus_in_play`: Samus is put between walls with spikes in the first level, where she can't get on foot, and drifts into them. They take 15 by the level's file less the Gravity Suit's share and throw her back, she turns red and flashes white, and she is out of them before they hurt her again. Before that she shoots a hornoad where the first one's spawn point says, until it is dead. Back again, it gets missiles: 100 by the tunable numbers and twice that by its actor file, so one is enough. One that it survives makes it flash like a shot does.

`shots_hurt`: shots of every beam, plain, charged and of the Beam Burst, at four in a row with a character's part, a thing's or none, dead, about to go or not to be met. Compared: what each part is told, bit by bit, and what the shot keeps. Stood in for: the part's own answer to the hit, the look-up of the tunable
number (0x5A4CDC), the classes (0x1EB828), the picture of the hit (0x547920). There is no gun. Not in it: grapple points, swarms, and "None" without a life part met twice, where the original reads through null.
