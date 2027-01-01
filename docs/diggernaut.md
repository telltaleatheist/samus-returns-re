# The Diggernaut

The mining machine that Samus fights in Area 7, and that has the Power Bomb behind it. It is the level's `SG_ManicMinerBot` in `s070_area7` ([area7.md](area7.md)); the machine that hunts her in Area 4 is another actor. `src/game/world/diggernaut_ai.h`, over what bosses share ([alpha.md](alpha.md)). Tests: `diggernaut_ai` compares it with the original by drawn requests; `diggernaut_in_play` is the game itself, from its door to the last stage, at three different moments, and with either arm first; it keeps the machine from attacking. `diggernaut_drills` and `diggernaut_drills_in_play` have the attacks with its drills and the order of all, in the same two ways, `diggernaut_lasers` and `diggernaut_lasers_in_play` those with its lasers, `diggernaut_vortex` and `diggernaut_vortex_in_play` the vortex, `diggernaut_rocks` and `diggernaut_rocks_in_play` the rocks, and `diggernaut_ring`, `stun_camera` and `diggernaut_ring_in_play` the last stage until it dies. `diggernaut_by_keys` plays the whole fight by key presses alone.

So far it comes, its head can be worn down, it goes down stunned, loses the drills of its two arms, and dies in its last stage by bombs in the ring around its head; and all nine of its attacks are there. Its last scene leaves the Power Bomb, with which Samus blows its wreck out of the way.

## How it comes

As Samus comes through `DoorManicMinerBot`, which takes a charged shot, the level's script plays the scene of the fight once ([cutscenes.md](cutscenes.md)). The door shuts in it. The script doesn't lock it, nor does it name it to the machine as the Metroids' doors are; the fight's camera is on as the scene ends. The Power Bomb behind the machine is hidden from then on (0x3DE640).

**Samus has a simpler body in this fight.** Before the scene the level's script hides `C01_Body_Ch` of her model and shows `C01_Combat_Ch`, and turns that back once she dies or the scene of its death is over. It doesn't ask which suit she wears. The Gravity Suit's model has that part, and so have all three of Fusion Mode's; the Power Suit's and the Varia Suit's don't, so in one of those only her arm cannon would be seen, in the original too. By her items she wears the Gravity Suit here; a test that gives it to her must also let her model follow ([entities.md](entities.md)). The scripts of Area 10 and of the last level on the surface do the same ([area10.md](area10.md), [ridley.md](ridley.md)).

**The bright magenta in its mouth is the game's own.** It is the part `C01_Mouth_Ch` in the material `MP_ManicMtl00_20`, whose first color in the model's file is 1, 0, 1. The shader adds that color where the texture `manicminer_a` is bright, without any light on it, as it does with the machine's blue and red lights. (Tried: with that color black the patch is gone. No picture of the original was beside it.)

It stays where it is, in the background. The fight's camera has more room around it than around a Metroid: 500 to the sides and below and 700 above, and while it is stunned 2,000 to the sides, so that both arms can be seen (0x5CAAC0). What it otherwise shows above and below Samus, 200 and 100, is none here (0x3DC9CC).

**The music of the fight** begins while that scene still plays, by an action in it (232, [audio.md](audio.md), "What goes on"). When Samus dies only the tune of her end is heard, and before its door the hall's own music is back. As the machine dies its music ends. The room has another piece from the last scene on, and a third once the way behind the wall is open: both belong to the setups that the room gets ("Its end"). Tests: `diggernaut_death_in_play`.

## The head

**Its head has a life of its own for each of three stages** (0x3D92B8, 0x5CAA18), and the machine's own life is never touched by a hit (0x3DD86C). Once that is used up the machine is stunned, and the head has less than at first (0x5CAA68), until the next stage begins with a whole one.

**What counts** is a missile, a Super Missile, the Plasma Beam and any beam under the Beam Burst, each by a factor from the balance file. Other beams, the Screw Attack and all that hits its drills do nothing. A bomb counts only where the hit names no collider.

**Shots touch the head only while one of its turning lasers is at work.** That isn't in the code but in its actions, which turn the head's collider on: of all of them only the two laser attacks do. At any other time a shot flies through it. (Tried: her own missiles and her Plasma Beam wear the head while the action of the first laser runs, which the test starts, and her missiles go through it before that. The Power Beam does nothing.)

## Stunned

It falls (0x3D9CF8) by one of several actions: one for each stage, in the second one for each arm that is left, and others when it was drawing her in. In the first two stages it lies with the drills of its arms on the floor for the time of its fall and two rounds of the action after it (0x5C1314), some 25 seconds in the first. Nothing hurts its head meanwhile. If she is too slow it gets up again (0x3D9618), with the same arms and in the same stage.

- **A bomb in a drill** takes that arm's (0x3DD86C). It goes dark, the next stage begins at once, and the head is whole. The bomb's middle has to be in the box of the drill as it goes off, and only while the action says that bombs count (`Manic Miner Bot Allow Bomb Damage`), which begins five or six seconds after it began to fall. Either arm can be first. Event 70 of its actions (0x3DB64C) has the head look as broken as it is, and the whole machine flashes as if it was hit ([effects.md](effects.md)).
- **It waits for a bomb** (0x3DB354): with one in a drill that is still whole it goes over into "stunrelax" and holds it open, so that it doesn't close before the bomb goes off.
- **While nothing can hurt her** her bombs in the drills vanish (0x3DB354).
- **Bombs that lie where the arms come down** go off as they do (0x3DC45C).
- **The way into a drill is at its top.** It stands on the floor, solid, with three rings that turn one above the other. On the side to the machine there is an opening above the highest, and from there a shaft goes down to the glowing middle, where the bomb has to go off. She climbs the outside with the Spider Ball, rolls over the edge and drops in. Each of the three heights has blades outside and others in the shaft, which show and hide in turn. Something hangs before the upper half and hurts, so she has to come from below. In the first stage all three heights are free outside at the same time for a while, in the second only one after the other.
- **The drills on the floor hurt her** where blades show, and are solid. For 0.3 seconds after that they aren't, so that she isn't caught between them (0x3DA0D4, 0x3DCF68).

**In the last stage** it has no arm to lose. Here it is stunned for the time that its settings give for one and a half turns of its head, and gets up again. Meanwhile the ring around its head turns.
**The first of these stuns is shown by a camera of its own:** event 100 of "finalstuninit" plays the file `finalstun.bccam` around the machine (0x359094), only while it was stunned once in that stage. As the file begins she hears no buttons, and she does again as it is over (0x3DC6C4, 0x3DC990), some five seconds later. Tests: `callbacks`, and in the game itself `diggernaut_vortex_in_play`.

## The ring

`src/game/world/diggernaut_ring.cpp`, all of it part of the machine's AI.

- **Two rings turn against each other**, a small one and a big one around it, by a sixth at a time. Then they rest for 1.2 seconds (0x3DCF68). Each has three contacts, a third of a turn apart. So whenever the rings rest, each contact of the big one has one of the small one behind it, and another one at the next rest.
- **A bomb near a contact is drawn in** (0x3D8F60): one laid less than 262 from the middle and within some 18 degrees of one of the big ring's is put onto that, 220 from the middle. It then goes round with the ring (0x2A52E0). This goes by where the contact is, also when that is lost already.
- **As it goes off it takes both contacts**, the big ring's and the small one's behind it, if both are still there (0x3DD86C). While the rings turn there is mostly none behind it, and then there is only a spark (0x3DC30C). A bomb whose contact has a lost one behind it does nothing at all.
- **What is lost stays lost** when the machine gets up. The action itself marks the contacts that are left, and takes the marks away again (events 122 and 123, which do the same for the drills on the floor).
- **With all six gone it dies**, 0.3 seconds later: its life ends as if by a hit, however much of it is left. The last bomb does kill it by itself.
- **The lightning** on the ring comes and goes by a clock of 23.4 seconds: on after 1.35, 9.15 and 16.95 seconds, each time for 3.9. It flickers for a second before. While it is on, the machine's colliders named `stundamage` hurt her. The part that is lit has the color (0, 0.9, 1), which the code makes as the game starts (0x787D00).
- **As the Spider Ball Samus holds on to the ring and goes round with it** ([movement.md](movement.md)), and her bombs don't throw her off. Tried so: she takes hold at a contact and lays a bomb just before the ring rests with one of the small ring's behind it.
- **Samus herself, and the ball without that button, go along too** while they are on top of it ([movement.md](movement.md), "Ground that turns"). Not for long: as she comes some 60 to the side of the middle the machine hurts her and throws her off, and the ball a little later. `diggernaut_head_in_play` puts both there.

**How it can be done.** The order matters: the last pair stands together at only two of the six rests, half a turn apart. Whoever is unlucky has it at the bottom of the ring, or on its lower side, and has to ride there.

## The ring's camera

The controller MANICMINERBOTSTUN ([scene.md](scene.md)), `src/game/camera/diggernaut_camera.h`. Two events of the machine's actions belong to it: 69 begins it, in all three stages, and in the last one the ring is held in the middle from then on; 99 turns Samus to the machine, only the first time in the last stage.

- **With an arm left** it stands to one side of the machine or the other, by where she is, so that the drill there is seen. On the side of an arm that is gone, and between the two, it is the fight's own camera, more of it the nearer she is to the machine's middle. High above the machine it gives way to that too.
- **In the last stage, while Samus isn't on the ring,** the picture is that of the fight's own camera, which comes after it. As she comes to be on the ring as a ball it goes near and to the ring's middle, in two seconds, and back in half a second (0x419D38).
- It is over as soon as the machine isn't stunned.

## What it attacks with

**Nine attacks, each for certain stages** (0x43FA74). In a stage all that belong to it are as likely, near or far, whichever way it looks.

| Attack | First stage | Second | Last | Ported |
|---|---|---|---|---|
| whips its drills across, `WHIPPINGDRILLS` | yes | | | yes |
| turns them, `ROTATINGDRILLS` | yes | | | yes |
| drives them into the floor, `CRUSHINGDRILLS` | | | yes | yes |
| the turning laser, `ROTATINGLASER1` and `2` | the first | the second | | yes |
| several lasers through the room, `MULTIPLEPIERCINGLASER` | | | yes | yes |
| the vortex, `ABSORPTIONVORTEX` | | yes | yes | yes |
| throws rocks, `ROCKTHROWING` | yes | | | yes |
| rocks and a laser, `ROCK+LASER` | | yes | | yes |

So nothing asks which arm it has lost: an arm goes with a stage, and in the last one it uses both drills again, dark as they are.

**Which comes next** (0x3DBFD4):

- After so many other attacks (a number drawn between two that the settings have for each stage, 0x3D94F4) comes the one in which it can be hurt: a turning laser, or the vortex, whichever may. In the last stage that is the vortex. Before that no turning laser comes, and in the last stage no vortex either.
- In the first stage it throws no rocks until it has both whipped and turned its drills once.
- Otherwise it is drawn, never the same twice in a row, and first one that wasn't among the last four (0x5A1DA8).

(Tried, three whole fights through the first two stages with no attack kept away. In the first stage two others came before each turning laser, no rocks before both drill attacks had been there, and it was stunned in the fifth laser, once in the fourth. In the second the rocks with their laser came first, then the vortex, and after two or three of these the turning laser, in which it was stunned at the fifth to seventh time. How long it takes is up to how well one shoots.)

**Whipping** (0x443320): three times across, to and fro, beginning on the side she is on (0x5CBEC8). **Turning** (0x442E1C): they stand side by side before it and are pushed apart. As either ends the machine asks at once what comes next (0x3DAFF0), and if that is another attack it begins in the same step, with an action of its own for going over. In the game they hit her nearly every time where she stands still.

**Into the floor** (0x442B2C, 0x44299C): three blows, each farther out. At each a wave runs along the floor from either drill, to both sides, 1,050 far in 0.6 seconds (the settings' `m_fAttackCrushingDrillSonicWaveTime`), and hurts whoever isn't in the air. What is seen of the blows is an actor of its own, `manicminerbotcrushing`, for as long as the attack lasts. (Tried: standing beyond the drills she is hit at every blow; the waves pass under her when she jumps, but not one that begins right beside her.)

## Its lasers

`src/game/world/diggernaut_lasers.h`.

**The turning laser** (0x43C3EC) comes from the ring at its head and turns with it. In the first stage there are two, one to either side; in the second there are three, one ahead and two turned away from it by nearly a third of a turn each. An action shows for some three seconds, with thin lines, where they begin. Then they burn and go round, as often as the settings say for each stage (`m_iAttackRotatingLaserNumLoopsStage1` and `2`: twice), in 16 seconds. Out of its drills it goes over into this attack with an action of its own, as it does between those (0x5CBD90).

- Each is a line of 3,000 from the ring (0x43B7E0), up to the first thing in its way that isn't she. She stops none, and is hurt once a step at most, by `fDamageManicMinerBotRotatingLaser`. A collider that is nobody's lets it through. If nothing at all is in its way, the original takes the level's middle, 0, 0, for its end; so does ours. In its room there are always walls.
- Being hit knocks her aside like most hits. It isn't one of those that throw her far. The hit itself has no push of its own (0x43B7E0), and its armor gives no other reaction (0x5CABFC); how far she goes is up to her own reaction to it, which wasn't compared here.
- **This is the attack in which its head can be hurt**, see above, and nothing else makes it go down in the first two stages.

**Eight at once** (0x5179C8), in the last stage: an actor of its own, `manicminerbotlaser`, which is made where the machine is, plays three actions one after the other and is gone with the attack. Its eight joints move through the room, and what they carry hurts; the lines from the machine's ring to them are only drawn (0x517630). Where they will be is shown before they burn. They come in from both walls, the lowest ahead, go out again with room between the second and the third of each side, and come in once more with room under the highest. The machine's own action ends as the actor's second does (0x51781C).

(Tried, at three different moments: where Samus stands she is hit, by all three. Moved between the turning ones, at sixteen units a step, and held at those heights between the eight, she isn't. That was done by placing her; with the buttons it can be done too, see "Played with the buttons alone". Her missiles wear its head while the laser turns.)

## Its vortex

`src/game/world/diggernaut_vortex.h`.

It lowers its head and draws in the air before its mouth, sweeping from the side she is on to the other and back, three times across (0x5CBFAC, 0x4469D4). What draws has a round collider of its own, of the kind "absorptionvortex", which goes along with its head.

- **Samus** is held as soon as she touches it (0x447270): she is taken to its mouth, bitten, and dropped, with one of three holds for whether she is more than 400 to its left, more than 400 to its right, or under it. That takes `fDamageManicMinerBotGrab`, once (0x3DB64C with event 158). The value that has the vortex's own name isn't what counts here. As the ball she is made Samus again first. **The ball that holds on with the Spider Ball isn't taken.**
- **Her bombs** that lie within 50 of its reach are held: they no longer burn down, and go to a place 200 before its mouth (0x446AC4), at 800 a second by the settings (`m_fAbsorptionVortexBombSpeed`), half as fast again once it no longer draws. There each goes off at once and hurts the machine's head, without the head's collider being asked. This is how its head is worn down in the last stage, and one of two ways in the second. A bomb that is still on its way as the attack ends goes off where it is and hurts nothing.
- **Her missiles** are drawn in likewise, and vanish. They do nothing to it. Those that have already bounced off something are left alone.
- As its head is worn down it falls in a way of its own for the side it was at.

(Tried, at three different moments: she is held on either side and in the middle; bombs laid in its way are drawn in and stun it in the second and the last stage; missiles do nothing; after it got up it goes on attacking.)

## Its rocks

`src/game/world/diggernaut_rocks.h` is the attack, `diggernaut_rock.h` one rock.

**By their looks they are big purple bubbles.** The code calls them rocks, their model and the effect as they burst bubbles.

- **They fall in waves of seven** (0x434454), one beside the other from wall to wall, always at the same places; only how high each begins is drawn. In the first stage there is one wave, in the second three. The first rock of the first wave is on her side.
- **There is no room to stand between two.** They are some 340 across and fall 346 apart. (Tried: halfway between two she is hit.) The way through is to shoot one: missiles, beams and more hurt it, and two missiles are enough. (Tried: in the gap it leaves she isn't hit.) How much a rock takes, and what it may drop, is in the files.
- A rock bursts a little above the floor, or as it hits her (0x3F3AB4, 0x3F3BF8). A shot that doesn't break it makes it white for 0.15 seconds. The original would let it flicker by the time of an enemy's life part, which the rock doesn't have (0x3F3CE4).
- The attack shakes the camera, and out of it the machine may go right over into its drills or its laser.

**The laser in the second stage** (0x43498C) goes after Samus from the ring at its head, with a mark where it aims, ever slower as it comes near.

- **It only makes ready to burn when it is within 25 of her and she stands still.** As long as she moves it just follows her.
- Then the mark stays where it is, turns from orange to red and back, and its two rings draw together (0x4341BC). After that the laser burns there for its time and hurts her within 75 of the mark, once a step at most, by the same value as a rock, `fDamageManicMinerBotRock`. What is between the machine and the mark isn't hurt. Then it aims anew, several times in one attack.
- If a laser is still to burn when the last wave is down, the attack waits for it.

(Tried, at three different moments: seven at once, as many waves and as fast as the settings say; it aims within 20 of her, burns her where she stands, and doesn't when she goes away in time; nothing is left lit after the attack.)

## A chosen attack that it can't begin

**It may choose an attack and be stunned before that begins.** What it chose is then kept, in the original as in ours: neither the stun (0x3D9CF8), nor the change of stage (0x3DC6AC), nor the way to fight that comes with it (0x256C50, and what the old and the new one do there, 0x5A41B0 and 0x5A4110) lets go of it, as other creatures' stuns do (0x2570F0, 0x257F68, by 0x256B58). If the next stage doesn't have that attack, nothing would ever come again. The original can choose anew when an attack has waited too long (0x256930, 0x259B00), but only by a preset with `m_fAbuseTime`, and none of the Diggernaut's has one.

**No player can bring that about.** Its head is worn down only in two ways: by shots while a laser turns, as its collider is off at any other time, and by bombs in the vortex, out of that attack's own step. Both are attacks that have begun, and beginning lets go of the choice. The stun ends the attack, and as long as it lies there it chooses none ("Ignore Attack"). (Tried for the vortex: from the stun on it has neither an attack nor a chosen one.) Only a test that wears its head at another moment runs into it.

## Its end

`src/game/world/diggernaut_death.cpp`; its last scene is in [cutscenes.md](cutscenes.md).

1. **It dies** (0x3DCC0C), and its own script hears of it by `OnDead` ([life.md](life.md)), which begins `manicminerbotdeath`. As that begins, the level's script turns on the sphere with the Power Bomb (`LE_PowerUp_Powerbomb`) and `Door024`, and notes `manicMinerDead` in what the level remembers.
2. **The scene ends**, and the script calls `OnDeadCutsceneEnd` (0x3DAD48): the wall `LE_ManicMinerWall` plays "demolish" and gets the wreck's arm to stand in the way, it is told which machine it was, Samus can be hurt again, and the machine counts as dead. **The wall isn't down yet:** the wreck hangs in it.
3. **She breaks the sphere and takes the Power Bomb.**
4. **A Power Bomb goes off, anywhere** (0x347718 tells the boss that the level has now, 0x3DA914): the wreck plays "disassembling" and the wall "disassembly", the camera shakes, and `manicMinerDisassembled` is noted. At the end of that action (event 243) the arm and what stands for the fallen wall are gone, and there is no boss any more.
5. **The way on** through `Door024` is open.

**What the level remembers.** As the level begins the wall looks at the two notes (0x4438F0): with the second it is at the end of "disassembly", with only the first it plays "demolish". The wreck is a creature, so it has to be made again: the scene gives the room the setup `ManicMiner_Dead` (event 240), and when Samus starts in that room, the level's script has the machine made, puts it on its last action and calls `OnDeadCutsceneEnd` once more. Taking the Power Bomb makes a checkpoint at the start point in that room, so that is where a Continue leads. "disassembling" gives the room and those around it the setup `PostManicMiner`, with which that isn't done.

**Five events that never come.** 141, 189, 190, 191 and 225 do much the same as the level's script does: note the death, keep her buttons from her, turn on the Power Bomb, put her in her place, and hang the wreck in the wall. The scene does set them off, but by its own actor, which has no AI to hear them. They are ported, and compared with the original.

**It can come back to life.** **Read from the code, and seen in ours; not tried on a 3DS.** Only a creature that dies tells the group that made it. The machine that the script makes after a Continue is only marked as dead, so its group stays on, and that is kept. When Samus then blows up the wreck and comes back to the room by a Continue, a machine that lives is there and attacks. It takes a Continue between taking the Power Bomb and using it. Further up, a trigger (`TG_ManicMiner_Dead`) gives the room its last setup, without the machine; from then on it can't happen.

## Played with the buttons alone

`tests/world/diggernaut_player.h` is a player made of rules: it looks at where the machine is, what hurts and which contacts are left, and presses keys. It knows places and the ring's turning exactly, where a player has only their eyes. From the door on nothing is set. Samus has what a player has who comes there: the Spider Ball, the Space Jump, the High Jump, the Screw Attack, the Plasma Beam, 399 energy and 84 missiles. The walk through the area came to the door with 324 energy of 399 and 80 missiles of 87 ([area7.md](area7.md), "On foot"), and with that it won as well.

**The whole fight can be done, and without being hit.** (Tried, at ten different moments, with either arm first: won each time without a hit and without giving her energy, in 9,000 to 15,000 steps, some five to eight minutes. Then the last scene, the Power Bomb, the wreck and `Door024`. Three of them are tests. Of all nine attacks each came and missed her. In five more tests she stands still once for each of them, one to three in each test, and each hits her; she still wins, at each of ten moments. Together they would take more than the 399 she comes with: what a rock drops is luck, and the last stage has no rocks.)

| Attack | How it misses her | What it takes otherwise |
|---|---|---|
| the drills swung through the room | a jump over the lower one, on in the direction in which they go | 150 |
| the drills brought together | up and to the outside with the Space Jump | 150 |
| the drills into the floor | in the air at each blow, and not beside the drills | 150 |
| the laser that turns, two beams or three | round the head with it, over the top with the Space Jump; its head hurts too, by 75 | 150 |
| eight at once | outside first, then between the second and the third | 150 |
| the rocks | shooting the one overhead | 75 |
| the rocks with the laser | the same, and a few steps aside whenever the mark stays where it is | 75 |
| the vortex | as the Spider Ball, holding on to the floor | 300 |

**What a player finds hard,** by where the rules went wrong most often:

- **To see that the way into a drill is at the top,** and to come to it from below.
- **The drill in the second stage.** Its heights open one after the other, so she has to stop on the outside between two of them, and the ball rolls on a little after the stick is let go.
- **The last pair on the ring.** In one time that the machine is stunned the lightning leaves two gaps, with room for one bomb each, so three pairs take two times at least, and the last one, which stands together only now and then, may take several more.
- **To get at its head in the last stage.** No laser turns there, and only bombs that the vortex draws in wear it down. So the fight goes on until that attack comes.
- **Missiles.** The rocks take many. What rocks drop gives some back, and the Plasma Beam breaks them too, as well as wearing the head: tried twice without any missile, and won.

## What is missing

- **The effects of a contact that goes off** aren't looked at one by one; their places are compared with the original.
- Tried only in the test beside the original, not in the game: that a drill waits for a bomb, that bombs vanish, and that they go off under the arms.
