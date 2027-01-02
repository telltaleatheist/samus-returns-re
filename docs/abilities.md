# Samus's Aeion abilities

There are four: the Scan Pulse, the Lightning Armor, the Beam Burst and the Phase Drift, in the code `ScanningPulse`, `EnergyShield`, `EnergyWave` and `PhaseDisplacement`. Each is a class of its own on `CAbility` (record 0x77A5CC, vtable 0x6E07D8, 0x13C bytes),
and her part "ABILITY" holds them (`CAbilityComponent`; its other half is [melee.md](melee.md)). In ours: `ability`, `scanning_pulse`, `energy_shield`, `energy_wave`, `phase_drift` and `ability_component` in `src/game/world/`. Her Aeion itself is in [drops.md](drops.md), "Aeion: what Samus has".

A script gives the part each ability by name ("AddAbility", 0x3004B8), with arguments that the ability reads itself (its +0x30). She has it once its item is hers.

## The states

`CAbility` has six (`numbered_states.h`; 0x5942B4), and each change is told to the scripts (0x5943F8), which paint the cross anew ([menus.md](menus.md)).

| | | |
|---|---|---|
| 1 | locked | she lacks the item |
| 2 | unavailable | she can't use any now (below). What was on is turned off |
| 3 | too little Aeion | less than it costs |
| 4 | ready | |
| 5 | charging | until the ability's wait is over. One without a wait passes over it |
| 6 | active | as it begins, the Aeion is taken |

Which it should be is found anew (0x5946A4) when she gets or loses the item, and when that changes whether she can use any. Her Aeion moves it between 3 and 4, and turns off one that is on and needs more (0x59458C).

**She can use none** (0x308514) while her action has the tag "Ignore Ability Activation", while the input is ignored (but not while the way to another room is black: what is on stays on), while a level loads or one is asked for, and in a cutscene (0x3054FC, 0x305BB0).

**A blow can take them from her for some seconds** (0x305940), as the autoad's shock wave does. Those that are on go off at once. A second blow begins the time anew. The scripts hear when it begins, at each new blow, and when it is over.

**What is seen of that blow:**

- **As the wave takes Aeion,** a tenth of a second later a glow runs over her within a second, `sedisolve.bcmdl`, and sparks fly off her to the side that the wave went to (0x266B14, "sedisolvepartl" and "sedisolvepartr"). There is a glow for each side, too.
  It lies on her until she goes to another place or becomes the ball, though by then it has run through: what would take it off asks whether its material is still "alive", and a material always is (0x2691B4).
- **As it takes her abilities,** a burst (0x306BC0, "sedebuf"). 0.4 seconds later something stays on her (0x2668FC, "sedebufpart"), and the ball's model has a shell of its own shown, "C01_SPEnergy", which only the ball's three models have. The burst ends as she becomes the ball (0x305BBC).
- **In the HUD** the cross of her abilities shakes for half a second, and the bar if it still shows in red what she lost (0x4F8900, 0x46AA94).
- **As they come back,** another burst, "sereset" (0x307788), and the rest goes off. In another place, or as she begins anew, it goes off without it.
- **As she becomes the ball or stands up** it goes on on that one (0x267434). The glow would go over, too. But the ball isn't in play yet at that moment, and so gets none (0x1E0E34).

## The buttons

- **Choosing** (0x301174): up is the Scan Pulse, down the Phase Drift, left the Lightning Armor, right the Beam Burst. One that she lacks can't be chosen (0x307364). Another one than before is heard: her script's `OnAbilityTypeChanged` takes one of a few sounds by a random number. With none in use the first that she has is taken as she gets an item (0x308ED4), in the order right, left, down, up.
- **The ability button** counts as it is let go (0x3092A0), and only if it was held for less than `hold_to_start_deactivating_all`. It turns the chosen one on, or off if it is on. If it can't, that is a refusal: for a tenth of a second no button of hers is listened to. With too little Aeion nothing happens either, but there is no such pause.
- **What does nothing is heard and seen** (0x309044, 0x4F9744): too little Aeion, and a Scan Pulse that goes on and can't be broken off, with a low sound; anything while a blow has taken the abilities from her with another one; an ability that isn't ready again without a sound. Each time the icon in the cross goes red and back in half a second: [menus.md](menus.md), "The HUD".
- **Held** until `hold_to_complete_deactivating_all`, it turns all off, if she has two or more (0x307A68).
- **Only the D-pad or the arrow keys choose** in play; no touch of the lower screen does. One that she just took is chosen at once: the script that all levels share asks for it.
- All go off when she dies or is set up anew (0x3080C0, 0x30771C), and when a script forbids abilities (the game's +0x13CC).
- A hold and the Queen's inside choose an ability for her and go back to the earlier one afterwards. They don't if in the meantime she chooses one, also the same again (0x305E14, 0x307364), turns one on or off by the button (0x3092A0), or all go off (0x3080C0, also if none was on): each forgets the earlier one.

## The Scan Pulse

`CAbilityScanningPulse` (record 0x77B198, vtable 0x6D57F4, 0x260 bytes).

1. **It charges** for `charging_time`, with an effect about her that grows to its size (0x38DCFC, 0x38DBD8), half as large for the ball. It can be broken off by the button. The wave on the map begins here ([minimap.md](minimap.md), "The Scan Pulse").
2. **It goes off** (0x38D850): the Aeion is taken, her script's `OnAbilitySPBegin` sounds, an effect begins where she is and another goes along with her, and the hidden blocks are shown. The wave lasts as long as the script said; the one on her stops giving birth to particles while she is further than `discovered_tiles_distance` from where it began (0x38EE3C).
3. **The blocks stay shown** for `discovered_tiles_time` from the start, over all that is in front of them, and come and go in 0.3 seconds. As she comes into another sub-area meanwhile, those of the one before go out at once (0x3A80B0) and the ones there begin. Only where there are none to show do the old ones stay until the pulse ends, in the original too (0x38E15C).
4. **A Metroid that is near screams** meanwhile (0x4A48E0): [radar.md](radar.md).

**Which blocks** (0x5B959C): of the sub-area's group those that something still covers, but not those that break by weight; and in the whole level those that hide an item, covered or not. All within the distance to each side of where she was, not as the crow flies (0x1D8564). A block that breaks or is uncovered meanwhile goes out.
With another group of blocks or actors on, they are looked for again; blocks that are turned on by themselves are added, and ones that are turned off are taken out (0x1AACA0).

**What is seen of one** is a picture of 4 by 4 frames on all sides of a box ([pictures.md](pictures.md), "Boxes"). There is room for 40 blocks, and the drawing leaves the last one out if all are taken.

## The Lightning Armor

`CAbilityEnergyShield` (record 0x77A768, vtable 0x6D47E0, 0x208 bytes; its numbers at 0x77A788). It has no wait and costs nothing to begin. It costs Aeion for each hit that it keeps off, and goes off when none is left.

**What it keeps off** (0x5B7588): every hit but heat, poison, lava and the drill of the digging machine. Her part "ABILITY" is asked after the counter and the shield of her cannon ([melee.md](melee.md)).

**A hit** (0x37A508), in this order:

1. A blow of hers that is under way, and that reaches who hits, strikes it first (0x3090D8). Then the hit counts for nothing and costs nothing but what such a blow costs.
2. **What becomes of who hits** is looked up (0x5B7688): in the tag "Lightning Armor Behavior" of its action, else it hangs on if its action has "Electrified", else its AI's settings say it (their vtable +0x40), or those of its shot. The moheek, the tsumuri and the wallfire have an answer of their own (0x5C3C5C, 0x5C547C, 0x5CAC70). What each of the answers does is told below.
3. **The price is taken** (0x37367C, 0x5B77BC): the plain one times the attack's own number, which is found by the attack's name (0x5A4CDC), or one of its own for thorns, leeches, what sucks at her, the inside of the Queen and a tsumuri's acid. What hangs on her costs a small one each time (0x3734F8), and a better suit has a number for only that; in the game's balance both suits' are 1, so they change nothing.
4. **With too little Aeion** the part of the hit that isn't paid for gets through, times `not_enough_energy_damage_factor`.
5. She is thrown back or not, by what 2. said. After one that throws her back, others within 0.7 seconds are free and do nothing.

**What it does to who touches her**, by a function of its AI:

- **It is pushed** (0x25803C), as by a blow of hers ([melee.md](melee.md)), and takes no harm from that, as the number for it is 0. Most creatures have that for when they are at no attack. The moheek and the tsumuri keep the side to which they look (0x3374D4, 0x37166C).
- **It is shocked** (0x255CE8): electrified for a quarter of a second more ([ai.md](ai.md), "Electrified"), with lightning on it, and hurt by 10, as often as it can hit her. What times that is the tenth of a second below and not the quarter: at 30 steps a second it is every third or fourth step, 7.5 to 10 times a second, and about seven were seen in play. Creatures have that by the tag, in their attacks and once they were pushed; so one that stays at her soon dies.
- **It is thrown away** (0x2560D4 with 0x2560EC): its action is "impact", with a side before the name if it has one for it. With the plain one it flies off without gravity, at three quarters of her speed to the side and half of that upward, or a quarter high over the floor; if she didn't come toward it, it doesn't fly. The chute leech and the rock icicle have that.

What dies of it drops nothing ([drops.md](drops.md)).

**Her blow** is an electric one while it is on: [melee.md](melee.md), "The electric blow". And the ball doesn't take hold of a wall, nor look as if it did, within 0.7 seconds of a hit that the armor reacted to (0x5A47DC, [movement.md](movement.md)).

The same one can't hit her again within a tenth of a second (0x5B7620). She isn't safe after a hit that was kept off, as she is after another. What she loses all the same while it is on is given back (0x59F588, 0x5A4760, 0x5A99A4).

**What is seen:** her suit turns green, two more parts of her model are shown, and the ball has an effect of its own (0x3723E8, 0x373228, 0x404920). A hit has lightning about her for 0.7 seconds (0x37A100), and a burst where it struck if who hit is thrown back (0x372858). For 1.5 seconds her shell also changes between two colors, which are the same (0x372934). **What is heard:** on, off, a hum while it is on, and a crackle while thorns, acid or [leeches](fleech-swarm.md) are at her (0x372AD4). It begins 0.07 seconds after the button.

## The Beam Burst

`CAbilityEnergyWave` (record 0x77AE38, vtable 0x6D11F4). It has no wait and costs nothing to begin. While it is on and the button to fire is held, her gun fires shot after shot, and each costs Aeion: what the shots are is in [shots.md](shots.md), "The Beam Burst".

- **On** (0x326F04): the script `OnAbilityEWBegin` sounds. With the Ice Beam in use her gun goes to the first group's beam. **Off** (0x326DA8): `OnAbilityEWEnd`, and the Ice Beam comes back, unless she chose another meanwhile (0x34CF2C). It goes off when no Aeion is left.
- **A shot's price** (0x328988) is the beam's own tunable number `boost_energy`, or the one with `phase` in its name while time is slowed. A gun whose rate isn't the usual one pays a share of it: its rate and one, by the usual rate and one. Nothing is paid while the way to another room is black.
- **What is seen** (0x32873C, 0x327028): three effects, named by the script that gives her the ability, on Samus alone and not on the ball: particles, a model that comes in 0.3 seconds, and fire in the beam's color. They are there only with a beam that it works with. As it ends
  the particles die out and the model fades in 0.15 seconds (0x328680, 0x300D34).
- **What is heard:** a sound that goes on while she fires, one after it (0x2A94F0), and the scripts' for on and off.
- **It has no button of its own:** it is chosen by "right" and goes on by the ability button, as the others do. The buttons at the side of the lower screen show it ([menus.md](menus.md)).

`CEnergyWaveMovement` (0x7935A0) has nothing to do with it as far as read: nothing of the ability asks for it. What it is: [queen.md](queen.md), "The third weapon".

## The Phase Drift

`CAbilityPhaseDisplacement` (record 0x77B060, vtable 0x6D9BD0) is the button and the price; her part "PHASEDISPLACEMENT", a `CPhaseDisplacementComponent` (0x77B344, vtable 0x6DC7F8), slows time. All it does to the world is two numbers: how fast time goes for all but her (0x70EBF8, 1 or below), and the pitch of all effects that are heard (0x51D2DC).

- **On:** the script `OnAbilityPDBegin` sounds at once (0x3CBC24), and 0.04 seconds later time goes at the part's factor, a fifth, without a passage, while the pitch goes from 1 to 0.7 in 0.2 seconds (0x403E14, 0x403474). A sound of its own begins that goes on until it is off; if the last one still fades, that one stays instead (0x3CB958).
- **Off** (0x3CB8A4, 0x403DB4): both numbers are 1 at once, its sound fades in a second, and `OnAbilityPDEnd` sounds. It goes off by its button, without Aeion, and when she can use none (0x3CBC78).
- **The price** is Aeion by the second, 100 of it, and taken in each step once time is as slow as it gets; none while the way to another room is black. In a fight with a Metroid, the queen, Ridley or the Diggernaut it is another, for each of them 250 (0x5BFBC4). From one to the other it goes by 3 in a step (0x3CC3A0).
- **In a menu** all sounds have their usual pitch again (0x403D14), until the next step of the ability.

**What goes slowly:**

- the entities, but the player and the camera's, and those with a factor of their own ([entities.md](entities.md)). A boss has its own from the same tunables: a half for each of the seven kinds;
- their shots, and the effects and models that they leave, or that go by the scene's speed ([effects.md](effects.md)). Samus's beams aren't entities ([shots.md](shots.md)), and fly as fast as ever;
- the blocks: how long they stay away, and those that give way under her hold for a time ([blocks.md](blocks.md));
- how fast an autrack turns its head ([attacks.md](attacks.md)).

Both this and the Beam Burst can be on at once: a shot of the burst then has another price (the four beams' functions 0x5A4F18, 0x5A8748, 0x5A9AA0 and 0x5AA5B8 only choose between the two).

## Left out

- **A model over the whole screen in the Phase Drift,** "fsclock", which her part makes (0x4035CC). It is made turned off and not shown, and what is called later only fades its color (0x403E9C). Nothing found turns it on, so it isn't seen. The emulator agrees (2026-12-29): over some 42 pictures, from a drift's begin through its end, it wasn't seen, and it stayed off and not shown at every look. How the world looks in the drift is in [graphics.md](graphics.md), "While time is slowed".

## How it was compared

- **`abilities`:** her part with the Scan Pulse and a plain ability, given drawn buttons, Aeion, items, interruptions and blows that take them from her for a time, against the original's whole step: which is chosen, each one's state and time, the refusals and what is heard of them, which of her scripts are called, her Aeion, how long the pulse and its blocks last, and what her effects and the ball's shell are told as a blow takes the abilities. Without pictures, a map or blocks. The places that the pulse's blocks take are compared apart (0x1C8984): one stays empty, up to 40, so the pulse is still heard when all that it shows are broken.
- **`beam_burst`:** the Beam Burst with her gun part, in drawn steps, presses, beams, amounts of Aeion, choices, cutscenes and changes to the ball and back: its state, her Aeion, what the gun is asked to fire, sounds, scripts, and all that is told to the three effects. Also what the guns show at their muzzles and the color of her cannon ([shots.md](shots.md), "At the muzzle"). The shots themselves are in `beam_guns`.
- **`beam_burst_in_play`:** Area 3, by a gamepad and the keyboard: it is chosen, goes on and off and costs Aeion, kills an adamant gravitt, whose shield the same beam alone only warms, and a ramulken.
- **`phase_drift`:** the Phase Drift beside the Scan Pulse in her part's whole step, with drawn buttons, Aeion, interruptions, bosses, crossings, modes of the game and steps of four lengths: its state and price, how fast time goes and the pitch, bit by bit, the sounds that are asked for, and the scripts.
- **`phase_drift_in_play`:** Area 6, by a gamepad: a ramulken, a hornoad's spit in the air and an effect go slowly, the voices' pitches are lower, blocks that give way hold her for 20 steps, and all her Aeion lasts for 10 seconds. A picture was looked at of each but the sounds.
- **`minimap_wave`:** the wave on made-up maps, square by square.
- **`shot_picture_boxes`:** the corners of the boxes, bit by bit.
- **`pulse_in_first_level`:** she takes the pulse from its statue in the first level and uses it: squares light up, hidden blocks are shown and then no more.
- **`lightning_armor`:** the armor on and off, hits of every kind by drawn ones who hit, with drawn Aeion, suits and times: what the hit leaves, what it costs, all that the ability counts, the sounds that are asked for, bursts, and actions that begin. Bit by bit. So is what her blow and her counter cost, and whether the armor reacted just now. Whom her blow strikes (1.) is in `melee_hits`.
- **`armor_shocks`:** what the three functions do to a creature, with drawn places, speeds, floors and actions: the hit, the actions, how it flies off, how long it is electrified. The lightning on it was seen in play alone.
- **`armor_shocks_in_play`:** Area 1: a gullugg is pushed, shocked and dies, and a chute leech is thrown away.
- **`electric_blow_in_play`:** Areas 1 and 2: her blow with the armor on and off, an Alpha's electric mine, set before her, that only the electric one breaks, and a moto that is pushed by the armor and by the blow. The looks were seen on pictures of it.
- **`lightning_armor_in_play`:** Area 2, from the statue on: she takes it, both abilities are chosen and switched with a gamepad and with the keyboard, which is heard, the Scan Pulse goes off and is refused while it goes on, and later for want of Aeion, each time with its icon red in the HUD, and hits, a moto, thorns, a blow, the ball and too little Aeion are tried. The looks were seen on pictures of it.
- **Not compared:** which blocks are found, and the effects' places.
