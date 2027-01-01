# From the second elevator to the third: Area 2

What Area 2 asks of Samus from the elevator that brings her out of Area 1 to the one that takes her down to `s030_area3`, in order, and which of the original's code does it. The page before this one is [area1.md](area1.md). The next one is [area3.md](area3.md).

The area is three levels: `s028_area2c`, with both elevators and the seal; `s020_area2`, the great hall and the shafts under it; `s025_area2b`, the hot caves. She goes through them in that order, and back to the first one's seal.

- **Tried:** ours ran without a window with Samus put there and given what she would have.
- **Walked:** a made-up player went the whole way from the one elevator to the other by presses of buttons alone, beat all eight Metroids and saw the pool drain ("On foot", below). Samus wasn't put anywhere and was given nothing on the way.
- **Read:** taken from the levels' files, their scripts and the map of what is solid. What says neither "tried" nor "walked" is only read.

Sizes are of the original's code, in KB; one of a class is that of its whole file. "Left" is what isn't ported of it.

## In short

**The Gamma Metroid** of `s025_area2b` stopped the way for good. Now it flies about, can be killed and leaves its DNA ([gamma.md](gamma.md)), and has the attacks with its body. The seal wants eight DNA, one of every Metroid here, so without this one the pool would stay full, and it kills. Its arena is also the only way to the Wave Beam that needs nothing from a later area, and the Wave Beam opens `Door010` to `Alpha_004`.

The Varia Suit can be taken, and the hot caves before the Gamma do nothing to her in it (tried).

**Arachnus locks her in until he is beaten.** By the scripts `Door004` shuts behind her, and `Door014` is unlocked when he is beaten. She gets out by the game's own way: a block for bombs at the foot of the right wall, up a wall by bombs, another block behind two fans that swallow every bomb laid too low, so she lays it at the top of the Spring Ball's jump, then up on the far side of `Door014`, which she opens by a shot from there. Tried with the keys, from his room back to the passage before it. `Alpha_007` needs his Spring Ball too: its blocks for bombs lie behind fans of the same kind.

All the rest makes the area poorer, but doesn't stop her. The black wallfires at the door to the Varia Suit burn over her head, so she gets by (tried), and all three elevators ride (tried).

## On foot

Walked on 2026-12-28, in 41 minutes of the game's time. She began at the elevator with what Area 1 gives: the ball, bombs, the Spider Ball, the Charge Beam, the Ice Beam, the Scan Pulse, 24 missiles and 99 energy, and the game knew that the seal had been explained to her.

1. `s028_area2c`: `Alpha_002`, the Lightning Armor, the elevator to the hall.
2. `s020_area2`: `Alpha_006`, `Alpha_001` and `Alpha_003`, and the elevator to the hot caves.
3. `s025_area2b`: the Varia Suit, the Gamma, the Wave Beam, the High Jump Boots, back to the elevator.
4. `s020_area2` again: Arachnus and the Spring Ball, `Alpha_007`, `Alpha_004`, `Alpha_005`, the elevator back.
5. `s028_area2c` again: `Door003`, a block for missiles, down through the cave and `Door007` to the seal. It took all eight DNA in one go and filled up her missiles, and the pool drained. Then down through its bed, which doesn't hurt her any more, past the second parabites, through a tunnel with blocks for the Power Beam, and by the elevator to `s030_area3`.

**What the way needs of what is found here:**

- **The High Jump Boots**, to get back onto the elevator of `s025_area2b`, and up to the tube with the block for missiles before `Alpha_005`.
- **The Spring Ball**, to get out of Arachnus's room and to `Alpha_007`.
- **The Varia Suit**, for the heat before the Gamma and before `Alpha_005`. Lava hurts in it too.
- **The Wave Beam**, for `Alpha_004`. The shield of such a door takes several shots.

**What stopped her, and is mended:** the Wave Beam wasn't what she fired after she had taken it, and she never moved again after the last DNA that the seal wants ([alpha.md](alpha.md)).

**Passed over:** all tanks, the husks, the Teleport Stations, the fleech swarms, the glowfly's puzzle, and the doors for later.

## The way

### `s028_area2c`, from the elevator to the hall

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator; `SaveStation002`; the seal, `LE_ChozoUnlockAreaDNA`, and its pool `LE_HazarousPool` | [smart-objects.md](smart-objects.md), [seal.md](seal.md) | the seal wants eight DNA |
| 2 | `Door006`, which opens from its left side, and `Door007`, for a charged shot; a great cave with water, gulluggs, moheeks and the first **motos**; the Teleport Station `02_01`; a cutscene, `area2cam01`, by `TG_Area2Cam` | [doors.md](doors.md), [ai.md](ai.md) | the moto walks and charges (tried) |
| 3 | beside the way: a tunnel with a **fleech swarm**, behind blocks for the Power Beam; `LE_Item_001`, `LE_Item_003` | [fleech-swarm.md](fleech-swarm.md) | tried: it comes over to her and sucks until she is in water |
| 4 | **Metroid**, `Alpha_002`, an Evolved one, behind `Door008`, by `TG_Alpha_002_Intro` | [alpha.md](alpha.md); "The Evolved Alphas" | walked: it comes and fights, the door shuts |
| 5 | a block for missiles, brambles, `Door001` for a charged shot | [blocks.md](blocks.md) | walked |
| 6 | **the Lightning Armor**: `LE_SpecialEnergy_Statue`, `LE_SpecialAbility_EnergyShield` | "The Lightning Armor" | done: she takes it, and it keeps hits off (`lightning_armor_in_play`) |
| 7 | **parabites**, `Parabite_001`; blocks for weight and for the Power Beam; `LE_Item_002`; the elevator to `s020_area2`. `Door003` is the short way back | "The parabites" | the elevator rides, and the short way back opens (both walked); the parabites flock about their rest and go for her when hit |

### `s020_area2`, the hall and the shafts

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 8 | the hall: `SaveStation002`, `SaveStation001`, the Teleport Station `02_02`, the elevator to `s025_area2b`; hornoads, gulluggs, drivels, moheeks, motos; **rock icicles** | [ai.md](ai.md) | the elevator rides (tried); the icicles fall (tried) |
| 9 | **Metroid**, `Alpha_006`, by `Door015`, `Door013` or `Door018`, and `Door017` | [alpha.md](alpha.md) | walked: it fights, the door shuts |
| 10 | **Arachnus**, behind `Door004` with a shield for missiles; one on his feet and a ball by turns; he leaves **the Spring Ball**; out below `Door014` | "Arachnus" | walked: she shoots her way in, he can be beaten, the Spring Ball falls out of his mouth and is taken, she gets out; beaten by him, she can fight him again; the fight goes round after round by itself |
| 11 | **Metroid**, `Alpha_001`, an Evolved one, behind `Door020`, in an arena of several layers. Further on `Door012`, for a Super Missile, and `LE_Item_003` | "The Evolved Alphas" | walked: it fights her in both layers |
| 12 | `Door007` and a shaft down: `Door016`, a hot room with lava, `Door019`, `LE_AmmoCharge001`; an event, `TG_Event_02`; a tsumuri; `Door006`, which opens from one side | [doors.md](doors.md), [ai.md](ai.md) | walked; the lava hurts her in the Varia Suit too |
| 13 | `Door008`, `SaveStation003`, `LE_EnergyCharge001`; beside them the **glowfly's puzzle** for `LE_Item_006` | "The glowfly" | solved as a player would: bomb its floor, wait beside it, up and to the tank (tried) |
| 14 | **Metroid**, `Alpha_003`, behind `Door021`, by `TG_Alpha_003_Intro` | [alpha.md](alpha.md) | walked: it comes and rams, the door shuts |
| 15 | **Metroid**, `Alpha_007`, by `TG_Alpha_007_Intro`, past blocks for bombs and `LE_Fan_011` | as 14; the Spring Ball | walked: it comes, lays its mines and hurts her |
| 16 | `Door009`, for a charged shot; **Metroid**, `Alpha_004`, behind `Door010`, **for the Wave Beam**, so after row 25; an arena of several layers | "The Evolved Alphas", as to the arena | walked: it fights her in both layers |
| 17 | `Door011`, blocks for the Power Beam, **heat**, the Teleport Station `02_03`; a **blocking plant** by `HiddenPowerup001`; a tunnel with four fans and a block for missiles | the Varia Suit; the High Jump Boots, for the tube with that block; "The blocking plant" | the plant only guards the tank; it needs the Beam Burst or a Power Bomb (tried); past it to row 18 is walked, over the lava by the Spider Ball along the ceiling |
| 18 | **Metroid**, `Alpha_005`, an Evolved one, behind `Door022`, by `TG_Alpha_005_Intro` | "The Evolved Alphas" | walked: it comes and rams, the door shuts |

`Alpha_004` alone waits for the Wave Beam: `Door009` leads past its door to `Door011` and on to rows 17 and 18, which need the Varia Suit for their heat.

### `s025_area2b`, the hot caves

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 19 | the elevator, `LE_SaveStation`; to the right `Door003`, for a charged shot, or a block for the Power Beam; `Door005` | [doors.md](doors.md) | walked; back onto the elevator she needs the High Jump Boots |
| 20 | two **black wallfires**; `Door006` with a shield for missiles; **the Varia Suit** | "The wallfires"; "The Varia Suit" | tried: `Door005` opens, the wallfires' flames go over her head; the suit can be taken |
| 21 | to the left `Door002`; **heat**, gravitts, wallfires, `Parabite_001`, rock icicles; `HP_Item_001` | | tried: with the Varia Suit the heat does nothing; without it, it kills her in some four seconds |
| 22 | **the Gamma**, behind `Door010`, for a charged shot; a cutscene, `introgamma01`; out by `Door018` | [gamma.md](gamma.md) | walked: it flies, both doors are locked until it is dead, and she gets its DNA |
| 23 | blocks for missiles, weight and bombs, black wallfires, a long shaft up, a block for the Power Beam, `LE_AmmoCharge` | [blocks.md](blocks.md) | |
| 24 | **the Wave Beam**, behind `Door009` with a shield for missiles | [items.md](items.md), [shots.md](shots.md) | walked: she takes it |
| 25 | with it `Door008` back to the start, and `Door019`; from here row 16 | [doors.md](doors.md) | walked |
| 26 | `Door012`, `LE_EnergyCharge`, blocks for the Power Beam, the Teleport Station `02_04`; a shaft with three events and three black wallfires | | |
| 27 | **the High Jump Boots**, behind `Door013` with a shield for missiles | [items.md](items.md), [movement.md](movement.md) | walked: she takes them |
| 28 | beside the way: `LE_Item_001`, an energy tank; `LE_Item_002`; `Door016`, for the Wave Beam, with the second fleech swarm | [fleech-swarm.md](fleech-swarm.md) | |

### `s028_area2c` again

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 29 | **the seal**, with eight DNA; the pool drains | [seal.md](seal.md) | walked: it takes all eight, one after another, and the pool is gone |
| 30 | the drained pool's way: `Parabite_002`, a fan, brambles, blocks for bombs, weight and the Power Beam; `LE_Item_005` | [blocks.md](blocks.md) | walked, by the blocks for the Power Beam alone |
| 31 | **the elevator down** | [smart-objects.md](smart-objects.md) | walked: she rides, and stands in `s030_area3` |

**The Metroids** are eight: `Alpha_002` in the first level, `Alpha_001` and `Alpha_003` to `Alpha_007` in the second, `Gamma_001` in the third. 001, 002 and 005 are Evolved. 002, 006, 001 and 003 need nothing that Area 1 didn't give; the Gamma needs the Varia Suit, 005 that suit and the High Jump Boots, 004 the Wave Beam, 007 the Spring Ball. Each has a husk.

**For later, with what she finds in other areas:** in `s020_area2` `Door012` (Super Missile), `LE_Grapple_Hang` with `LE_Item_001`, `HiddenPowerup002`; in `s025_area2b` `Door015` (Power Bomb), `Door017` (a `doorcreature`, for the Plasma Beam), `LE_Grapple_Hang_001` with `LE_Item_006`, short ways with blocks for the Screw Attack; in `s028_area2c` `LE_Grapple_002`, `HiddenPowerup001`. The two hidden tanks lie behind baby blocks, which need what she gets last.

**Tanks:** ten for missiles, two for Aeion, one for energy, three for Super Missiles, two for Power Bombs. All are of kinds that [items.md](items.md) has; none was taken in the tries.

## The Varia Suit

- **Taking it** is there: [items.md](items.md), "A suit". Its script plays the cutscene `variasuit01`, five takes ([cutscenes.md](cutscenes.md)).
- **What it does** is there: heat takes nothing (tried), and her harm is counted with the suit ([life.md](life.md)).
- **What the cutscene owes her** when it is passed over is all in the level's two scripts; its actors' animations call nothing but sounds and effects. The second script puts her where the cutscene ends, at `LM_VariaSuit_Cutscene` and looking to the left, has her wear the suit, keeps a checkpoint and tells the message.
- **Left out:** that the lower screen's parts go off (0x237674, 0x245B4C).

**The Spring Ball** (`CPickableSpringBallComponent`) is there too. As Arachnus begins to play it is turned off, unless he was beaten before (0x37E908), so she can't have it without the fight. When he is dead it falls out of his mouth, and that place is kept as `SpringBallPosition` (0x37D4F8). The level's file has it turned on until she comes near his room.

**What stays taken:** `CPersistenceComponent` keeps an ability's item away once she has it ([entities.md](entities.md)). Of the items here only the Lightning Armor's has it.

## The creatures

| what | where | record | KB left | ours |
|---|---|---|---|---|
| hornoad, gullugg, `moheek`, `moheekwall`, gravitt, drivel, tsumuri, chute leech | | | | ported, [ai.md](ai.md) |
| moto | 9 in 02c, 18 in 02 | | | ported, [ai.md](ai.md) |
| rock icicle | 11 in 02, 10 in 02b | | | ported, [ai.md](ai.md) |
| the normal Alpha | five | | | ported, [alpha.md](alpha.md) |
| Evolved Alphas | three | below | 0 | fight |
| parabites | 2 in 02c, 1 in 02b | below | 45.5 | done |
| fleech swarm | 1 in 02c, 1 in 02b | | | ported, [fleech-swarm.md](fleech-swarm.md) |
| wallfires | 17 and 7 black ones in 02b | | | ported, below |
| blocking plant | 1 in 02 | | | ported, below |
| glowfly's puzzle | 1 in 02 | | | ported, [ai.md](ai.md) and below |
| Arachnus | 02 | below | about 39 | on his feet he has all his attacks; as a ball he rams, jumps and stomps; he can be beaten |
| the Gamma | 02b | [gamma.md](gamma.md), and below | 101.9 | flies, can be killed, rams, stings, makes the floor electric; no lightning beside that |

02 is `s020_area2`, 02b `s025_area2b`, 02c `s028_area2c`.

The stronger moto (0x788218, 0x78818C, 3.5) isn't in this area. The rock icicle is the first level's, too: seven of them hang there.

### The parabites

A swarm drawn as many small pictures, not as models: [swarms.md](swarms.md). It is seen, each can be hit and dies by itself, and may leave something; it flocks, hurts who touches it, and a hit sends it along a path on her side. A spin jump with a full charge takes some of it, the Screw Attack all of a group.

### The fleech swarm

Ported: [fleech-swarm.md](fleech-swarm.md). It comes at Samus as she goes into its passage, sucks at her, and only water gets it off her.

### The wallfires

Here only the kind with a flame, and the black one, which comes of it; the one that throws a ball of fire isn't in the area. Ported: [ai.md](ai.md), "The machines"; [attacks.md](attacks.md), "The wallfire's flame"; and the black one's shield, [life.md](life.md), "The shield".

- **Each burns** for three seconds, every seven. Missiles, Super Missiles and Power Bombs hurt it; her beam doesn't.
- **The black ones** can't be hurt but by the Beam Burst or a Power Bomb. Two hang over the corridor before the Varia Suit, 001 and 002; two in the shaft of row 23; three in that of row 26.
- **Looked for in the game:** 003, a plain one, at -11200, -1150, and the black 001 at -4300, -200.

### The blocking plant

`CBlockingPlantAIComponent` 0x783340. Ported: [ai.md](ai.md), "The blocking plant". There is one, at -14350, -7350: in a niche under the ceiling, high over the floor beside the Teleport Station `02_03`. It isn't on her way.

- **It guards one missile tank,** `HiddenPowerup001`, in the rock at the niche's end. The ball doesn't get past it (tried).
- **She can't get rid of it on her first way.** Its shield lets nothing in but the Beam Burst, which is in Area 3, and Power Bombs, which come much later. By the shield's rule the Lightning Armor can't help either (read, not tried).
- **Later the Beam Burst kills it** from the ground by the Station, aimed freely up to the left (tried, with the Wave Beam and all the Aeion).
- **Once it is dead** the niche is free, a bomb opens the rock, and the tank is hers (tried). It never comes back.

### The glowfly

Ported: [ai.md](ai.md), "The glowfly".

- **What it does:** a glowfly comes out of a hole at the right end of a low tunnel, runs through it to the left and goes into another hole, right under the missile tank `LE_Item_006`. Then the next one comes. Samus can only get to the tank through that tunnel, as a ball, and it is faster than she is and bursts at her.
- **The answer** is in the tunnel's floor: two blocks for bombs, with a side passage below them where she can wait as a ball. With the blocks bombed its path goes down through the gap, past her, to a second hole far below, and no longer to the first.
- **She has a few seconds** then: up through the gap before the blocks grow back, through the tunnel, up through the opening in its ceiling and round to the tank, before the next one comes along the top again.
- **Tried in play** both ways: with the blocks standing it runs over her head and into the hole under the tank; with them bombed it goes down, and she gets the tank unhurt, with the Spider Ball along the walls.

### The Evolved Alphas

Everything that a normal Alpha has works for them, and so do their giant mine and the arenas of several layers of `Alpha_001` and `Alpha_004`: [alpha.md](alpha.md).

## Arachnus

Two creatures that take turns throughout the fight: a ball, which sleeps there, and one on his feet, which the ball makes as it begins to play (0x3C2BD0) and keeps out of sight. When one takes the other's
place it is put there, turned the same way (0x3C2F44, 0x37DA28), and each fights as the other does (0x3C2E78, 0x37D42C). The ball wakes, and gets on his feet at the end of "intro": **the fight begins on his feet.** After an attack he
rolls up, rams, and gets on his feet again. Behind them stands `statuearachnus`, whose arms he sleeps in. The sizes below are of the functions between the first and the last of each class. They
add up to about 39 KB; a list by class said 54, and why it is more isn't checked.

### As a ball

About 15 KB: `src/game/world/arachnus_ball.h`, `src/game/behavior/arachnus_behaviors.h`.

- **His AI**, `CArachnusBallAIComponent` 0x782178 (4.1; settings 0x782290, 2.3). He sleeps until Samus comes into his collider "check" (0x3C3518) or something hits the one named "intro" (0x3C36B8). Then he and the
  statue play "intro", and the fight begins as any boss's does. That action's event 92 puts him on his feet, so he doesn't ram until he has rolled up again.
- **What a hit does** (0x3C36B8, 0x5C9400): nothing, unless it is a bomb, or her spin, which hurts him as any creature. A bomb puts him on his feet at once, while he is on the ground: with "mb2stunned" when the
  bomb was on the side that he doesn't look to, and with "mb2stunnedback" when it was in front of him.
- **His ram**, `CArachnusBallRamAttack` 0x781E30 (3.8; settings 0x781FD4). He warns ("attackraminit") and rolls at a place 10,000 to her side (0x3A2630), so only a wall stops him. There (0x3A2760) he shakes the
  camera and the statue and bounces off, by "attackramwall" when Samus is before him and "attackramwallback" when she will be behind him: which it is counts from where the bounce ends. While she is in the arena he does it
  again, up to three times, or as often as the value `NumRams` of the section `RAM` says; after so many the next attack is a jump (0x3A2C84). Then he gets on his feet (0x3A2A94), with "mb2relax" or, when she is
  behind him, "mb2turn".
- **The ends of his arena** are two landmarks that his spawn point's settings name (0x5A0384), at -3000 and -1000. Nearer than 160 to one of them the one on his feet is put 161 from it (in 0x3C2F44).
- **How he moves**, `CArachnusBallMovement` 0x782204 (0.8): the ball's own joint turns by the way that he came, measured on his radius (0x38FDA4). The chase, 0x7820EC (1.2), keeps how far his jump takes him (0x2990E4).
- **His behavior file** keeps the text `NextAttack`, by `CStoreStringInBlcAction` 0x77CF84 (0x2902F0): a ram, unless something else asked for a jump, or a stomp with `WantsLaunchStomp`.
- **His jump**, `CArachnusBallJumpAttack` 0x781DA4 (2.5 with its settings 0x781F48): "attackjumpinit" and "attackjumpinit2", then "attackjumpfront" up to seven times. Before each jump he turns to her (0x3B0FD0), so he follows her. He ends
  it when he comes down after the seventh, or when she is out of his arena, and gets on his feet (0x3B116C). When a jump took him over her and a later one back again, he ends it sooner: he asks for one ram (`NumRams`), and the attack after
  that is a jump again. The jump can make the floor's wave where he comes down (0x3B17A0), but the byte that says so (+0x8D of its settings) isn't set by anything found, so it never does.
- **His stomp**, `CArachnusBallStompAttack` 0x781EBC (0.4; settings 0x782060), as he comes down from the stomp of the one on his feet: he plays the rest of the same action (0x5BEEF8). On the ground he sends a wave to both sides (0x3C3BC0),
  5 meters far in 0.4 seconds, which takes 50 from Samus unless she is in the air: [attacks.md](attacks.md), "A shock wave".

### On his feet

About 23 KB: `src/game/world/arachnus.h`, `arachnus_attacks.h`, `arachnus_shots.h`, `init_selector_attack.h`, `src/game/behavior/arachnus_behaviors.h`.

- **His AI**, `CArachnusAIComponent` 0x7826F0 (7.1; settings 0x78277C, 3.4). What hits his collider "Back" does nothing, but for her spin (0x5C5AB8).
  The shape and the route of his room are those of his ball's spawn point (0x37D49C, 0x5A0A34). The ball gives him that point's name as it is made (0x3C3ABC), so he would find the same by himself.
- **When he rolls up**, with "relax2mb": after one attack (0x37D278), or after one that found her out of reach for more than 2 seconds. Once a time of 5 to 15 seconds is over he doesn't, and stomps instead; the
  stomp draws the next time. Also when he has turned round three times without an attack and looks away from her (0x37E77C). Event 92 of the action puts the ball in his place (0x37DA28).
- **How he goes after her**, 0x782664 (1.2): as every creature that walks. His own part, a jump at her with "jumpfront", only comes when his settings have him keep no distance (0x294250).
- **His death** (0x37DE10): the camera of `death.bccam` needs him 500 from Samus, with her on the side that he looks to. Where that isn't so he is turned, or one of the two is put elsewhere, and `deathclose.bccam` plays.
  The ball dies with him. Event 98 of his action turns Samus to him, event 189 drops the Spring Ball. When the camera is done (0x37DBA8) she can act again, `BattleFinished` is set and the map gets the ball's sign.
  From when the camera begins (0x6B7A48) until then it sees as far aslant as it does ahead ([scene.md](scene.md)).
- **His attacks**, `src/game/world/arachnus_attacks.h`. Which one it is goes by chance, as the ball's do ([attacks.md](attacks.md), "One that varies"), but the stomp only comes when he has made all others that he may (0x5B8A0C, 0x5BFFC4,
  0x5C002C), so a turn on his feet is one attack from afar and then a stomp, or rolling up. How he begins one from afar goes by the room that he has: [attacks.md](attacks.md), "One with several beginnings".
  - **The wave** 0x78231C (settings 0x7824C0). It leaves his mouth at 1600 and goes along (0x3CCB14, `CArachnusEnergyWaveMovement` 0x79300C). It hurts everyone that it goes through (0x3FC6F8); a wall ends it (0x3FC78C). At the end
    of his arena its effect fades, and 375 behind that it is gone (0x3FC794). A second one follows at once while the fight is on and Samus is before him: the last frame but one of "attackenergywave1" says so
    ([ai.md](ai.md), "What it hears of its actions"). If she isn't, he plays "attackenergywaveend".
  - **The fire** 0x7823A8 (settings 0x78254C). Up to three balls, thrown up by 45 degrees, to the left by less, so fast that they come down by her, and by 800 at least (0x3CCF64). After each he stops if she is behind him now (0x3CD328).
    One that hits her or a block bursts, and hurts all within 60 (0x354F0C). On flat ground it goes on as fire (`CArachnusFireSplash` 0x793098, its settings 0x793124): it grows to both sides, burns, and hurts her
    while she stands in it, not in the air (0x354A2C). His file has him throw it only while she is in his arena.
  - **The stomp** 0x782434 (settings 0x7825D8). He jumps ("attackstomp", another action when she is nearer than 500, or he comes out of a run: 0x5B8C28), and in the air the ball takes his place with `WantsLaunchStomp` set (0x37EF20).
    She has to be within 700, or within 1100 with less than 400 between her and the end of his path (0x5B8A0C).

- **The wave in the floor**, `CFloorShockWaveComponent` 0x78F14C, done: [attacks.md](attacks.md), "A shock wave".

## The Gamma

Over the ported `CBossAIComponent`. All of it is its own:

| what | record | KB left |
|---|---|---|
| its AI, `CGammaAIComponent`; settings | 0x785828; 0x785570 | 30.7; 14.6 |
| its movement; settings; its attacks' part | 0x785960; 0x78579C; 0x7858D4 | 3.2; 2.3; 1.0 |
| actions and conditions: the chase, fleeing, thawing | 0x78519C, 0x785228, 0x785340; 0x7853CC, 0x785458 | 1.6, 3.6, 0.9; 0.8, 0.8 |
| attacks with its body: the base, the ram, climbing, two stings, taking off, landing; settings | 0x7849F4, 0x784A80, 0x784B0C, 0x784FF8, 0x785110, 0x785084, 0x784F6C; 0x7842D8, 0x784364, 0x784850, 0x784968, 0x7848DC, 0x7847C4 | 14.9 in all |
| attacks with lightning: three discharges, mines, the pulse, the electric floor, the giant mine; settings | 0x784B98, 0x784C24, 0x784CB0, 0x784D3C, 0x784DC8, 0x784E54, 0x784EE0; 0x7843F0, 0x78447C, 0x784508, 0x784594, 0x784620, 0x7846AC, 0x784738 | 18.4 in all |
| the pulse that goes out, `CGammaElectricPulse` | 0x7936B8 | 3.1 |
| going into a valve | 0x7852B4, 0x7854E4; 0x78D698, 0x78D60C | 5.9 |

The valve comes only from Area 3 on: this level has none. Which of the attacks this one uses, its first, wasn't looked up: its behavior file should be read before the attacks are shared out.

**The least that opens the way**, a Gamma that is there, can be killed and leaves its DNA, is ported: [gamma.md](gamma.md) says what of it is left out.

## The Lightning Armor

Ported: [abilities.md](abilities.md), "The Lightning Armor", has how it works and what is left out. The parts of it:

- **For every ability:** `CAbility` 0x77A5CC (3.6) and `CAbilityComponent` 0x77A658 (21.5; settings 0x77B2C4, 0.6): which one is chosen, what it costs, the button.
- **Its own:** `CAbilityEnergyShield` 0x77A768 (10.4).
- **The statue** is that of the Scan Pulse, `CReturnAreaSmartObjectComponent` ([smart-objects.md](smart-objects.md)), which glows only when it is used.

## What the levels' scripts call

| | scripts | functions of `Game` and `GUI` |
|---|---|---|
| `s028_area2c` | 31 | 48 |
| `s020_area2` | 44 | 43 |
| `s025_area2b` | 42 | 56 |

All are ported but `SetLoadScreenType`, which chooses the picture while a level loads. Of these there is more to say:

| functions | where | hang on |
|---|---|---|
| `Game.LockAeionReserveTank` 0x237714; `PlayLoadingMusic` 0x22FDDC, `PlayLoadingStream` 0x232CD0, `SetSFXMuted` 0x2283CC; `SetLoadScreenType` 0x23318C | all three | as in Area 1 |
| `GUI.ElevatorStartUseActionStep1InnerArea` 0x2450A8 | all three | the lower screen is locked for a ride inside the area ([menus.md](menus.md), "The lock of the panels") |
| `Game.HUDAvailabilityGoOff` 0x237674, `SetIgnoreHUDAvailabilityActivationByAbilityComponent` 0x245B4C | 02c, 02b | the same lock |
| `Game.MetroidRadarForceStateOnBegin` 0x243CF8 | 02b | the sign of a Metroid nearby, before the Gamma; ported ([radar.md](radar.md)) |

`area2cam01` is played. So are `introgamma01` and `variasuit01`. So is `energyshield01` (tried).

The cutscenes' music and sounds: [cutscenes.md](cutscenes.md#what-is-heard).

## What is missing, in the order for making it

Each row is one hand-in. The first four open the way.

| | what | KB | after |
|---|---|---|---|
| 1 | done: the Varia Suit is taken, and the Spring Ball; what the suit's passed-over cutscene owes her | 3 | |
| 2 | done: the Gamma, first part: it flies, can be hurt and killed, leaves its DNA; its doors | 12 | |
| 3 | done: the Gamma, second part: it lands, takes off and climbs, chases and flees, ice; the rest of its AI and its settings | 48 | 2 |
| 4 | done: the Gamma's attacks with its body, and its electric floor | 15 | 3 |
| 5 | done: the Gamma's attacks with lightning and its pulse | 22 | 3 |
| 6 | done: the moto and the rock icicle, both of them all over the hall | 7 | |
| 7 | done: the wallfires and the enemy's shield | 16 | |
| 8 | done: the Evolved Alphas' giant mine; arenas of several layers | 13 | |
| 9 | Arachnus as a ball: done | 15 | |
| 10 | Arachnus on his feet: done; the Spring Ball where he was beaten: done | 27 | 1, 9 |
| 11 | done: the blocking plant | 4 | |
| 12 | done: the abilities of Aeion: which is chosen, the button, what it costs | 26 | |
| 13 | done: the Lightning Armor, and what it does to those that touch her | 10 | 12 |
| 14 | done: the fleech swarm | 10 | |
| 15 | done: swarms: the pictures, their life, who of them is hit, what they leave | 32 | |
| 16 | the parabites: done | | 15 |
| 17 | done: the glowfly's puzzle | 20 | |

Some 310 KB in all; the Gamma alone is 96 of it. The Gamma's valve (5.9) belongs to Area 3, the Grapple Beam and the Super Missile to the areas that give them.
