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
  **in time**.
- **A thing** whose life part is open to melee takes a hit with a damage of 1000 (0x3041C8).
- **One that blocks** (no creature that is ported does) makes her play "meleefail", at a ledge "meleehangfail".

After a blow in time she may strike again at once. If her action has the tag "Melee Success Action" and she isn't in the air, she plays the action that it names, with "back" at its end when the creature is behind her and there is one, and her gun is
charged in full ([shots.md](shots.md)).

## Not ported yet

- **What becomes of the creature:** that it is thrown back (0x301E04) or pushed (0x25BC64, by its AI's vtable +0xE4), and kept as far away as her collider reaches (0x345CA0, 0x3455F4). A frozen one is hit instead. And that a blow in time guards her from
  an attack: 0x3099DC, 0x5AD58C, 0x308D14.
- **Swarms** ("CONTROLLER", "BILLBOARD") that a blow touches: 0x125C50, 0x125F30.
- **What a boss does about it:** that its attack is blocked by a blow in time (0x5ACD34, 0x307B88, 0x372264).
- **The camera "MELEE"** (0x2F4010), which a blow that struck back asks for in the rest of 0x2A1370, and the lock on the creature that belongs to it.
- **Effects:** the trail ("meleetrail", "meleetrailend", by 0x1C5C40) and those of a blow that hits (0x301920, 0x3044EC, 0x30504C). And the sounds, which are the scripts "OnMeleeAttack", "OnMeleeAttackPush", "OnMeleeAttackCrazy", "OnMeleeAttackImpact" and
  "OnMeleeAttackBlocked".
- **That a blow ends other things:** the Grapple Beam (0x2C8394), the aim's lock and laser (0x2A181C, 0x29EB7C).
- **The electric blow**, which the Lightning Armor makes of it, and what it costs (0x3BC088).
- **The abilities:** which there are (0x3004B8, "AddAbility"), choosing one (0x307364), turning it on and off (0x3092A0, 0x3080C0, 0x307A68, 0x308514, 0x305E14), and what the scripts ask about them (0x305D48, 0x302968, 0x306860, 0x30761C). None is
  there, so none is ever active.
- **As the ball on a wall by the Spider Ball** she can't strike (its +0x284 at 2 or 3); the Spider Ball isn't ported.
- What the tutorial of the melee waits for (0x22DB04).

Checked by `melee`, against the original's whole step, by `melee_hits`, against the original's strike, and by `melee_in_play`, in the first level.
