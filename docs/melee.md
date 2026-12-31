# Samus's melee: the blow with her cannon

Her part "ABILITY" does it (`CAbilityComponent`, `ability_component.h`; record 0x77A658, vtable 0x6CFF78, 0xD4 bytes), the same that holds her Aeion abilities ([abilities.md](abilities.md)). It hears the button by a listener of its own at the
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
reach (0x309498): ahead of her or above, and not much lower. Of a few whose AI says so (its settings' +0x114 and +0x115; the second counts while she hangs, and the autrack has it), and at a ledge of whoever doesn't fly, none behind her at all.

What comes of it (0x302DFC) is decided by who it is:

- **Nothing** for the dead, and in an action with the tag "Ignore Melee Hit". Such a one can still be struck later in the same blow.
- **A creature** answers by its AI's settings (vtable +0x3C), which are told of the hit when she strikes back at one: only the autrack's looks at it. The usual one answers nothing (0x5BAA44). The hornoad (0x5C4EB0) and the gullugg (0x5C4E50) are pushed, unless their action has the tag "Allow Crazy", as while they charge: then the blow was
  **in time**. What becomes of it is below.
- **A frozen creature** takes a hit with as much damage as it has life ([freezing.md](freezing.md)), also in an action with the tag "Ignore Melee Hit".
- **A thing** whose life part is open to melee takes a hit with a damage of 1000 (0x3041C8).
- **One that blocks** (a machine) makes her play "meleefail", at a ledge "meleehangfail". Only while she has the part that aims (her +0x1A8).

After a blow in time she may strike again at once. If her action has the tag "Melee Success Action" and she isn't in the air, she plays the action that it names, with "back" at its end when the creature is behind her and there is one, and her gun is
charged in full ([shots.md](shots.md)). Her aim is locked on that creature then ([movement.md](movement.md), "She is locked on a creature"); while it is, a blow that is blocked shows nothing (0x3030C0).

## What becomes of the creature

- **In time it is thrown back** (0x301E04, its AI's vtable +0xE0, 0x255ACC): it turns to her, and plays "crazyinit", or "crazy" without one, which it stays in until its AI has it end ([attacks.md](attacks.md)). Not in an action with the tag
  "Ignore Crazy". While its action has the tag "FX Crazy", as "crazy" itself does and "crazyinit" doesn't, white arcs go around it (0x255EFC): `stun.bcptl`, at the joint `m_sCrazyFXNode` of its AI settings,
  with a place and angles of its own. After that they fade; as it dies they are gone at once (0x25B5A8).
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

## The electric blow

With the Lightning Armor on as it begins ([abilities.md](abilities.md)), a blow is an electric one to its end (`m_blow` is 2, not 1; 0x3009F0), also if the armor goes off meanwhile.

- **It reaches twice as far:** 320 to each side of her instead of 160, by a collider of its own, "ElectricMelee".
- **It clears more:** its hit is of two kinds, melee and electric melee (0x80000800). The electric mines of the Alphas and Gammas, Arachnus' splashes of fire and the balls of fire that some wallfires and Zetas throw are open to the second and not to the first, so a plain blow goes
  through them. A drivel's drop and a hornoad's spit are open to both. To a creature it does what a plain one does.
- **It costs Aeion** for each that it pushes, throws back, hits or counters (0x37A398, 0x372264): `default_impact_consumption`, 50, times a number that the attack of that one may have for it, and, but for a counter, times the suit's. A blow at nothing costs nothing. Who was struck can't hit her for a tenth of a second.
- **One that it pushed** goes on in another direction once at least when something stops it (+0x3DC of its movement, [enemy-movement.md](enemy-movement.md)), if it flies.
- **One that blocks**, which the plain blow's collider doesn't touch (0x3096A0), only has lightning at where the blow's reach ends (0x3044EC); she isn't stopped.
- **The effects** are others: the trail, what is seen where it hits (0x301920), and at her cannon as it is blocked.

## The trail, and what sounds

The action itself switches the trail (0x3061EC, its event 28, with "EnabledFX": 1 the trail, 2 its end, 0 neither), and both are off as the blow ends. They are the effects "meleetrail" and "meleetrailend" of hers, or "meleetrailelectric" and
"meleetrailendelectric". What stops her blow shows "block" or "energyblock" at her cannon (0x30504C), the second pointing back from there. The sounds are her script's: "OnElectricMeleeStart", "OnMeleeAttack", "OnMeleeAttackPush", "OnMeleeAttackCrazy", "OnMeleeAttackImpact",
"OnMeleeAttackBlocked", which is told whether that one is frozen, and "OnShieldSynchronizedBlock" for a counter.

## A counter against a boss

A boss isn't thrown back. Its attack's action has the tag "Attack Fail Action", and a blow in time ends that (0x5ACD34 says whether, 0x307B88 does it). It comes to the same whether the blow touches it or it touches her while she strikes.

- **In time** is within the tag's `SyncBlockWindowTime` from where the blow began, or 0.34 seconds without one (`m_fSynchronizedBlockTime`). It and she must look to different sides, it must be a boss by its settings, and the tag has to name an action (`SyncBlockAction`). With `Collider` in the tag, it has to be one of those of its colliders.
- **She** turns to it, plays "block", or "blockhang" as she hangs, loses nothing, can't be hurt for 0.03 seconds, and shows the effect of her part once in a quarter of a second. Unless she is in the air, she aims at it with a full charge.
- **It** (0x325634) begins `SyncBlockAction` when she can take hold of it, else `SyncBlockNoGrabAction`. For the first it turns square to her and comes to where its joint `DC_Grab` is level with her, if the file asks for that; a wall in the way stops it at nine tenths of the way there. For the other it only straightens up.
- Then she may shoot it, which begins the hold: [smart-objects.md](smart-objects.md), "The melee's hold on a Metroid".

## Two rare cases

- A creature in the air (the tag "Flying") that is thrown back or pushed can be brought to her height by the end of its action (0x258418, 0x345DB4): what the action itself doesn't rise or fall is added evenly over its time. Its file asks for that with `m_bWantsAdjustHeightOnMelee`. The 22 files that name it all switch it off, so it never happens.
- **As the ball during the Spider Ball's boost** she can't strike (its +0x284 at 3), nor while it holds on to a wall (2); on oil and on something that turns she may.

Checked by `countered`, against the original's answer whether it counters a boss, where that puts the boss and whether she can hold it then, by `alpha_grip`, in play against the first Metroid, by `melee`, against the original's whole step, by `melee_hits`, against the original's strike, plain and electric, and with whom it strikes that touches her armor (0x3090D8), by `shapes_and_bodies`, against how the original finds what a collider touches (0x5B4C1C), by `lightning_armor`, for what the electric one costs, and by `melee_in_play` and `electric_blow_in_play`, in the first level and in Areas 1 and 2. That a trail starts anew each time it is switched is only read, not compared, and so is where her cannon is as a blow is blocked.
