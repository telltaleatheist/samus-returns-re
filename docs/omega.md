# The Omega Metroid

The form after the Zeta ([zeta.md](zeta.md)). The first one, `Omega_001`, is in `s070_area7`, and that area can't be finished without its DNA ([area7.md](area7.md)). `src/game/world/omega_ai.h`, over what all Metroids share ([alpha.md](alpha.md)). Two nodes of its tree are its own, in `src/game/behavior/omega_behaviors.h`. Tests: `omega_ai` compares it with the original by drawn requests; `omega_in_play` is the game itself, from the first seal to the second, at three different moments.

So far it comes, walks to Samus and turns round for her. Its shell breaks and grows back, it can be held after a counter, hurt and killed, and it leaves its DNA. **It doesn't attack yet.**

## How it comes

Its room is another one once the area's first seal is open. As Samus comes through `Door015` the level's script plays the scene `introomega` once ([cutscenes.md](cutscenes.md)). Then the door is locked and the fight's camera is on. It walks to within some 430 of her as fast as its action "walk" carries it, some 700 a second.

It has two ways to fight: the second once it has less than 0.66 of its life (0x3EBAA8). What differs in them is said by its attacks.

**It turns round** (0x5C2244) with "attackturn180" when she is nearer than 400, else with "turn180". Within a second after its plasma arc it is always "turn180".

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

**It dies** with a camera from afar or one from near by (0x3ED1D4), then as an Alpha: the DNA comes out, it is counted, the door opens.

## When she stays out of its reach

It jumps back from her (in 0x317BF0, 0x5AEBD8) with "abusejumpback" if it has at least as much room behind it as before it. That is so when

- she is within 300 to its side, it looks at her, and it had to turn round for her twice, while she has been in a Space Jump's spin for more than a second or has clung to something above as a Spider Ball for more than two;
- or she is a ball under its middle, within 200, and it turned round three times.

**From a Power Bomb** (0x29AF3C, 0x296824): when one was laid half a second ago or longer and would reach it, it leaps back, if its shell is whole. With 1,500 of room behind it that is "attackdodgepowerbomb3", with 1,125 "attackdodgepowerbomb2".

## What is missing

- **Its attacks** (0x3ECA98, 0x318CD8): the bite, claws, slap, tail and leap; the plasma; the stalactites and the pools. A level's script can already set a number for the stalactites (`iNumStalactites`, 0x5E5864). With them the order that they come in (0x2584E4), the action with which its last bite began (0x316A64), what the camera shows while one goes on (0x5C2428), and the leap that an action ends in by its event 146 (in 0x316FE8). The counter's action is started by the test itself as long as nothing can be struck back.
- **What its plasma lights up** (in 0x317BF0, 0x316C98, 0x318C60).
- **The flash of its ribs** as the shell is hit is switched on and off, but can't be seen: it is one of the effects by `FXCreateCustomMaterial`, which aren't ported ([effects.md](effects.md)).
- Its action for when it gets angry (0x5AEB78).
- Tried only in the test beside the original, not in the game: both jumps back and the stagger.
