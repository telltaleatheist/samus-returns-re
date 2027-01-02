# Shots

What Samus's beams fire, and the guns that do. `src/game/combat/shots.h`, `guns.h`, `src/game/world/gun_component.h`. All five beams fire, and their shots are seen.

## A shot is no entity

The original keeps **fifty records** of 0x1BC bytes (0x10F86C, the object at `*0x76F31C`, made at set-up and never deleted), one for each shot of any beam in the air. `Shots` is that object, `Shot` a record.

- **Taken** (0x273E44): the first that doesn't fly. When all fifty fly, none is fired and nothing is said about it. Missiles and bombs aren't among them.
- **Its number** is that of the beam: 0 power, 1 ice, 2 wave, 3 plasma, 4 spazer (0x2B0A94, 0x24EBB0, 0x278BB0, 0x2C3E14, 0x2CEEA0). 0 and 1 are stopped by what is on the layer "GENERIC", the others fly through it (0x758518);
  all five meet the layers for creatures and things that can be hit (0x1480).
- **They all go at once** only where a cutscene begins at once and in the dark (0x182740, 0x1A5664).
- **A level's end leaves them.** Nothing empties the records. While there is no level nothing takes their step, and in the next one the shooter is gone, so a shot is freed at its first step unless its place there is on the screen.

## In a frame

The step of all (0x273E94) comes in play (0x2513FC) **after the entities'** (0x26DBD4), not while the game is paused, but also while a cutscene plays, when the entities stand still. So a shot that Samus fires in her step flies in that same frame.

1. **Too far** (0x548944): more than 1400 from the shooter, or without one, it ends, unless the place 200 behind it is still on the screen (0x5DECBC): then all of its tail would vanish in sight.
2. **Her own speed** (0x548150). A shot takes along the speed that she moves with in its direction. It is given at the start (0x2B0A94), and measured anew in each step by how far she came, but only for a shot that flies exactly along an axis, and only what is more
   than before. So running after a shot never catches up with it, and stopping doesn't slow it.
3. **It flies** 2700 a second, and from its second step on her speed is added.
4. **What is in the way** (0x547980): a line from where it is, *twice* as long as the step. The eight nearest contacts are looked at, the nearest first (0x6BA710), until one stops it. So it ends up to a step before it would touch, at the place where it hits.
   - *The level's walls* (class 0x79BF74): it ends (0x54800C). A wall that faces along with the shot, by more than 0.9, doesn't count when the shooter can move. No such contact came up in the tests, as a line only touches what it goes into.
   - *A creature or a thing* (0x790778): it decides whether the shot ends (0x5482AC). Some count only in the first half of the line, so as far as the shot really gets (its class's +0x45).
   - *Blocks* (0x798340): a block may break; without one there it is as a wall.

## Out of the gun

0x594C6C, at the moment it is fired: the line of (4) goes from behind her muzzle to the muzzle, so that no shot begins beyond a wall she stands at. If something is there, the shot ends at once, though it was fired.

- From 90 behind, by the tunable numbers "Gun".
- While her action has one of the tags "Gun Check Back Hang Distance", "... Analog Distance" or "... Analog Fall Distance" it is 120 to 140. Then a wall between the muzzle and that place is looked for first, from the muzzle backward (0x20B438 on GENERIC and
  HITTABLE_PROP), and if there is one the line begins just before it: she may hang on that wall herself.

## The picture of a shot

A shot has no model. It is a few **small flat pictures out of one texture**, turned the way it flies, and a wide glow over them. `src/game/combat/shot_pictures.h` says which, `src/game/graphics/billboards.h` makes corners of them.

- **How a beam looks** (0x44 bytes from +0x13D88 on, by beam and by +0x05 of the shot: 0 plain, 1 charged, 2 of the Beam Burst) is written out in the set-up (0x117F34). The power beam's plain shot: one picture of 144 by 36 at its place, one of 240 by 60 with its middle
  30 behind that, and an orange glow of 240 by 96. The numbers there are halves, and each group has a factor (the item's +0x254, here 1.2). The charged one, with a texture of its own, has 200 by 80, 200 by 48 with its middle 100 behind, and 240 by 120, by the factor 2.
- **After each shot's step** (0x273E94) its pictures go into the list for its kind, 0x24 bytes each, up to 125 (0x595DD0), and its glow into another (0x59613C). When all shots have had theirs, each list is handed to what draws it (0x13E1FC), and none is left for the next step.
- **Only the first time** is a picture worked out, unless it grows (below): place, size, color, turn. The shot keeps it (+0x104, +0x108, five at most) and from then on only its place moves with the shot.
- **It flickers:** in each step the next part of the texture is shown, along a row and then the next one. Which one a shot begins with is left over from whoever had this place in the list before, and the first time it is by chance, from numbers drawn at the set-up. Those numbers
  don't disturb the others: the game seeds them anew after that (0x1096C0).
- **The turn** is a byte, 256 for once round (0x777CA8, 0x1E94F4), but it is worked out with 255. So the pictures of a shot that flies to the left are turned by 178.6 degrees instead of 180.
- **Two groups of lists** for all beams: the ice beam has its own, the other four share one, each by its kind.
- **The corners** (0x587194, 0x5872D8) are made when the pass takes its step, into two buffers in turn. A picture whose size is 0 has none; one with a size below 0 is mirrored.

- **What draws them** (0x141F70, 0x174B44): each list is one thing of the world's pass, made once at the set-up from its texture and the shader `mp_billboardmtl00`. They are tested against the depth but don't write it, the fog falls on them, and they are always
  drawn, wherever the camera looks. The glow adds its light. The shot itself is drawn twice ([graphics.md](graphics.md), "The world's pass"): first over what is behind it, in white with an alpha of 0.7, then it adds its light. So it is seen before something bright too.
- **They outlive the level.** The pass keeps them through its layers, and only the step of all shots gives them new lists. Leaving the level for the title ends no shot: the last pictures stay where they were, in the world behind the title, where the title's camera doesn't see them.
  Of the nine functions that take the shots (`*0x76F31C`), none belongs to the end of a level.

**The other beams' looks.** The ice beam's shot is one picture and a blue glow, and stays as it is. The wave, spazer and plasma beams' are three pictures at one place: the core, a wave and a tail, with a glow. The spazer beam has the wave beam's texture, the plasma beam its own.
The power and ice beams have no look for the Beam Burst.

**The shots of those three grow** (a record of 0x60 bytes by the look, 0x164A64, 0x168D40, 0x16892C), for 0.3 seconds, those of the Beam Burst for 0.2:

- **Size** (0x5AB7C8): the core goes from half its width (in the Beam Burst: from the whole) to three times it, the wave from half to four times, and both get lower. The tail stays. It is quick at first and slow at last: the share is (1 - (1 - t)²)², and for the core's height that squared again.
- **Alpha** (0x5AB830): the core and the wave fade, by t³. **The glow** (0x5AB920) grows as the core does.
- **Their middle lies behind the shot** (0x5ABAB0), by twice half their width, and the glow's by four times its own: so they stretch backward from it.
- While a shot grows its pictures are worked out anew in each step (0x5ABA34), and after that they are kept as the power beam's are.

**Left out:** the other way in which 0x5872D8 fills, which no shot asks for.

## Where a shot hits

A hit is seen for a quarter of a second or a little longer (0x547920, `src/game/combat/shot_hits.h`). It is not an effect of the usual kind but, like the shot, **two small pictures**: a burst that goes through eight pictures of its texture once, and a glow behind which there is only one. Only what is charged, and a shot of the Beam Burst
of the power beam or the ice beam, has an effect file instead ([effects.md](effects.md)).

- **Four looks for each of the five beams** (0x68 bytes each, from +0x25C04 on for the burst and +0x26424 for the glow), written out in the set-up (0x11B3CC): plain, charged, of the Beam Burst, and **no harm**, small and red, which is the same for all beams. The power beam's burst is 30 wide and high, grows to four times that and goes from
  orange to red; its glow is 240 and grows to twice that. Size and color each go through three values, with the second at a share of the time of its own.
- **On a wall** it is turned the way the wall faces. **On creatures and things** (0x548ABC) it is turned the way of the shot and a quarter further. "No harm" is for the answers 2, 7 and 9. Nothing is seen for 12, as the shot flies on, nor on a creature that is dead, or dies of this hit.
- **Thirty hits** at most are seen at once (0x274374); one more isn't seen. Each of the thirty places drew a number once, as the game was started (0x1147C0), and keeps it: by it the hits in that place are always a little smaller or larger, up to a quarter, and 5 to 10 off the point.
  Where that turns the way to there below 0, the original takes the angle from a whole turn instead of adding it (0x2A7988), so it goes off to another side. Ours does so too.
- **In front of what was hit** by 50, or by 15 while an animation moves the camera (0x2EA4DC).
- **After each step** of all shots (0x273E94) the pictures go into the list for their look, and an empty list's thing isn't in the pass.


## From the button to the shot

A step of Samus goes through her parts in the order of their priorities in her actor file, the greatest first. Those that a shot meets: her input 4500, aim 4200, movement 4000, gun 3150, animation 3000, model 2500, "FIRE" 2000, colliders 1000. The shots' own step
follows once all entities have had theirs. So the button is heard, she aims and moves, the gun asks for a shot, her body takes the pose for it, and only then does the shot leave the muzzle, which is where that pose has it.

1. **The gun hears the button** (0x2A7FE0, in its step 0x2AC8D4). It listens to her input part and keeps up to 20 messages. The fire button counts as down while a message says "held": when that changes, the gun in use is told (its +0x24 and +0x28) and answers
   whether to fire. The power beam fires when it is pressed (0x51B1E0), not when it is let go (0x51B010). Pressed and let go within one step fires nothing.
2. **May she?** (0x2AC270) An action with the tag "Cant Fire" says no. If it has "2mb" in its name she is becoming the ball, and the ball's gun is asked in her place (docs/movement.md). With its "Buffer Input" the shot is **kept** (+0xAC) and tried again in the next step, until an action lets her; "Buffer Input Action" names an action that then begins. And the time since the
   gun's last shot must be over (0x5CC408, the actor file's number for the gun).
3. **How her body takes it:** the tag "Fire Action Shot", or else "Fire Action", names an action with the time to pass over to it ("BlendTime"), and whether it goes on where the one before was ("Maintain Frame", 0x2A9F5C). Without either, the recoil of the action
   she is in plays for 0.12 seconds (+0xA8).
4. **The aim is told,** before (0x2A1858: in the free aim she points at once where the stick does) and after (0x29ECE8: the time since the shot begins anew, and who aimed nowhere aims ahead).
5. **"FIRE" waits with it** (`CFireComponent`, 0x2BD11C) until its own step (0x2BD17C). A jump that begins in between takes it back (0x2AB1A0). Asked again for the same gun, it keeps the first; the original then puts one flag of the shot in another's place, and so
   does ours.
6. **The shot** (0x2B07D0, 0x2B0A94) leaves from the joint "DC_Shot" of her model, or from her place without one. Its direction (0x5A63F4) is one of the five that she aims in; with the tag "Use DC_Shot Orientation", as in the free aim, it is the joint's own. While she
   hangs and doesn't climb it is ahead; "Invert Aim" turns it round. Of her speed it takes what goes its way: nothing sideways when she aims up or down, nothing up or down when she aims ahead or on a slant.

7. **The Charge Beam** ("ITEM_WEAPON_CHARGE_BEAM"): while the button is held, and no action's tag "Cant Charge" or "Spin Jump" stands in the way, she charges (0x2A7FE0, 0x2A8B10). Let go after half a second it fires once more, and from 1.2 seconds on that is a
   charged shot (the two numbers are at 0x768A24). While "Cant Fire" stands in the way it waits. Another gun, a blow of her melee and her death end it; a gun that is put away fires it first, if it may. What a good blow gives her (0x2ABAB4) is a whole charge that
   stays without the button until it is fired.

## What isn't ported

What a full charge and the Screw Attack do in a spin is ported: [attacks.md](attacks.md), "What Samus does in a spin".

**Of firing:** what scripts are told. None on the cartridge asks for it.

## Her guns

Her part "GUN" (`CSamusGunComponent`, entity +0x1A4) has the guns, each an object of a class of its own that her actor file names in a call (0x2A874C).

- **Primary guns come in groups** (+0x6C), one for each beam that can be chosen: 0 power, wave, spazer and plasma, of ranks 0 to 3; 1 ice; 2 the Grapple Beam. The ball's bomb is a primary gun of its own part. **The first gun of a group is the one that
  counts.** After each reset of the player (0x2A7CAC) the gun of group 0 with the greatest rank among those she has comes to the front (0x2AC024). The scripts ask for the same of Samus and the ball as she gets something (`Game.OnPrimaryGunsPropertiesChanged`, 0x2445DC). So a better beam takes the place of the one before. A gun is hers when
  the item it names is in the inventory, or when it names none, as the power beam does (0x5CC004).
- **A primary gun has a color** (+0x158C), three numbers from 0 to 1 at the end of its call. Without them it is black. The glow of a spin with a full charge takes it.
- **Secondary guns** (+0x84) are the missiles, the Super Missile and the Power Bomb.
- **In use** is one primary (+0x9C) and one secondary (+0xA0); +0xA4 says which of both fires. `SelectGun` names one (0x2AD648).
- **Readied** (0x2A8C14, in each step by the button's part 0x2A7FE0): while the action "SwitchGunMode", the button R, is held, the secondary gun is the one that fires, and else the primary one. The gun that fired until then still hears the fire button of that step, and the
  other one shoots. When she is deaf the primary one comes back, but not while the way to another room is black. The ball's part tells Samus's, and as she comes out of the ball what was asked for last counts (0x2A9E9C).
- **The next one** (0x2AABEC): the action "SwitchGun" goes to the next group of beams whose first gun she has, or, while the secondary ones are ready, to the next of those. That also comes by itself when a gun other than the first is readied and has none left.
- **A beam that she gets is in her hand at once** (0x2ABDF0): her gun's part and the ball's are on the list of those who hear what she has (0x2AD290). The Ice Beam is chosen as she gets it. The Wave Beam, Spazer, Plasma Beam and Charge Beam choose the first gun of the first group,
  so they put the Ice Beam down. Nothing tells them of it as a level, a save or a checkpoint gives back what she had: from a save and a checkpoint she starts with the strongest beam of the first group, also if it was the Ice Beam before (0x2AA184); in another level she keeps what she had in her hand.
- **One that comes by itself,** and goes back to the one before: the Grapple Beam's ([grapple-beam.md](grapple-beam.md)).
- **How it fires** (+0xB0): 1, or 2 in the Beam Burst (0x2A8E1C).

### The five beams

Each has a class of its own, and their fire functions are nearly one and the same, so ours has them once (`CBeamGun::fire_one`, `fire_three`). What is different:

| beam | how it fires | its shot |
|---|---|---|
| Power (0x2B07D0, 0x2B0A94) | one shot | stopped by walls and blocks. As it leaves, a wall that she hangs at is looked for behind the muzzle |
| Ice (0x24EBB0) | one shot | the same. Its factor for metroids always counts, for the others only in the Beam Burst |
| Wave (0x2788CC, 0x278BB0) | one shot | flies through walls and blocks; no wall is looked for behind the muzzle |
| Plasma (0x2C3A80, 0x2C3E14) | three side by side | as the Wave Beam's, and goes on through creatures ([life.md](life.md)) |
| Spazer (0x2CEB10, 0x2CEEA0) | three side by side | as the Wave Beam's |

- **Three side by side:** first one to the right of her aim, seen the way it flies, then one to the left, then the middle one, by the tunable `perpendicular_offset`. Each takes a place among the fifty; with too few left the last ones aren't fired, and the gun has fired all the same.
- **What they do** comes from the beam's tunable numbers. Two of them say how hot a shot is (the hit's +0x6C and +0x70); those of the Wave, Plasma and Spazer Beams have others for the Beam Burst. The power beam and the ice beam have 0 for the second.
- **Freezing** isn't the gun's: the Ice Beam's shot has "ICE_BEAM" among its kinds, and who is hit makes of that what it will. The gun's own calls about a hit (+0x74 to +0x80) are sounds: [audio.md](audio.md#shots-that-hit).

### At the muzzle

What a gun shows are effects that Samus's own part keeps by a name; her actor file says the names with the gun (0x2A874C, 0x2A91D4) and with its charge (0x2AA934). An effect that she hasn't is passed over.

- **As a shot leaves** (0x51B698), after it, two that are alike take turns, so that one can end while the next begins: their name is the given one with a 0 or a 1 (0x51A7C0). A full charge has one of its own, and so has the fire of the Beam Burst, which goes on for a tenth of a second after the last shot. The missiles have theirs, the
  Grapple Beam and the ball's bombs none.
- **A charge** shows sparks from where it can be fired (0x51AF3C), and a ball of light once it is full (0x51B018), when her script hears "OnAbilityChargeCharged" too. All beams share these two, in a color of each gun's own (its +0x3C). Both end with the charge (0x51AEBC). In the Beam Burst another one takes the place of
  the ball of light, but only of a charge that a good blow gave her: one that she makes herself is full at once there, and nothing notices that it became so.
- **The color of her cannon** (0x51B248) is the primary gun's, three numbers of the actor file. A missile has none, so the cannon keeps that of the beam.
- **They go by her time,** not the world's, when she is faster than that (0x51AE18). As she stops playing the shots' effects end (0x51B298).

### The Beam Burst

While the ability is on ([abilities.md](abilities.md)), a beam that knows it (its +0x1588, which her actor file says of each gun with a rate, 0x2AAB5C) fires in the kind 2: the Wave, Spazer and Plasma Beams do. The Power Beam fires as ever, and that is free. The Ice Beam can't be chosen meanwhile (0x2AABEC).

- **How often** (0x34BD28): with the button held her charge is full at once, and she fires. Then as many steps pass without a shot as the gun's rate says, one with the Wave Beam and none with the other two.
- **From three places** (0x41BDC0, 0x41BF90): across her aim lie three, and a list in the code says from which one the next shot leaves, round after round in the same order. The Power Beam's gun has such a list too, which it never gets to use. The Spazer and Plasma Beams have three rows of three,
  one for each of the shots side by side; two of the rows start a drawn way ahead, up to twice as far one time as another, and each row shoots only every other time.
- **They go through what a charged one does,** hurt by numbers of their own for each creature ([life.md](life.md)), and heat a shield through, which the same beams' plain shots can't: those only warm it.
- **The camera shakes** with them (0x26EFC0).
- **A shot that is charged** as the ability begins is lost.

### The missiles

`AddSecondaryGun` (0x2A91D4, 0x2A8EB0) has these values, in this order: the gun's name, its class, the actor that it fires, **the seconds between two shots**, the item for how many she can have, the item for how many she has left, the effect at the muzzle, and whom it tells of
a shot. The number goes to +0x18 of the gun, which 0x5CC408 holds against the game's time since the last shot: 0.25 for the missile, 0.5 for the Super Missile.

- **A new game's missiles** are the script's `Init.tNewGameInventory.ITEM_WEAPON_MISSILE_MAX`, 24, a number that the script's code puts at that very name. The function that fills her inventory for a new game (line 94 of that script) then sets how many she has (`ITEM_WEAPON_MISSILE_CURRENT`) to the same.
- **She can fire one** (0x5AA9A8) when one is left, the last one is long enough ago, and one of the actor is at rest in the store ([entities.md](entities.md), "The store"): the missile's actor file has 16 made ahead, so never more than 16 fly.
- **Her cannon** has three parts for it in her model (0x252CBC, 0x252064): `C01_MuzzleClosed_Ch`, or, readied, `C01_MuzzleOpened_Ch` with `C01_Missile_Ch` in it. In each step the missile in it is seen only while one can be fired (0x252DB0), so not for the quarter of a second after a
  shot, and not when none is left: then the cannon opens all the same, and the button fires nothing.
- **One less** (0x252170). After the last one her Reserve Tank gives her others, if it is full ([gift-bags.md](gift-bags.md), "The Reserve Tanks").

### A missile flies

A missile is no record among the fifty but **an actor of its own**, `missile`, taken out of the store (0x1C8540) with its model, its animation and its part "MOVEMENT" (`CMissileMovement`, `src/game/world/projectile_movement.h`). It takes its steps among the entities.

- **It leaves** (0x2DC420) from the joint "DC_Shot", in the direction that she aims in, and with her own speed by the power beam's rules. It gets its damage, its kinds and its heat from the tunable numbers "Missile".
- **Its speed** (0x2F41CC) is the call `SetSpeedParams` of its actor file (0x2F4150): 2750 a second at the end, 1000 at first, until 0.2 seconds, and the whole from 0.4 seconds on. In between it grows by the sine of a share that goes up to 1, and not to a quarter turn. So it
  comes to 0.84 of the way, and then it is at full speed at once.
- **Her speed** is measured anew in each step as for the beams (0x36C0BC, the same rule as 0x548150), but only while she is there, and only when she is a player.
- **It is over** (0x36C22C) when it is more than 1400 from her *and* no longer on the screen (0x1BE718), or out of the camera's view. Then it goes back to rest in the store.
- **Its place** is written straight to the entity in each step (0x36A820): there is no mover, and none of its parts is told.

**What it meets** (0x2F4738, 0x36B2B0) it looks for in each step on its way to its next place, by its own collider if it has one, else by a line:

- **How far:** twice as far as it goes in the step. Its collider is only asked what it touches where it stands when it doesn't move or its settings say so.
- **On which layers:** those of the call `SetCollisionParams` of its actor file, and more by whose side it is on (its part "FACTION", 0x30F854): of Samus's side `HITTABLE_ENEMY`, `HITTABLE_ENEMY_NO_AUTOAIM` and `HITTABLE_PROP`, of the enemies' `HITTABLE_PLAYER` and `HITTABLE_PROP`, of
  neither both of the enemies' and the player's.
- **A wall** ends it (0x36BA68), as it does a shot: on a floor or a ceiling a tenth of a second of Samus's own speed further on. One whose outside points the way that it flies (more than 0.9) doesn't: that is the back of a wall.
- **A block** ends it too (0x36C320), and hears of the hit first (0x2E3234, [blocks.md](blocks.md)): a missile breaks its own kind and those that any weapon breaks.
- **A creature or a thing** hears of the hit by its life part (0x36AF6C, 0x2E305C, 0x2E2758; [life.md](life.md)), nobody twice in a flight. Whether the missile ends there is said by the part, as with a shot (0x90 of its vtable): it flies on through some, and always when the
  answer to the hit is 12. Else it stands where it hit. A shot remembers what the one who is hit does to the damage; a missile gives each a copy, so the next one is told the same as the first.
- **Doing no harm it bounces** (0x2F43F0; the answers 0, 2, 7 and 9): it plays the action "bounce" of its file, in which it tumbles, at the place where it hit, turned straight to its side, and that action's event of kind 60 takes it away. Then it doesn't end at once, neither in its flight nor at the cannon.

**Out of the cannon** (0x2DC0A8) it looks behind itself, as the beams do ([above](#out-of-the-gun)), but 15 further, and from half its collider's width before a wall there. When something is in the way it ends at once, and a block there still breaks: so Samus can break one that
she stands right at.

### The Super Missiles

`CSuperMissileGun` fires the actor `supermissile`, with `CSuperMissileMovement`. Both are the missile's, but for this:

- **The numbers** are of the tunable "SuperMissile" (0x5AC558, 0x5AC568, 0x5AC548), half a second is between two, and its part in her cannon is `C01_SuperMissile_Ch` (0x2F83EC, 0x2F81A0, 0x2F8F30).
- **What it breaks** (0x3A0960): the blocks of missiles and those of Super Missiles. A missile takes the scenery off one of the latter, no more. A door's shield for them goes by its own numbers ([doors.md](doors.md)).
- **After the last one** (0x2F82B8, 0x2AC220) the next of the secondary guns is the one readied at once: the missiles. With none left they can't be chosen for a shot either: readied, they give way to the next in the same way (in 0x2A8C14).
- **Its trail's color** (0x2F4790, given as it is fired): a missile's would be red, this one's green. Neither actor file has an effect by the name "trail", so nothing is seen of it.
- After the last one the same Reserve Tank gives her Super Missiles. What it does to an Alpha and a Gamma beyond the damage is in [alpha.md](alpha.md) and [gamma.md](gamma.md).

Ported: the primary guns' groups, the choice, the secondary guns, the classes of the power beam and of the missiles' and Super Missiles' guns, and how both fly.
**Not ported:** that a shot's own script hears of a hit ("OnCollision", 0x36C5AC). Six scripts have that function, and it is empty in all of them.

### What a hornoad spits, and the stronger drivel's bomb

`CHornoadSpit` (`src/game/world/hornoad_spit.h`, vtable 0x6CC4C0) is what the stronger hornoads spit and what the drivel's drop falls by. It flies as a missile does, and bursts at the first wall, block or creature that it meets, but not at the one it came from (0x271DD4, 0x271EFC, 0x271F14).

- **The burst** (0x27241C) hurts whom it met, and then everyone else within a radius (`m_fExplosionRadius`), unless the first kept it off with her blow or her shield.
- **It is seen** (0x271F2C) at the place where it met them, turned away from them or from the wall; one that was kept off, at the edge of what kept it off. Its script's `OnDestroy` is told.
- **It can be shot:** each hit has it burst to look at, and it is gone once no life is left (0x271D5C).

Nothing was found that reads the times `m_fTimeStopped`, `m_fMinTimeToExplode` and `m_fMaxTimeToExplode`.

`CDrivelStrongAcidBombMovement` (`src/game/world/drivel_stronger.h`, vtable 0x6DDC4C) is the bomb of the stronger drivel. It flies and bursts as the spit does (0x41F874), with these differences:

- **At a wall, a block or someone who can't be hurt** it doesn't burst, but leaves a cloud (0x41F844, 0x41F85C, 0x41F6E0): [attacks.md](attacks.md), "The stronger drivel's bombs". Through Samus, while she can't be hurt, it flies on.
- **It can't be shot.** A hit does nothing to it (tried with one of the Power Beam's kind).
- **Kept off by her shield,** it is seen at the shield's edge; where the way back doesn't cross that, in the shield's middle, where the spit stays where it was.

### What the shooter's script hears

Whatever flies as a missile does tells the script of who shot it: "OnProjectileEntityCollision" when it met someone, hurt or not (0x36AF6C), and "OnProjectileScenarioCollision" at a wall (0x36BA68). With it goes a place. It is where the step that met it began and not where it met it. The spit tells neither.

### A Zeta's balls of fire

Her shots go through them, but for those of the Beam Burst (0x2C12F4): [zeta.md](zeta.md), "Its fire".

### A wallfire's ball of fire

`CWallfireFireBall` (`src/game/world/wallfire_ball.h`, vtable 0x6D0FD4) flies as a missile does, and burns to hear all the way (0x324F04).

- **Through walls at first:** for the first tenth of a second no wall stops it (0x324CCC), as the mouth that it comes from sits in one. Blocks do, and Samus too.
- **It bursts** at the first of them that it meets (0x324D70). It is seen there and hurts nobody but whom it met. The burst is thrown back from a wall, and goes on along the ball's way at someone. Its script's `OnDestroy` is told, and at a wall or a block the wallfire's script where.
- **Any hit breaks it** (0x324A58), however little it takes. But its file opens it to the electric melee alone, so that is her blow with the Lightning Armor; all else flies through it.

Nothing found reads its `m_fExplosionRadius`.

## The ball's bombs

The Morph Ball has a gun part of its own, of the plain class. Its primary gun is "Bomb" (`CBombGun`), its secondary one the Power Bomb ([below](#the-power-bomb)). So the fire button lays a bomb as it is pressed, on the same way through "GUN" and "FIRE" as a shot; none of the ball's actions has
"Cant Fire". A bomb is an actor out of the store, `bomb`, as a missile is. `src/game/world/bomb_movement.h`.

- **One can be laid** (0x5E3468) with the item "ITEM_WEAPON_BOMB" while one is at rest in the store. The actor file has four made ahead, so never more than four lie there. There is no time to wait between two.
- **Where** (0x2A5488): at the ball's place, and from there 0.33 of its +0xC0 toward the ground under it, or straight down when nothing is; nearer to the eye by both ones' +0xC0. In the air it stays where it was laid: it only moves by a speed, and nothing ported gives it one.
- **What it does** (0x5959C4): its damage, kinds and heat are the tunable numbers "Bomb".
- **It goes off** (0x2A4C24, 0x2A48C4) 0.81 seconds after that. Its model is hidden then, and it is an effect alone.
- **The blast** begins with nothing in that very step and grows evenly to a radius of 100 in 0.35 seconds. It looks around itself in each step while it grows, and no more after that. Half a second after it went off the bomb goes back to the store: so each one is away for 1.31 seconds.
- **What it meets** (0x2A5554): in each of those steps a circle around the bomb's place looks for colliders on the layers 0x14A0, and of each keeps the touch nearest to the middle, twelve colliders at most.
- **Blocks** (0x2A57C0): of a group that is touched, up to ten blocks that the circle meets and that aren't broken (0x5B4364), walls or not between them. Those of bombs, of the power beam and of no kind break (0x5A8538); a covered one of any other kind is uncovered, but for the baby's. The rule that scripts
  set for shots (`Uncovers`) isn't asked, only whether hits are locked.
- **Creatures and things** (0x2A5100): their life part is hit away from the bomb, by its damage. One that was hurt isn't hit again; one that answers anything else is hit again in the next step.
- **Whoever plays** isn't hurt (0x2A58FC), but the ball is thrown, once by each bomb: [movement.md](movement.md), "The bomb jump".

**On ground that turns itself** it goes round with it (0x2A52E0), as on the ring around the Diggernaut's head ([diggernaut.md](diggernaut.md)); and a boss hears of each one laid (its AI's vtable +0x16C).

**Left out:** a list of bombs that nothing ported goes through (0x2A59C4, 0x2A4818).

**Inside the Queen** the ball's action names another actor for each: [queen.md](queen.md), "Inside her".

### The power bomb

It is a bomb of its own class (`CPowerBombMovement`, `src/game/world/bomb_movement.h`) and an actor of its own, `powerbomb`. The ball lays it with R held and the fire button.

- **One can be laid** (0x5A87B8) with one left ("ITEM_WEAPON_POWER_BOMB_CURRENT") and one at rest in the store. The actor file has a single one, so there is no second while the first is out, 1.5 seconds and more after it went off. The gun's seconds between two aren't asked.
- **Laid** (0x2B17E8) it lies and waits as a bomb does, 0.81 seconds. Its numbers are the tunable numbers "PowerBomb".
- **It goes off** (0x347718) with a flash: the second of the two screen fades (+0x78C) goes to white in a second, to an alpha of 0.15, and back in half a second once the wave is at its widest (0x15C8F8).
  The explosion itself, a ball of white light with a yellow ring, is an effect that its actor file has it hold by the name "explosion" (0x7525EC). It is off until then, begins anew, and is as large as the wave goes far, 1 for 1,000.
- **The wave** (0x347AF4) grows by 1500 a second until it is wider than 1500. Then it shrinks twice as fast and touches nothing any more, and at 0 the bomb is gone. In each step in which it grows it is a circle as a bomb's blast is, with the same search (0x2A5554), but on the layers 0x1480: all but the
  player's. It stays where it went off.
- **Blocks:** those that a bomb breaks and those of power bombs (0x5B2858), walls or not between them; the others are uncovered. Only groups that are on are there to be found, so not those of other rooms. Ten blocks of a group in a step at most, so a big group goes in several.
- **Creatures and things** are hit as by a bomb. Most lose all their life ([life.md](life.md)). Whom it hurt it doesn't hurt again.
- **Whoever plays** isn't hurt. As it goes off, and only then, it asks for the player where it lies (0x347DA0). A ball that rolls is left alone; one that holds on by the Spider Ball flies off what it holds on to (0x33FFEC): the Spider Boost ([movement.md](movement.md#the-spider-boost)).

What the Diggernaut does as one goes off (0x3DA914): [diggernaut.md](diggernaut.md). The Queen has one of her own (`CPowerBombQueenMovement`).

## The fans

A fan (`CBombFanComponent`, `src/game/world/bomb_fan.h`) does nothing to Samus. It swallows her bombs, power bombs too.

- **As it begins** (0x30DC40) it keeps the way that it blows, which is its z axis, and the way across, its y axis, and moves 52 nearer to the eye.
- **On or off** (0x30DE30, for scripts "SetIsWorking"): its wind, the effect that its settings name, begins or runs out, and two materials are drawn or not.
- **In each step while it is on** (0x30E434) it goes through the bombs in the level. One counts that is up to 50 beside its middle, and before it up to the length that its settings give and 20 more. Its place is taken 20 behind itself for that. It gives the bomb a speed towards itself, by 1000 to 5000 a second,
  the more the nearer the bomb is, and one to its middle. The bomb's time begins anew in each step, so **it never goes off** while it is drawn in.
- **At the fan** (0x30E174) the bomb is deleted, the fan's script hears "OnBombSwallowed", and an effect is fired, another one for a power bomb.

What the levels' scripts do when a bomb was swallowed wasn't looked at.

## How it is checked

`fans`: drawn fans with up to three bombs about them, step by step until they are swallowed, turned on and off: all that is kept, and what is asked of the wind, the colors, the script and the effects, bit by bit. `chute_leech_in_play` has a fan of Area 1 swallow a bomb and a power bomb; one behind it goes off, and one before it when it is off.

`shot_pictures`: the set-up's numbers, and Samus's shots of all five beams, plain, charged and of the Beam Burst, among drawn walls: after each step what every shot keeps, the lists and the corners made of them. `shot_picture_corners`: drawn pictures, mirrored, turned or not, without a size, more than there is With both, the material's settings and what is told to it. `shot_hits`: the looks of all beams, hits with drawn places and angles, more than there is room for, and those of shots at walls, creatures and things with every answer: after each step the hits, the lists and the effects fired. `effect_in_level` has a hit on a wall, one on a hornoad and a charged one in the first level.
`draw_billboards_0058D740`, `draw_billboards_twice_0058BDC0`: every setting and draw. `draw_world_0058F59C`: their place in the order among models. `kinds_of_surface`: the vertex program. `samus_in_play` counts the draws of each shot, and leaves the level while one flies.
room for.

`guns`: made, chosen, reset and renewed, over drawn guns of the power beam's, the missiles' and the Super Missiles' classes, in drawn groups and ranks, with items that she or the other player has or not; readied and put away by the buttons, by the ball's part and as she begins to play again; each beam's item that she gets and one of another kind, with the Ice Beam in use and not, and with the gun to be chosen there, not hers or missing; how many are
left, whether one can be fired, which parts of her model are shown, and what a missile is as it leaves. It leaves while she aims up, down, on a slant either way, ahead and nowhere, turned to both sides. Stood in for there: the actor out of the store, the joint, and the wall at her muzzle (none). `samus_in_play` holds R in the first level, with missiles and
without, and fires one: it leaves her cannon, flies by its speed as its actor file says, is shown where it is and turned its way, and is at rest again once it is far away and out of sight. Before that she breaks the block at x 700 with one, standing right at it. Last a hornoad gets three: one that the test lets do no harm
bounces off and goes, one that finds twice its life takes its damage and makes it flash, and one that finds just its life kills it.

`bombs_hurt`: the blast as it grows, among up to 15 that lie about it in drawn sizes on drawn layers, with a character's life part, a thing's or none, dead, about to go, not to be met, or the one who plays: what each part is told, bit by bit, and whom the bomb remembers. After the bombs come power bombs, laid beside one who plays, or right at them, as the ball or not, and whether that shoots a Spider Ball off. `bombs_into_blocks`: beside, on the corners of and
within blocks of every kind, covered or not, with hits locked or not and under each rule: what the blocks are and the walls around them. In the first level `ball_in_play` breaks a block of bombs with one and rolls on, and hurts a hornoad.

`projectiles`: drawn flights of the missile and of the plain class that it derives from: made, begun, given a shooter who walks, falls, goes or isn't there, pushed, with and without gravity, a time and a distance, and begun anew. An electric mine of a Metroid is flown among shapes too, where a step looks for Samus first. All that it keeps, its place and its angles are compared after each call.
Stood in for: the action's tag, the hit test, the effects, and what deletes it. And whose side an entity is on, by the names that its actor file may give it.

`spits`: the spit among drawn shapes, at creatures, blocks and her blow, and hit itself: what each part is told, bit by bit, and how the burst is seen. Stood in for: her shield, which is never on. `fire_balls`: a wallfire's ball in the same way, with what it asks of the sound and what the scripts are told. `acid_bombs`: the stronger drivel's bomb as the spit, but for the clouds, which `drivel_stronger` has.

`missiles_among_shapes`: the missile and the plain class out of the gun and through their steps among the drawn shapes of `shots`, with a collider of their own of each plain kind or without one, on every side, for a shooter who walks, falls or stands: where it ends, and what it keeps
of the hit. `missiles_into_blocks`: into blocks of every kind, broken by drawn sets of kinds, by a line. `missiles_hurt`: at four in a row with a character's life part, a thing's or none, dead, about to go or not to be met: what each part is told, bit by bit, whether it flies on, ends or bounces, and what it keeps.
Stood in for in all three: that its collider is found by its name, a life part's own answer to the hit, that an action starts, the rumble, the effects, and what deletes it.

`bombs`: whether one can be laid, laid by the gun and by itself over drawn places of the ball with and without ground, used again, and its steps at drawn frame lengths until it goes, with its own numbers and with drawn ones, moved and turned as nothing ported does.
After the bombs come power bombs, with the flash that each asks for. Stood in for: the actor out of the store and how many are at rest, the player's items, the fades, what the blast meets, the effects, the scripts, whether the model is seen, and what deletes it. `ball_in_play` lays them in the first level by the button, and a power bomb with R held, which breaks a block of its kind at the end of a cave.

`samus_shoots`, and `samus_shoots_as_ball`, in which she becomes the ball over and over, often with a charge: Samus with drawn models, animation trees, actions and their tags, walking, jumping, crouching and aiming freely, while the fire button is tapped, held, held from before, and let go and pressed within a step, with and without the Charge Beam, and the charge is now and then made full or given a drawn length. The whole step is compared, in the order above:
her buttons' messages, aim, movement, gun, animation, model, "FIRE" and the shots, on both sides from the same place. Compared after each: what her movement, animations, aim, gun and "FIRE" keep, and every shot. `samus_shoots_in_first_level`: the same with her own files, her recoils
too, among the walls of the first level. Stood in for in both: the charge's effects, which `beam_burst` has, and sound, and all that "What isn't ported" names. Not in them: her input ignored or missing, and creatures near her aim, which `near_aims` has ([movement.md](movement.md)).

`samus_in_play` fires in the real first level, by the buttons alone: standing, running, aiming up, in a jump, down in a jump, freely at 60 degrees, crouching, and at a wall. Each shot goes the way she aims, straight, and ends at a wall or breaks a block.

`super_missiles_in_play`: the game itself in Area 2, with two Super Missiles given to her: a missile uncovers the block at the tank there and doesn't break it, a Super Missile does; a missile does the shield of Door012 no harm, a Super Missile breaks it; after the last one the missiles are readied; entered again, both are gone.

`beam_items_in_play`: the Ice Beam and the Wave Beam from their spheres in Area 1 and 2: in the step in which she has it, it is in her hand and lit on the lower screen; then a save and a checkpoint with the Ice Beam in her hand.

`beam_guns`: 960 times one of the five beams' guns fires, made by the original's own functions, with drawn numbers, from before, at and in a wall, with her aim, speed and action drawn; each shot it makes is compared, and what it is told to do. In some there is place for two
shots, one or none. The burst isn't compared, as ours leaves it out.
`beams_in_play`: in the first level she is given each beam, the scripts' function brings it to the front, and she fires it, plain and charged: how many shots fly, with which look, and whether they grow.

`shots`: ours and the original's functions over shots among drawn shapes, in every direction, of all five beams, with a shooter that walks, falls, or is no one; and by themselves: from inside a wall and through its corner, the fifty all in use, Samus running
with the shot and away from it, the distance's border to the last bit, the tail at the screen's edges, a level that ends while shots fly. All that a record keeps is compared after each step. `shots_in_levels`: through the walls of five of the cartridge's levels. `shots_into_blocks`: into blocks ([blocks.md](blocks.md)).
Stood in for in both: the action's tags, whose a collider is, and all that the table above names.
