# The Metroid Queen

The last Metroid, in `s100_area10` ([area10.md](area10.md), "The Queen"). `src/game/world/queen_ai.h`, over what bosses share ([alpha.md](alpha.md)).

**In the game** she comes with her scene, walks, plays her combos, is hurt, staggers and goes from stage to stage. Her body, her crushing and her lunge hurt Samus, her stamp shakes a Spider Ball off, her roar blows Samus and her missiles away, her arcs of plasma lie along the floor, the ceiling and the far wall, and her balls of plasma go round the room. The Grapple Beam holds her mouth, a long pull stuns her, and then the ball can roll into her, where its bombs and Power Bombs hurt her, until she spits it out. She can be beaten, by missiles or by a Power Bomb inside her, and it stays so after a save. The colors by her life in two of her scenes are missing ("Not ported"). The buttons of a test play the whole fight; nobody has played it by hand. What follows is read from the code and her files, and what "Tests" names was compared with the original or seen in play.

## Three stages

Which one she is in goes by the share of her life that is left. The two borders are tunable numbers, `stage_2_life_share` and `stage_3_life_share`, and the balance file sets them. A stage changes only which attacks can come, and how they follow each other.

## What hurts her

By her settings (0x5C2644) only these count at all: the Ice Beam, missiles, Super Missiles, the Beam Burst, and what the Spider Ball sets off, the last only on her head and her mouth.

- **Only while her mouth is open** (0x31E0C8). Nothing that hits her head harms her, and while an action has "Queen Ignore Mouth Damage" nothing harms her anywhere. The action in which she rests between two attacks has it, so she can be hurt only while she attacks, walks or staggers (tried).
- **How much** each counts is a tunable number of its own (0x31BA20), another one while she staggers and another while she is stunned; for a boost one more while Samus slows the time. A Screw Attack counts only with the Ice Beam and in the mouth. Bombs and Power Bombs have one number each that is always the same, but her settings let neither harm her.
- **A Power Bomb after her last stagger** takes all the life that she has left, but only one **inside her** (tried). One that goes off beside her does nothing, then as before: her settings turn it away first (tried, with 0, 300 and 700 between them). Before her last stagger one inside her does the harm that "Inside her" gives.
- **The Spider Boost** has her stagger while an action says "Can Be Staggered By Spider Impulse": of what she does alone, those in which an arc comes out of her mouth say so, from some 1.6 seconds in until it is over (tried, but not each of them; the balls of plasma don't). The arc ends with it. It takes no life from her. At any other time the ball is only thrown back, unhurt (tried).

## Her staggers

**A new stage begins with one** (0x2E8CCC, 0x2E6A78, 0x5AEE28). If what she does can't be broken off ("Can Be Staggered"), or she staggers already, she tries again at each step. Her combo is over and forgotten with it, and she is put at once to where the stagger was drawn for: the back of the room, or 350 ahead of it if she was 300 away or more (0x31B904). Which of three it is goes by whether a hit did it and by where she is. Both forms of the Omega get angry by the same code.

**The last stagger** comes once her life is at `final_stagger_life` or below (0x31B444), and only once. Whether it began or not, the game remembers it from then on.

**She may bite in it.** Event 16 (0x31B5D8) lets her do so if Samus is before her, no more than 1,575 ahead and not higher than she is. After the last stagger event 61 has her stagger again after such a bite, up to `final_stagger_max_bites` times. The bite hits by itself, as her crushing does: its action says when, and that it does `fDamageQueenGiantBite`. Who stands some 1,200 ahead or nearer is hit and thrown, and who stands 1,350 ahead isn't (tried).

**Struck back,** she fails, with her mouth open for the Grapple Beam ("Her mouth"), for `m_fTimeToFail` seconds (0x3198BC); event 34 ends that once they are over.

**At rest** she stands exactly at the back of the room or 700 ahead of it: event 17 puts her there if she is off by more than 0.1.

## Her touch

Her body throws Samus back even while nothing can hurt her, as right after a hit or in the Lightning Armor (0x39C810), unless Samus can't be steered just then. After any hit of hers Samus looks to the left, away from her (0x39C760). An arc of plasma that is a part of her has a damage of its own.

**That she hit Samus** counts for her combos only if it was an arc, without the Lightning Armor and not in an action that says "Queen Ignore Plasma Arc Damage" (0x31A56C; for the arcs that are actors 0x31D518, by 0x3CA0E0).

## How she comes

The level's script begins the scene `introqueen` ([cutscenes.md](cutscenes.md)) as Samus comes into her room after the ten Metroids. While it plays the script has her made, unseen until it is over, and puts three groups of blocks back by `ResetTileGroup` (0x31A518). As she begins she notes her place (0x31E2A8) and makes an actor for what is seen inside her, and from then on no weapon does anything to a block of the level. After a death Samus begins again before the room, the scene comes again, and the Queen is as at first (tried).

## Her attacks

She has fifteen, some of them in several kinds, so 25 in her settings (0x3EEFD4). Her file gives no list of them; the code makes them all.

She is either **at the back** of the room or **a step ahead**. Walking forward and the short assault bring her ahead, walking back brings her home, and she never goes two steps.

| | when it may come |
|---|---|
| crushing | Samus is below her, and not holding on with the Spider Ball under a ceiling or to a wall some way up. At the back only at some distance; once ahead, at any |
| the short assault | only from the back |
| walking forward | not right after she walked back. If Samus is as high as she is, only while the Spider Ball holds on to a wall or a ceiling |
| walking back | only from ahead |
| the shaking jump | while the Spider Ball holds on to something other than a floor, or in a Spin Jump; the kind for the ceiling only for the Spider Ball, and not at the far end of the room |
| the balls of plasma | only from the back, and while none of the last ones are there |
| the roar | while an arc is there, at any distance; else only if Samus is near |
| the arcs of plasma | only from the back |
| nothing | she waits for some seconds; it is over early if Samus was hit |

**An arc that comes alone goes to where Samus is.** Along the floor: not while the Spider Ball holds on to anything steeper. Along the ceiling: only to someone high up. Up or down the wall: only to a Spider Ball at the far wall, down for one low on it, up for one higher. From the ceiling to the wall: only to someone who has been in a Spin Jump for more than a second. The arcs that come as a part of something longer don't ask.

## How they follow each other

Unlike other creatures, she doesn't take the best of her attacks but **plays combos**, and those are written in a script of her own on the cartridge. As she is made the game calls `Queen.CreateComboTree` with her AI (0x319CC0), and the script makes a list of combos for each stage by `CreateCombo` (0x31965C) and `AddComboAttack` (0x319E48). A combo is a tree: a first attack, and after each one those that can follow, each with a chance.

**A new combo is drawn** (0x31BE2C) from those of her stage, each by its chance beside the others':

1. Its first attack has to be able to come now, by the table above and all that every attack asks. One that is marked for it needs a Power Bomb in Samus's store.
2. The same combo doesn't come twice in a row, unless it is marked as one that may, or nothing else is left. A combo or an attack can also name others that may not come after it; her script doesn't use that.
3. Combos that begin with the same kind of attack as one of her last ones are left out, from the latest back, as long as others are left. **That has a slip:** the original looks for each of the alike ones only at its own number among them, in the list of all. So one is left out only if all before it in the list are alike too; the others may come again. Those with "Abuse" in their names are never left out.

**Within a combo** the next is drawn in the same way from those that may follow and can come now. If none can, the combo is over, and she draws a new one the next time. A follow-up that only waits for no time at all is the same as none.

**"Over when Samus is hit":** many follow-ups are marked so. As one of those hits Samus, the combo ends with that attack and she draws anew, and waiting ends at once. If the script gives an attack a shortest and a longest pause, she waits for a time between them after it (0x3197DC); hers has none.

**What her script makes of that**, in words; the numbers are on the cartridge:

- **Whoever stands too near is hit.** The two "Abuse" combos, the assault and the crushing for someone nearer than those begin at, have a chance so much larger than all others that one of them nearly always comes.
- **After walking forward she nearly always crushes**, if Samus is where that can hit; otherwise she may jump and then crush.
- **In the first stage** the arcs come one at a time, now and then two after each other.
- **In the second** the balls come too, with an arc after them and then a jump or a second arc, and an arc down the wall with the roar after it. That last one has the largest chance of them.
- **In the third** the balls come most of the time, and one of four things after them: an arc down the wall and the roar, an arc along the floor and up the wall that soon leaves the floor and one along the ceiling, an arc along the ceiling and down the wall that soon leaves the ceiling and a slow one along the floor, or the jump that shakes someone off the ceiling. The third of those only if Samus has a Power Bomb.

## Near her

**The crushing and the lunge** (the short assault) have no code of their own for the hit. Their actions say from when to when she hits and with what: `fDamageQueenCrushing` for some half a second in the middle of the one, `fDamageQueenShortAssault` to the end of the other, which also throws Samus as a strong hit does. Both numbers are on the cartridge. Who stands before her is hit; who runs away to the right as she begins gets off (tried, both).

**The shaking jump** hurts nobody. As she lands (event 148) the ground shakes (0x3BA2FC):

- a Spider Ball that holds on, to anything and anywhere, lets go and can't hold on again for a second, even with its button held;
- whoever is in a Spin Jump stops in the air and falls (0x2C59A4).

**The roar** (0x2F601C) lasts as long as the combo says, or half a second more once Samus was hit. It is over with another action. As long as she roars a wind blows to the right, away from her. It is the game's, not hers (game object +0x14C, and its seconds at +0x150):

- **It takes Samus and the ball along** (0x2DD6F0), more and more in the first two seconds, up to 400 units per second. What carries her to the left counts no more, and her own speed that way is set to none, but for the Spider Ball while it holds on. Against someone who is on the way to the left it has 0.7 of its strength. A Samus who hangs isn't moved. It does no harm.
- **It holds her missiles and Super Missiles** that fly toward her or up and down. Three shapes of the level say where: in `LS_QueenRoar`, right before her, all of those; in `LS_QueenRoarAll`, farther off, only those that fly slantwise. Such a missile stands still for all others, slows down to nothing within half a second or a second (0x2F5CD0), and then, or before her mouth (`LS_QueenRoarMouth`), it is turned around and tumbles away in its action "blownaway". At the end of the roar all that it still holds go at once (0x2F5B1C).
- **It does nothing to the arcs and the balls of plasma.** Nothing in this code asks for them.

## Her arcs

**A beam draws them.** While her action has the tag "Queen Plasma Arc Attack" plasma comes out of her mouth, from the joint `DC_Shot` toward `DC_FX`, and sweeps along as she turns her head. The beam itself is a part of her body and hurts whoever is in it. At each step the game looks where its line meets the shape that she stays within, the one of her spawn point (0x39D0E0). At the first such place it makes an actor, `queenplasmaarc`, and from then on that actor's line gets longer with the beam, 30 away from the edge. Around a corner it only goes on to the next edge, in the direction that the attack is for; with an edge skipped the arc waits.

**It stays** as an obstacle after the beam is over (0x5BFA58):

- for the seconds that her script gives that attack, or without any as long as the combo is played;
- no longer than that combo: once it is over, or the next is drawn, all its arcs go;
- 0.3 seconds after an arc hit Samus, if the attack at play is one that is over when she is hit. Then the beam ends as well.

It goes all at once, and its flames in the second after, each at a time of its own.

**The kinds:** along the floor, along the ceiling, up and down the far wall, from the floor up the wall, from the ceiling down the wall, five of those as ones that come alone, and a slow one along the floor, which is the first with a slower action. Two are named "FloorDisappear" and "CeilingDisappear". **Nothing of the room goes away with them, neither floor nor ceiling.** As the beam gets to the wall, event 148 ends the first arc and begins another (0x39CD3C). The first goes by itself after its seconds, so the floor or the ceiling is free again, and the one on the wall stays until the combo is over (tried).

**What it does to Samus:** `fDamageQueenPlasmaArc`, half of it with both suits, and she is thrown. She looks to the left after it, but to the right when a wall's arc was touched on its left side (0x42D2C8). The Screw Attack is no help. **Where she is safe** (tried, by the buttons): near the Queen for those of the ceiling and the far wall, as the beam goes over her there; under the ceiling as a Spider Ball for those of the floor. The arcs that come alone hit whoever stays where they were sent.

**What is seen** (0x3CA6AC, 0x3CAA08): a flame every 50 along the way, 100 at most, each with a red glow and with a height and a depth by chance, and at the arc's end the Queen's effect `plasmaarchit`. The last flame isn't handed to the picture, so one less is seen than there are. An arc hums as long as it is there.

**Her AI keeps a list of them** (0x319904, 0x31A7D4), three at most. By it the camera goes further ahead, and the roar comes at any distance.

## Her balls

**They are one actor**, `queenplasmaballs`. As event 148 of her attack comes it is made where she is, turned as she is (0x3BA0A8). Eight colliders and eight effects go along with the joints of its model, and **its animation is all that moves them**: no code of the game steers a ball, nothing is drawn by chance, and they don't look for Samus. First they fly out of her mouth, for some four seconds, then they go round the room in a loop of some eleven. She only ever does this from the same place, so they take the same ways each time (tried).

**They stay** for the seconds that her script gives that attack, or without any as long as the combo is played. Her script gives none (0x31FD10). Then their colliders are off at once, no more particles come, and half a second later the actor is gone. They don't burst, neither at a wall nor at Samus. She doesn't begin the attack again while they are there.

**What they do to Samus:** `fDamageQueenPlasmaBalls`, half of it with both suits, and she is thrown. The same ball can hit her again later. The Screw Attack is no help. **She can't shoot them down:** they have no life, and missiles fly through them (tried). But there is a place in her room where none comes, on the floor some 1,150 ahead of her (tried, standing).

**Each hit is heard:** their attack part tells them of it, and the script plays one of two sounds where the balls' actor is (0x31FBFC, 0x31FB30). It doesn't count for her combos. An attack that is over once Samus was hit goes on.

## Her mouth

`src/game/world/queen_mouth.cpp`; the ball's side is `ball_inside.cpp`, the camera's `src/game/camera/queen_camera.cpp`.

**When the beam takes hold.** Her grapple point is of the kind that tells her AI ([grapple-beam.md](grapple-beam.md)), and it is there only in some of her actions: struck back as she bites, she hangs in "attacksynchrofailloop" and her mouth can be taken (tried). At first the beam only holds, with her in "yankinit". From then on she is in a state of her own, and each way out of it is by one of these:

- **Nobody pulls:** after five seconds she breaks free ("yankbreak", 0x319B6C).
- **Samus pulls** with the stick away from her (0x31B2E8). She drags, and after 1.5 seconds of it the Queen is **stunned**.
- **Samus stops too soon:** within 0.2 seconds nothing happens and she can pull again; later the Queen breaks free.
- **The button is let go:** the Queen recovers ("yankrecover", 0x31D648) and the fight goes on.

While she is held Samus is kept some 50 before the mouth: whoever stands nearer is pushed back, at 300 a second at most (0x31D8A0).

**Stunned** (0x31CD6C, 0x31BC88) she lies there with her mouth open for six seconds, or until she took as much harm as her settings say. Each of these ends it sooner or later, so she always gets up again.

**The ball rolls in** as soon as it is as near as her mouth, on the ground (0x31AABC). A stunned Queen's mouth that it rolls onto takes it as well. Then her colliders are off, so nothing of hers touches it and nothing hits her, and:

1. **First it is led in** (0x33CCE4), for some two and a half seconds; the input isn't heard, and it comes down if it came in high. Its action "queeninside" says the way, and time in that action is the place in her.
2. **Then the stick moves it**, deeper or back, along the same way. **It can't get back out by the mouth:** the least that the stick goes back to is 3.75 seconds into the action, some 1,460 beyond the mouth (tried). The original's code has a way out there, for a ball that is before the mouth again, but no stick brings it there.
3. **It is hurt** every half second (`fDamageQueenInside`), without being thrown.
4. **Ten seconds** after it came in she spits it out: the script plays the scene `metroidqueenspit`, and the fight goes on with the Queen at the back of the room. All shakes 2.3 seconds before. While a Power Bomb of Samus lies there the time waits for it.

**Meanwhile** (0x306D4C) the Scan Pulse, the Beam Burst and the Phase Drift aren't there, the Lightning Armor is chosen, and nobody stands up. Afterwards the ability from before is chosen again. A ball whose energy is gone is let go first, so that Samus plays her end; then the room begins anew (tried). Nothing hides the Queen's inside for that: her step leaves out all that it does once the one who plays is dead (at 0x31AF6C), so throat and stomach stay where they are until the room begins anew. They are seen for the first four tenths of a second or so; then all but Samus goes black, as at every death. In the original and in ours alike (seen side by side, 2026-12-30). It is hidden as she spits the ball out, and as she dies herself (0x31D924, not ported).

**What is seen** (0x31CDD4): a second actor stands where she is, turned to the picture, with a throat and a stomach. As long as the ball is in the throat only her own throat is hidden, and from its action's frame 34 on her body too.

**The camera** QUEENGRAPPLE (0x3B8ECC, 0x3B97D8) stands beside her mouth and goes further off as Samus goes away; at the back of the room it goes over to the fight's own camera. If she is a step ahead it has another place while Samus pulls and another for a Samus high up. With the ball inside a file of its own moves it (`queeninside.bccam`), by the time of the ball's action. Beside the original in the emulator its place and direction were the same to 0.0001 in most steps, and so were the ball's end place, the life it loses and the ten seconds. As long as it has the picture the level's script gives Samus and the Queen their finer models back (`SetLowModelsVisibility`).

## Inside her

`src/game/world/queen_inside.cpp`, and for what she makes of it `queen_mouth.cpp`. The ball's action in there names other actors for its bombs, "bombqueen" and "powerbombqueen" (the tags "Tweak Bomb CharClass" and "Tweak Power Bomb CharClass"). They are the usual ones ([shots.md](shots.md), "The ball's bombs") but for this:

- **Where they lie** (0x329B2C, 0x3B8C48): behind the ball's body, on the floor of her throat.
- **A bomb** (0x3299EC) hurts her only if the ball lay **at her heart** as it was laid: that is deep in her stomach, in the last 25 of its action's 140 frames ("Queen Bomb Core Damage"). In her throat it goes off and does nothing (tried). The harm comes once, when the bomb has been going off for six tenths of its time.
- **A Power Bomb** (0x3B8B14) hurts her wherever the ball is, a third of a second after it went off.
- **The harm** is that of the usual bomb, times her own number for bombs or for Power Bombs. With the player's files a bomb takes 10 of her 10,000 and a Power Bomb 1,000 (tried).
- **Her inside flashes** with each bomb. With a Power Bomb it would too, but in the same moment the inside is hidden. She herself doesn't flash then.
- **In the two scenes that spit the ball out** she has the colors that go with her life ([alpha.md](alpha.md#its-colors-by-its-life)); they come from an action's event 140.

**After a bomb** (0x31B19C) she spits the ball out as soon as its harm since the ball came in is as much as her settings say (`fInsideMaxDamage`), or if it brought her to her next stage; then she staggers for that once the ball is out. Not while a Power Bomb lies there. **After a Power Bomb** (0x31D3F8) she always does, by a scene of its own, `metroidqueenspitpowerbomb`. That ends the stun at once too.

**The Beam Burst does nothing in there:** it isn't there to be chosen ("Meanwhile", above). The code has a shot of it for her inside all the same, `CEnergyWaveQueenMovement` (0x3C7840 to 0x3C7C04), which goes ahead of the ball to her heart, and the actor files name it. But the code has no name of its actor and no tag that would ask for it, so nothing fires it. It is ported and never used, and so is its parent `CEnergyWaveMovement`, which flies after a target (`src/game/world/homing_movement.cpp`).

## Her death

`CQueenAIComponent::died` (0x31D924), in `queen_mouth.cpp`. It does at once, in this order:

- It notes whether a bomb or a Power Bomb did it (`QueenDeadByBomb` in the section "Boss"). The note is on the board that no save keeps.
- It lets a ball inside her go, and hides her inside.
- It calls the script's `OnQueenDead`, which begins the scene `metroidqueendeath` ([cutscenes.md](cutscenes.md)).
- It takes away her, her inside, her balls and her arcs.
- It adds one to the count of Metroids, so that the display shows one less.

**After the scene** the script makes a checkpoint. A save after that keeps her beaten: on Continue she isn't there, and her room is open (tried). The way on to the Baby's scene is a few steps from there ([baby.md](baby.md)).

## Beside the original

In the emulator (2026-12-30), each attack asked for alone. By the numbers:

- **The arcs**, from the ceiling to the wall, down the wall and from the floor to the wall: they come, go on, go out and are gone within 0.07 seconds of the original's, and lie along the same lines, within a flame's place or two of 50 while they grow. One takes 200 from Samus in both. When it hits her wasn't compared, as she stood elsewhere.
- **The balls** come at the same moment, 1.6 seconds into her action, at the same place, and play the same. Her inside glows green from then on, also in the attack after it.
- **Her roar**: the same times.
- **Her death**, by a bomb at her last point of life: the camera of its scene was the same to 0.001 in 95 of 100 steps over 18 seconds, and Samus stands at the same place after the ball was let go.

The pictures agree too, but for the shape of flames, sparks and smoke, which is chance. Not compared: her crushing, her lunge, and the arc up the wall.

## Played with the buttons alone

A test plays the whole fight from her door on, with what the walk through Area 10 ends with ([area10.md](area10.md)): 362 energy, 67 missiles, five Super Missiles and Power Bombs, 1,300 Aeion. It sees where she, her arcs and her balls are, and its rules (`tests/world/queen_player.h`) choose the buttons. What it does:

- **It shoots missiles** into her mouth while that is open, with the Lightning Armor on.
- **At her crush** it jumps to the far wall if she is ahead of her place at the back of the room.
- **At her arcs** it goes where they don't lie: as a ball on the floor, or under the ceiling by the Spider Ball.
- **Her balls** fly the same way each time, so it learns that way and stands where none comes.
- **As she bites in a stagger** it strikes her back, takes her mouth with the Grapple Beam, pulls until she is stunned, rolls in and lays one Power Bomb.
- **What she drops** in her staggers it picks up: missiles, energy and Aeion.

**With Power Bombs inside her** she died in each of nine random starts, after 5,779 to 8,235 steps (some 3 to 5 minutes), with 314 to 399 energy left. Played again on 2026-12-31, with the trail of the High Jump Boots, which draws random numbers too, she died in eleven of twelve. In the twelfth (start 2) Samus had no missiles left in the last stage, went on with the beam alone and was dead after 10,246 steps. **With missiles alone at the end** she died in three of nine (6,740 to 8,273 steps); in the other six she still lived after 11,000 steps. On 2026-12-31 it was seven of twelve, and on 2027-01-01 nine of sixteen, before and after her missiles got their sounds, which draw random numbers too: another fight for each start, and as many won. That is a limit of these rules; whether the original is as short of missiles isn't checked.

## The third weapon

`CHomingMovement` (0x2D6E10, 0x36AAFC, 0x2D6ECC) turns to its target in each step, and is over once that is dead or has no collider for it. `CEnergyWaveMovement` (0x365928) also gets faster the farther away the target is, goes through walls and hits nobody but the target.

## The camera

It looks further ahead of her while arcs are there and comes back when they are gone, at the same speed both ways (in 0x31DF5C). Her settings have a speed of its own for the way back, which nothing reads. The box of the fight is from her place at the top of her to so far ahead (0x5C2700).

## Not ported

The pieces with their sizes are in [area10.md](area10.md), "What is missing".

## Tests

**Which beam she fires:** a test that gives her items has to say so to the game (`Game.OnPrimaryGunsPropertiesChanged`). Of the Queen's tests in the game itself only the `queen_beaten_` ones do; in the others she fires the Power Beam.

- `queen_combos`: her script and 60 made up on the spot run in the original and in ours, and make the same trees; then drawn requests choose, end, give up, hit Samus and pass time, and both have to be at the same attack with the same time left and have drawn as many random numbers.
- `queen_attacks`: the list of attacks, when each may come and what it does as it begins, by drawn places, movements and touches; the camera, the stages, what hurts her.
- `queen_ai`: some 14,000 drawn hits, stages, events, touches and ends of the roar, each with her place, her action's tags and her life drawn too. What her parents do is stood in for.
- `queen_strikes`: the roar with drawn shapes, missiles, times and wind, and the stamp with a drawn ball and Samus. How a missile's turn and the end of its effects are shown is stood in for. `held_player` has what the wind does to a speed; `samus_falls`, `ball_rolls` and `spider_ball` blow it through whole steps.
- `queen_strikes_in_play`, for three random starts: she crushes, lunges, stamps and roars as the test asks, at a Samus who stands and at one who gets away by the buttons, at a Spider Ball on the wall and under the ceiling, at a Spin Jump, at the ball and at missiles.
- `queen_boost_in_play`, for two random starts: a Power Bomb shoots the Spider Ball off the far wall at her head, while she breathes an arc and while she rests.
- `queen_arcs`: some 21,000 drawn requests: the beam along rooms with drawn corners, both parts of an arc, its flames from the first to the last with all their numbers, when it goes, the Queen's list, and what its hit says. What the beam touches is taken from ours, and that the actor is made and gets longer is stood in for. How many flames are handed to the picture isn't compared.
- `queen_arcs_in_play`, for three random starts: all fourteen kinds as the test asks, where each lies and for how long, at a Samus whom it hits and at one who is safe; a fall onto an arc, the wall's after the floor's is gone, the camera, and her giant bite.
- `queen_balls`: some 14,000 drawn requests: that they are made, where and for how long, that the Queen knows them, and when they go. That the actor is made is stood in for in the original.
- `queen_balls_in_play`, for three random starts: at a Samus in their way and at one where none comes, that they fly the same way each time, missiles through them, that they go with the combo or after a time of their own.
- `queen_mouth`: some 16,000 drawn stands of her three states: the beam taken, pulled and let go, how far Samus is pushed back, the stun, the ball that comes near, each step inside with its harm and its end, what is seen of her, and how the ball is held and let go with its abilities. The scripts, the models and her parents are stood in for.
- `queen_inside`: some 50,000 drawn requests: bombs, Power Bombs and the unused shot of the Beam Burst inside her, where each is laid, each step, and what she makes of it. What the usual bomb does, her life part and the scripts are stood in for.
- `queen_inside_in_play`, for three random starts, by the buttons: a bomb in her throat, bombs at her heart until it is enough, a Power Bomb, and a bomb that brings her to her next stage. Her life is set for each.
- `queen_dies`: 1,500 drawn deaths, each with what killed her, what is there of her, whether the ball is inside and the count, and 1,960 drawn requests to event 64. The script and what her parents do are stood in for.
- `queen_beaten_in_play`, for two random starts, and `queen_beaten_by_missiles`: the whole fight by the buttons ("Played with the buttons alone"), her death with and without the ball in its scene, the count, the checkpoint, a save, Continue, and the way to the Baby. What Samus has is set as she falls in, and nothing after that.
- `queen_camera`: 12,000 drawn steps of her camera. What its file says is stood in for.
- `ball_in_queen`: each step that the ball makes inside her in the game itself, some 320, done once more by the original from the same place. How far its action moves it is asked of ours. In the same steps the unused shot of the Beam Burst goes ahead of it.
- `queen_mouth_in_play`, for three random starts, by the buttons: she is struck back, held until she breaks free, pulled too short and pulled until she is stunned; then she is left alone, and the ball rolls in, is moved about, hurt and spat out; and it dies in her, and the fight begins anew. That she bites is made up.
- `queen_in_play`, for three random starts: the scene, three stages of combos, in the last two with her balls of plasma, what hurts her and what doesn't, all staggers, the Power Bomb at the end, and a death of Samus. Its hits are made up but for those of one part, in which Samus shoots at her mouth by the buttons.
- `blocks` and `scenery` have the blocks that are put back and whether a group of the scenery is on, which her level's script asks.
- `actor_files`: her settings
