# The first Metroid, and bosses

The first Metroid is an `alphanewborn`, the smallest of three kinds of Alpha: `CCharClassAlphaAIComponent`'s `m_eType` is `Newborn`, `Normal` or `Evolved`. Its code: `src/game/world/boss_ai.h`, `alpha_ai.h` and
`src/game/behavior/boss_behaviors.h`. **Ported so far: it is there, flies its idle path and hurts whom it touches; the fight begins with its doors and its camera, hits take its life, it rams Samus and leaves electric mines, and it dies in a scene of its own and leaves its DNA, which Samus takes. The oldest Alphas leave a giant mine.** Where it comes in the game: [first-hour.md](first-hour.md).

| class | base | what it is |
|---|---|---|
| `CBossAIComponent` | `CBehaviorTreeAIComponent` | everyone who is fought in a place of its own, with a camera and doors |
| `CBaseAlphaAIComponent` | `CBossAIComponent` | what Alphas and Gammas share: the mines |
| `CAlphaAIComponent` | `CBaseAlphaAIComponent` | the Alphas |
| `CBossLifeComponent` | `CEnemyLifeComponent` | a boss's life: nothing goes through it (0x329DA4) |

## How it comes

The level's script does it all. A trigger launches the introduction, three takes in a row. The first take's script turns on the spawn group and asks for the fight's camera at once; the last one's gives Samus back to the player and writes down that the introduction was played.
As the spawn point makes the creature its script names the door that the fight shuts, the fight's camera, its paths, two for each of its three presets, and one path each for the mines and for when it doesn't fight. It also says that it is no **placeholder**: a boss is one from the start (+0x2D), and as long
as it is, its tree does nothing but idle and no hit reaches its AI (0x5A079C).

## What it does without a fight

- **Its tree** ([ai.md](ai.md)) has three branches: idle while its AI is ignored; the idle path while no fight has begun or it is outside its place; and the fight. `CIsInsideSpawnPointShapeCondition` and `CIsInCombatCondition` ask a boss for what it found at its last step (+0x968, +0xA5C).
- **Its place** is a shape of the level that its spawn point names (+0x74, 0x38A128). What is inside (0x25B0FC): for polygons, whose place is in one that is closed; to be wholly inside, its collider may touch no edge either. For another shape, whose collider touches it. Without a shape everything is inside.
- **The idle path** is one of those that the script named, any of them (0x5A54CC). `CFollowIdlePathAction` differs from `CFollowPathAction` in that and in one thing more: it changes paths only after the seconds that its file gives, never because of where the target is (0x5A54C4).
- **The ground under it** (in 0x30BF84): each step a line goes 5,000 straight down, to the first thing on the layer of the level's walls. When that is another collider or another edge than before, it finds the path along that ground anew (its vtable +0x10C). Others take what they stand on (vtable +0x114).
- **It goes as fast as its action moves** while the action has the tag `Flying` (0x5AD820).
- **Its touch** hurts Samus as any creature's does ([attacks.md](attacks.md)).

## What a hit does to it

In this order (0x30CA44):

1. The damage is multiplied by a factor for the weapon and the part that is hit (0x30B218), if that part's kind is `core` or `head`. The 30 factors of each kind of Alpha are tunables (`fCore...`, `fMouth...`, `fGrab...`, [metroid_tunables.h](../src/game/tunables/metroid_tunables.h)); an Evolved has its own.
2. A spin attack (0x1000000) always counts as a hit.
3. Any other part than those two can't be hurt. Nor can those two **while it rams three times in a row**: lightning is all around it then (its actions' tag "FX Control", with "lightningbody" as what is active), and nothing but a weapon boost gets through. Sparks fly where it was hit (`m_sPlasmaProtectionFX`), along with its body, and lightning runs about a missile that hits it (`m_sMissilePlasmaProtectionFX`, an effect of the missile's own). A newborn never does those rams.
4. **Before the fight has begun the damage is 0** (0x2E98E0), and so it is again while the fight is off.
5. Only the Ice Beam, missiles, super missiles and a beam in a weapon boost (0x86, 8) do something. Any other beam bounces off.

A blow of Samus's melee is blocked, unless its action has the tag `Alpha Allow Push` (0x5C1C20). A charged shot during a boss's charge doesn't kill it, as it does other creatures (0x3648F8).

**A missile staggers it** (0x30C4D0): when it flies with the tag "Alpha Allow Missile Stagger" the action "stagger" begins and it is thrown the way the missile flew, at `m_fStaggerImpulse`. A Super Missile has more to it, below.

**A missile may have it cry out** (0x2E97EC, then in 0x2E941C), as every boss: a tenth of a second later, unless it staggers, by the chance `m_fMissileDamageSoundProbability`, one of two sounds. The settings' pause between two cries never holds one back.

**Ice makes it slower** (0x30C4D0, 0x30A1B4, 0x5AD888). A plain shot of the Ice Beam does no more than that, for `m_fFrozenTime`. A charged one is seen: ice grows around its core, the core is colored, and it is thrown back as by a missile, by the action "frozenimpact" or the one that its own action names with the tag "Alpha Tweak Frozen Impact Anim" (0x30A71C). It lasts for a time of its own, 6 seconds with the first one, which then goes at 0.8 of its speed. Each further charged shot begins that time anew; a plain one does nothing then. It is over after the time, or once it took more than a number of damage since the last charged shot, as soon as its action lets it begin "unfreeze" (0x309F34): the ice flies off in pieces, and the color goes back in 0.3 seconds. A hit by a spin with the Ice Beam doesn't count. It goes on fighting all the while, but a charged shot keeps it from three rams in one.

**A Super Missile throws it** (in 0x30CA44) the way it flew, at `m_fStaggerImpulse`, unless its action has "Alpha Ignore Super Missile Reaction". What else happens goes by the room along the path that it would take, from where it is (0x5C4300, 0x5C407C, 0x5C4574): could it go on for as long as it is faster after a hit, it plays "stagger", and 0.77 seconds later gets faster, as after a dodge. Else it plays "staggercorner", and for that time and 0.77 seconds no other Super Missile throws it.

**It may dodge** a hit (in 0x30C4D0): by a chance, on a path that goes on for far enough, and when it isn't just getting faster or slower. Then it plays "dodge" and gets faster along a curve, until the time for that is over (0x30B9F4). A newborn's file gives that no chance.

## How a fight begins

At each step (0x2E941C) the AI looks whether both, Samus and itself, are within the spawn point's shape (0x2E9034, +0x974), and with that it asks for the fight or gives it up (0x2E7E78).

- **It is asked for** when it is alive and in view. Out of view it is too once the fight has begun before (the group's name with "_Found" is on the blackboard in the level's section, 0x5ABB10), when its action has the tag "Force Boss Camera", or when its settings don't ask for that (+0x154). A script that calls `SetBossCamera`
  (0x2E71E4) asks for it in any case; told "at once", its doors don't wait for Samus to be out of them.
- **Then the doors.** Each is locked (0x32F480, [doors.md](doors.md)). If one isn't yet, it waits for it (+0xA64) and asks again at the next step. Once all are, the fight is on (0x2E6DF4, +0xA5C) and BOSS has the camera ([scene.md](scene.md), "How it follows a fight").
- **It is given up** when one of the two leaves the place, when it is put away (0x2E7B58), or while its action has the tag "Ignore Boss Camera". The doors are unlocked (0x32C0A4) and the level's own camera comes back.
- `AddBossDoor` and `AddBossDoorUnlockedOnDeath` name a door (0x2E6C5C; the list +0x8D8), `AddBossCamera` the camera (+0x94C), and two more landmarks its floor and ceiling (+0x960, +0x964). A door of the second kind stays locked when the fight is given up, and opens only when the boss is dead.
- **It recovers while she is away**, by `m_fRecoverLifeSpeed` in a second, 10 for a newborn, if that is above 0. When she leaves, its life, at least 0.15 of the most, and the time are written on the blackboard that is forgotten with the level, in the section "LIFE" (0x2E88C4). When she is back it gets that and what it has gained, by the time
  played, and begins with the preset for it (0x2E89BC). Not when she takes DNA from another one as she comes back (in 0x2E8EAC): then it keeps the life it has, and its music doesn't begin. That counts for every boss; of them only the Alphas, Gammas and Zetas recover, each by 10 a second.
- **Its presets:** the second begins at 0.66 of its life and the third at 0.33 (0x3E5654). A creature goes on by one at a hit and at a step of its AI, never back (0x257F68); its turn to attack is given up then. Which paths it flies goes by them.
- **It begins again** when Samus dies in it: she comes back in front of it, and it has all its life ([checkpoints.md](checkpoints.md), "Before a boss").

## Arenas of several layers

`Alpha_001` and `Alpha_004` of Area 2 fly in an arena of two layers, one above the other (at most two, +0xD4C; code: `src/game/world/alpha_layers.cpp`). A script names the shape of each (`SetMultiLayerArenaPoly`) and its paths for the fight, for the mines and for while it is idle (`AddMultiLayerArenaLogicPath`, `AddMultiLayerArenaElectricMinesLogicPath`, `AddMultiLayerArenaIdleLogicPath`). These take the place of the paths by its preset.

- **Where both are** (0x30A830): at each step the AI finds the layer that it is in and hers. Where two overlap, each stays in the one that it was in.
- **Where it is to be:** in hers, while the fight is on. As its second preset begins (0x30B9AC) it leaves for the other one, and the fight pauses (0x5AD84C) until she has come there too. It is told the same for the first one as it begins.
- **It attacks** only when it has been where it is to be for more than a second, and she is in the same layer or in none (0x30BD28). A ram ends in another layer, unless it is told to go to one (0x3CC5B0), and so do its mines (0x3CC6FC).
- **Its tree** asks whether there are layers (`CAlphaHasMultiLayerArenaCondition`), and begins its path anew when the layer changes, by an action that fails then (`CAlphaCheckMultiLayerChangeAction`).

## When it dies

1. As its life ends (0x2E9274) Samus can neither act nor be hurt; a charge of her gun ends. The start points for before and after the fight are forgotten. Its settings can say no to the first two (`m_bRemovePlayerInputOnDeath`, `m_bSetPlayerInvulnerableWithReactionOnDeath`).
2. It is thrown the way the shot flew, or without that away from Samus, at `m_fDeathImpulse` (0x30BE64).
3. Its action of dying takes 150 frames. At frame 22 it calls a script that begins the camera for the DNA, at 113 the DNA comes out of it, and at 148 it is deleted. The place where it was made hears of its end only from the DNA (0x3BEF04, its AI's +0x224 is off, 0x391D58).
4. As it is put away (0x2E7B58) the doors open and the level's camera comes back. Samus can be hurt and act again, the latter after 0.1 seconds, unless a camera is on whose file has "death" in its name.
5. The DNA flies to Samus and she takes it in ("Its DNA" below). Then the creature is counted (`DEFEATED_ENEMIES`, by the name that its settings give), and a checkpoint is made: `SG_Name` has the start point `ST_Name_Checkpoint`, and a level without that takes the nearest.
6. The level's own scripts do the rest, by triggers that ask how often its group has died: the part around it changes its setup.

The fight's camera ends by itself a while after its boss is dead ([scene.md](scene.md)); by then the original's DNA camera is on.

## Its DNA

It is an actor of its own, "adn". It moves by `CADNMovementComponent` (0x77B47C, `dna_movement.cpp`). What Samus does meanwhile is a part of hers, `CADNScannerUserComponent` (0x77B56C, `dna_taking.cpp`), which goes from one state to the next (0x3C2634):

| | What happens | Until |
|---|---|---|
| 1 | nothing | the creature's action of dying calls a script, 22 frames in |
| 2 | she stands still, and can neither act nor be hurt; the camera is ADN | the DNA comes out of the creature: from its middle, or a joint that its settings name (0x5469C8) |
| 3 | the DNA hangs in the air and turns. What else creatures dropped doesn't grow old while it is there. The place where the creature was made hears that it is dead | the creature has been gone for a second |
| 4 | she turns to it and points her hand at it. It flies to her hand: at 200 at first, and at 1,200 once it has come 500; the faster it is, the faster it turns (0x38CBA8). After 0.7 seconds, and when less than seven tenths of the way are left, she draws at it | it is within 50 of her hand, or past it |
| 5 | she takes it in. After 1.4 seconds she has one more `ITEM_ADN` and one more `ITEM_METROID_COUNT`; after 1.6 the creature is counted and the checkpoint made | 1.6 seconds |
| 6 | instead of that checkpoint, after the first DNA in the first level: it gets dark, and the camera goes around the seal (below) | the camera's file is over |
| 7 | when she has as much as the next seal needs (0x5BE2D0): the camera goes to her side, near and with a field of 25 degrees (0x2B348C) | the HUD has said so for 7 seconds (below), and half a second later her action after that is over |

Then she can be hurt again, and act again after 0.1 seconds; in the first level with her first DNA after a whole second.

**The camera** is the controller ADN (`dna_camera.cpp`, 0x77B3F0). It looks at the DNA at first, from 500 away, and in about two seconds draws back until both fit into the picture and 300 more; then it looks at the middle between them. So it comes nearer as the DNA does.

**Enough for the seal:** the action in which she looks up (`recievednalastinit`) sets off 138, and with that (0x3C046C) the lower screen begins to say so (0x49B5D4). It counts 7 seconds down (0x480128): its map goes to the seal's square, which flashes after two and a half of them, and goes back after five. At the end it tells her part (0x3C2004), and only then can she go on. In ours the small map does that ([minimap.md](minimap.md), "How it goes to a square and back").

**The first DNA leads her to the seal** (0x3C0FE4, 0x3C08BC, 0x3C0794). The part of the level around the seal is turned on and kept. In the dark the level's script is called (`FirstTimeDNAStatueHint.OnEnterWithDNA`), which plays a camera's file around the seal ([scene.md](scene.md)); the state lasts as long as that. Two
seconds in, the script is told that it was explained, and the seal is found: from then on it is of use, and she needs its one DNA ([seal.md](seal.md)). That has a sound (`gui/hud_eggfound.wav`, 0x18C940), and its square on the map flashes until she feeds it (0x16B900). As it gets dark again the checkpoint is made, and she is back.

### The scene of its death

`src/game/world/death_scene.h`. As state 1 begins, the original looks for places for Samus and the creature that a camera has room for (0x3BE2E0), puts them there (0x3BF8FC) and plays the camera of its death around the creature (0x3C201C). The settings name two such files, `death.bccam` from afar and `deathclose.bccam` close by.

**A place is good** (0x3BFA68) when all of this is so:

- they are neither too near nor too far (0x3C1274): at least 310 and half the width of each apart, or the DNA scanner's own least distance if that is more, and at most 300 more than that, or its own most distance;
- the creature has 100 free before it, the way it looks (0x5BE52C);
- Samus stands on a floor and doesn't hang (0x5BDC30). Within 95 of her there is no wall toward the creature, and none behind her that faces away from it; she is in nothing that harms. Where she is already, nothing that others shot is in the air either;
- where she is already, the fight's camera is the one that shows her.

**The search** goes: where they are; if only the room before the creature is missing, the same with the creature turned around; else the best of the level's landmarks. With those it always ends, whatever is wrong with the place.

**The landmarks** are points in the level's file, `LM_ADNScanner_Samus_...`. The level's script says which of them belong to the creature's spawn group (`CurrentScenario.tDNAScanLandmarks`: ten for the first Metroid); without an answer all of that name count. The best has the most points (0x5BE6C8): up to 50,000 the nearer it is to her, up to 50,000 the less higher or lower it is, 10,000 if
the distance fits, and 10,000 if she stays on the same side of the creature. Beyond 4,000 from the creature it has none.

| | when | what is seen |
|---|---|---|
| from afar | where they are is good, or she was only too far away or on a bad floor | the camera comes to it; Samus stays where she is and is moved, if at all, as the DNA comes out |
| close by | they were too near, the fight's camera wasn't there, or it has to be turned | the camera cuts to it; Samus is at the landmark at once, turned to it |

**Not ported:** when they are too near, the original also looks for the end of a way for each (0x5BD8E8). Both ends of that way are the same place, so it changes nothing. In 0x5BE8D4 it looks for the ground below her and doesn't use it.

## Its attacks

Its settings make five (0x3E6AD0) and its AI takes them in this order (0x30D780): `RAMMING`, `TRIPLERAMMING`, `MINES`, `SINGLEMINES`, `GIANTMINE`. Which of them each kind uses:

| | newborn | normal | Evolved |
|---|---|---|---|
| the ram | yes | yes | yes |
| three rams in a row | no (0x5C8558) | yes | yes |
| mines, in flight and over her | yes | yes | no |
| the giant mine | no | no | yes (0x5C5844) |

A newborn's ram has six times the weight of either kind of
mines, and both kinds rest for a time after its last attack (`m_fTimeSinceLastAttackToForceMinesAttacks`).

**It varies them** (0x30B7FC): never the same a third time in a row, and first one that isn't among its last four ([attacks.md](attacks.md), "One that varies").

## The ram

`CAerialRammingAttack` ([aerial_ramming.h](../src/game/world/aerial_ramming.h)) is a machine of six states, for Alphas and Gammas. The settings are an Alpha's (0x3E5E04). It rests 0.5 to 0.7 seconds after it.

- **When it may** (0x5B7974). From where the action before the ram leads to, she must be 300 to 1,200 to the side and no more than 1,000 below; when she is above it, neither is asked. Nothing may be in the way of its shape on the first two of the path's three parts but herself (0x5B7A10, 0x5B7D78).
- **Where it aims** (0x5B87DC): above the floor that she stands on, by half its own size and 20, and 40 more by a wall. In the air it is above the floor under her. When she hangs, and during a space jump, it is her own place.
- **Where she is** (0x3916E4, found at each step of its AI) gives the path one of three shapes (0x5B82C8): in the open it comes down early and passes her low, 200 to each side; by a wall or on a slope it comes down on her more steeply; when she hangs it goes straight.
- **It turns** first when she is behind it, with an action of its own.
- **It warns** (0x37AC6C, 0x37B358): it stands and flashes, and aims anew at each step while she stays on the same side and the way is free. When its action says so (0x37C228) it goes, and aims no more: who moves then is missed.
- **It rams** along that path at 3,300 a second, which it reaches in a quarter of one. It hurts by its touch as ever, by the number for the ram, as its action has the tag "Modify Damage".
- **It ends** at the end of its path (0x37BA64), when she leaves its place (0x37C4AC), or when something stops it (0x37BC38): she herself, or a wall that is straight ahead. The floor along which it glides doesn't.
- **It brakes** for 0.6 seconds to a fifth of its speed, and that is gone at 0.35 more; when it was stopped, at once.

**Three rams in a row** (`CAlphaTripleAerialRammingAttack`, 0x5C8348) are the same ram. When it is over and the way that it would brake along is free, it stands, flashes and rams again, up to three times (its count +0xA8). A newborn never does it.

## The mines

Both attacks have it fly loops along a path for mines, one of those that the script named for its preset ([electric_mines.h](../src/game/world/electric_mines.h)). It takes another when Samus isn't over the one that it follows. It leaves the mines by itself (`alpha_mines.cpp`, 0x391AC0), at each step after its AI's own.

- **When:** neither in the first two seconds of a fight (0x5E19D4, the settings' +0x68), nor within two seconds of its having been after her, nor soon after the last mines (`m_fTimeSinceLastAttackToForceMinesAttacks`). An Evolved never does. While she hangs the first kind isn't begun.
- **`MINES`** (0x41CF80, 0x3CC6FC) goes on for six seconds, and then until no mine is on its way. After half of that it may go over to a ram at once, by a chance that its settings give. It rests ten seconds after it.
- **`SINGLEMINES`** (0x390E94) waits until she is ahead of it and near, leaves mines once and is over half a second later. If its path turns round before that, or she isn't near in time, or she begins a space jump, it gives up and attacks another way at once.
- **A burst:** it glows (`lightningcharge`) for a while and leaves a mine, and more after 0.15 seconds each (0x39158C, 0x3909E0). What it draws is the number of the first of three; it is never the same twice in a row. So one, two or three mines come. Over a Samus who hangs it is always three.
- **The next burst** begins when it is far enough from the last mine, by a distance drawn between two of its settings, or after `m_fElectricMinesMaxTimeBetween`. It waits while it is too near to a mine of the same burst.
- **A mine** (`CAlphaElectricMineMovement`, `electric_mine_movement.cpp`) falls. It goes off at the ground, at blocks, and at anyone with a life part but the one that left it (0x3E5180). That hurts everyone within 100, other creatures too: 21 for a newborn's, 60 for a grown Alpha's (`fDamageAlphaNewbornElectricMine`, `fDamageAlphaElectricMine`).
- **It can be shot:** its life is 10 and its part asks its movement what a hit does (0x3E5020). Then it is gone without hurting anyone.

### The giant mine

`GIANTMINE`, of an Evolved alone (`CAlphaGiantElectricMineAttack`, `CAlphaGiantElectricMineMovement`). One creature at a time has the electric ground ([effects.md](effects.md)), so it waits while another has it (0x5C9344).

- **It flies** the loops of the mines, for three seconds at most (0x41C644). It gives up and attacks another way when they are over, when its path turns round after it was once turned to her, and when she begins a space jump.
- **It leaves the mine** as soon as she is on the same floor that it is over, or touches the ground that it could electrify. The floors are those of its spawn group in the level's navigation file (in 0x30BF84); some that go on one from another count as one.
- **The mine falls** at 100 a second and faster, as far as the ground that was below as it was left (0x4375F4, 0x42E03C). There the whole ground that the Alpha walks around is electric for a third of a second and hurts her who touches it. The mine itself hurts her too, and can be shot.
- **The camera** shows as far down as the mine is, and then goes back up at 800 a second (in 0x391AC0, 0x5BA564).
- **An evolved Gamma** leaves one too ([gamma.md](gamma.md)).

## Held after a counter

Its ram has the tag that lets a blow in time end it, and so has one more of its actions, from frame 23 on ([melee.md](melee.md), "A counter against a boss"). Then she can hold it by a shot ([smart-objects.md](smart-objects.md), "The melee's hold on a Metroid"): both play `grabsamusalpha`, about 80 steps.

- **What hurts it then:** anything that hits it anywhere, by the third set of factors, `fGrab...` (0x30B218). A missile takes 100 from the first one, of its 700. Nothing staggers it.
- **The camera** goes around it for as long, near and to the side, by the file `grabsamusalpha.bccam` that the action names.
- **Afterwards** it is turned around (0x30D8BC). One that isn't a newborn doesn't ram for 50 seconds after it (its settings' +0x80 of the ram).
- **A newborn teaches it:** as the fight begins it has the message for the counter shown (0x30A5AC), and takes it away once it was countered (0x30A10C), was staggered or is dead. The ram's rest begins anew then.

## Its colors by its life

Of every boss, `src/game/world/boss_colors.cpp`. Its file says whether it shows them (`m_bWantsLifeFeedback`): all kinds of Alpha, Gamma, Zeta and Omega and the Queen do; Arachnus, the Diggernaut and Ridley don't.

- **Which** (0x2E6F04): as it begins, it looks in its model for the materials of 15 names (`MP_OmegaMtl00_00` to `_07`, `MP_OmegaMtl00_1` to `_7`), and keeps the third color of each as the file has it.
- **How they go** (0x2E86D4, 0x5ABCCC): the share of its life that is gone takes the green away evenly and the blue along a curve, and brings red, up to 0.6. So the blue-green skin goes brown and then red. A newborn has a formula of its own, which comes to red later. The Queen counts within her stage (0x31D754), so she reddens anew in each.
- **When:** at once with a loss. When it gets life back, they go over within 0.75 seconds. An action's tag `Ignore Color Change` holds them as they are.
- **In a scene** (an action's event 140, 0x35A700) the actor that plays the action gets the colors of the boss of this fight. The event may give the share that is gone (`Factor`) and how long it takes (`InterpTime`). In the game's files only the two scenes in which the Queen spits the ball out have it, without either.
- **Its flash** (0x2E7228, 0x2E70B0): the second color of the same materials, opaque or not by turns, each as long as its life's settings say. The Queen doesn't flash while the ball is inside her (0x319DEC); her inside does.

## Not ported

- **Of its death:** a newborn's message (0x496658, 0x492430); what its action sets off with the number 55.
- **Of a boss:** where its arena ends (0x5A0384).
- **Of the hold:** that the camera METROID is told of it (0x337338).

## Tests

`alpha_ai`: its settings, what a hit and a blow do, held or not, whether something is inside, a boss's step, its ground, its paths for mines and the layers of an arena, against the original. `boss_colors`: the colors by its life, the flash and the event of a scene, for a boss and the Queen, a newborn or not, against the original. `electric_ground` has how the giant mine begins, falls, hurts and goes, against the original. `layers_in_play` and `layers_in_play_other`: `Alpha_001` and `Alpha_004` follow her through their layers and leave their giant mine. `boss_fight`: how the fight begins and ends, its doors, what it recovers, its presets, what the camera keeps in view, the stagger, and its death and what Samus gets back, against the original. `alpha_ram`: its settings, when it may ram, where she is, the path, and each state's orders, step by step among made-up walls, three in a row as well, against the original; its glow as it comes near (0x37C0F8) isn't compared. `boss_checkpoints`: where she comes back to, against the original. `boss_camera`: the camera.
`ai`: the tree's new nodes. `alpha_in_play`: the game itself, told not to attack, from the trigger on: the door, the camera, missiles and beams, a flight and the way back. `alpha_dies`: the same, with her death in the fight and a second one, its death, the scene of it from afar, its DNA until Samus has it, what is counted and when, the seal that she is shown, the checkpoint, the door, the level's setup after it, a save and Continue. Its shots are hits that the test gives it, not Samus's own. `alpha_dies_near`: the same until the DNA is hers, with her too near for that camera: she is put at a landmark, and the close camera shows it. `alpha_dies_enough`: with one DNA that she has before and a seal that wants two, until she can act again: the HUD's seven seconds, the small map's way to the seal and back, and the flash, also after Continue.
`death_scene`: 3,000 drawn deaths (the search, what is wrong with a place, the floor, the landmarks, where both end up, which camera and with what options) and 1,500 scores, against the original. What a drop, a collider's box, a trigger and the script answer is made up; a camera that begins as far as the action is (first frame -1) isn't compared.
`dna`: ADN, the DNA's flight, and where her hand points, step by step against the original; her part's states and what she plays aren't compared.
`alpha_rams`: all by the player's keys: (in the first fight it is told to use the ram alone; in the second its mines come too) the passage to it, a ram that hits, one that misses, a death by it, the fight once more, won with her own missiles, and the way out through the door. Only where she begins, the Morph Ball, and how little energy she has left before that death are given.
`alpha_mines`: both attacks with mines: when they may come, what each step orders, each mine that is left and where, and whether a path turns round within a distance, against the original; not that a ram follows at once. How a mine flies and goes off is in `missiles_among_shapes` and its kin.
`metroid_reacts`: ice, the dodge, the speed after a hit and what a Super Missile does, to an Alpha and to a [Gamma](gamma.md), on drawn paths, against the original, and what lightning keeps off, with where its sparks fly. The other effects, the color and the script's calls aren't compared.
`alpha_reacts_in_play`: the game itself, by the keys: a charged shot of the Ice Beam throws it back and makes it slower, it is seen in ice and thaws, and a Super Missile throws it. The two weapons are given to her, and she is kept well.
`alpha_lightning_in_play`: the game itself: an Alpha of Area 1 rams three times; a missile does nothing to it then, one with a boost does. Then she shoots it by the keys with missiles alone until it is dead; she is kept well, and her missiles are given to her.
`alpha_mines_in_play`: the game itself: the newborn is told to leave mines, which fall, hurt Samus and are shot; then it attacks by chance.
`alpha_grip`: by the keys too: she counters its ram and lets it go by, counters it again, holds it, shoots it, and it fights on. Its factors for the other weapons are compared by `alpha_ai` alone.
