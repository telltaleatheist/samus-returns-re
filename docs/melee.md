# Samus's melee: the blow with her cannon

Her part "ABILITY" does it (`CAbilityComponent`, `ability_component.h`; record 0x77A658, vtable 0x6CFF78, 0xD4 bytes), the same that holds her Aeion abilities in the original. It hears the button by a listener of its own at the
input part ([input.md](input.md)), and goes over to whoever plays, Samus or the ball ([entities.md](entities.md)). Its settings are a `CCharClassAbilityComponent` (record 0x77B2C4, vtable 0x6DB0DC, 0x3C bytes): whether she aims at what
a blow threw back, and an effect and a sound for a kill.

## When she strikes

Each step (0x309840), but not in a cutscene, and not while her input part is ignored:

1. **The button** (0x301174) asks for a blow when it is pressed; to hold it does nothing.
2. **Whether she may** (0x3017F0):
   - not in an action with the tag "Ignore Melee";
   - not before `min_time_between_melee` is over since the last blow began (`CTunableAbilityComponent`, 0.83 seconds in the game's file);
   - as the ball only where Samus has room to stand up, and never inside the queen.

   A press that comes in an action with the tag "Turn" is kept: she strikes once the action lets her. One that comes too early for the time between blows is lost.
3. **The blow** (0x3009F0). The ball becomes Samus first, and the blow follows as soon as she is there. The action (0x305A7C) is "meleemb" out of the ball, "meleehang" at a ledge, "meleefall" in the air, and "melee" otherwise. The same one again
   is started by way of "relax". If she is still turning she looks at once to where she turns, except at a ledge.
4. **While it goes on** (0x300E40): it lasts as long as the action has the tag "Melee". In the air it ends when she turns round: then she plays "fall". When it is over her colliders are as in their file again (0x35FFF0).

The action's own files say how she moves meanwhile: on the ground she stops.

## Whom it strikes

While the action has the tag "Melee Damage" with "CheckCollider", her collider "Melee" is tested each step against what can be hit of enemies (0x304934). Whoever owns a collider that it touches is struck, but once a blow, and only from where she can
reach (0x309498): ahead of her or above, and not much lower. Of a few whose AI says so (its settings' +0x114 and +0x115), and at a ledge of whoever doesn't fly, none behind her at all.

What comes of it (0x302DFC) is decided by who it is:

- **Nothing** for the dead, and in an action with the tag "Ignore Melee Hit". Such a one can still be struck later in the same blow.
- **A creature** answers by its AI's settings (vtable +0x3C). The usual one answers nothing (0x5BAA44). The hornoad (0x5C4EB0) and the gullugg (0x5C4E50) are pushed, unless their action has the tag "Allow Crazy", as while they charge: then the blow was
  **in time**. What becomes of it is below.
- **A frozen creature** takes a hit with as much damage as it has life ([freezing.md](freezing.md)), also in an action with the tag "Ignore Melee Hit".
- **A thing** whose life part is open to melee takes a hit with a damage of 1000 (0x3041C8).
- **One that blocks** (no creature that is ported does) makes her play "meleefail", at a ledge "meleehangfail". Only while she has the part that aims (her +0x1A8).

After a blow in time she may strike again at once. If her action has the tag "Melee Success Action" and she isn't in the air, she plays the action that it names, with "back" at its end when the creature is behind her and there is one, and her gun is
charged in full ([shots.md](shots.md)). Her aim is locked on that creature then ([movement.md](movement.md), "She is locked on a creature"); while it is, a blow that is blocked shows nothing (0x3030C0).

## What becomes of the creature

- **In time it is thrown back** (0x301E04, its AI's vtable +0xE0, 0x255ACC): it turns to her, and plays "crazyinit", or "crazy" without one, which it stays in until its AI has it end ([attacks.md](attacks.md)). Not in an action with the tag
  "Ignore Crazy".
- **Out of time it is pushed** (vtable +0xE4, 0x255E28, with 0x25BC64): it plays "push", and turns to her. While it is "Crazy" it plays "crazypush" instead, and when it was pushed less than 2.2 seconds
  before, "pushshort" goes first. Not in an action with the tag "Ignore Push".
- Of each such action one with "left" or "right" before its name goes first: the side away from her (0x5A0584).
- **It is kept off her** (the end of 0x302DFC): in 0.03 seconds, whatever its action does meanwhile, it is brought to where her collider's reach ends, but never nearer to her than it is. One that stands on the ground stays at its height.
- **The effect** "melee", or "meleesuc" in time (0x301920), is fired there, and points to where the creature goes: with what its action moves it from first to last.

## What a blow keeps off

A hit that comes from someone while she strikes asks the blow first (0x3099DC, from her life part's hit, 0x384C94). It is kept off her (0x5AD58C) when

- her action has the tag "Melee Damage" just then,
- who hits stands where the blow reaches, and
- its action has the tag "Attack", but not "Cant Be Blocked With Melee". An AI may refuse (vtable +0xA8); no ported one does.

Then she loses no energy, isn't thrown back and doesn't turn, and nothing keeps the next hit off her. The blow ends, and strikes who hit her as if it had touched them (0x308D14): a hornoad that jumps into it is thrown back. A hit against which
nothing helps (`Hit::m_whatever`) goes through.

## A counter against a boss

A boss isn't thrown back. Its attack's action has the tag "Attack Fail Action", and a blow in time ends that (0x5ACD34 says whether, 0x307B88 does it). It comes to the same whether the blow touches it or it touches her while she strikes.

- **In time** is within the tag's `SyncBlockWindowTime` from where the blow began, or 0.34 seconds without one (`m_fSynchronizedBlockTime`). It and she must look to different sides, it must be a boss by its settings, and the tag has to name an action (`SyncBlockAction`). With `Collider` in the tag, it has to be one of those of its colliders.
- **She** turns to it, plays "block", or "blockhang" as she hangs, loses nothing, can't be hurt for 0.03 seconds, and shows the effect of her part once in a quarter of a second. Unless she is in the air, she aims at it with a full charge.
- **It** (0x325634) begins `SyncBlockAction` when she can take hold of it, else `SyncBlockNoGrabAction`. For the first it turns square to her and comes to where its joint `DC_Grab` is level with her, if the file asks for that; a wall in the way stops it at nine tenths of the way there. For the other it only straightens up.
- Then she may shoot it, which begins the hold: [smart-objects.md](smart-objects.md), "The melee's hold on a Metroid".

## Not ported yet

- **A creature that isn't frozen and takes a hit** instead of being pushed (its AI's vtable +0xE8, 0x255E08 with 0x2560EC, and +0xF4, 0x2560D4). And that one is brought to a height that fits her blow (0x258418, 0x345DB4).
- **Swarms** ("CONTROLLER", "BILLBOARD") that a blow touches: 0x125C50, 0x125F30.
- **Of a counter against a boss:** what the Energy Shield does besides (0x372264), and the script "OnShieldSynchronizedBlock". And the Energy Shield, which keeps hits off by itself (0x5B7588, 0x37A508).
- **Effects:** the trail ("meleetrail", "meleetrailend", by 0x1C5C40) and what a blow shows besides where it hits (0x3044EC, 0x30504C). And the sounds, which are the scripts "OnMeleeAttack", "OnMeleeAttackPush", "OnMeleeAttackCrazy", "OnMeleeAttackImpact" and
  "OnMeleeAttackBlocked".
- **That a blow ends other things:** the Grapple Beam (0x2C8394).
- **The electric blow**, which the Lightning Armor makes of it, and what it costs (0x3BC088).
- **The abilities:** which there are (0x3004B8, "AddAbility"), choosing one (0x307364), turning it on and off (0x3092A0, 0x3080C0, 0x307A68, 0x308514, 0x305E14), and what the scripts ask about them (0x305D48, 0x302968, 0x306860, 0x30761C). None is
  there, so none is ever active.
- **As the ball during the Spider Ball's boost** she can't strike (its +0x284 at 3): the boost isn't ported. While it holds on to a wall (2) she can't either, and that is asked; on oil and on something that turns she may.
- What the tutorial of the melee waits for (0x22DB04).

Checked by `countered`, against the original's answer whether it counters a boss, where that puts the boss and whether she can hold it then, by `alpha_grip`, in play against the first Metroid, by `melee`, against the original's whole step, by `melee_hits`, against the original's strike, and by `melee_in_play`, in the first level.
