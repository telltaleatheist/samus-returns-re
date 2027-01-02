# The Omega Metroid

The form after the Zeta ([zeta.md](zeta.md)). The first one, `Omega_001`, is in `s070_area7`, and that area can't be finished without its DNA ([area7.md](area7.md)). `src/game/world/omega_ai.h`, over what all Metroids share ([alpha.md](alpha.md)). Two nodes of its tree are its own, in `src/game/behavior/omega_behaviors.h`. Tests: `omega_ai` compares it with the original by drawn requests; `omega_in_play` is the game itself, from the first seal to the second, at three different moments. Its attacks are in `src/game/world/omega_attacks.h`; `omega_attacks` compares them with the original, and `omega_attacks_in_play` has it choose them in the game, from three different random numbers. Those with plasma are in `src/game/world/omega_plasma.h`; `omega_attacks` compares them too, and `omega_plasma_in_play` has them in the game. The stalactites and the pool are in `src/game/world/omega_stalactites.h` and `src/game/world/omega_pool_light.h`: `omega_attacks`, `omega_stalactites` and `stalactites` compare them, and `omega_stalactites_in_play` has them in the game. **`omega_fight_in_play` plays the whole fight**, from the scene to the death, with Samus's keys alone and with all ten attacks.

It comes, walks to Samus, turns round for her and attacks her from near by, with its plasma, with stalactites and with a pool of plasma. Its shell breaks and grows back, its bite can be struck back and it can be held then, hurt and killed, and it leaves its DNA.

## How it comes

Its room is another one once the area's first seal is open. As Samus comes through `Door015` the level's script plays the scene `introomega` once ([cutscenes.md](cutscenes.md)). Then the door is locked and the fight's camera is on. It walks to within some 430 of her as fast as its action "walk" carries it, some 700 a second.

It has two ways to fight: the second once it has less than 0.66 of its life (0x3EBAA8). What differs in them is said by its attacks. As the second begins **it gets angry** ("angry", 0x2E6A78 with 0x5AEB78), as soon as what it does lets it; until then it tries again at every step. Of the bosses only the two Omegas and the Queen do so, by their settings (`m_bUseAngry`).

**What the anger means for a player** (played, from the doors of the rooms and with nothing given):

- **When:** once a third of its life is gone, when its skin has turned from blue-green to gray ([alpha.md](alpha.md#its-colors-by-its-life)). It ends what it does first. In eleven fights that took 0.4 to 9.4 seconds, the longest in one where it was held.
- **The blow:** 0.3 seconds after the action began its body comes down, head and arms before it, its tail behind it. Who is there is hurt as by any touch of it and thrown. She was hit from some 150 to 330 before it and from 24 to 150 behind it, on her feet, in a jump and twice of three times as a ball. The Melee Counter doesn't help.
- **Where it doesn't hit:** farther off than some 350, and **right under its chest**. There she stood 80 before its middle, and nothing touched her, in a jump neither.
- **How it is dodged:** by standing in one of these two places beforehand, from when its skin is gray until it has been angry. Out of reach by looking is nearly impossible: of three times, running away helped twice only within 0.03 seconds, and once within 0.13. Running in under it from 230 off helped within 0.1.
- **What follows:** the action lasts 2.9 seconds and has no second blow. From then on the arc and the pool can come. If its shell breaks in the first moments of it, the blow may not come at all (seen once).

**It turns round** (0x5C2244) with "attackturn180" when she is nearer than 400, else with "turn180". Within a second after its plasma arc it is always "turn180".

## What it attacks with from near by

All that follows is for both ways to fight (0x3ECA98). Which one comes is chosen as for any creature ([attacks.md](attacks.md), "Which attack comes next"). Between two it waits up to half a second. If it can't begin the one that it chose it takes another or none after half a second to five, by which one it is ([attacks.md](attacks.md#when-it-waits-too-long-for-its-attack-0x256930-0x259b00)). The distances are to the side, and her size comes on top.

| | from | up to | when |
|---|---|---|---|
| **bite** (0x3EBB18) | 300 | 425 | only while its chest is open (0x5AC1A0), and in the 50 seconds after it was held it doesn't come. Not at a ball, nor when she crouches |
| **claws** (0x3EBCEC) | | 500 | |
| **slap** (0x3EBFA4) | | 450 | only while it would stand short of the place that the level names on that side (`LM_SlapLeft`, `LM_SlapRight`) |
| **tail** (0x3EBE30) | | 550 | not at a ball |
| **leap** (0x3ED074) | 550 | 1650 | not in its first three seconds. Not at a Spider Ball that holds on to a wall or a ceiling (0x5BF8C8) |

All but the leap want her on the floor and no more than 200 above. They stop once it has been at the end of its arena for two seconds, with her on that side. Then only its plasma is left, for which it leaps back out of the corner, and the leap if she is far enough off. While its chest is open the bite is ten times as likely to be drawn as each of the others, but as none comes twice in a row, and what it did lately goes back every second time, that is far less than ten times as often.

- **The bite** warns her in one of three ways, of different length, and never in the one that it began with the last time (0x5C0170, 0x316A64). It can be struck back. After that a shot in the open chest begins the hold.
- **The claws** strike up to three times (0x2F4D60). Another stroke comes only if she is still before it, within 800, and it has more than 50 left to go; the third only if she is farther off than 200. While she can be hurt the next stroke is a faster one.
- **The tail** strikes once the first time. From then on a second blow follows if she is still before it, within 1,000 (0x2F55A8).
- **The leap** has three widths, by how far off she is: up to 850, up to 1,250, and beyond (0x5C97D0). It carries it over her, and what is under it is hurt.

**How long each warns.** From the first step of its action to the first hit, the shortest that was seen, most of it in twenty fights of a simple player who dodged nothing:

| | seconds |
|---|---|
| slap | 0.6 |
| the leap that crushes | 0.6 (once) |
| blast along the front | 0.9 |
| arc | 1.0 |
| tail | 1.1 |
| claws | 1.3, and 1.1 more to the second stroke |
| bite | 0.9, 1.4 or 2.1 until it snaps, by which of its three ways it warns (she wasn't bitten) |
| pool | 3.6 until it hurts (one time) |
| the anger | 0.3 |
| turning round with "attackturn180" | 0.3, for who stands within 190 |

These are the lengths of its actions, which the game's files give. So every attack announces itself. Only the anger and the turn are too quick to be answered: for them she has to stand right beforehand. The stalactites of the floor beating and the stream aren't in the table, as what hit her there wasn't told apart from what still lay about.

## Its plasma

| | way to fight | when |
|---|---|---|
| **stream** (0x3ED300, 0x5BF9B4) | both | not in its first three seconds. Farther off than 550 only while she is in the air |
| **blast along the front** (0x3ECD8C, 0x5BD180) | both | she is on the floor and no more than 200 above; not at a ball, nor when she crouches |
| **arc** (0x3EC404, 0x5BB67C) | only the second | |

It minds no distance for them, and they can come at the end of its arena. The blast and the arc only come if it stands on the right side of two planes, through the level's points `LM_PlasmaArcLeft` and `LM_PlasmaArcRight` ([attacks.md](attacks.md), the preset's +0x5C). Each of the three is as likely to be drawn as the claws.

- **It leaps back first** if she is within 550 ([attacks.md](attacks.md), `CCharClassInitSelectorAttack`). There are three widths, and it takes the widest that there is room for behind it: 1,500, 1,125 or 750 for the stream and the blast, a hundred more for the arc. If she has been in a Space Jump's spin for a second it leaps in another way, and without any room it does its crushing leap instead. That one the blast doesn't have: without room it doesn't come from so near.
- **Never right after its leap** (0x2584E4), unless there is nothing else to do.
- **The stream:** its neck turns to where she is as the action's event 148 comes, and back at the next one (0x3C9724). It doesn't follow her. Only for a Spider Ball that rolls along a wall or a ceiling does it aim once more (event 142, 0x3C9898), 150 ahead of her if she rolls the way that it looks. It stops when she leaves its arena (0x3C9B40), as the other two do.
- **The arc** comes from above or from below (0x39B108). When she is within 550 as it begins it is always from above. Else it is by chance, but after two the same in a row the other.
- **Get behind it,** and it stops: a second behind it, or 0.2 seconds if the arc came from below or she was near, and it turns its tail to her (0x39B2B4, 0x3B85E4). How long she was behind it during the blast is kept among its AI's values, "Time" of `PLASMAFRONT`, which nothing else that was found reads. A blast that is cut short so bursts at its mouth.
- **An action goes on with an arc** by its event 146 (0x316FE8), with a probability, a least distance to her and a least room ahead that the action names. She must still be before it. So a slap and a stroke of its tail can be followed by an arc, in its first way to fight as well (seen in play).
- **The Screw Attack** doesn't keep it off (0x39AFF8).
- **Where it meets the level** a glow burns (`plasmablasthit`, in 0x317BF0). While the action says that the plasma is out, by its tag "FX Control", a line of 6,000 goes from the joint at its mouth, and the glow is put where that comes to the first wall or floor.

**Its hide glows before the plasma.** Every action with plasma has the tag "Material Property Transition", from the leap back or the first frame on: in one second the color of its body's material goes over to orange, and in one second back. What is seen of it is the brown skin at the neck, the head's underside and the forearms; the blue plates stay as they are. In play (ours) one sees it from about the tenth step on, and the plasma came out 20 to 100 steps after its beginning, 0.7 to 3.3 seconds. The burst at the mouth (`plasmaready`) is the brighter sign: before the plasma to the front it burned from the 9th step on, before the one from above from the 1st, and before the stream only from the 28th, so there the skin glows for almost a second before any fire. An anger or a leap with none of the plasma has no glow. If the next plasma begins while the hide is still going back, it remembers that color as its own, and some of the glow stays.

## The stalactites and the pool

| | way to fight | how long | stalactites | the end |
|---|---|---|---|---|
| **beats the floor**, `EARTHQUAKE` (0x3EC7FC) | both | 9.5 seconds | one each 0.25 seconds | "attackearthquakeend" |
| **pool**, `PLASMAPOOL` (in 0x3ECA98) | only the second | 9 seconds | one each 0.5 seconds | "attackplasmapoolspend" |

Each is as likely to be drawn as the claws. After one of the two neither comes for 30 seconds: they are of one kind, `STALACTITES`. Like the plasma they have it leap back first, by three widths, if she is near. If its action has a jump in it all of it lasts a second longer (0x3F6520). They don't follow right after its crushing leap either (0x2584E4), and they end when she leaves the arena (0x3F6390).

**Where a stalactite comes down** (0x5C2DF0). There is a place each 100 along the arena, the first 50 from its left end. So many as the script of the level sets count: `iNumStalactites`, 37 to 40 (0x5E5864). Area 7's scripts set nothing, and so it is 39. Those of Area 9 do.

- It begins at the place over Samus, or by chance at any between the two and five beyond. When it beats the floor it is one or the other by the toss of a coin.
- No place is taken again for 1.25 seconds, or 2 with the pool; and with it go the four before it and the three after it (0x316C44).
- If the place is taken, one of three goes on, by chance: over her once more (with the pool, or beside it), 17 places on in the way that she looks (with the pool 7), or 4 to the right.

**A stalactite** (`omegastalactite`, `CStalactiteMovement`) comes out of the ceiling, which is looked for above the Omega's height, at 300 a second. It slows down by 500 a second each second until it stands still, then falls by 1,000 a second each second (0x370788). Before that nothing breaks it (0x37064C). Then what she fires does, but not the Screw Attack. Whoever it touches, it is over, and so it is at the first wall or floor that doesn't lie the way it goes.

**The camera** shows 800 above the arena and 800 below it while any hang or fall (0x5C2428).

**The pool** (0x3ABF9C). While the action has the tag "Process Attack" its plasma runs down where its head points, up to 800, to the first floor. From there the pool spreads to both sides at 3,300 a second, up to 3,300: over all of the arena within a second. It hurts whoever isn't in the air and no farther from its middle than that, by left and right alone. So jumping is all that helps.

**What burns** (0x316C98, 0x317BF0). Flames stand along the floor from the one end of the Omega's path to the other, one each 50 and at most a hundred, with a glow behind each. They grow and die down, each a little faster or slower than the next. When it is over an effect goes off in the middle.

**Which attacks only the evolved one has: none.** The Omega of Area 9 gets the same ten by the same code (0x3ECA98) and the same two ways to fight. `m_bEvolved` changes only numbers: how much its pool hurts (`fDamageOmegaEvolvedPlasmaPool`, 0x3ABF9C) and by how much each weapon hurts it (0x3175A0). Its actor file names a stalactite of its own. How the levels differ is written in their scripts and points.

## Its way along the ground

Its settings say that it follows the ground (+0x99, set as they are made, 0x3EEE44). So it has [a path](ways.md) from one end of the floor to the other. The flames burn along it, and by it it knows how much room it has to leap away from a Power Bomb.

## What hurts it

A hit counts by the kind of the collider that it touches (0x5C232C, 0x31879C, 0x3175A0): the chest, the mouth and the neck. Everywhere else it has armor.

**The shell** over its chest has a life of its own, 5,000 here. While it is whole a hit in the chest wears only the shell, each weapon by a factor of its own from the balance file. Ice does by far the most, ten times its worth and charged twenty times; a missile 8.5 times, a Super Missile 4.2. Plasma does half, and Wave and Spazer do nothing. A Power Bomb breaks it at once.

- **It breaks** (0x31879C) with "breakcore". An action with the tag "Omega Cant Break Dermoskeleton" ends first. The action itself says when the shell is gone, by its event 119 (0x316FE8).
- **Then the chest is open,** and what hits it takes the Metroid's life: ice more than its worth, a missile 0.6 of it, a Super Missile 0.27. Beams without ice do nothing.
- **It grows back** (0x317BF0) with "recovercore", after 30 seconds or once it lost 1,000 of its life. It doesn't begin while the action is an attack or says "Ignore Attack". Again event 119 says when.
- **Only once.** What counts how often it grew back (+0xA94) has to be 0 for it. So the second time the chest stays open to the end.

**The mouth** can be hurt with the shell whole, but only while its action has the tag "Omega Mouth Opened": most of the time as it stands. A missile there does 0.3 of its worth.

**A Super Missile** at its mouth or its neck has it stagger if its action lets it ("Can Be Staggered").

**The hold** after a counter ([smart-objects.md](smart-objects.md)) begins only with a hit in the chest while that is open (0x5AECD0). As she holds it each hit counts, with factors of its own.

**It dies** with a camera from afar or one from near by (0x3ED1D4), then as an Alpha: the DNA comes out, it is counted, the door opens. As there, only the DNA tells the place where it was made, and the detector, of its end, 118 steps after the last hit (0x31953C).

## When she stays out of its reach

It jumps back from her (in 0x317BF0, 0x5AEBD8) with "abusejumpback" if it has at least as much room behind it as before it. That is so when

- she is within 300 to its side, it looks at her, and it had to turn round for her twice, while she has been in a Space Jump's spin for more than a second or has clung to something above as a Spider Ball for more than two;
- or she is a ball under its middle, within 200, and it turned round three times.

**From a Power Bomb** (0x29AF3C, 0x296824): when one was laid half a second ago or longer and would reach it, it leaps back, if its shell is whole. With 1,500 of room behind it that is "attackdodgepowerbomb3", with 1,125 "attackdodgepowerbomb2".

## What is missing

- **The burst at its mouth** and the place of the glow weren't compared with the original, only written after it. The glow was looked at in play.
- **How long the anger and "attackturn180" warn** was timed in ours alone. That it is as short in the original follows from the files, which give the lengths; seen there it wasn't.
- **The slap is rare:** its chance is 0.1 and it needs the right place. In three of sixteen random starts (2027-01-01) the Omega never made it in 16,000 steps, and a test that waits for all ten attacks goes on without end there.
- Tried only in the test beside the original, not in the game: both jumps back and the stagger; that the bite and the tail leave a ball alone, the leap a clinging one, and the slap's places.
